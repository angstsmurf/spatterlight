#import "GlkTextBufferWindowPrivate.h"

#import "GlkTextGridWindow.h"
#import "Constants.h"
#import "GlkController.h"
#import "Theme.h"
#import "Game.h"
#import "Metadata.h"
#import "GlkStyle.h"
#import "InputHistory.h"
#import "MarginContainer.h"
#import "BufferTextView.h"
#import "Font3LayoutManager.h"
#import "MyAttachmentCell.h"
#include "glkimp.h"

#import "DebugLog.h"

/*
 * GlkTextBufferWindow is the Glk text buffer window type — a scrollable,
 * styled text view used for the main game text. It manages the full
 * NSText* stack (NSTextStorage → NSLayoutManager → MarginContainer →
 * BufferTextView → NSScrollView), handles line and character input requests,
 * maintains command history, supports inline and margin images, hyperlinks,
 * Z-machine color overrides, the find bar, VoiceOver speech, and autosave
 * serialization of all of the above.
 */

@implementation GlkTextBufferWindow

// GlkWindow implements -textview (nil), so it is not auto-synthesized here.
@synthesize textview = _textview;

// These readonly properties are computed by getters in the category files
// (+Scrolling and +Input), so no ivars must be synthesized for them here.
@dynamic scrolledToBottom, editableRange, numberOfColumns, numberOfLines, textHeight;

+ (BOOL) supportsSecureCoding {
    return YES;
}

// Initialize a new text buffer window. Builds the entire NSText* stack from
// scratch: NSTextStorage → NSLayoutManager → MarginContainer → BufferTextView,
// wrapped in an NSScrollView. Also initializes Glk styles from the current
// theme and style hints, command history, and link appearance.
- (instancetype)initWithGlkController:(GlkController *)glkctl_ name:(NSInteger)name_ {

    self = [super initWithGlkController:glkctl_ name:name_];

    if (self) {
        NSInteger marginX = self.theme.bufferMarginX;
        NSInteger marginY = self.theme.bufferMarginY;


        // Deep-copy the style hints so per-window hint changes don't affect others
        self.styleHints = [GlkWindow deepCopyOfStyleHintsArray:self.glkctl.bufferStyleHints];
        styles = [self buildStyles];

        echo = YES;

        _lastchar = '\n';

        // We use lastLineheight to restore scroll position with sub-character size precision
        // after a resize
        lastLineheight = self.theme.bufferCellHeight;
        rewrapLastseenChar = NSNotFound;

        history = [[InputHistory alloc] init];

        self.moveRanges = [[NSMutableArray alloc] init];
        scrollview = [[NSScrollView alloc] initWithFrame:NSZeroRect];

        [self restoreScrollBarStyle];

        // Construct the NSText* stack manually rather than using IB, because
        // we need a custom MarginContainer that supports margin images and
        // flow breaks. The very large height (10M) allows unbounded vertical
        // growth as text accumulates.
        textstorage = [[NSTextStorage alloc] init];
        bufferTextstorage = [textstorage mutableCopy];

        layoutmanager = [[Font3LayoutManager alloc] init];
        layoutmanager.delegate = self;
        layoutmanager.backgroundLayoutEnabled = YES;
        layoutmanager.allowsNonContiguousLayout = NO;
        [textstorage addLayoutManager:layoutmanager];

        container = [[MarginContainer alloc]
                     initWithContainerSize:NSMakeSize(0, 10000000)];

        container.layoutManager = layoutmanager;
        [layoutmanager addTextContainer:container];

        _textview =
        [[BufferTextView alloc] initWithFrame:NSMakeRect(0, 0, 0, 10000000)
                                textContainer:container];

        [self configureBufferTextView:_textview];
        _textview.editable = NO;

        container.textView = _textview;

        scrollview.documentView = _textview;
        scrollview.contentView.copiesOnScroll = YES;
        scrollview.verticalScrollElasticity = NSScrollElasticityNone;

        // The container tracks the text view's width (for word wrapping) but
        // not its height (so the text view grows vertically as text is added).
        container.widthTracksTextView = YES;
        container.heightTracksTextView = NO;

        _textview.delegate = self;
        textstorage.delegate = self;

        _textview.textContainerInset = NSMakeSize((CGFloat)marginX, (CGFloat)marginY);
        _textview.insertionPointColor = styles[style_Normal][NSForegroundColorAttributeName];

        [self updateLinkTextAttributesOf:_textview];

        [_textview enableCaret:nil];

        scrollview.accessibilityLabel = NSLocalizedString(@"buffer scroll view", @"buffer scroll view");

        [self addSubview:scrollview];
        [self observeLiveScroll];

        if (self.glkctl.usesFont3)
            [self createBeyondZorkStyle];

        underlineLinks = (self.themeLinkStyle != NSUnderlineStyleNone);
        [self recalcBackground];
        scrollAdjustTimeStamp = [NSDate distantPast];
    }

    return self;
}

