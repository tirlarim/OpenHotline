#pragma once
#import <Foundation/Foundation.h>

@class OpenHotlineUpdatePrompts;
@class SPUStandardUpdaterController;

namespace oh {

// Asks Sparkle for new releases once a day and adds Check for Updates… to the menu of the app. The feed and its key are
// in Info.plist, see cmake/Updates.cmake. Without a feed it does nothing.
class Updates {
public:
  Updates() = default;
  Updates(const Updates&) = delete;
  Updates& operator=(const Updates&) = delete;

  // The windows of Sparkle wait until the player can click them: in a menu, with the arrow of the system. Sparkle starts
  // only then, because on the second start of the game it asks whether to check by itself. Call it once per frame.
  void follow(bool menu);

private:
  void start();

  bool started_ = false;
  OpenHotlineUpdatePrompts* prompts_ = nil;
  SPUStandardUpdaterController* updater_ = nil;
};

}
