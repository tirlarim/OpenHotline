#include "AboutWindow.hpp"
#include <logger/Logger.hpp>
#include <algorithm>

// Fills the window from top to bottom.
@interface OpenHotlineAboutBackground : NSView
@property(nonatomic) NSGradient* gradient;
@end

// A line of text that opens a page in the browser or a letter in the mail app. A label, not a button, so it lines up
// with the other lines.
@interface OpenHotlineAboutLink : NSTextField
@property(nonatomic) NSURL* destination;
@end

@interface OpenHotlineAboutPanel : NSPanel
@end

// Shows the About window for the item of the app menu, which does not keep its target.
@interface OpenHotlineAboutItemTarget : NSObject
- (void)showAbout:(id)sender;
@end

@implementation OpenHotlineAboutBackground

- (BOOL)isOpaque {
  return YES;
}

- (void)drawRect:(NSRect)dirtyRect {
  [self.gradient drawInRect:self.bounds angle:90];
}

@end

@implementation OpenHotlineAboutLink

- (void)resetCursorRects {
  [self addCursorRect:self.bounds cursor:NSCursor.pointingHandCursor];
}

// The window moves when the player drags its background, but not from the link.
- (BOOL)mouseDownCanMoveWindow {
  return NO;
}

- (void)mouseDown:(NSEvent*)event {
}

// Like a button: it opens when the mouse is released over it.
- (void)mouseUp:(NSEvent*)event {
  if (NSPointInRect([self convertPoint:event.locationInWindow fromView:nil], self.bounds)) [self accessibilityPerformPress];
}

- (NSAccessibilityRole)accessibilityRole {
  return NSAccessibilityLinkRole;
}

- (BOOL)accessibilityPerformPress {
  return [NSWorkspace.sharedWorkspace openURL:self.destination];
}

@end

@implementation OpenHotlineAboutPanel

// Escape closes the window, as Command-W does.
- (void)cancelOperation:(id)sender {
  [self performClose:sender];
}

@end