// Apply the standard BufferTextView configuration to the text view built in
// init. Instance-specific properties (frame, insets, colors, delegate,
// editable) are set by the caller.
- (void)configureBufferTextView:(BufferTextView *)textView {
    textView.minSize = NSMakeSize(1, 10000000);
    textView.maxSize = NSMakeSize(10000000, 10000000);
    textView.horizontallyResizable = NO;
    textView.verticallyResizable = YES;
    textView.autoresizingMask = NSViewWidthSizable;
    textView.allowsImageEditing = NO;
    textView.allowsUndo = NO;
    textView.usesFontPanel = NO;
    textView.usesFindBar = YES;
    textView.incrementalSearchingEnabled = YES;
    textView.smartInsertDeleteEnabled = NO;
}

// Append `toAppend` to the text storage, coalescing any pending echo-off delete
// into the same edit pass so the input replacement is a single paint rather
// than two (delete now, append milliseconds later). When echo is off and the
// player submits a line, the typed text is left in place and
// pendingEchoDeleteRange records what to delete; this folds that deletion into
// the next output append. Returns YES if a deferred delete was applied.
- (BOOL)coalescePendingEchoDeleteWithAppend:(NSAttributedString *)toAppend {
    if (pendingEchoDeleteRange.length
        && NSMaxRange(pendingEchoDeleteRange) <= textstorage.length) {
        [textstorage beginEditing];
        [textstorage deleteCharactersInRange:pendingEchoDeleteRange];
        [textstorage appendAttributedString:toAppend];
        [textstorage endEditing];
        pendingEchoDeleteRange = NSMakeRange(0, 0);
        fence = textstorage.length;
        return YES;
    }
    [textstorage appendAttributedString:toAppend];
    return NO;
}

// Apply a deferred echo-off delete if one is pending and still within the text
// storage, then clear the pending range unconditionally. Used by call sites
// (unputString, initLine, cancelLine) that need the ghost input gone before
// they read or manipulate the tail of the text. Returns YES if characters were
// actually deleted.
- (BOOL)applyPendingEchoDeleteIfValid {
    BOOL applied = NO;
    if (pendingEchoDeleteRange.length
        && NSMaxRange(pendingEchoDeleteRange) <= textstorage.length) {
        [textstorage deleteCharactersInRange:pendingEchoDeleteRange];
        applied = YES;
    }
    pendingEchoDeleteRange = NSMakeRange(0, 0);
    return applied;
}

// Override setFrame: to defer the actual frame change until flushDisplay.
// This batching prevents layout thrashing when multiple windows are resized
// in a single update cycle. Also includes a Curses-specific workaround to
// adjust the buffer window height when quote boxes expand the status line.
- (void)setFrame:(NSRect)frame {
    GlkController *glkctl = self.glkctl;

    if (glkctl.gameID == kGameIsCurses && glkctl.quoteBoxes.count && glkctl.turns > 0) {
        // When we extend the height of the status
        // line in Curses in order to make the second line
        // visible when showing quote boxes, we also need to
        // reduce the height of the buffer window below it.
        // This is mainly to prevent the search bar from
        // being partially hidden under the status window.
        for (GlkTextGridWindow *grid in glkctl.gameView.subviews) {
            if ([grid isKindOfClass:[GlkTextGridWindow class]]) {
                frame.size.height = glkctl.gameView.frame.size.height - grid.pendingFrame.size.height;
                frame.origin.y = NSMaxY(grid.pendingFrame);
                break;
            }
        }
    }

    if (self.framePending && NSEqualRects(self.pendingFrame, frame)) {
        // Same frame as last frame, returning
        return;
    }
    self.framePending = YES;
    self.pendingFrame = frame;

    if (self.inLiveResize)
        [self flushDisplay];
}

