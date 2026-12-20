#include "scene/WalkSession.hpp"

#include "scene/Rooms.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <types/types.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <concepts>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <sstream>
#include <string_view>
#include <type_traits>

// Not a test. With OPENHOTLINE_TRACE, every step of every test leaves one row in that file, which
// scripts/compare_simulation.py compares with the same step of another version. It asks only the public functions of the
// session, so it survives changes inside.
namespace oh {
namespace {

class Hash {
public:
  template <typename Value>
    requires std::is_arithmetic_v<Value> || std::is_enum_v<Value>
  Hash& operator<<(Value value) {
    if constexpr (std::is_same_v<Value, f32>) return mix(std::bit_cast<u32>(value));
    else return mix(static_cast<u64>(value));
  }
  Hash& operator<<(glm::vec2 value) { return *this << value.x << value.y; }
  Hash& operator<<(std::string_view text) { return mix(std::hash<std::string_view>{}(text)); }
  template <typename Value>
    requires requires(Hash& hash, const Value& value) { hash << value; }
  Hash& operator<<(const std::optional<Value>& value) {
    *this << value.has_value();
    return value ? *this << *value : *this;
  }
  Hash& operator<<(const SpriteDraw& draw) {
    return *this << std::string_view(draw.texture.native()) << draw.source.x << draw.source.y << draw.source.width << draw.source.height << draw.position
                 << draw.origin << draw.scale << draw.rotation << draw.color << draw.depth << draw.additive << draw.subtract
                 << (draw.gradient ? std::optional(draw.gradient->endColor) : std::nullopt);
  }
  Hash& operator<<(const std::vector<SpriteDraw>& draws) {
    for (const auto& draw : draws) *this << draw;
    return *this << draws.size();
  }
  u64 value() const { return value_; }

private:
  Hash& mix(u64 word) {
    value_ = (value_ ^ word) * 0x9e3779b97f4a7c15ULL;
    value_ ^= value_ >> 32;
    return *this;
  }

  u64 value_ = 0x243f6a8885a308d3ULL;
};

class Trace final : public StepProbe {
public:
  // The script reads these names. The first two columns are values, and the others are hashes.
  static constexpr std::string_view columns = "room place player world view interface aim picture around random";

  Trace(const char* path, i32 input) : file_(path, std::ios::binary), input_(input) {
    file_ << columns << '\n';
    for (const auto room : walkRooms) file_ << static_cast<i32>(room) << '=' << recordOf(room).name << ' ';
    file_ << std::endl;
  }

  // 0 leaves the input of the test alone. 1 moves the mouse, 2 also locks the aim and looks further, and 3 also protects the player.
  // Tests fail like this, but their steps are still the same in two versions that play the same.
  void before(WalkSession& session, WalkInput& input) override {
    ++ticks_;
    if (input_ == 0) return;
    const auto time = static_cast<f32>(ticks_);
    if (!input.look) input.look = glm::vec2(90 * std::cos(time * 0.07F), 60 * std::sin(time * 0.05F));
    if (input_ >= 2 && ticks_ % 41 == 0) input.lockPressed = true;
    if (input_ >= 2 && ticks_ / 64 % 3 == 0) input.lookFurther = true;
    if (input_ >= 3) session.setInvulnerable(true);
  }

