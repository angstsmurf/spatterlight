//
//  MarginContainer.m
//  Spatterlight
//
//  Created by Administrator on 2021-04-02.
//

#import "MarginContainer.h"
#import "MarginImage.h"
#import "FlowBreak.h"
#import "GlkTextBufferWindow.h"
#import "BufferTextView.h"
#include "glk.h"

// How many characters past a margin image its effect on layout can reach.
// Flow breaks and later images further away than this are not examined,
// which keeps re-layout of a long scrollback fast. MarginFlowBreakTests fails
// without these cutoffs.
static const NSUInteger kFlowBreakReach = 1000;

// A line fragment squeezed narrower than this by margin images is pushed
// down below them instead. A slightly arbitrary cutoff width.
static const CGFloat kMinLineFragmentWidth = 50;

@interface MarginContainer () <NSSecureCoding> {
    NSMutableArray<FlowBreak *> *flowbreaks;
    // Character index of the line fragment currently being laid out, or
    // NSNotFound when it is unknown.
    NSUInteger layoutCharIndex;
    // End of the paragraph that line fragment belongs to. A flow break
    // anywhere on the line pushes the whole line down, and the line can't
    // extend past its paragraph.
    NSUInteger layoutParagraphEnd;
}
@end

@implementation MarginContainer

+ (BOOL) supportsSecureCoding {
    return YES;
}

+ (BOOL)isCompatibleWithResponsiveScrolling
{
    return YES;
}

- (instancetype)initWithContainerSize:(NSSize)size {
    self = [super initWithContainerSize:size];
    if (self) {
        layoutCharIndex = NSNotFound;
        layoutParagraphEnd = NSNotFound;
        _marginImages = [[NSMutableArray alloc] init];
        flowbreaks = [[NSMutableArray alloc] init];
    }
    return self;
}

- (instancetype)initWithCoder:(NSCoder *)decoder {
    self = [super initWithCoder:decoder];
    if (self) {
        layoutCharIndex = NSNotFound;
        layoutParagraphEnd = NSNotFound;
        // The arrays come back immutable (or missing, from a damaged
        // archive), and both are appended to later. (decodeArrayOfObjectsOfClass:
        // would be neater, but needs macOS 11.)
        NSArray *images = [decoder decodeObjectOfClasses:[NSSet setWithObjects:[NSArray class], [MarginImage class], nil] forKey:@"marginImages"];
        _marginImages = images ? images.mutableCopy : [[NSMutableArray alloc] init];
        for (MarginImage *img in _marginImages) {
            img.container = self;
        }
        NSArray *breaks = [decoder decodeObjectOfClasses:[NSSet setWithObjects:[NSArray class], [FlowBreak class], nil] forKey:@"flowbreaks"];
        flowbreaks = breaks ? breaks.mutableCopy : [[NSMutableArray alloc] init];
    }

    return self;
}

- (void)encodeWithCoder:(NSCoder *)encoder {
    [super encodeWithCoder:encoder];
    [encoder encodeObject:_marginImages forKey:@"marginImages"];
    [encoder encodeObject:flowbreaks forKey:@"flowbreaks"];
}

- (void)clearImages {
    _marginImages = [[NSMutableArray alloc] init];
    flowbreaks = [[NSMutableArray alloc] init];
    [self.layoutManager textContainerChangedGeometry:self];
}

// A flow break only pushes text below margin images anchored before it, so
// breaks older than the oldest surviving image can never have any effect.
- (void)pruneInertFlowBreaks {
    if (!flowbreaks.count)
        return;
    if (!_marginImages.count) {
        [flowbreaks removeAllObjects];
        return;
    }
    // Margin images are appended in pos order, so the first is the oldest.
    NSUInteger oldest = _marginImages.firstObject.pos;
    NSIndexSet *inert = [flowbreaks indexesOfObjectsPassingTest:^BOOL(FlowBreak *f, NSUInteger idx, BOOL *stop) {
        return f.pos < oldest;
    }];
    [flowbreaks removeObjectsAtIndexes:inert];
}