// Commit all pending changes to the display:
// 1. Apply any deferred frame change
// 2. If a clear is pending, replace textstorage with the buffered content
// 3. Otherwise, append buffered text to textstorage
// 4. Perform any pending scroll
// Hyphenation follows the game's language through the NSLanguage attribute
// carried by every style (see styleAttributesWithLanguage:), not through
// the NSHyphenationLanguage user default: TextKit reads that default only
// once per process, and each write to it posted a defaults-changed
// notification whose AppKit-side KVO fan-out cost up to a third of the main
// thread on timer-driven games.
// Applies a frame change deferred by setFrame:. wasAtBottom is the
// scrolledToBottom state captured before this flush appended any text.
- (void)applyPendingFrameWasAtBottom:(BOOL)wasAtBottom {
    GlkController *glkctl = self.glkctl;
    if (!self.framePending)
        return;
    self.framePending = NO;
    if (!NSEqualRects(self.pendingFrame, self.frame)) {

        if ([container hasMarginImages])
            [container invalidateLayout:nil];

        if (NSMaxX(self.pendingFrame) > NSWidth(glkctl.gameView.bounds) && NSWidth(self.pendingFrame) > 10) {
            self.pendingFrame = NSMakeRect(self.pendingFrame.origin.x, self.pendingFrame.origin.y, NSWidth(glkctl.gameView.bounds) - self.pendingFrame.origin.x, self.pendingFrame.size.height);
        }

        // A width change re-wraps the whole document, so every
        // y-coordinate captured in the old layout — the clip origin as
        // well as _lastseen — is invalid afterwards: content above the
        // viewport that wraps to more lines pushes everything below it
        // further down. Capture the position as a character anchor
        // before the old layout goes away, and schedule the same
        // uncapped restore used after theme changes and live resizes.
        // Without this, a game-driven arrange (e.g. ADRIFT opening its
        // map pane) leaves the auto-scroll caps aiming at old-layout
        // coordinates, which strands the view mid-scrollback when the
        // rewrap growth exceeds the caps (wide margins and large line
        // spacing make it large). Live resizes and fullscreen
        // transitions store/restore around the whole gesture instead.
        BOOL rewrapRestore = NSWidth(self.pendingFrame) != NSWidth(self.frame)
            && !_pendingScrollRestore && !self.inLiveResize
            && !glkctl.ignoreResizes && textstorage.length > 0;
        if (rewrapRestore) {
            [self storeScrollOffset];
            // _lastseen is a y-coordinate in the layout that is about to
            // go away; remember the character under it so restoreScroll
            // can recompute it once the new layout exists. Also note
            // whether an auto-scroll was pending: it will run against
            // old-layout coordinates and typically go nowhere, so the
            // restore re-runs it afterwards.
            if (_lastseen > 0) {
                rewrapLastseenChar =
                    [layoutmanager characterIndexForPoint:NSMakePoint(0, (CGFloat)_lastseen - 1)
                                          inTextContainer:container
                 fractionOfDistanceBetweenInsertionPoints:nil];
                if (rewrapLastseenChar >= textstorage.length)
                    rewrapLastseenChar = textstorage.length - 1;
            }
            rewrapFollowupScroll = _pendingScroll;
        }

        super.frame = self.pendingFrame;

        // If the viewport shrank while we were pinned to the bottom,
        // re-pin immediately. Without this, a live-resize shrink leaves
        // clipView.bounds.origin.y unchanged while the viewport height
        // decreases, so NSMaxY(clipView.bounds) no longer reaches the
        // document end and the last line disappears below the visible area.
        // Growing works without intervention: the clip view extending
        // downward already satisfies scrolledToBottom, so the existing
        // restoreScroll / layoutComplete path is not needed there.
        // (On a rewrap this is a stale-layout best effort that reduces
        // the visible jump; the scheduled restoreScroll finishes the job.)
        //
        // A scroll-to-bottom that is still in flight (queued callback or
        // running animation) counts as "was at bottom": when a game
        // prints a line and then opens a graphics window above this one
        // (Alan 2's pause-then-viewer sequence), the append and the frame
        // shrink arrive in separate flushes, and at this point the view
        // still sits one line above the bottom waiting for the delayed
        // scroll. That callback caps its advance to one viewport of the
        // now-shrunken window, which strands the view mid-scrollback with
        // nothing scheduled to finish the job. For the in-flight case the
        // re-pin is capped at _lastseen so it can never race past output
        // the player hasn't acknowledged.
        BOOL bottomScrollInFlight = scrollToBottomPending
            || (scrolling && lastAtBottom);
        if ((wasAtBottom || bottomScrollInFlight) && !self.scrolledToBottom) {
            NSClipView *clipView = scrollview.contentView;
            CGFloat viewportHeight = NSHeight(clipView.bounds);
            CGFloat newBottom = NSMaxY(_textview.frame) - viewportHeight
                                + _textview.textContainerInset.height;
            if (!wasAtBottom && newBottom > (CGFloat)_lastseen)
                newBottom = (CGFloat)_lastseen;
            if (newBottom > clipView.bounds.origin.y) {
                [clipView scrollToPoint:NSMakePoint(clipView.bounds.origin.x, newBottom)];
                [scrollview reflectScrolledClipView:clipView];
            }
            // The capped in-flight re-pin may stop short of the true
            // bottom; only record "at bottom" when that is actually so,
            // or a later restoreScroll would jump past unread text.
            if (wasAtBottom || self.scrolledToBottom)
                lastAtBottom = YES;
        }

        if (rewrapRestore) {
            _pendingScrollRestore = YES;
            [self performSelector:@selector(restoreScroll:) withObject:nil afterDelay:0.2];
        }
    }
}

