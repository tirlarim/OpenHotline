#include "ControlsScreen.hpp"
#include "Film.hpp"
#include "Palette.hpp"
#include "Texts.hpp"
#include <glm/common.hpp>
#include <cmath>

namespace oh {
namespace {

using namespace gm;
using Pose = ControlsArt::Pose;
using Item = ControlsArt::Item;

constexpr Control walkKeys[]{Control::Up, Control::Left, Control::Down, Control::Right};
constexpr Control lookKey[]{Control::Look};
constexpr Control lockKey[]{Control::Lock};
constexpr Control executeKey[]{Control::Execute};
constexpr Control restartKey[]{Control::Restart};

struct Page {
  std::unique_ptr<textdata::ControlT> textdata::ControlsT::*text;
  std::span<const Control> keys;
  Pose pose;
  // The figure changes to this pose and back every 90 steps. The item belongs to the first pose.
  Pose other;
  std::optional<Item> item;
  glm::vec2 place{0, 0};
  glm::vec2 speed{0, 0};
  // A page without an action shows a figure that stands still.
  bool still = false;
  // The buttons of a gamepad, for withKeys. The first page has none, but the left stick.
  std::string_view pad;
  // The button has to stay down.
  bool holds = false;
};

constexpr Page pages[]{
    {.text = &textdata::ControlsT::walk, .keys = walkKeys, .pose = Pose::Walk, .other = Pose::Walk},
    {.text = &textdata::ControlsT::interact, .pose = Pose::Walk, .other = Pose::Call, .item = Item::Machine, .place = {32, 0}, .pad = "{attack}/{take}"},
    {.text = &textdata::ControlsT::punch, .pose = Pose::Punch, .other = Pose::Punch, .pad = "{attack}"},
    {.text = &textdata::ControlsT::pick_up, .pose = Pose::Walk, .other = Pose::WithBat, .item = Item::Bat, .place = {16, 16}, .pad = "{take}"},
    {.text = &textdata::ControlsT::swing, .pose = Pose::SwingBat, .other = Pose::SwingBat, .pad = "{attack}"},
    {.text = &textdata::ControlsT::shoot, .pose = Pose::Shoot, .other = Pose::Shoot, .pad = "{attack}"},
    {.text = &textdata::ControlsT::throw_weapon, .pose = Pose::Walk, .other = Pose::WithKnife, .item = Item::Knife, .place = {16, 0}, .speed = {6, 0}, .pad = "{take}"},
    {.text = &textdata::ControlsT::drop_weapon, .pose = Pose::Walk, .other = Pose::WithBat, .item = Item::Bat, .place = {8, 16}, .pad = "{take}", .holds = true},
    {.text = &textdata::ControlsT::finish, .keys = executeKey, .pose = Pose::Walk, .other = Pose::Execution, .item = Item::Enemy, .pad = "{execute}"},
    {.text = &textdata::ControlsT::look, .keys = lookKey, .pose = Pose::Walk, .other = Pose::Walk, .still = true, .pad = "{look}"},
    {.text = &textdata::ControlsT::lock_on, .keys = lockKey, .pose = Pose::Walk, .other = Pose::Walk, .pad = "{lock}"},
    {.text = &textdata::ControlsT::advance_dialogue, .pose = Pose::Walk, .other = Pose::Walk, .still = true, .pad = "{confirm}/{attack}"},
    {.text = &textdata::ControlsT::skip_dialogue, .pose = Pose::Walk, .other = Pose::Walk, .still = true, .pad = "{take}", .holds = true},
    {.text = &textdata::ControlsT::pause, .pose = Pose::Walk, .other = Pose::Walk, .still = true, .pad = "{pause}"},
    {.text = &textdata::ControlsT::restart, .keys = restartKey, .pose = Pose::Walk, .other = Pose::Walk, .still = true, .pad = "{restart}/{confirm}"}};

constexpr i32 poseSteps = 90;
// The line that offers to change the keys, as a share of the height of the view.
constexpr f32 changeLine = 0.75F;

// A tap on the line that offers new keys. Anywhere else it would wait for a key that a touch screen does not have.
bool clicksChange(const MenuInput& input) {
  if (!input.click) return false;
  const auto y = input.view.y * 0.5F + input.click->y;
  return std::abs(y - input.view.y * changeLine) <= 10;
}

}

std::optional<Control> ControlsScreen::editing() const {
  return edited_ ? std::optional(pages[page_].keys[*edited_]) : std::nullopt;
}

std::string ControlsScreen::input(const Settings& settings) const {
  const auto& page = pages[page_];
  const auto& words = *texts().controls;
  if (pad_ && !edited_) return withKeys(page.pad.empty() ? words.left_stick : page.holds ? withValue(words.hold, "button", page.pad) : page.pad, settings, pad_);
  std::string keys;
  for (const auto key : page.keys) {
    if (!keys.empty()) keys += ", ";
    keys += keyName(settings.key(key));
  }
  return withValue((words.*page.text)->input, "keys", keys);
}

bool ControlsScreen::step(const MenuInput& input, Settings& settings) {
  pad_ = input.pad;
  ++steps_;
  ++pageSteps_;
  palms_.step();
  // The held key is always known, so a key that was just bound does not turn the page.
  const auto turn = sideways_.step(input.direction.x);
  if (edited_) {
    calm_ = calmSteps;
    if (input.back) {
      settings = before_;
      edited_.reset();
    } else if (input.key && Settings::bindable(*input.key)) {
      settings.bind(*editing(), *input.key);
      if (++*edited_ >= pages[page_].keys.size()) edited_.reset();
    }
    return false;
  }
  if (calm_ > 0) {
    --calm_;
    return false;
  }
  if (input.back) return true;
  if (turn != 0) {
    page_ = (page_ + std::size(pages) + static_cast<usize>(turn)) % std::size(pages);
    pageSteps_ = 0;
  } else if ((input.confirm || clicksChange(input)) && !pages[page_].keys.empty() && !pad_) {
    before_ = settings;
    edited_ = 0;
  }
  return false;
}

void ControlsScreen::append(std::vector<SpriteDraw>& draws, const ControlsArt& art, const Settings& settings, glm::vec2 view, f32 amount) const {
  constexpr glm::vec3 green{0, 0.5F, 0};
  constexpr glm::vec3 olive{0.5F, 0.5F, 0};
  const auto dir = 90 + (static_cast<f32>(steps_) + amount - 1) * 0.25F;
  const auto middle = view * 0.5F;
  const auto top = glm::mix(black, glm::mix(glm::mix(orange, maroon, 0.5F + 0.5F * cosine(dir * 3.12F)), olive, 0.125F - 0.125F * sine(dir * 1.73F)),
                            0.35F - 0.25F * sine(dir * 1.73F));
  const auto bottom = glm::mix(black, glm::mix(yellow, red, 0.5F + 0.5F * cosine(dir * 3.12F)), 0.5F + 0.25F * cosine(dir * 1.13F));
  draws.push_back(filledRectangle({0, 44}, {view.x, view.y - 43}, pack(top), Gradient{pack(bottom), false}));
  const auto glow = glm::mix(glm::mix(glm::mix(aqua, green, 0.5F + 0.5F * cosine(dir * 3.12F)), lime, 0.125F - 0.125F * sine(dir * 1.73F)),
                             glm::mix(white, blue, 0.5F + 0.3F * cosine(dir)), 0.5F + 0.5F * cosine(dir * 2.33F));
  palms_.append(draws, art.palms, middle, 250, glow, amount);

  const auto& page = pages[page_];
  const auto& words = *texts().controls;
  const auto& shown = *(words.*page.text);
  const auto light = glm::mix(white, glm::mix(aqua, fuchsia, 0.5F + 0.5F * cosine(dir * 3)), 0.25F + 0.25F * cosine(dir));
  const auto lit = [&](glm::vec3 color) { return pack(color * light); };
  std::vector<SpriteDraw> text;
  const auto stack = std::lround(std::clamp(7 + 15 * cosine(dir * 15), 1.0F, 22.0F));
  for (i32 layer = 0; layer < stack; ++layer) {
    const auto level = static_cast<f32>(layer);
    const auto color = glm::mix(glm::mix(lime, yellow, 0.5F + 0.5F * cosine(dir * 3.232F)), white, level / 22);
    appendText(text, art.menu, shown.title, {.anchor = {middle.x, view.y * 0.28F - level * 0.5F}, .alignment = {0.5F, 0.5F},
                                            .scale = glm::vec2(1 + level * 0.01F)}, lit(color));
  }
  const auto line = [&](std::string_view value, f32 y, glm::vec3 color) {
    // Long names of keys shrink to the view.
    const auto scale = std::min(1.0F, (view.x - 40) / std::max(1.0F, textWidth(art.menu, value)));
    const TextPlace place{.anchor = {middle.x, y}, .alignment = {0.5F, 0.5F}, .scale = glm::vec2(scale)};
    auto shifted = place;
    shifted.anchor += glm::vec2(1, 1);
    appendText(text, art.menu, value, shifted, lit(glm::mix(color, white, 0.5F + 0.5F * cosine(dir * 16))));
    appendText(text, art.menu, value, place, lit(glm::mix(color, white, 0.5F - 0.5F * cosine(dir * 16))));
  };
  const auto edited = editing();
  line(input(settings), view.y * 0.67F, edited ? lime : orange);
  if (edited) line(withValue(words.press_key, "control", words.names[static_cast<usize>(*edited)]), view.y * changeLine, lime);
  else if (!page.keys.empty() && !pad_) line(words.change, view.y * changeLine, lime);
  else if (!shown.condition.empty()) line(shown.condition, view.y * changeLine, lime);
  appendOutlined(draws, std::move(text));

  // The figure and its item turn together.
  const auto first = draws.size();
  const bool second = pageSteps_ / poseSteps % 2 == 1;
  const auto& frames = art.poses[second ? page.other : page.pose];
  auto figure = frames[page.still ? 0 : static_cast<usize>(static_cast<f32>(pageSteps_ % poseSteps) * 0.2F) % frames.size()];
  figure.position = middle;
  if (page.item && !second) {
    auto item = art.items[*page.item];
    item.position = middle + page.place + page.speed * static_cast<f32>(pageSteps_ % poseSteps);
    if (*page.item == Item::Machine) item.rotation = -90;
    draws.push_back(std::move(item));
  }
  draws.push_back(std::move(figure));
  turn(std::span(draws).subspan(first), middle, (static_cast<f32>(steps_) + amount - 1) * 0.5F);
  appendBars(draws, view, 44);
}

}