  void after(const WalkSession& session) override {
    constexpr glm::vec2 view{480, 270};
    constexpr glm::vec2 cursor{60, -35};
    const auto& state = session.state();
    std::vector<SpriteDraw> draws;
    const auto drawn = [&](const std::invocable auto& append) {
      draws.clear();
      append();
      return (Hash() << draws).value();
    };
    const auto picture = [&](const std::invocable auto& append) {
      draws.clear();
      append();
      return visible(draws);
    };
    // What a frame between two steps does.
    auto aiming = session;
    aiming.aimAt(cursor);
    std::ostringstream random;
    random << state.random << ' ' << state.effects.random;

    const std::array<u64, 10> row{
        static_cast<u64>(session.room().id),
        std::bit_cast<u64>(session.position()),
        player(session),
        world(state),
        (Hash() << session.camera().center << session.camera().angle << session.cursorLean()).value(),
        drawn([&] { session.appendHudDraws(draws, view, cursor); session.appendPopupDraws(draws); }),
        drawn([&] { aiming.appendPlayerDraws(draws); }),
        picture([&] {
          session.appendRoomDraws(draws, false);
          session.appendEnemyDraws(draws);
          session.appendPlayerDraws(draws);
        }),
        around(session, view),
        (Hash() << std::string_view(random.view())).value()};
    file_.write(reinterpret_cast<const char*>(row.data()), sizeof(row));
    // A test may crash with another input, and its last steps have to be there.
    file_.flush();
  }

private:
  // What the renderer makes of these sprites. It sorts them by depth, so nobody can see in which order two of them come that
  // have different depths or do not touch each other.
  static u64 visible(const std::vector<SpriteDraw>& draws) {
    struct Part {
      u64 hash;
      glm::vec2 position;
      f32 radius;
      i32 depth;
    };
    std::vector<Part> parts;
    parts.reserve(draws.size());
    for (const auto& draw : draws) {
      // A light has no place in the atlas.
      const auto size = draw.texture == lightTexture ? glm::vec2(lightTextureSize) : glm::vec2(draw.source.width, draw.source.height);
      const auto corner = glm::max(glm::abs(draw.origin), glm::abs(size - draw.origin)) * glm::abs(draw.scale);
      parts.push_back({(Hash() << draw).value(), draw.position, glm::length(corner), draw.depth});
    }
    std::ranges::stable_sort(parts, std::ranges::greater{}, &Part::depth);
    u64 sum = parts.size();
    for (usize index = 0; index < parts.size(); ++index) {
      const auto& upper = parts[index];
      sum += upper.hash;
      for (usize below = index; below-- > 0 && parts[below].depth == upper.depth;) {
        const auto& lower = parts[below];
        const auto way = upper.position - lower.position;
        const auto reach = upper.radius + lower.radius;
        if (lower.hash != upper.hash && glm::dot(way, way) < reach * reach) sum += (Hash() << lower.hash << upper.hash).value();
      }
    }
    return sum;
  }

  static u64 player(const WalkSession& session) {
    const auto inventory = session.inventory();
    return (Hash() << session.position() << session.facing() << inventory.weapon << inventory.ammo << inventory.knives << inventory.briefcase
                   << inventory.lastGun << inventory.order << inventory.files << session.reload() << session.attacking() << session.executing()
                   << session.shielded() << session.wounds() << session.dead() << session.mask() << session.masked() << session.car().phase
                   << session.talking() << session.storyOver() << session.missionDone() << session.lockedEnemy() << session.score().points()).value();
  }

  // The sky, the lights and the music of the room, and how it comes to its end.
  static u64 around(const WalkSession& session, glm::vec2 view) {
    std::vector<SpriteDraw> sky;
    session.appendBackgroundDraws(sky, view);
    Hash hash;
    hash << sky << session.musicVolume() << session.ringing() << session.caught() << session.fadeSpeed();
    for (const auto& light : session.viewLights(view)) hash << light.position << light.radius << light.color.r << light.color.g << light.color.b;
    if (const auto vision = session.dizzyView()) {
      hash << vision->dizziness;
      for (const auto& ghost : vision->ghosts) hash << ghost.offset << ghost.color.r << ghost.color.g << ghost.color.b;
    }
    return hash.value();
  }

  static u64 world(const WalkRoomState& state) {
    Hash hash;
    for (const auto& enemy : state.enemies) {
      hash << enemy.position << enemy.direction << enemy.frame << enemy.mode << enemy.active << enemy.knockedOut << enemy.weapon << enemy.ammo << enemy.corpse;
    }
    for (const auto& weapon : state.weapons) hash << weapon.position << weapon.angle << weapon.kind << weapon.ammo;
    for (const auto& bullet : state.bullets) hash << bullet.position << bullet.direction;
    for (const auto& door : state.doors) hash << door.angle << door.swingSpeed << door.barred << door.unlocked;
    for (const auto sound : state.sounds) hash << sound;
    return hash.value();
  }

  std::ofstream file_;
  i32 input_;
  u64 ticks_ = 0;
};

// The tests do not know about it, so it installs itself.
const bool installed = [] {
  const auto* const path = std::getenv("OPENHOTLINE_TRACE");
  if (!path) return false;
  const auto* const input = std::getenv("OPENHOTLINE_TRACE_INPUT");
  static Trace trace(path, input ? std::atoi(input) : 0);
  WalkSession::stepProbe = &trace;
  return true;
}();

}
}