// Remembers the bottom edge of the viewport for applyPendingFrameKeepingBottom.
// Unlike the character anchor of storeScrollOffset this is an exact position.
// An animated scroll to the bottom may have stopped a few points past the end
// of the text, which would not survive the next resize, so settle that first.
- (void)storeClipBottom {
    NSClipView *clipView = scrollview.contentView;
    CGFloat end = MAX(0, NSHeight(_textview.frame) - NSHeight(clipView.bounds));
    if (NSMinY(clipView.bounds) > end) {
        [clipView scrollToPoint:NSMakePoint(NSMinX(clipView.bounds), end)];
        [scrollview reflectScrolledClipView:clipView];
    }
    storedClipBottom = NSMaxY(clipView.bounds);
}

// Applies a frame deferred by setFrame: at once, for a window growing upward
// on screen (the end of the fullscreen animation). The text at the stored
// bottom of the view stays where it is and more of the text above is uncovered.
// When there is no more text above, the clip origin stays at 0 and the text
// moves up along with the top of the window.
- (void)setScrollerHiddenDuringAnimation:(BOOL)hidden {
    scrollview.verticalScroller.alphaValue = hidden ? 0 : 1;
}

- (void)applyPendingFrameKeepingBottom {
    if (self.framePending) {
        self.framePending = NO;
        super.frame = self.pendingFrame;
    }
    NSClipView *clipView = scrollview.contentView;
    // Text shorter than the viewport stays at the top
    CGFloat bottom = MIN(storedClipBottom, NSHeight(_textview.frame));
    [clipView scrollToPoint:NSMakePoint(NSMinX(clipView.bounds),
                                        MAX(0, bottom - NSHeight(clipView.bounds)))];
}

// Runs the auto-scroll requested by this flush's output, unless the user
// has paused it by scrolling up during a command script.
- (void)resumeAutoScrollWasAtBottom:(BOOL)wasAtBottom {
    GlkController *glkctl = self.glkctl;
    // Resume auto-scrolling once the user has scrolled back to the bottom.
    // wasAtBottom was captured before flushDisplay appended, so it reflects
    // whether the user was following output rather than the just-grown
    // document (which always reads as "not at bottom" until we scroll).
    // This is the resume counterpart to userDidScrollFromPosition's pause and
    // covers both command-script and timer-driven output.
    if (pauseScrolling && wasAtBottom)
        pauseScrolling = NO;

    if (glkctl.commandScriptRunning) {
        if (!commandScriptWasRunning) {
            // A command script just started
            pauseScrolling = NO;
            commandScriptWasRunning = YES;
        }

        if (pauseScrolling) {
            _pendingScroll = NO;
            return;
        }
    } else if (commandScriptWasRunning) {
        // A command script was just switched off
        pauseScrolling = NO;
        commandScriptWasRunning = NO;
    }

    [self reallyPerformScroll];
}