// When the container changes size (as it does on every step of a live
// resize), the text rewraps and the anchors of the margin images move. Forget
// their cached bounds, so that they are recalculated during the re-layout
// that follows instead of staying where they were at the old width.
- (void)setSize:(NSSize)size {
    if (!NSEqualSizes(size, self.size)) {
        for (MarginImage *i in _marginImages)
            [i uncacheBounds];

        for (FlowBreak *f in flowbreaks)
            [f uncacheBounds];
    }
    super.size = size;
}

- (void)invalidateLayout:(id)sender {
    [self pruneInertFlowBreaks];

    for (MarginImage *i in _marginImages)
        [i uncacheBounds];

    for (FlowBreak *f in flowbreaks)
        [f uncacheBounds];

    [self.layoutManager textContainerChangedGeometry:self];
}

- (void)addImage:(NSImage *)image
       alignment:(NSInteger)alignment
              at:(NSUInteger)pos
          linkid:(NSUInteger)linkid {
    MarginImage *mi = [[MarginImage alloc] initWithImage:image
                                               alignment:alignment
                                                  linkId:linkid
                                                      at:pos
                                                  sender:self];
    BOOL wasSimple = (_marginImages.count == 0);
    [_marginImages addObject:mi];
    if (wasSimple) {
        // The container just stopped being a simple rectangle
        [self.layoutManager textContainerChangedGeometry:self];
    } else {
        [self invalidateLayoutFrom:pos];
    }
}

// A new margin image or flow break can only affect text at or after its
// anchor, so there is no need to throw away the layout of everything above it.
- (void)invalidateLayoutFrom:(NSUInteger)pos {
    NSLayoutManager *layout = self.layoutManager;
    NSUInteger length = layout.textStorage.length;
    if (pos < length)
        [layout invalidateLayoutForCharacterRange:NSMakeRange(pos, length - pos)
                             actualCharacterRange:NULL];
}

- (void)flowBreakAt:(NSUInteger)pos {
    FlowBreak *f = [[FlowBreak alloc] initWithPos:pos];
    [flowbreaks addObject:f];
    [self invalidateLayoutFrom:pos];
}

// Flow breaks are appended in pos order, so a binary search finds one.
- (BOOL)hasFlowBreakAt:(NSUInteger)pos {
    NSUInteger low = 0, high = flowbreaks.count;
    while (low < high) {
        NSUInteger middle = low + (high - low) / 2;
        NSUInteger found = flowbreaks[middle].pos;
        if (found == pos)
            return YES;
        if (found < pos)
            low = middle + 1;
        else
            high = middle;
    }
    return NO;
}

- (BOOL)isSimpleRectangularTextContainer {
    return _marginImages.count == 0;
}

// The typesetter calls this variant, which in NSTextContainer forwards to the
// sweepDirection: one below. Remember which character the line starts at, so
// that we can skip margin images and flow breaks anchored further down. They
// sit below this line and can't intersect it, and asking for their bounds
// would force a nested layout all the way to their anchors, which makes a
// re-layout of a long scrollback many times slower.
// A margin image is always anchored at the start of a line, but a flow break
// may follow text on its line. We don't know yet where this line will end, so
// flow breaks are only skipped when they are past the end of the paragraph.
// The marks of flow breaks may stand between the start of the line and the
// anchor of its margin image (a list of pictures, each with a flow break
// after its caption), so the line counts as starting after them. Otherwise
// the image would be skipped and its caption would run underneath it.
- (NSRect)lineFragmentRectForProposedRect:(NSRect)proposedRect
                                  atIndex:(NSUInteger)characterIndex
                         writingDirection:(NSWritingDirection)baseWritingDirection
                            remainingRect:(NSRect *)remainingRect {
    NSUInteger savedIndex = layoutCharIndex;
    NSUInteger savedParagraphEnd = layoutParagraphEnd;
    layoutCharIndex = characterIndex;
    layoutParagraphEnd = NSNotFound;
    if (flowbreaks.count) {
        NSString *string = self.layoutManager.textStorage.string;
        if (characterIndex < string.length)
            layoutParagraphEnd = NSMaxRange([string paragraphRangeForRange:NSMakeRange(characterIndex, 0)]);
        while ([self hasFlowBreakAt:layoutCharIndex])
            layoutCharIndex++;
    }
    NSRect rect = [super lineFragmentRectForProposedRect:proposedRect
                                                 atIndex:characterIndex
                                        writingDirection:baseWritingDirection
                                           remainingRect:remainingRect];
    layoutCharIndex = savedIndex;
    layoutParagraphEnd = savedParagraphEnd;
    return rect;
}