namespace oh {
namespace {

// The smallest size of the window, and the room that it keeps around the columns when they need more.
constexpr NSSize aboutSize{416, 206};
constexpr f64 aboutMargin = 16;

// Dark like the game around it, with the hot pink of its neon on the links.
NSColor* srgb(u32 hex) {
  const auto channel = [&](i32 shift) { return static_cast<f64>((hex >> shift) & 0xff) / 255; };
  return [NSColor colorWithSRGBRed:channel(16) green:channel(8) blue:channel(0) alpha:1];
}

NSColor* textColor() { return NSColor.whiteColor; }
NSColor* secondaryColor() { return [NSColor colorWithWhite:1 alpha:0.72]; }
NSColor* dividerColor() { return [NSColor colorWithWhite:1 alpha:0.14]; }
NSColor* linkColor() { return srgb(0xff2e9a); }

NSTextField* label(NSString* text, NSFont* font, NSColor* color) {
  auto* field = [NSTextField labelWithString:text];
  field.font = font;
  field.textColor = color;
  return field;
}

NSStackView* column(NSArray<NSView*>* views, NSLayoutAttribute alignment, f64 spacing) {
  auto* stack = [NSStackView stackViewWithViews:views];
  stack.orientation = NSUserInterfaceLayoutOrientationVertical;
  stack.alignment = alignment;
  stack.spacing = spacing;
  return stack;
}

// The title and a pink arrow after it, which says that the link leaves the game.
NSTextField* link(NSString* title, NSString* destination) {
  auto* font = [NSFont systemFontOfSize:12];
  auto* text = [[NSMutableAttributedString alloc] initWithString:title attributes:@{
    NSFontAttributeName: font,
    NSForegroundColorAttributeName: textColor(),
  }];
  // The gap before the arrow.
  [text addAttribute:NSKernAttributeName value:@4 range:NSMakeRange(title.length - 1, 1)];
  auto* style = [[NSImageSymbolConfiguration configurationWithPointSize:8 weight:NSFontWeightSemibold]
      configurationByApplyingConfiguration:[NSImageSymbolConfiguration configurationWithPaletteColors:@[linkColor()]]];
  auto* arrow = [NSTextAttachment new];
  arrow.image = [[NSImage imageWithSystemSymbolName:@"arrow.up.right" accessibilityDescription:nil] imageWithSymbolConfiguration:style];
  // In the middle of the capital letters, not on the baseline.
  const auto size = arrow.image.size;
  arrow.bounds = {{0, (font.capHeight - size.height) / 2}, size};
  [text appendAttributedString:[NSAttributedString attributedStringWithAttachment:arrow]];

  // A label with attributes wraps, so it would rather break an address than make the column wider.
  auto* line = [NSMutableParagraphStyle new];
  line.lineBreakMode = NSLineBreakByClipping;
  [text addAttribute:NSParagraphStyleAttributeName value:line range:NSMakeRange(0, text.length)];

  auto* field = [OpenHotlineAboutLink labelWithAttributedString:text];
  field.destination = [NSURL URLWithString:destination];
  field.toolTip = destination;
  field.accessibilityLabel = title;
  return field;
}

NSView* divider() {
  auto* line = [NSBox new];
  line.boxType = NSBoxCustom;
  line.titlePosition = NSNoTitle;
  line.borderWidth = 0;
  line.fillColor = dividerColor();
  line.accessibilityElement = NO;
  [line.widthAnchor constraintEqualToConstant:1].active = YES;
  [line.heightAnchor constraintEqualToConstant:112].active = YES;
  return line;
}

NSString* versionLine(const AboutFacts& facts) {
  if (facts.build <= 0) return [@"Version " stringByAppendingString:facts.version];
  return [NSString stringWithFormat:@"Version %@ · Build %d", facts.version, facts.build];
}

// The day in the language of the rest of the window, in the time zone of the player.
NSString* buildDay(NSDate* built) {
  auto* formatter = [NSDateFormatter new];
  formatter.locale = [NSLocale localeWithLocaleIdentifier:@"en_GB"];
  [formatter setLocalizedDateFormatFromTemplate:@"dMMMy"];
  return [@"Built " stringByAppendingString:[formatter stringFromDate:built]];
}

// The icon, the name, the version and the day of the build.
NSView* applicationColumn(const AboutFacts& facts) {
  auto* icon = [NSImageView new];
  icon.image = facts.icon;
  icon.imageScaling = NSImageScaleProportionallyUpOrDown;
  icon.accessibilityElement = NO;
  [icon.widthAnchor constraintEqualToConstant:64].active = YES;
  [icon.heightAnchor constraintEqualToConstant:64].active = YES;

  auto* small = [NSFont systemFontOfSize:11];
  NSMutableArray<NSView*>* lines = [NSMutableArray arrayWithObjects:
      label(@"OpenHotline", [NSFont systemFontOfSize:22 weight:NSFontWeightSemibold], textColor()),
      label(versionLine(facts), [NSFont monospacedDigitSystemFontOfSize:11 weight:NSFontWeightRegular], secondaryColor()),
      nil];
  if (facts.built) [lines addObject:label(buildDay(facts.built), small, secondaryColor())];

  auto* whole = column(@[icon, column(lines, NSLayoutAttributeCenterX, 4)], NSLayoutAttributeCenterX, 8);
  // Wider only for a long version, so the divider usually stays in its place.
  [whole.widthAnchor constraintGreaterThanOrEqualToConstant:139].active = YES;
  return whole;
}

// The author with the links, and the rights.
NSView* authorColumn() {
  auto* small = [NSFont systemFontOfSize:11];
  auto* author = column(@[
    label(@"Tirlarim", [NSFont systemFontOfSize:15 weight:NSFontWeightSemibold], textColor()),
    link(@"GitHub", repositoryPage),
    link(@"stasromanov801@gmail.com", @"mailto:stasromanov801@gmail.com"),
  ], NSLayoutAttributeLeading, 5);
  auto* rights = column(@[
    // TODO: The name of the license, once it is chosen.
    label(@"License to be decided", small, secondaryColor()),
    label(@"© 2026 Tirlarim", small, secondaryColor()),
  ], NSLayoutAttributeLeading, 4);
  return column(@[author, rights], NSLayoutAttributeLeading, 12);
}

NSPanel* makePanel(NSView* content) {
  auto* panel = [[OpenHotlineAboutPanel alloc] initWithContentRect:content.frame
                                                        styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                                                                  NSWindowStyleMaskFullSizeContentView
                                                          backing:NSBackingStoreBuffered
                                                            defer:YES];
  // Hidden, but the title still names the window for VoiceOver and in Mission Control.
  panel.title = @"About OpenHotline";
  panel.titleVisibility = NSWindowTitleHidden;
  panel.titlebarAppearsTransparent = YES;
  panel.movableByWindowBackground = YES;
  // A panel would hide while another app is in front.
  panel.hidesOnDeactivate = NO;
  // ARC owns the window, so closing must not release it.
  panel.releasedWhenClosed = NO;
  // Over the game in full screen too, instead of on the desktop behind it.
  panel.collectionBehavior = NSWindowCollectionBehaviorFullScreenAuxiliary | NSWindowCollectionBehaviorMoveToActiveSpace;
  panel.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
  panel.contentView = content;
  return panel;
}

NSMenuItem* standardAboutItem(NSMenu* mainMenu) {
  for (NSMenuItem* item in mainMenu.itemArray.firstObject.submenu.itemArray) {
    if (item.action == @selector(orderFrontStandardAboutPanel:)) return item;
  }
  return nil;
}

}

AboutFacts aboutFacts(NSDictionary* info, NSDictionary* build) {
  AboutFacts facts;
  if (id version = info[@"CFBundleShortVersionString"]; [version isKindOfClass:NSString.class]) facts.version = version;
  if (id number = build[@"Number"]; [number isKindOfClass:NSNumber.class]) facts.build = std::max<i32>(0, [number intValue]);
  if (id date = build[@"Date"]; [date isKindOfClass:NSDate.class]) facts.built = date;
  return facts;
}

AboutFacts aboutFacts() {
  auto* bundle = NSBundle.mainBundle;
  NSURL* stamp = [bundle URLForResource:@"Build" withExtension:@"plist"];
  return aboutFacts(bundle.infoDictionary, stamp ? [NSDictionary dictionaryWithContentsOfURL:stamp error:nil] : nil);
}

NSView* makeAboutView(const AboutFacts& facts) {
  auto* columns = [NSStackView stackViewWithViews:@[applicationColumn(facts), divider(), authorColumn()]];
  columns.spacing = 23;
  columns.alignment = NSLayoutAttributeCenterY;
  columns.translatesAutoresizingMaskIntoConstraints = NO;
  const auto needed = columns.fittingSize;
  const NSSize size{std::max(aboutSize.width, needed.width + 2 * aboutMargin), std::max(aboutSize.height, needed.height + 2 * aboutMargin)};
  auto* view = [[OpenHotlineAboutBackground alloc] initWithFrame:{NSZeroPoint, size}];
  view.gradient = [[NSGradient alloc] initWithStartingColor:srgb(0x0f0c12) endingColor:srgb(0x1c1620)];
  view.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
  [view addSubview:columns];
  [NSLayoutConstraint activateConstraints:@[
    [columns.centerXAnchor constraintEqualToAnchor:view.centerXAnchor],
    [columns.centerYAnchor constraintEqualToAnchor:view.centerYAnchor],
  ]];
  return view;
}

void replaceAboutPanel(NSMenu* mainMenu) {
  static auto* target = [OpenHotlineAboutItemTarget new];
  NSMenuItem* item = standardAboutItem(mainMenu);
  if (!item) {
    Logger::warning("The app menu has no About item");
    return;
  }
  item.target = target;
  item.action = @selector(showAbout:);
}

}

@implementation OpenHotlineAboutItemTarget {
  NSPanel* _panel;
}

- (void)showAbout:(id)sender {
  if (!_panel) {
    auto facts = oh::aboutFacts();
    facts.icon = NSApp.applicationIconImage;
    _panel = oh::makePanel(oh::makeAboutView(facts));
    [_panel center];
  }
  [_panel makeKeyAndOrderFront:sender];
}

@end
