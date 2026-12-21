#include "TouchControls.hpp"
#include "storage/Storage.hpp"
#include <glm/geometric.hpp>
#include <SDL3/SDL_keyboard.h>
#include <algorithm>

namespace oh {
namespace {

// In points, which keep the size of a thumb on every iPad.
constexpr f32 stickRadius = 70;
constexpr f32 buttonRadius = 40;
constexpr f32 smallRadius = 30;
constexpr f32 margin = 24;
// A smaller push of the stick does not walk. A larger one walks at full speed, as the keys do.
constexpr f32 deadZone = 0.25F;

CGPathRef circle(f32 radius) {
  return [UIBezierPath bezierPathWithArcCenter:CGPointZero radius:radius startAngle:0 endAngle:2 * M_PI clockwise:YES].CGPath;
}

// The scale is the number of pixels in a point, so that the words stay sharp.
CAShapeLayer* ring(f32 radius, NSString* label, CGFloat scale) {
  auto* layer = [CAShapeLayer layer];
  layer.path = circle(radius);
  layer.fillColor = [UIColor colorWithWhite:1 alpha:0.12].CGColor;
  layer.strokeColor = [UIColor colorWithWhite:1 alpha:0.55].CGColor;
  layer.lineWidth = 2;
  if (label) {
    auto* text = [CATextLayer layer];
    text.string = label;
    text.font = (__bridge CFTypeRef)[UIFont boldSystemFontOfSize:14];
    text.fontSize = 14;
    text.alignmentMode = kCAAlignmentCenter;
    text.foregroundColor = [UIColor colorWithWhite:1 alpha:0.8].CGColor;
    text.contentsScale = scale;
    text.frame = CGRectMake(-radius, -9, 2 * radius, 18);
    [layer addSublayer:text];
  }
  return layer;
}

void move(CALayer* layer, glm::vec2 center) {
  layer.position = CGPointMake(center.x, center.y);
}

}

TouchControls::TouchControls(UIView* parent) {
  overlay_ = [[UIView alloc] initWithFrame:parent.bounds];
  overlay_.userInteractionEnabled = NO;
  overlay_.backgroundColor = UIColor.clearColor;
  overlay_.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
  [parent addSubview:overlay_];

  const auto scale = parent.traitCollection.displayScale;
  NSString* const labels[buttonCount] = {@"BACK", @"R", @"GRAB", @"KILL", @"LOCK", @"LOOK"};
  for (usize index = 0; index < buttonCount; ++index) {
    const auto button = static_cast<Button>(index);
    const bool small = button == Button::Back || button == Button::Restart;
    buttonLayers_[index] = ring(small ? smallRadius : buttonRadius, labels[index], scale);
    [overlay_.layer addSublayer:buttonLayers_[index]];
  }
  stickBase_ = ring(stickRadius, nil, scale);
  stickKnob_ = ring(stickRadius * 0.45F, nil, scale);
  [overlay_.layer addSublayer:stickBase_];
  [overlay_.layer addSublayer:stickKnob_];
  overlay_.hidden = YES;
}

TouchControls::~TouchControls() {
  [overlay_ removeFromSuperview];
}

glm::vec2 TouchControls::size() const {
  const auto bounds = overlay_.bounds.size;
  return {static_cast<f32>(bounds.width), static_cast<f32>(bounds.height)};
}

TouchControls::Place TouchControls::place(Button button) const {
  const auto insets = overlay_.safeAreaInsets;
  const glm::vec2 topLeft(static_cast<f32>(insets.left) + margin, static_cast<f32>(insets.top) + margin);
  const auto bottomRight = size() - glm::vec2(static_cast<f32>(insets.right), static_cast<f32>(insets.bottom)) - margin;
  // The right thumb reaches these four without a stretch. The grab is the one it needs most.
  const auto corner = bottomRight - buttonRadius;
  constexpr f32 step = 2.4F * buttonRadius;
  switch (button) {
    case Button::Back: return {topLeft + smallRadius, smallRadius};
    case Button::Restart: return {{bottomRight.x - smallRadius, topLeft.y + smallRadius}, smallRadius};
    case Button::Grab: return {corner, buttonRadius};
    case Button::Execute: return {corner - glm::vec2(step, -0.3F * buttonRadius), buttonRadius};
    case Button::Lock: return {corner - glm::vec2(0, step), buttonRadius};
    case Button::Look: return {corner - glm::vec2(step, step * 0.85F), buttonRadius};
    case Button::Count: break;
  }
  return {{0, 0}, 0};
}

bool TouchControls::visible(Button button) const {
  // The menus need only a way back. The pause menu goes back with the same button that opened it.
  return mode_ == GameLoop::Mode::Game || button == Button::Back;
}

std::optional<TouchControls::Button> TouchControls::buttonAt(glm::vec2 point) const {
  for (usize index = 0; index < buttonCount; ++index) {
    const auto button = static_cast<Button>(index);
    const auto [center, radius] = place(button);
    // A finger is wider than it looks, so a press a little outside the ring still counts.
    if (visible(button) && glm::distance(point, center) <= radius * 1.25F) return button;
  }
  return std::nullopt;
}

bool TouchControls::inStickArea(glm::vec2 point) const {
  const auto share = point / size();
  return share.x < 0.4F && share.y > 0.3F;
}

void TouchControls::press(Button button, GameLoop& loop) {
  const auto& settings = loop.settings();
  switch (button) {
    case Button::Back: loop.press(keyFor(SDL_SCANCODE_ESCAPE)); break;
    case Button::Restart: loop.press(settings.key(Control::Restart)); break;
    case Button::Grab: loop.press(GameLoop::Button::Right); break;
    case Button::Execute: loop.press(settings.key(Control::Execute)); break;
    case Button::Lock: loop.press(GameLoop::Button::Middle); break;
    case Button::Look:
    case Button::Count: break;
  }
}

void TouchControls::release(Button button, GameLoop& loop) {
  if (button == Button::Grab) loop.release(GameLoop::Button::Right);
}

bool TouchControls::takeEvent(const SDL_Event& event, GameLoop& loop) {
  if (event.type != SDL_EVENT_FINGER_DOWN && event.type != SDL_EVENT_FINGER_MOTION && event.type != SDL_EVENT_FINGER_UP &&
      event.type != SDL_EVENT_FINGER_CANCELED) return false;
  active_ = true;
  layout();
  const auto& finger = event.tfinger;
  const auto share = glm::clamp(glm::vec2(finger.x, finger.y), 0.0F, 1.0F);
  const auto point = share * size();
  const auto id = finger.fingerID;

  if (event.type == SDL_EVENT_FINGER_DOWN) {
    if (const auto button = buttonAt(point)) {
      buttons_[static_cast<usize>(*button)] = {id, true};
      press(*button, loop);
    } else if (!stick_.down && inStickArea(point)) {
      stick_ = {{id, true}, point, point};
    } else if (!pointer_.down) {
      pointer_ = {id, true};
      aim_ = share;
      loop.press(GameLoop::Button::Left);
    }
  } else if (event.type == SDL_EVENT_FINGER_MOTION) {
    if (stick_.down && stick_.id == id) stick_.place = point;
    if (pointer_.down && pointer_.id == id) aim_ = share;
  } else {
    if (stick_.down && stick_.id == id) stick_.down = false;
    if (pointer_.down && pointer_.id == id) {
      pointer_.down = false;
      loop.release(GameLoop::Button::Left);
    }
    for (usize index = 0; index < buttonCount; ++index) {
      if (!buttons_[index].down || buttons_[index].id != id) continue;
      buttons_[index].down = false;
      release(static_cast<Button>(index), loop);
    }
  }
  redraw();
  return true;
}

void TouchControls::apply(PlayerInput& input, glm::vec2 view) const {
  if (stick_.down) {
    const auto push = (stick_.place - stick_.origin) / stickRadius;
    if (glm::length(push) > deadZone) input.movement = glm::normalize(push);
  }
  input.look = (aim_ - 0.5F) * view;
  input.attackHeld = input.attackHeld || pointer_.down;
  input.secondaryHeld = input.secondaryHeld || buttons_[static_cast<usize>(Button::Grab)].down;
  input.lookFurther = input.lookFurther || buttons_[static_cast<usize>(Button::Look)].down;
}

void TouchControls::update(GameLoop::Mode mode) {
  const bool hidden = !active_;
  if (mode == mode_ && hidden == static_cast<bool>(overlay_.hidden) && size() == laidOut_) return;
  mode_ = mode;
  overlay_.hidden = hidden;
  laidOut_ = {0, 0};
  layout();
  redraw();
}

void TouchControls::layout() {
  if (size() == laidOut_) return;
  laidOut_ = size();
  [CATransaction begin];
  [CATransaction setDisableActions:YES];
  for (usize index = 0; index < buttonCount; ++index) {
    const auto button = static_cast<Button>(index);
    move(buttonLayers_[index], place(button).center);
    buttonLayers_[index].hidden = !visible(button);
  }
  [CATransaction commit];
}

void TouchControls::redraw() {
  [CATransaction begin];
  [CATransaction setDisableActions:YES];
  for (usize index = 0; index < buttonCount; ++index) {
    buttonLayers_[index].fillColor = [UIColor colorWithWhite:1 alpha:buttons_[index].down ? 0.4 : 0.12].CGColor;
  }
  // The stick rests where a left thumb lands, and follows the finger while it walks.
  const auto insets = overlay_.safeAreaInsets;
  const glm::vec2 rest(static_cast<f32>(insets.left) + margin + stickRadius,
                       size().y - static_cast<f32>(insets.bottom) - margin - stickRadius);
  const auto origin = stick_.down ? stick_.origin : rest;
  auto knob = origin;
  if (stick_.down) {
    auto push = stick_.place - origin;
    if (glm::length(push) > stickRadius) push = glm::normalize(push) * stickRadius;
    knob = origin + push;
  }
  move(stickBase_, origin);
  move(stickKnob_, knob);
  stickBase_.opacity = stick_.down ? 1.0F : 0.5F;
  stickKnob_.opacity = stick_.down ? 1.0F : 0.5F;
  [CATransaction commit];
}

}