// Fit the line fragment around the margin images. The outer loop repeats
// until a full pass over the images finds no overlap. For each overlapping
// image, the inner loop narrows the fragment past the image, and whenever
// that leaves it too narrow (kMinLineFragmentWidth), moves it below the last
// image it collided with at its original width, and tries again. The
// fragment only ever moves right, gets narrower, or moves down.
- (NSRect)lineFragmentRectForProposedRect:(NSRect)proposed
                           sweepDirection:(NSLineSweepDirection)sweepdir
                        movementDirection:(NSLineMovementDirection)movementdir
                            remainingRect:(NSRect *)remaining {
    NSRect bounds;
    NSRect rect;
    MarginImage *lastleft, *lastright;

    rect = [super lineFragmentRectForProposedRect:proposed
                                   sweepDirection:sweepdir
                                movementDirection:movementdir
                                    remainingRect:remaining];

    if (_marginImages.count == 0)
        return rect;

    BOOL overlapped = YES;
    NSRect newrect = rect;

    while (overlapped) {
        overlapped = NO;
        lastleft = lastright = nil;

        for (MarginImage *image in _marginImages.reverseObjectEnumerator) {
            if (layoutCharIndex != NSNotFound && image.pos > layoutCharIndex)
                continue;

            // Measure the flow breaks that follow this image before placing
            // the line. A flow break finds its position by forcing layout up
            // to its anchor and then invalidating that line again, and this
            // has to happen up front. If it is left to adjustForBreaks:, which
            // only runs once the line is found to overlap an image, that
            // nested layout happens halfway through placing the line. Lines
            // then end up at the wrong height, beside an image they should be
            // below or on top of the lines above. MarginFlowBreakTests fails
            // without this loop.
            for (FlowBreak *f in flowbreaks)
                if (f.pos > image.pos) {
                    if (f.pos - image.pos > kFlowBreakReach)
                        break;
                    if (layoutParagraphEnd != NSNotFound && f.pos >= layoutParagraphEnd)
                        break;
                    [f boundsWithLayout:self.layoutManager];
                }

            bounds = [image boundsWithLayout:self.layoutManager];

            if (NSIntersectsRect(bounds, newrect)) {
                overlapped = YES;

                newrect = [self adjustForBreaks:newrect];

                BOOL overlapped2 = YES;

                // The call above may have moved the rect down, so we need to
                // check if the image still intersects

                while (overlapped2) // = while (NSIntersectsRect(bounds,
                                    // newrect) || newrect.size.width <= kMinLineFragmentWidth)
                {
                    overlapped2 = NO;

                    if (NSIntersectsRect(bounds, newrect)) {
                        overlapped2 = YES;
                        if (image.glkImgAlign == imagealign_MarginLeft) {
                            // If we intersect with a left-aligned image, cut
                            // off the left end of the rect

                            newrect.size.width -=
                                (NSMaxX(bounds) - newrect.origin.x);
                            newrect.origin.x = NSMaxX(bounds);
                            lastleft = image;
                        } else // If the image is right-aligned, cut off the
                               // right end of line fragment rect
                        {
                            newrect.size.width =
                                bounds.origin.x - newrect.origin.x;
                            lastright = image;
                        }
                    }
                    if (newrect.size.width <= kMinLineFragmentWidth) {
                        overlapped2 = YES;
                        // If the rect has now become too narrow, push it down
                        // and restore original width
                        newrect.size.width = rect.size.width; // Original width
                        newrect.origin.x = rect.origin.x;
                        if (lastleft && lastright) {
                            newrect.origin.y = MIN(NSMaxY(lastright.bounds),
                                                   NSMaxY(lastleft.bounds));
                            // If the rect is squeezed between a right-aligned
                            // and a left-aligned image, push it down below the
                            // highest of the two
                        } else {
                            if (lastleft)
                                newrect.origin.y = NSMaxY(lastleft.bounds);
                            else
                                newrect.origin.y = NSMaxY(lastright.bounds);
                        }

                        lastleft = lastright = nil;
                    }
                }
            }
        }
    }
    return newrect;
}

