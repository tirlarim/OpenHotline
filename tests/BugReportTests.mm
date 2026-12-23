#include "macos/BugReport.hpp"
#include <gtest/gtest.h>

namespace oh::test {
namespace {

NSString* issueForm() {
  return [NSString stringWithContentsOfFile:@OPENHOTLINE_TEST_ISSUE_FORMS "/bug_report.yml" encoding:NSUTF8StringEncoding error:nil];
}

TEST(BugReportTest, OpensTheFormOfThisRepositoryWithTheFacts) {
  NSURL* page = bugReportPage({.version = @"0.1.0 (build 524)", .system = @"macOS 26.1 (25B78)", .device = @"Mac15,9, Apple M3 Max"});
  EXPECT_STREQ(page.absoluteString.UTF8String,
               "https://github.com/tirlarim/OpenHotline/issues/new?template=bug_report.yml&version=0.1.0%20(build%20524)"
               "&system=macOS%2026.1%20(25B78)&device=Mac15,9,%20Apple%20M3%20Max");
}

// GitHub says nothing about a field that the form does not have, it only leaves the fact out.
TEST(BugReportTest, TheFormHasAFieldForEveryFact) {
  NSString* form = issueForm();
  ASSERT_TRUE(form != nil);
  auto* page = [NSURLComponents componentsWithURL:bugReportPage({}) resolvingAgainstBaseURL:NO];
  ASSERT_GT(page.queryItems.count, 1u);
  for (NSURLQueryItem* item in page.queryItems) {
    if ([item.name isEqualToString:@"template"]) continue;
    NSString* field = [NSString stringWithFormat:@"    id: %@\n", item.name];
    EXPECT_TRUE([form containsString:field]) << item.name.UTF8String;
  }
}

TEST(BugReportTest, KnowsTheSystemAndTheMac) {
  const auto facts = bugReportFacts();
  EXPECT_TRUE([facts.system hasPrefix:@"macOS "]) << facts.system.UTF8String;
  EXPECT_TRUE([facts.device containsString:@"Apple"]) << facts.device.UTF8String;
  EXPECT_FALSE([facts.system containsString:@"unknown"]) << facts.system.UTF8String;
  EXPECT_FALSE([facts.device containsString:@"unknown"]) << facts.device.UTF8String;
}

TEST(BugReportTest, AddsTheItemUnderAbout) {
  auto* appMenu = [NSMenu new];
  [appMenu addItemWithTitle:@"About OpenHotline" action:@selector(orderFrontStandardAboutPanel:) keyEquivalent:@""];
  [appMenu addItem:NSMenuItem.separatorItem];
  [appMenu addItemWithTitle:@"Quit OpenHotline" action:@selector(terminate:) keyEquivalent:@"q"];
  auto* mainMenu = [NSMenu new];
  [mainMenu addItemWithTitle:@"" action:nil keyEquivalent:@""].submenu = appMenu;

  addBugReportItem(mainMenu);
  ASSERT_EQ(appMenu.numberOfItems, 4);
  EXPECT_STREQ(appMenu.itemArray[0].title.UTF8String, "About OpenHotline");
  NSMenuItem* report = appMenu.itemArray[1];
  EXPECT_STREQ(report.title.UTF8String, "Report a Bug…");
  EXPECT_TRUE([report.target respondsToSelector:report.action]);
  EXPECT_TRUE(appMenu.itemArray[2].separatorItem);
}

}
}
