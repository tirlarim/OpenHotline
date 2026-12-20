#pragma once
#import <Foundation/Foundation.h>

namespace oh {

class Storage;

// Earlier versions of the game kept everything in the defaults of macOS. This copies what the storage does not have
// yet, and leaves the defaults as they are.
void importOldProfile(NSUserDefaults* defaults, const Storage& storage);

}