- (void)flushDisplay {
    if (!bufferTextstorage)
        bufferTextstorage = [[NSMutableAttributedString alloc] init];

    // Capture whether the user is following output at the bottom *before* we
    // append new text (which would grow the document and make the check read
    // false). Used to gate scrollback trimming, which must not run while the
    // user has paged or scrolled up to read.
    BOOL wasAtBottom = self.scrolledToBottom;

    [self applyPendingFrameWasAtBottom:wasAtBottom];

    if (_pendingClear) {
        [self reallyClear];
        [textstorage setAttributedString:bufferTextstorage];
        // A window clear starts a fresh page, so the viewport belongs at the
        // top. AppKit only auto-clamps the scroll origin back to the top when
        // the new content is shorter than the viewport; without this reset an
        // equally-tall (or taller) post-clear page — e.g. an ADRIFT title
        // screen's multi-screen "Playing Instructions" — inherits the previous
        // page's bottom scroll origin and opens scrolled to its end. (The
        // _lastseen == 0 early-return in reallyPerformScroll leaves the origin
        // untouched, so it can't correct this on its own.) Skipped during
        // autorestore, where restoreScroll re-applies the saved position.
        if (!_pendingScrollRestore)
            [self scrollToTop];
    } else if (bufferTextstorage.length) {
        [self coalescePendingEchoDeleteWithAppend:bufferTextstorage];
    }

    bufferTextstorage = [[NSMutableAttributedString alloc] init];

    [self trimScrollbackIfNeeded:wasAtBottom];

    if (_pendingScroll)
        [self resumeAutoScrollWasAtBottom:wasAtBottom];
}

// Returns the style attributes with the game's language added as the
// NSLanguage attribute (the value of NSLanguageIdentifierAttributeName,
// spelled out so builds with a pre-12 deployment target link). TextKit
// hyphenates each range according to this attribute; it also informs
// spell checking and VoiceOver. Games without language metadata get
// English, as the old NSHyphenationLanguage code did.
- (NSDictionary *)styleAttributesWithLanguage:(NSDictionary *)attributes {
    NSString *language = self.glkctl.game.metadata.language;
    if (!language.length)
        language = @"en";
    if ([attributes[@"NSLanguage"] isEqualToString:language])
        return attributes;
    NSMutableDictionary *withLanguage = [attributes mutableCopy];
    withLanguage[@"NSLanguage"] = language;
    return withLanguage;
}

// Track user scrolling while the game produces unattended output —
// command-script playback or a timer-driven (real-time/animated) game.
// Scrolling up pauses auto-scrolling so the user can read; scrolling back to
// the bottom resumes it.
//
// Called *after* the scroll has been applied, with the clip origin from
// before it, by every route the user has for moving the view: the scroll
// wheel, a live scroll (trackpad gesture or scroller knob), and the paging
// keys. The verdict comes from where the view ended up, not from the event's
// deltas: a gesture's opening event often carries no delta at all, and the
// trackpad-momentum sub-events wobble in both directions.
//
// The at-bottom test takes priority: once the user has scrolled back down to
// the bottom, a rubber-band/momentum bounce there must not re-arm the pause
// while the view is sitting on the input prompt — leaving auto-scroll stuck off
// after the next command. Being at the bottom always resumes (and never
// pauses). It is the strict scrolledToBottom test, not "within one viewport of
// the bottom", so that a pause just set is not cancelled straight away.
- (void)userDidScrollFromPosition:(CGFloat)oldPosition {
    if (self.glkctl.commandScriptRunning || self.glkctl.timerActive) {
        if (self.scrolledToBottom) {
            pauseScrolling = NO;
        } else if (scrollview.contentView.bounds.origin.y < oldPosition) {
            // The view moved up, away from the bottom. Auto-scroll only ever
            // moves it down, so this was the user.
            pauseScrolling = YES;
        }
    }
}

