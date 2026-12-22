#include "macos/AboutWindow.hpp"
#include <types/types.h>
#include <SDL3/SDL.h>
#include <gtest/gtest.h>
#include <logger/Logger.hpp>
#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

namespace oh::test {
namespace {

// The day of the build at noon in the time zone of the test, which shows it as the same day.
NSDate* noonOf(i32 year, i32 month, i32 day) {
  auto* parts = [NSDateComponents new];
  parts.year = year;
  parts.month = month;
  parts.day = day;
  parts.hour = 12;
  return [NSCalendar.currentCalendar dateFromComponents:parts];
}

NSView* laidOut(const AboutFacts& facts) {
  NSView* view = makeAboutView(facts);
  [view layoutSubtreeIfNeeded];
  return view;
}

// The views of a class inside a view.
std::vector<NSView*> viewsOf(NSView* view, Class kind) {
  std::vector<NSView*> found;
  if ([view isKindOfClass:kind]) found.push_back(view);
  for (NSView* child in view.subviews) std::ranges::copy(viewsOf(child, kind), std::back_inserter(found));
  return found;
}

std::vector<std::string> lines(NSView* view) {
  std::vector<std::string> texts;
  for (NSView* field : viewsOf(view, NSTextField.class)) texts.emplace_back(((NSTextField*)field).stringValue.UTF8String);
  return texts;
}

bool has(const std::vector<std::string>& texts, std::string_view text) {
  return std::ranges::find(texts, text) != texts.end();
}

TEST(AboutWindowTest, ReadsTheVersionAndTheStampOfTheBuild) {
  NSDate* built = noonOf(2026, 12, 21);
  const auto facts = aboutFacts(@{@"CFBundleShortVersionString": @"0.1.0"}, @{@"Number": @524, @"Date": built});
  EXPECT_TRUE([facts.version isEqualToString:@"0.1.0"]);
  EXPECT_EQ(facts.build, 524);
  EXPECT_TRUE([facts.built isEqualToDate:built]);
}

TEST(AboutWindowTest, ShowsTheVersionTheBuildAndItsDay) {
  const auto texts = lines(laidOut({.version = @"0.1.0", .build = 524, .built = noonOf(2026, 12, 21)}));
  EXPECT_TRUE(has(texts, "OpenHotline"));
  EXPECT_TRUE(has(texts, "Version 0.1.0 · Build 524"));
  EXPECT_TRUE(has(texts, "Built 21 Dec 2026"));
}

// A build from an archive of the sources knows no number, and a bundle without the stamp knows no day.
TEST(AboutWindowTest, LeavesOutWhatTheBuildDidNotKnow) {
  const auto facts = aboutFacts(@{@"CFBundleShortVersionString": @"0.1.0"}, @{@"Number": @0});
  EXPECT_EQ(facts.build, 0);
  EXPECT_TRUE(facts.built == nil);
  const auto texts = lines(laidOut(facts));
  EXPECT_TRUE(has(texts, "Version 0.1.0"));
  EXPECT_FALSE(std::ranges::any_of(texts, [](const std::string& text) { return text.starts_with("Built"); }));
}

TEST(AboutWindowTest, EveryLineFitsInTheWindow) {
  NSView* view = laidOut({.version = @"10.10.10", .build = 99'999, .built = noonOf(2026, 9, 30)});
  const auto controls = viewsOf(view, NSControl.class);
  ASSERT_FALSE(controls.empty());
  for (NSView* control : controls) {
    const auto frame = [view convertRect:control.bounds fromView:control];
    EXPECT_TRUE(NSContainsRect(view.bounds, frame)) << control.description.UTF8String;
    // A cut line has less room than it needs.
    EXPECT_LE(control.intrinsicContentSize.width, NSWidth(frame) + 0.5) << control.description.UTF8String;
  }
}

// The game takes the item from the menu that SDL makes when its video starts. SDL makes the menu only together with the
// app object, and the views of the other tests already start the standard one. So SDL starts in a process of its own,
// as in the game, which touches nothing of AppKit before.
TEST(AboutWindowTest, SdlMakesTheAboutItem) {
  GTEST_FLAG_SET(death_test_style, "threadsafe");
  EXPECT_EXIT(
      {
        // Without a Dock icon.
        SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");
        if (!SDL_Init(SDL_INIT_VIDEO)) {
          Logger::error("Could not start SDL video: {}", SDL_GetError());
          std::exit(1);
        }
        replaceAboutPanel(NSApp.mainMenu);
        NSMenuItem* about = NSApp.mainMenu.itemArray.firstObject.submenu.itemArray.firstObject;
        const bool taken = [about.title hasPrefix:@"About "] && about.action != @selector(orderFrontStandardAboutPanel:) &&
                           [about.target respondsToSelector:about.action];
        if (!taken) Logger::error("The first item of the app menu is not the About window of the game");
        SDL_Quit();
        std::exit(taken ? 0 : 1);
      },
      testing::ExitedWithCode(0), "");
}

TEST(AboutWindowTest, TakesTheAboutItemOfTheAppMenuThatSdlMakes) {
  auto* appMenu = [NSMenu new];
  [appMenu addItemWithTitle:@"About OpenHotline" action:@selector(orderFrontStandardAboutPanel:) keyEquivalent:@""];
  [appMenu addItem:NSMenuItem.separatorItem];
  [appMenu addItemWithTitle:@"Quit OpenHotline" action:@selector(terminate:) keyEquivalent:@"q"];
  auto* mainMenu = [NSMenu new];
  [mainMenu addItemWithTitle:@"" action:nil keyEquivalent:@""].submenu = appMenu;

  replaceAboutPanel(mainMenu);
  NSMenuItem* about = appMenu.itemArray.firstObject;
  EXPECT_TRUE([about.title isEqualToString:@"About OpenHotline"]);
  EXPECT_TRUE(about.action != @selector(orderFrontStandardAboutPanel:));
  EXPECT_TRUE([about.target respondsToSelector:about.action]);
  EXPECT_TRUE(appMenu.itemArray.lastObject.action == @selector(terminate:));
}

}
}
