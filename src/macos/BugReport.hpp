#pragma once
#import <AppKit/AppKit.h>

namespace oh {

// What the game knows about itself and the Mac, so the player does not have to look it up for the report.
struct BugReportFacts {
  NSString* version = @"";
  NSString* system = @"";
  NSString* device = @"";
};

BugReportFacts bugReportFacts();

// The form of a new issue on GitHub with the facts filled in. The player sees all of them there before sending it, and
// GitHub asks for the sign-in first. The fields are in .github/ISSUE_TEMPLATE/bug_report.yml.
NSURL* bugReportPage(const BugReportFacts& facts);

// Adds Report a Bug… under About in the app menu that SDL makes. It opens the form in the browser.
void addBugReportItem(NSMenu* mainMenu);

}
