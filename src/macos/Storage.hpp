#pragma once

#include "scene/Results.hpp"
#include "scene/Settings.hpp"

#import <Foundation/Foundation.h>

namespace oh {

// What the game remembers between two starts.

// Scancode names stay the same in every language of the keyboard.
Key keyFor(i32 code);
bool isShift(i32 code);

Settings loadSettings(NSUserDefaults* store);
void saveSettings(NSUserDefaults* store, const Settings& settings);
GameProgress loadProgress(NSUserDefaults* store);
void saveProgress(NSUserDefaults* store, const GameProgress& progress);

}
