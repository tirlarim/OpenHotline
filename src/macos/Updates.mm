#include "Updates.hpp"
#import <AppKit/AppKit.h>
#import <Sparkle/Sparkle.h>
#include <logger/Logger.hpp>
#include <algorithm>

// The windows of Sparkle, but an error has the button OK. Sparkle calls it Cancel Update, also when no update has begun.
@interface OpenHotlineUpdateWindows : SPUStandardUserDriver
@end

@implementation OpenHotlineUpdateWindows

- (void)showUpdaterError:(NSError*)error acknowledgement:(void (^)(void))acknowledgement {
  // Closes the progress of the check or of the download.
  [self dismissUpdateInstallation];
  auto* sparkle = [NSBundle bundleForClass:SPUStandardUserDriver.class];
  NSString* advice = error.localizedRecoverySuggestion;
  auto* alert = [NSAlert new];
  alert.messageText = advice ? error.localizedDescription : [sparkle localizedStringForKey:@"Update Error!" value:nil table:@"Sparkle"];
  alert.informativeText = advice ? advice : error.localizedDescription;
  // An alert without a button of its own gets OK in the language of the system.
  [alert runModal];
  acknowledgement();
}

@end

// Keeps an update that Sparkle has found by itself until the player can click its window. The checks of the player himself
// show at once.
@interface OpenHotlineUpdatePrompts : NSObject <SPUStandardUserDriverDelegate, NSMenuItemValidation>
@property(nonatomic) SPUUpdater* updater;
// The player is in a menu, and no other app is in front of the game.
@property(nonatomic) BOOL menu;
@property(nonatomic) BOOL waiting;
@end

@implementation OpenHotlineUpdatePrompts

- (BOOL)supportsGentleScheduledUpdateReminders {
  return YES;
}

- (BOOL)standardUserDriverShouldHandleShowingScheduledUpdate:(SUAppcastItem*)update andInImmediateFocus:(BOOL)immediateFocus {
  // Sparkle shows the window at once only with this focus. Otherwise it waits until the player comes back from another
  // app, which can be in the middle of a level.
  return self.menu && immediateFocus;
}

- (void)standardUserDriverWillHandleShowingUpdate:(BOOL)handleShowingUpdate forUpdate:(SUAppcastItem*)update state:(SPUUserUpdateState*)state {
  if (!handleShowingUpdate) self.waiting = YES;
}

- (void)standardUserDriverWillFinishUpdateSession {
  self.waiting = NO;
}

// Also brings the window of an update that waits.
- (void)checkForUpdates:(id)sender {
  [self.updater checkForUpdates];
}

- (BOOL)validateMenuItem:(NSMenuItem*)item {
  return self.updater.canCheckForUpdates;
}

@end

namespace oh {

void Updates::follow(bool menu) {
  if (!started_ && menu) start();
  if (!prompts_) return;
  prompts_.menu = menu && NSApp.active;
  if (prompts_.menu && prompts_.waiting) {
    prompts_.waiting = NO;
    [prompts_ checkForUpdates:nil];
  }
}

void Updates::start() {
  started_ = true;
  NSString* feed = [NSBundle.mainBundle objectForInfoDictionaryKey:@"SUFeedURL"];
  if (feed.length == 0) return;
  auto* prompts = [OpenHotlineUpdatePrompts new];
  prompts.menu = YES;
  auto* bundle = NSBundle.mainBundle;
  auto* windows = [[OpenHotlineUpdateWindows alloc] initWithHostBundle:bundle delegate:prompts];
  prompts.updater = [[SPUUpdater alloc] initWithHostBundle:bundle applicationBundle:bundle userDriver:windows delegate:nil];
  NSError* error = nil;
  if (![prompts.updater startUpdater:&error]) {
    // The game can be played without it.
    Logger::warning("Could not start the check for updates: {}", error.localizedDescription.UTF8String);
    return;
  }
  prompts_ = prompts;
  // SDL makes the menu of the app.
  NSMenu* menu = NSApp.mainMenu.itemArray.firstObject.submenu;
  auto* item = [[NSMenuItem alloc] initWithTitle:@"Check for Updates…" action:@selector(checkForUpdates:) keyEquivalent:@""];
  item.target = prompts_;
  [menu insertItem:item atIndex:std::min<NSInteger>(1, menu.numberOfItems)];
}

}
