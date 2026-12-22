#include "Updates.hpp"
#import <AppKit/AppKit.h>
#import <Sparkle/Sparkle.h>
#include <algorithm>

// Keeps an update that Sparkle has found by itself until the player can click its window. The checks of the player himself
// show at once.
@interface OpenHotlineUpdatePrompts : NSObject <SPUStandardUserDriverDelegate>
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

@end

namespace oh {

void Updates::follow(bool menu) {
  if (!started_ && menu) start();
  if (!updater_) return;
  prompts_.menu = menu && NSApp.active;
  if (prompts_.menu && prompts_.waiting) {
    prompts_.waiting = NO;
    // Brings the window of the found update.
    [updater_ checkForUpdates:nil];
  }
}

void Updates::start() {
  started_ = true;
  NSString* feed = [NSBundle.mainBundle objectForInfoDictionaryKey:@"SUFeedURL"];
  if (feed.length == 0) return;
  prompts_ = [OpenHotlineUpdatePrompts new];
  prompts_.menu = YES;
  updater_ = [[SPUStandardUpdaterController alloc] initWithStartingUpdater:YES updaterDelegate:nil userDriverDelegate:prompts_];
  // SDL makes the menu of the app. The controller turns the item off while a check runs.
  NSMenu* menu = NSApp.mainMenu.itemArray.firstObject.submenu;
  auto* item = [[NSMenuItem alloc] initWithTitle:@"Check for Updates…" action:@selector(checkForUpdates:) keyEquivalent:@""];
  item.target = updater_;
  [menu insertItem:item atIndex:std::min<NSInteger>(1, menu.numberOfItems)];
}

}
