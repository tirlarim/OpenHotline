#pragma once

#include "Collision.hpp"
#include "GmxScene.hpp"

#include <types/types.h>

#include <array>
#include <optional>
#include <vector>

// The biker comes to the telephone company. Its people only run away from him, and then the first player comes for him.
namespace oh {

enum class OfficeRole : u8 { Employee, Worker, Executive };
inline constexpr usize officeRoles = 3;

struct OfficeLook {
  std::vector<SpriteDraw> walk;
  std::vector<SpriteDraw> legs;
  std::vector<SpriteDraw> dead;
};

struct PhoneRaidArt {
  struct Placement {
    OfficeRole role;
    glm::vec2 position;
  };
  std::vector<Placement> people;
  std::array<OfficeLook, officeRoles> looks;
  // An employee with a knife in his body.
  std::vector<SpriteDraw> stabbed;
  CollisionBox mask{};

  // Only on the floor with the office of the executive.
  struct Office {
    glm::vec2 desk{0, 0};
    CollisionBox deskBounds{};
    SpriteDraw arrow;
    // The biker at the computer, and how he kicks.
    std::vector<SpriteDraw> computer;
    std::vector<SpriteDraw> kick;
    glm::vec2 bagPosition{0, 0};
    std::vector<SpriteDraw> bag;
    // The intruder is the first player, without and with the golf club.
    std::vector<SpriteDraw> legs;
    std::vector<SpriteDraw> walk;
    std::vector<SpriteDraw> walkClub;
    std::vector<SpriteDraw> swing;
    std::vector<SpriteDraw> kneel;
    std::vector<SpriteDraw> stomped;
    SpriteDraw head;
  };
  std::optional<Office> office;
};

// Somebody from the telephone company.
struct OfficeWorker {
  OfficeRole role;
  glm::vec2 position;
  glm::vec2 previous;
  f32 direction = 0;
  f32 speed = 0;
  f32 frame = 0;
  // Steps until he turns, and until he looks for the biker again.
  i32 wait = 0;
  i32 check = 0;
  // He has seen the biker and keeps an eye on him from now on.
  bool alert = false;

  struct Body {
    i32 frame = 0;
    bool stabbed = false;
    f32 scaleY = 1;
  };
  std::optional<Body> body;
};

struct Intruder {
  glm::vec2 position;
  glm::vec2 previous;
  glm::vec2 velocity{0, 0};
  f32 direction = 270;
  f32 frame = 0;
  f32 stride = 0;
  // The frame of his blow with the club.
  std::optional<f32> swing;
  f32 scaleY = 1;
};

enum class PhoneRaidPhase : u8 {
  // Nothing keeps the biker here.
  Open,
  // The executive is alive. He begs for his life and then backs away.
  Executive, Plea, Doomed,
  // The computer waits. The biker finds the address in it.
  Desk, Computer, Address,
  // The intruder walks in, listens to the biker and takes a club out of the golf bag.
  Arrival, Warning, Arming, Fight,
  // The end of one of them.
  Revenge, Beaten, Kick, Approach, Mockery, LastKick
};

struct PhoneRaidState {
  PhoneRaidPhase phase = PhoneRaidPhase::Open;
  std::vector<OfficeWorker> people;
  std::optional<Intruder> intruder;
  // The biker has put his cleaver away.
  bool handsFree = false;
  bool bagOpen = false;
  // Steps and frames of the scene.
  i32 wait = 0;
  f32 frame = 0;
  // The first kick has thrown the intruder on his back.
  bool struck = false;
  glm::vec2 kickPlace{0, 0};

  bool arrived() const { return phase >= PhoneRaidPhase::Arrival; }
  // He sits at the computer.
  bool sits() const { return phase >= PhoneRaidPhase::Computer && phase <= PhoneRaidPhase::Arrival; }
  bool kicks() const { return phase >= PhoneRaidPhase::Kick; }
};

}
