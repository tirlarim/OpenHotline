#pragma once
#include <types/types.h>
#import <AppKit/AppKit.h>

namespace oh {

inline NSString* const repositoryPage = @"https://github.com/tirlarim/OpenHotline";

// What the About window says about the app and its build.
struct AboutFacts {
  NSImage* icon = nil;
  NSString* version = @"";
  // The number of commits behind the build. Zero where git did not know it, as in an archive of the sources.
  i32 build = 0;
  // When the app was linked. Nil if the build did not write it.
  NSDate* built = nil;
};

// The facts from Info.plist and from Resources/Build.plist, which the build writes. The icon stays empty.
AboutFacts aboutFacts(NSDictionary* info, NSDictionary* build);

// The facts of the running app. The icon stays empty here too.
AboutFacts aboutFacts();

// The content of the About window, in its final size. A long version makes it wider.
NSView* makeAboutView(const AboutFacts& facts);

// Points "About OpenHotline" in the app menu that SDL makes at the About window of the game, in place of the standard
// panel of AppKit. The standard panel has no place for the author and the links.
void replaceAboutPanel(NSMenu* mainMenu);

}