- (NSRect)adjustForBreaks:(NSRect)rect {
    NSRect flowrect;

    for (FlowBreak *f in flowbreaks.reverseObjectEnumerator) {
        if (layoutParagraphEnd != NSNotFound && f.pos >= layoutParagraphEnd)
            continue;
        if (_marginImages.count == 1) {
            if (f.pos - _marginImages.firstObject.pos > kFlowBreakReach)
                continue;
        }
        flowrect = [f boundsWithLayout:self.layoutManager];

        if (NSIntersectsRect(flowrect, rect)) {
            CGFloat lowest = 0;

            for (MarginImage *img2 in _marginImages)
                // Moving below the lowest image drawn before the flowbreak.
                // A flowbreak does not affect images drawn after it.
                if (img2.pos < f.pos && NSMaxY(img2.bounds) > lowest &&
                    NSMaxY(img2.bounds) > rect.origin.y) {
                    lowest = NSMaxY(img2.bounds) + 1;
                }

            if (lowest > 0)
                rect.origin.y = lowest;
        }
    }

    return rect;
}

- (void)unoverlap:(MarginImage *)image {
    // Skip if we only have one image, or none, or bounds are empty
    if (_marginImages.count < 2 || NSIsEmptyRect(image.bounds))
        return;
    NSUInteger index = [_marginImages indexOfObject:image];
    if (index == NSNotFound)
        return;

    NSTextView *textview = self.textView;

    CGFloat leftMargin =
        textview.textContainerInset.width + self.lineFragmentPadding;
    CGFloat rightMargin = textview.frame.size.width -
                          textview.textContainerInset.width * 2 -
                          self.lineFragmentPadding;
    NSRect adjustedBounds = image.bounds;

    // If outside margin, move to opposite margin
    if (image.glkImgAlign == imagealign_MarginLeft &&
        NSMaxX(adjustedBounds) > rightMargin + 1) {
        // Left-aligned image outside right margin
        adjustedBounds.origin.x = self.lineFragmentPadding;
    } else if (image.glkImgAlign == imagealign_MarginRight &&
               adjustedBounds.origin.x < leftMargin - 1) {
        // Right-aligned image outside left margin
        adjustedBounds.origin.x = rightMargin - adjustedBounds.size.width;
    }

    for (NSInteger i = (NSInteger)index - 1; i >= 0; i--) {
        MarginImage *img2 = _marginImages[(NSUInteger)i];

        // Margin images are appended in pos order and unoverlap only ever moves
        // the current image down, never up - so once we're kFlowBreakReach character
        // positions past img2 there's no way a downward push could reach it.
        // Mirrors the flowbreak cutoff in lineFragmentRectForProposedRect:.
        if (image.pos - img2.pos > kFlowBreakReach)
            break;

        // If overlapping, shift in opposite alignment direction
        if (NSIntersectsRect(img2.bounds, adjustedBounds)) {
            if (image.glkImgAlign == img2.glkImgAlign) {
                if (image.glkImgAlign == imagealign_MarginLeft) {
                    adjustedBounds.origin.x =
                        NSMaxX(img2.bounds) + self.lineFragmentPadding;
                    // Move to the right of image if both left-aligned,
                    // or below and to left margin if we get too close to the
                    // right margin
                    if (NSMaxX(adjustedBounds) > rightMargin + 1) {
                        adjustedBounds.origin.x = self.lineFragmentPadding;
                        adjustedBounds.origin.y = NSMaxY(img2.bounds) + 1;
                    } else if (img2.bounds.origin.y > adjustedBounds.origin.y)
                        adjustedBounds.origin.y = img2.bounds.origin.y;
                    // Try to keep an even upper edge on images pushed down.
                    // This looks nicer and simplifies calculations
                } else {
                    adjustedBounds.origin.x = img2.bounds.origin.x -
                                              adjustedBounds.size.width -
                                              self.lineFragmentPadding;
                    // Move to the left of image if both right-aligned,
                    // or below and to right margin if we get too close to the
                    // left margin
                    if (adjustedBounds.origin.x < leftMargin - 1) {
                        adjustedBounds.origin.x =
                            rightMargin - adjustedBounds.size.width;
                        adjustedBounds.origin.y = NSMaxY(img2.bounds) + 1;
                    } else if (img2.bounds.origin.y > adjustedBounds.origin.y)
                        adjustedBounds.origin.y = img2.bounds.origin.y;
                }
            } else {
                // If we have collided with an image of opposite alignment,
                // move below it and back to margin
                if (image.glkImgAlign == imagealign_MarginLeft)
                    adjustedBounds.origin.x = self.lineFragmentPadding;
                else
                    adjustedBounds.origin.x =
                        rightMargin - adjustedBounds.size.width;
                adjustedBounds.origin.y = NSMaxY(img2.bounds) + 1;
            }
        }
    }

    image.bounds = adjustedBounds;
}

