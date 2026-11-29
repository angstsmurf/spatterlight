/*
 * Application -- the main application controller
 */

#import <CoreSpotlight/CoreSpotlight.h>

#import "AppDelegate.h"
#import "Constants.h"
#import "GlkController.h"
#import "GlkController+Speech.h"
#import "Preferences.h"
#import "CoreDataManager.h"
#import "NSString+Categories.h"
#import "AttributeDictionaryTransformer.h"
#import "InsecureValueTransformer.h"
#import "ColorTransformer.h"
#import "HelpPanelController.h"
#import "InfoController.h"
#import "FolderAccess.h"
#import "LibController.h"
#import "TableViewController.h"
#import "TableViewController+DragDrop.h"
#import "TableViewController+LibraryManagement.h"
#import "GameLauncher.h"
#import "Metadatahandler.h"
#import "Game.h"
#import "Theme.h"

#import "DebugLog.h"
#import "NSAlert+Spatterlight.h"

// Debug builds log to stderr without the NSLog timestamp prefix.
#ifdef DEBUG
#define NSLog(FORMAT, ...)                                                     \
    fprintf(stderr, "%s\n",                                                    \
            [[NSString stringWithFormat:FORMAT, ##__VA_ARGS__] UTF8String])
#endif

@interface AppDelegate () <NSWindowDelegate, NSWindowRestoration> {
    HelpPanelController *_helpLicenseWindow;
    NSDocumentController *theDocCont;
    BOOL addToRecents;
}
@end

@implementation AppDelegate

- (void)awakeFromNib {
    [super awakeFromNib];

    InsecureValueTransformer *insecureValueTransformer = nil;

    if (@available(macOS 10.14, *)) {
        AttributeDictionaryTransformer *dicTransformer = [AttributeDictionaryTransformer new];
        [NSValueTransformer setValueTransformer:dicTransformer
                                        forName:@"AttributeDictionaryTransformer"];

        ColorTransformer *colorTransformer = [ColorTransformer new];
        [NSValueTransformer setValueTransformer:colorTransformer
                                        forName:@"ColorTransformer"];
    } else {
        insecureValueTransformer = [InsecureValueTransformer new];
        [NSValueTransformer setValueTransformer:insecureValueTransformer
                                        forName:@"AttributeDictionaryTransformer"];
        [NSValueTransformer setValueTransformer:insecureValueTransformer
                                        forName:@"ColorTransformer"];
        [NSValueTransformer setValueTransformer:insecureValueTransformer
                                        forName:@"NSSecureUnarchiveFromData"];
    }

    InitializeConstants();

    if (![[NSUserDefaults standardUserDefaults] boolForKey:@"HasDeletedSecurityBookmarks"]) {
        [FolderAccess deleteBookmarks];
        [[NSUserDefaults standardUserDefaults] setBool:YES forKey:@"HasDeletedSecurityBookmarks"];
    }

    [FolderAccess loadBookmarks];

    addToRecents = YES;

    if (!self.coreDataManager.persistentContainer) {
        NSLog(@"No persistentContainer?");
        abort();
    }

    // Repair libraries migrated by an early IfidToHashMigrationPolicy that
    // could cross a game's title with a same-ifid sibling's filename.
    if (![[NSUserDefaults standardUserDefaults] boolForKey:@"HasRepairedCrossedTitles"]) {
        [self.coreDataManager repairCrossedFilenameTitles];
        [[NSUserDefaults standardUserDefaults] setBool:YES forKey:@"HasRepairedCrossedTitles"];
    }

    NSStoryboard *storyboard = [NSStoryboard storyboardWithName:@"SplitView" bundle:nil];
    _libctl = (LibController *)[storyboard instantiateControllerWithIdentifier:@"LibraryWindowController"];
    _libctl.tableViewController = _tableViewController;
    _libctl.window.restorable = YES;
    _libctl.window.restorationClass = [self class];
    _libctl.window.identifier = @"library";

    _prefctl = [[Preferences alloc] initWithWindowNibName:@"PrefsWindow"];
    _prefctl.window.restorable = YES;
    _prefctl.window.restorationClass = [self class];
    _prefctl.window.identifier = @"preferences";
    _prefctl.libcontroller = _tableViewController;
}

#pragma mark -
#pragma mark License window

- (void)setHelpLicenseWindow:(HelpPanelController *)newValue {
    _helpLicenseWindow = newValue;
}

- (HelpPanelController *)helpLicenseWindow {
    if (!_helpLicenseWindow) {
        _helpLicenseWindow = [[HelpPanelController alloc]
                              initWithWindowNibName:@"HelpPanelController"];
        _helpLicenseWindow.window.restorable = YES;
        _helpLicenseWindow.window.restorationClass = [AppDelegate class];
        _helpLicenseWindow.window.identifier = @"licenseWin";
        _helpLicenseWindow.window.minSize = NSMakeSize(290, 200);
    }
    return _helpLicenseWindow;
}

- (IBAction)showHelpFile:(id)sender {
    NSString *title = [sender title];
    NSURL *url = [[NSBundle mainBundle] URLForResource:title
                                         withExtension:@"rtf"
                                          subdirectory:@"docs"];
    NSError *error;

    if (!_helpLicenseWindow) {
        _helpLicenseWindow = self.helpLicenseWindow;
    }

    NSAttributedString *content = [[NSAttributedString alloc]
                                   initWithURL:url
                                   options:@{ NSDocumentTypeDocumentOption :
                                                  NSRTFTextDocumentType }
                                   documentAttributes:nil
                                   error:&error];

    [_helpLicenseWindow showHelpFile:content withTitle:title];
    _helpLicenseWindow.window.representedFilename = url.path;
}

#pragma mark -
#pragma mark Windows restoration

+ (void)restoreWindowWithIdentifier:(NSString *)identifier
                              state:(NSCoder *)state
                  completionHandler:
(void (^)(NSWindow *, NSError *))completionHandler {
    NSWindow *window = nil;
    AppDelegate *appDelegate = (AppDelegate *)NSApp.delegate;
    if ([identifier isEqualToString:@"library"]) {
        window = appDelegate.libctl.window;
    } else if ([identifier isEqualToString:@"licenseWin"]) {
        window = appDelegate.helpLicenseWindow.window;
    } else if ([identifier isEqualToString:@"preferences"]) {
        window = appDelegate.prefctl.window;
    } else if ([identifier hasPrefix:@"infoWin"] || [identifier hasPrefix:@"gameWin"]) {
        NSString *hashTag = [identifier substringFromIndex:7];

        if ([identifier hasPrefix:@"infoWin"]) {
            InfoController *infoctl =
            [[InfoController alloc] initWithHash:hashTag];
            infoctl.libcontroller = appDelegate.libctl.tableViewController;
            NSWindow *infoWindow = infoctl.window;
            infoWindow.restorable = YES;
            infoWindow.restorationClass = [AppDelegate class];
            infoWindow.identifier =
            [NSString stringWithFormat:@"infoWin%@", hashTag];
            (appDelegate.libctl.tableViewController.infoWindows)[hashTag] = infoctl;
            window = infoctl.window;
        } else {
            window = [appDelegate.libctl.tableViewController.gameLauncher playGameWithHash:hashTag restorationHandler:[completionHandler copy]];
            if (window)
                return;
        }
    }
    completionHandler(window, nil);
}

#pragma mark -
#pragma mark Library

- (IBAction)showLibrary:(id)sender {
    [_libctl showWindow:nil];
}

/*
 * Forward some menu commands to libctl even if its window is closed.
 */

- (IBAction)addGamesToLibrary:(id)sender {
    [_libctl showWindow:sender];
    [_tableViewController addGamesToLibrary:sender];
}

- (IBAction)importMetadata:(id)sender {
    [_libctl showWindow:sender];
    [_tableViewController importMetadata:sender];
}

- (IBAction)exportMetadata:(id)sender {
    [_libctl showWindow:sender];
    [_tableViewController exportMetadata:sender];
}

- (IBAction)deleteLibrary:(id)sender {
    [_libctl showWindow:sender];
    [_tableViewController deleteLibrary:sender];
}

- (IBAction)pruneLibrary:(id)sender {
    [_libctl showWindow:sender];
    [_tableViewController pruneLibrary:sender];
}

#pragma mark -
#pragma mark VoiceOver

// Speech > Limit VoiceOver to Last Move (⌥⌘T). The setting is global and
// persists; open game windows pick it up at once. See BufferTextView.h.
- (IBAction)toggleVoiceOverTailMode:(id)sender {
    NSUserDefaults *defaults = NSUserDefaults.standardUserDefaults;
    BOOL on = ![defaults boolForKey:kVOTailModeKey];
    [defaults setBool:on forKey:kVOTailModeKey];

    GlkController *keyController = nil;
    for (NSWindow *window in NSApp.windows) {
        if ([window.delegate isKindOfClass:[GlkController class]]) {
            [(GlkController *)window.delegate voiceOverTailModeChanged];
            if (window.keyWindow)
                keyController = (GlkController *)window.delegate;
        }
    }

    // The key equivalent gives no feedback of its own, so say what changed.
    NSString *message = on ? NSLocalizedString(@"VoiceOver now reads only the last move", @"VoiceOver now reads only the last move")
                           : NSLocalizedString(@"VoiceOver now reads all the game text", @"VoiceOver now reads all the game text");
    if (keyController) {
        [keyController speakStringNow:message];
    } else {
        NSAccessibilityPostNotificationWithUserInfo(NSApp, NSAccessibilityAnnouncementRequestedNotification,
                                                    @{NSAccessibilityAnnouncementKey: message,
                                                      NSAccessibilityPriorityKey: @(NSAccessibilityPriorityHigh)});
    }
}

- (BOOL)validateMenuItem:(NSMenuItem *)menuItem {
    if (menuItem.action == @selector(toggleVoiceOverTailMode:))
        menuItem.state = [NSUserDefaults.standardUserDefaults boolForKey:kVOTailModeKey] ? NSControlStateValueOn : NSControlStateValueOff;
    return YES;
}

/*
 * Open and play game directly.
 */

- (IBAction)openDocument:(id)sender {
    NSLog(@"appdel: openDocument");

    // If the Open Game panel is already showing, bring it forward. Only that
    // panel will do: any other NSOpenPanel in NSApp.windows may be a sheet on
    // a game window (a game asking for a file to restore), a folder access
    // prompt, or one that has been dismissed but not yet released, and
    // ordering such a panel front leaves a dialog whose buttons do nothing.
    static __weak NSOpenPanel *openGamePanel = nil;
    NSOpenPanel *showing = openGamePanel;
    if (showing.visible && !showing.sheet) {
        [showing makeKeyAndOrderFront:nil];
        return;
    }

    NSString *directoryPath = [[NSUserDefaults standardUserDefaults] stringForKey:@"GameDirectory"];
    NSURL *directory = directoryPath.length ?
    [NSURL fileURLWithPath:directoryPath isDirectory:YES] : nil;

    NSOpenPanel *panel = [NSOpenPanel openPanel];
    NSMutableArray *allowedTypes = gGameFileTypes.mutableCopy;
    if ([_tableViewController.gameLauncher hasActiveGames]) {
        [allowedTypes addObjectsFromArray:gDocFileTypes];
        [allowedTypes addObjectsFromArray:gSaveFileTypes];
    }
    panel.allowedFileTypes = allowedTypes;
    panel.directoryURL = directory;
    panel.message = NSLocalizedString(@"Please select a game", @"Please select a game");

    panel.accessoryView = _tableViewController.addToLibraryCheckBox;
    NSButton *addToLibraryCheckBox = (NSButton *)panel.accessoryView;
    addToLibraryCheckBox.state = [[NSUserDefaults standardUserDefaults]
                      boolForKey:kAddToLibraryKey];

    openGamePanel = panel;

    [panel beginWithCompletionHandler:^(NSInteger result) {
        NSButton *blockAddToLibraryCheckBox = (NSButton*)panel.accessoryView;
        if (result == NSModalResponseOK) {
            BOOL addToLibrary = (blockAddToLibraryCheckBox.state == NSOnState); ;
            [[NSUserDefaults standardUserDefaults]
             setBool:addToLibrary forKey:kAddToLibraryKey];
            [Preferences instance].addToLibraryCheckbox.state = blockAddToLibraryCheckBox.state;

            NSURL *theDoc = panel.URLs.firstObject;
            if (theDoc) {
                NSString *pathString =
                theDoc.path.stringByDeletingLastPathComponent;
                if ([gSaveFileTypes indexOfObject:theDoc.path.pathExtension] != NSNotFound)
                    [[NSUserDefaults standardUserDefaults]
                     setObject:pathString
                     forKey:@"SaveDirectory"];
                else
                    [[NSUserDefaults standardUserDefaults]
                     setObject:pathString
                     forKey:@"GameDirectory"];

                [self application:NSApp openFile:theDoc.path];
            }
        }
    }];
}

- (BOOL)application:(NSApplication *)theApp openFile:(NSString *)path {
    NSLog(@"appdel: openFile '%@'", path);

    NSString *extension = path.pathExtension.lowercaseString;

    if ([extension isEqualToString:@"ifiction"]) {
        [_tableViewController.metadataHandler importMetadataFromFile:path inContext:_libctl.managedObjectContext];
    } else if ([gDocFileTypes indexOfObject:extension] != NSNotFound) {
        [_tableViewController.gameLauncher runCommandsFromFile:path];
    } else if ([gSaveFileTypes indexOfObject:extension] != NSNotFound) {
        [_tableViewController.gameLauncher restoreFromSaveFile:path];
    } else {
        [_tableViewController.gameLauncher importAndPlayGame:path];
    }

    return YES;
}

- (BOOL)applicationOpenUntitledFile:(NSApplication *)theApp {
    NSLog(@"appdel: applicationOpenUntitledFile");

    return [self showLibraryOrOpenDocument];
}

// Shows the library if the user prefers it, otherwise the Open panel.
// Returns YES if the library was shown.
- (BOOL)showLibraryOrOpenDocument {
    if ([[NSUserDefaults standardUserDefaults] boolForKey:kShowLibraryKey]) {
        [self showLibrary:nil];
        return YES;
    }
    [self openDocument:nil];
    return NO;
}

- (BOOL)application:(NSApplication *)application
continueUserActivity:(NSUserActivity *)userActivity
 restorationHandler:(void (^)(NSArray<id<NSUserActivityRestoring>> *restorableObjects))restorationHandler {
    NSLog(@"continueUserActivity");

    // We're coming from a search result
    NSString *searchableItemIdentifier = userActivity.userInfo[CSSearchableItemActivityIdentifier];

    if (searchableItemIdentifier.length) {
        NSLog(@"searchableItemIdentifier: %@", searchableItemIdentifier);

        NSManagedObjectContext *context = _coreDataManager.mainManagedObjectContext;
        if (!context) {
            NSLog(@"Could not create new context!");
            return NO;
        }

        NSURL *uri = [NSURL URLWithString:searchableItemIdentifier];
        NSManagedObjectID *objectID = uri ? [context.persistentStoreCoordinator managedObjectIDForURIRepresentation:uri] : nil;
        if (!objectID) {
            return NO;
        }

        id object = [context objectWithID:objectID];

        if (!object) {
            return NO;
        }

        [_tableViewController.metadataHandler handleSpotlightSearchResult:object];
    }

    return YES;
}

- (NSWindow *)preferencePanel {
    return _prefctl.window;
}

- (IBAction)showPrefs:(id)sender {
    [_prefctl showWindow:nil];
}

- (void)addToRecents:(NSArray *)URLs {
    if (!addToRecents) {
        addToRecents = YES;
        return;
    }

    if (!theDocCont) {
        theDocCont = [NSDocumentController sharedDocumentController];
    }

    NSDocumentController __weak *localDocCont = theDocCont;

    [URLs enumerateObjectsUsingBlock:^(id obj, NSUInteger idx, BOOL *stop) {
        [localDocCont noteNewRecentDocumentURL:obj];
    }];
}

- (void)application:(NSApplication *)sender openFiles:(NSArray *)filenames {
    /* This is called when we select a file from the Open Recent menu,
     so we don't add them again */

    addToRecents = NO;
    for (NSString *path in filenames) {
        [self application:NSApp openFile:path];
    }
    addToRecents = YES;
}

#pragma mark - Core Data stack

@synthesize coreDataManager = _coreDataManager;

- (CoreDataManager *)coreDataManager {
    // The persistent container for the application. This implementation creates and returns a container, having loaded the store for the application to it.
    @synchronized (self) {
        if (_coreDataManager == nil) {
            _coreDataManager = [[CoreDataManager alloc] initWithModelName:@"Spatterlight"];
        }
    }

    return _coreDataManager;
}

- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)app {
    NSArray *windows = app.windows;
    NSUInteger count = windows.count;
    NSInteger alive = 0;
    NSInteger restorable = 0;

    NSLog(@"appdel: applicationShouldTerminate");

    NSUserDefaults *defaults = [NSUserDefaults standardUserDefaults];
    NSMutableArray *games = [[NSMutableArray alloc] initWithCapacity:count];

    GlkController *key = NULL;

    while (count--) {
        NSWindow *window = windows[count];
        id glkctl = window.delegate;
        if ([glkctl isKindOfClass:[GlkController class]] &&
            [glkctl isAlive]) {
            if (((GlkController *)glkctl).supportsAutorestore && ((GlkController *)glkctl).theme.autosave) {
                restorable++;
                if (window.keyWindow)
                    key = glkctl;
            } else {
                alive++;
                Game *game = ((GlkController *)glkctl).game;
                if (game)
                    [games addObject:game];
            }
        }
    }

    if ([defaults boolForKey:kTerminationAlertSuppressionKey]) {
        NSLog(@"Termination alert suppressed");
    } else {
        if (alive > 0) {
            NSString *msg = [NSString stringWithFormat:@"%@ %@ still running.\nAny unsaved progress will be lost.",
                             [NSString stringWithSummaryOfGames:games], (alive == 1) ? @"is" : @"are"];

            if (restorable != 0)
                msg = [msg
                       stringByAppendingFormat:
                           NSLocalizedString(@"\n(There are also %ld autorestorable games running.)", @"\n(There are also %ld autorestorable games running.)"),
                       restorable];

            NSAlert *anAlert = [NSAlert alertWithMessage:NSLocalizedString(@"Do you really want to quit?", @"Do you really want to quit?")
                                                    info:msg
                                                 buttons:@[NSLocalizedString(@"Quit", @"Quit"), NSLocalizedString(@"Cancel", @"Cancel")]];
            [anAlert showSuppressionButtonWithTitle:nil];

            if ([anAlert runModalSuppressingWithKey:kTerminationAlertSuppressionKey] == NSAlertSecondButtonReturn) {
                return NSTerminateCancel;
            }
        }
    }

    // We remember which window is key on termination
    // in order to make it key on restoration
    [defaults setObject:key.game.hashTag forKey:@"KeyWindowController"];

    return NSTerminateNow;
}

- (void)applicationWillFinishLaunching:(NSNotification *)notification {
    NSWindow.allowsAutomaticWindowTabbing = NO;
}

- (void)applicationWillTerminate:(NSNotification *)notification {

    NSManagedObjectContext *mainContext = _coreDataManager.mainManagedObjectContext;

    [mainContext performBlockAndWait:^{
        NSError *error = nil;
        if (mainContext.hasChanges) {
            [mainContext save:&error];
            if (error) {
                NSLog(@"Saving managed object context on quit failed. %@", error.localizedDescription);
            }
        }
    }];

    [FolderAccess listActiveSecurityBookmarks];
}


// Returns the NSUndoManager for the application. In this case, the manager returned is that of the managed object context for the application.
- (NSUndoManager *)windowWillReturnUndoManager:(NSWindow *)window
{
    return (_coreDataManager.mainManagedObjectContext).undoManager;
}

- (void)applicationDidBecomeActive:(NSNotification *)notification {
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(0.4 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^(void){
        NSApplication *app = (NSApplication *)notification.object;
        BOOL visibleWindows = NO;
        for (NSWindow *win in app.windows)
            if (win.visible)
                visibleWindows = YES;
        if (!visibleWindows)
            [self showLibraryOrOpenDocument];
    });
}

- (void)applicationDidUpdate:(NSNotification *)notification {
    NSApplication *app = (NSApplication *)notification.object;
    for (NSWindow *win in app.windows) {
        if (([win isKindOfClass:[NSFontPanel class]] || [win isKindOfClass:[NSColorPanel class]]) && win.visible) {
            win.restorable = NO;
        }
    }
}

- (BOOL)applicationSupportsSecureRestorableState:(NSApplication*)app {
    return YES;
}

@end