// The same, for an upward scroll that may be applied as a short animation (a
// plain mouse wheel tick, a paging key): the view may not have moved yet, in
// which case the test saw nothing, so look again once it has had time to land.
// Skip the second look if the viewport changed height meanwhile: when the
// window grows (an HTML TADS map window above it closing as a command is
// entered — every keystroke comes through here via scrollRangeToVisible:),
// the clip origin moves up so that the taller viewport still ends at the end
// of the document. That is not the user scrolling, and pausing on it strands
// the view above the reply.
- (void)userDidScrollUpFromPosition:(CGFloat)oldPosition {
    [self userDidScrollFromPosition:oldPosition];
    if (!pauseScrolling) {
        CGFloat oldHeight = NSHeight(scrollview.contentView.bounds);
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(0.3 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
            if (NSHeight(self->scrollview.contentView.bounds) == oldHeight)
                [self userDidScrollFromPosition:oldPosition];
        });
    }
}

// Called from -[BufferTextView scrollWheel:] after the event has been passed
// on to the scroll view.
- (void)scrollWheelchanged:(NSEvent *)event fromPosition:(CGFloat)oldPosition {
    if (event.scrollingDeltaY > 0)
        [self userDidScrollUpFromPosition:oldPosition];
    else
        [self userDidScrollFromPosition:oldPosition];
}

// Live scrolls — trackpad gestures and dragging the scroller knob — are
// tracked by the scroll view itself and mostly never reach scrollWheel:, so
// follow them through its notifications instead.
- (void)observeLiveScroll {
    NSNotificationCenter *center = NSNotificationCenter.defaultCenter;
    [center addObserver:self selector:@selector(willStartLiveScroll:)
                   name:NSScrollViewWillStartLiveScrollNotification object:scrollview];
    [center addObserver:self selector:@selector(didLiveScroll:)
                   name:NSScrollViewDidLiveScrollNotification object:scrollview];
    [center addObserver:self selector:@selector(didLiveScroll:)
                   name:NSScrollViewDidEndLiveScrollNotification object:scrollview];
}

- (void)willStartLiveScroll:(NSNotification *)notification {
    liveScrollStartPosition = scrollview.contentView.bounds.origin.y;
}

- (void)didLiveScroll:(NSNotification *)notification {
    [self userDidScrollFromPosition:liveScrollStartPosition];
}

// Make this window's text view the first responder (keyboard focus).
- (void)grabFocus {
    BufferTextView *localTextView = _textview;
    dispatch_async(dispatch_get_main_queue(), ^{
        [self.window makeFirstResponder:localTextView];
    });
}

// This window wants focus if it has an active character or line input request.
- (BOOL)wantsFocus {
    return char_request || line_request;
}

// Called when the interpreter process terminates. Locks the text view to
// read-only, grabs focus for accessibility, and performs a final scroll/flush.
- (void)terpDidStop {
    _textview.editable = NO;
    [self grabFocus];
    [self performScroll];
    [self flushDisplay];
}

// Insert blank lines at the beginning of the text storage. Used during
// autorestore to pad the text so that scroll position can be restored
// correctly (the restored content needs the same vertical extent).
- (void)padWithNewlines:(NSUInteger)lines {
    if (lines == 0)
        return;
    NSString *newlinestring = [@"" stringByPaddingToLength:lines
                                                withString:@"\n"
                                           startingAtIndex:0];
    NSDictionary *attributes = nil;
    if (textstorage.length)
        attributes = [textstorage attributesAtIndex:0 effectiveRange:nil];
    else if ([styles[style_Normal] isKindOfClass:[NSDictionary class]])
        attributes = styles[style_Normal];
    NSAttributedString *attrStr = [[NSAttributedString alloc] initWithString:newlinestring attributes:attributes];
    [textstorage insertAttributedString:attrStr atIndex:0];
    if (self.moveRanges.count) {
        NSRange range = self.moveRanges.firstObject.rangeValue;
        range.location += lines;
        (self.moveRanges)[0] = [NSValue valueWithRange:range];
    }
    fence += lines;
}

- (BOOL)validateMenuItem:(NSMenuItem *)menuItem {
    return [_textview validateMenuItem:menuItem];
}

#pragma mark Font 3

// Font 3 characters are laid out as empty cells that Font3LayoutManager paints.