- (void)drawRect:(NSRect)rect {
    BufferTextView *textview = (BufferTextView *)self.textView;
    NSSize inset = textview.textContainerInset;
    NSSize size;
    NSRect bounds;

    for (MarginImage *image in _marginImages.reverseObjectEnumerator) {
        bounds = image.bounds;

        if (!NSIsEmptyRect(bounds)) {
            bounds.origin.x += inset.width;
            bounds.origin.y += inset.height;

            if ([textview needsToDrawRect:bounds]) {
                size = image.image.size;
                [image.image
                        drawInRect:bounds
                          fromRect:NSMakeRect(0, 0, size.width, size.height)
                 operation:NSCompositingOperationSourceOver
                          fraction:1.0
                    respectFlipped:YES
                             hints:nil];
            }
        }
    }

    // The padding for a low image is normally settled when layout completes,
    // before any scrolling is worked out. Image bounds can also change in a
    // layout pass that does not reach the end of the container, so catch
    // that here. The frame can't be resized in the middle of drawing.
    [textview bottomPaddingNeedsUpdate];
}

- (NSUInteger)findHyperlinkAt:(NSPoint)point {
    for (MarginImage *image in _marginImages) {
        if ([self.textView mouse:point inRect:image.bounds]) {
            return image.linkid;
        }
    }
    return 0;
}

- (nullable MarginImage *)marginImageAt:(NSPoint)p {
    for (MarginImage *image in _marginImages) {
        if ([self.textView mouse:p inRect:image.bounds]) {
            return image;
        }
    }
    return nil;
}

- (void)shiftAnchorsAfterTrimOf:(NSUInteger)cut {
    if (cut == 0)
        return;

    NSMutableArray<MarginImage *> *keptImages =
        [NSMutableArray arrayWithCapacity:_marginImages.count];
    for (MarginImage *img in _marginImages) {
        if (img.pos < cut)
            continue; // anchor character was trimmed away
        img.pos -= cut;
        [img uncacheBounds];
        [keptImages addObject:img];
    }
    _marginImages = keptImages;

    NSMutableArray<FlowBreak *> *keptBreaks =
        [NSMutableArray arrayWithCapacity:flowbreaks.count];
    for (FlowBreak *f in flowbreaks) {
        if (f.pos < cut)
            continue;
        f.pos -= cut;
        [f uncacheBounds];
        [keptBreaks addObject:f];
    }
    flowbreaks = keptBreaks;

    [self.layoutManager textContainerChangedGeometry:self];
}

- (BOOL)hasMarginImages {
    return (_marginImages.count > 0);
}

- (CGFloat)marginImagesBottom {
    CGFloat bottom = 0;
    for (MarginImage *image in _marginImages) {
        NSRect bounds = image.bounds;
        if (!NSIsEmptyRect(bounds) && NSMaxY(bounds) > bottom)
            bottom = NSMaxY(bounds);
    }
    return bottom;
}

@end
