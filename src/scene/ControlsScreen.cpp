#include "ControlsScreen.hpp"

#include "Film.hpp"
#include "Palette.hpp"

#include <glm/common.hpp>

namespace openhotline {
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
  std::string_view title;
  // {keys} stands for the names of the controls.
  std::string_view control;
  std::string_view condition;
  std::span<const Control> keys;
  Pose pose;
  // The figure changes to this pose and back every 90 steps. The item belongs to the first pose.
  Pose other;
  std::optional<Item> item;
  glm::vec2 place{0, 0};
  glm::vec2 speed{0, 0};
};

constexpr std::string_view change = "[enter] to change";
constexpr Page pages[]{
    {"Walk", "{keys}", change, walkKeys, Pose::Walk, Pose::Walk, {}},
    {"Interact", "Left/Right Mouse Button", "(story object)", {}, Pose::Walk, Pose::Call, Item::Machine, {32, 0}},
    {"Punch", "Left Mouse Button", "(unarmed)", {}, Pose::Punch, Pose::Punch, {}},
    {"Pick Up", "Right Mouse Button", "(close to weapon)", {}, Pose::Walk, Pose::WithBat, Item::Bat, {16, 16}},
    {"Swing Weapon", "Left Mouse Button", "(melee weapon)", {}, Pose::SwingBat, Pose::SwingBat, {}},
    {"Shoot Weapon", "Left Mouse Button", "(firearm)", {}, Pose::Shoot, Pose::Shoot, {}},
    {"Throw Weapon", "Right Mouse Button", "(when armed)", {}, Pose::Walk, Pose::WithKnife, Item::Knife, {16, 0}, {6, 0}},
    {"Drop Weapon", "Hold Right Mouse Button", "(when armed)", {}, Pose::Walk, Pose::WithBat, Item::Bat, {8, 16}},
    {"Finish Enemy", "{keys}", change, executeKey, Pose::Walk, Pose::Execution, Item::Enemy},
    {"Look", "{keys}", change, lookKey, Pose::Walk, Pose::Walk, {}},
    {"Lock On", "Mouse Wheel or {keys}", change, lockKey, Pose::Walk, Pose::Walk, {}},
    {"Advance Dialogue", "Left Mouse Button", "(cutscene)", {}, Pose::Walk, Pose::Walk, {}},
    {"Skip Dialogue", "Hold Right Mouse Button", "(cutscene)", {}, Pose::Walk, Pose::Walk, {}},
    {"Pause Menu", "ESC", "", {}, Pose::Walk, Pose::Walk, {}},
    {"Restart", "{keys}", change, restartKey, Pose::Walk, Pose::Walk, {}}};

constexpr std::array<std::string_view, controlCount> names{"up", "left", "down", "right", "look", "finish", "lock", "restart"};
constexpr i32 poseSteps = 90;

// Pages without an action show a figure that stands still.
bool moves(std::string_view title) {
  return title != "Advance Dialogue" && title != "Skip Dialogue" && title != "Pause Menu" && title != "Look" && title != "Restart";
}

}

std::optional<Control> ControlsScreen::editing() const {
  return edited_ ? std::optional(pages[page_].keys[*edited_]) : std::nullopt;
}

bool ControlsScreen::step(const MenuInput& input, Settings& settings) {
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
  } else if (input.confirm && !pages[page_].keys.empty()) {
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
  const auto light = glm::mix(white, glm::mix(aqua, fuchsia, 0.5F + 0.5F * cosine(dir * 3)), 0.25F + 0.25F * cosine(dir));
  const auto lit = [&](glm::vec3 color) { return pack(color * light); };
  std::vector<SpriteDraw> text;
  const auto stack = std::lround(std::clamp(7 + 15 * cosine(dir * 15), 1.0F, 22.0F));
  for (i32 layer = 0; layer < stack; ++layer) {
    const auto level = static_cast<f32>(layer);
    const auto color = glm::mix(glm::mix(lime, yellow, 0.5F + 0.5F * cosine(dir * 3.232F)), white, level / 22);
    appendText(text, art.menu, page.title, {.anchor = {middle.x, view.y * 0.28F - level * 0.5F}, .alignment = {0.5F, 0.5F},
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
  std::string control;
  for (const auto key : page.keys) control += (control.empty() ? "" : ", ") + settings.key(key).name;
  std::string value(page.control);
  if (const auto at = value.find("{keys}"); at != value.npos) value.replace(at, 6, control);
  const auto edited = editing();
  line(value, view.y * 0.67F, edited ? lime : orange);
  if (edited) line("[press a key for " + std::string(names[static_cast<usize>(*edited)]) + "]", view.y * 0.75F, lime);
  else if (!page.condition.empty()) line(page.condition, view.y * 0.75F, lime);
  appendOutlined(draws, std::move(text));

  // The figure and its item turn together.
  const auto first = draws.size();
  const bool second = pageSteps_ / poseSteps % 2 == 1;
  const auto& frames = art.poses[second ? page.other : page.pose];
  auto figure = frames[moves(page.title) ? static_cast<usize>(static_cast<f32>(pageSteps_ % poseSteps) * 0.2F) % frames.size() : 0];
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