- (void)textStorage:(NSTextStorage *)textStorage didProcessEditing:(NSTextStorageEditActions)editedMask range:(NSRange)editedRange changeInLength:(NSInteger)delta {
    [Font3LayoutManager restoreBaseFontsInTextStorage:textStorage range:editedRange];
}

- (NSUInteger)layoutManager:(NSLayoutManager *)layoutManager shouldGenerateGlyphs:(const CGGlyph *)glyphs properties:(const NSGlyphProperty *)props characterIndexes:(const NSUInteger *)charIndexes font:(NSFont *)aFont forGlyphRange:(NSRange)glyphRange {
    return [Font3LayoutManager layoutManager:layoutManager shouldGenerateGlyphs:glyphs properties:props characterIndexes:charIndexes font:aFont forGlyphRange:glyphRange];
}

- (NSControlCharacterAction)layoutManager:(NSLayoutManager *)layoutManager shouldUseAction:(NSControlCharacterAction)action forControlCharacterAtIndex:(NSUInteger)charIndex {
    return [Font3LayoutManager layoutManager:layoutManager shouldUseAction:action forControlCharacterAtIndex:charIndex];
}

- (NSRect)layoutManager:(NSLayoutManager *)layoutManager boundingBoxForControlGlyphAtIndex:(NSUInteger)glyphIndex forTextContainer:(NSTextContainer *)textContainer proposedLineFragment:(NSRect)proposedRect glyphPosition:(NSPoint)glyphPosition characterIndex:(NSUInteger)charIndex {
    return [Font3LayoutManager layoutManager:layoutManager boundingBoxForControlGlyphAtIndex:glyphIndex forTextContainer:textContainer proposedLineFragment:proposedRect glyphPosition:glyphPosition characterIndex:charIndex];
}

#pragma mark Inline images

// A theme can cap the line height (a paragraph style's maximum line height),
// and the cap applies to a line with an inline image in it too: a picture,
// standing on the baseline, then runs up over the lines above. Make such a
// line tall enough for the pictures in it. An image no taller than its font's
// own line height (such as a graphics character drawn as an image) is text
// sized, and keeps to the cap as the text does, so that rows of them still
// meet when the cap is there to close the gaps between rows.
- (BOOL)layoutManager:(NSLayoutManager *)layoutManager shouldSetLineFragmentRect:(inout NSRect *)lineFragmentRect lineFragmentUsedRect:(inout NSRect *)lineFragmentUsedRect baselineOffset:(inout CGFloat *)baselineOffset inTextContainer:(NSTextContainer *)textContainer forGlyphRange:(NSRange)glyphRange {
    NSRange charRange = [layoutManager characterRangeForGlyphRange:glyphRange actualGlyphRange:NULL];
    __block CGFloat above = 0, below = 0;
    NSRect proposed = *lineFragmentRect;
    [layoutManager.textStorage enumerateAttribute:NSAttachmentAttributeName inRange:charRange options:0 usingBlock:^(id value, NSRange range, BOOL *stop) {
        if (![value isKindOfClass:[NSTextAttachment class]])
            return;
        id cell = ((NSTextAttachment *)value).attachmentCell;
        if (![cell isKindOfClass:[MyAttachmentCell class]] || ((MyAttachmentCell *)cell).isMargin)
            return;
        // y is the image's bottom, measured up from the baseline.
        NSRect frame = [(MyAttachmentCell *)cell cellFrameForTextContainer:textContainer proposedLineFragment:proposed glyphPosition:NSZeroPoint characterIndex:range.location];
        NSFont *font = [layoutManager.textStorage attribute:NSFontAttributeName atIndex:range.location effectiveRange:NULL];
        if (font && frame.size.height <= [layoutManager defaultLineHeightForFont:font])
            return;
        above = MAX(above, NSMaxY(frame));
        below = MAX(below, -NSMinY(frame));
    }];
    if (above == 0 && below == 0)
        return NO;

    CGFloat grow = MAX(0, above - *baselineOffset);
    CGFloat height = lineFragmentRect->size.height + grow;
    height = MAX(height, *baselineOffset + grow + below);
    if (grow == 0 && height == lineFragmentRect->size.height)
        return NO;
    *baselineOffset += grow;
    CGFloat extra = height - lineFragmentRect->size.height;
    lineFragmentRect->size.height = height;
    lineFragmentUsedRect->size.height += extra;
    return YES;
}

@end
