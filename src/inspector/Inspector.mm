#include "Inspector.hpp"
#include "errors/RuntimeError.hpp"
#include "render/FramesInFlight.hpp"
#include "scene/Alley.hpp"
#include "scene/EnemyRules.hpp"
#include "scene/Mission.hpp"
#include "scene/Subway.hpp"
#include <imgui.h>
#include <imgui_impl_metal4.h>
#include <imgui_impl_sdl3.h>
#include <cmath>

namespace oh {
namespace {

const char* enemyName(EnemyKind kind) {
  switch (kind) {
    case EnemyKind::Pee: return "Idle pee";
    case EnemyKind::Smoke: return "Idle smoke";
    case EnemyKind::Mobile: return "Melee mobile";
    case EnemyKind::Stationary: return "Melee stationary";
    case EnemyKind::Briefcase: return "Briefcase carrier";
    case EnemyKind::Unarmed: return "Unarmed";
    case EnemyKind::Hobo: return "Hobo";
    case EnemyKind::Gunman: return "Gunman";
    case EnemyKind::Guard: return "Guard with a rifle";
    case EnemyKind::Sentry: return "Sentry";
    case EnemyKind::Sitting: return "Sitting";
    case EnemyKind::Dog: return "Dog";
    case EnemyKind::Ambusher: return "Ambusher";
    case EnemyKind::Doorman: return "Doorman";
    case EnemyKind::Brute: return "Brute";
    case EnemyKind::Waiter: return "Waiter";
    case EnemyKind::EatingGuest: return "Eating guest";
    case EnemyKind::CallingGuest: return "Calling guest";
    case EnemyKind::ToiletGuest: return "Guest on the toilet";
    case EnemyKind::Drinking: return "Sitting with a bottle";
    case EnemyKind::Phoning: return "On the phone";
    case EnemyKind::Officer: return "Police officer";
    case EnemyKind::Chief: return "Chief of the police";
  }
  return "";
}

const char* swingerName(DoorState::Swinger swinger) {
  switch (swinger) {
    case DoorState::Swinger::None: return "None";
    case DoorState::Swinger::Player: return "Player";
    case DoorState::Swinger::Enemy: return "Enemy";
  }
  return "";
}

const char* weaponName(WeaponKind kind) {
  switch (kind) {
    case WeaponKind::None: return "None";
    case WeaponKind::Rifle: return "Rifle";
    case WeaponKind::Shotgun: return "Shotgun";
    case WeaponKind::DoubleBarrel: return "Double-barrelled shotgun";
    case WeaponKind::Pistol: return "Silenced pistol";
    case WeaponKind::Uzi: return "Uzi";
    case WeaponKind::SubmachineGun: return "Submachine gun";
    case WeaponKind::Axe: return "Axe";
    case WeaponKind::NightStick: return "Night stick";
    case WeaponKind::Crowbar: return "Crowbar";
    case WeaponKind::Drill: return "Drill";
    case WeaponKind::Pan: return "Pan";
    case WeaponKind::BoilingPot: return "Pot of boiling water";
    case WeaponKind::Pot: return "Pot";
    case WeaponKind::SilencedUzi: return "Silenced Uzi";
    case WeaponKind::Trophy: return "Trophy";
    case WeaponKind::ThrowingKnife: return "Throwing knife";
    case WeaponKind::Cue: return "Billiard cue";
    case WeaponKind::BrokenCue: return "Broken cue";
    case WeaponKind::Club: return "Club";
    case WeaponKind::Pipe: return "Pipe";
    case WeaponKind::Bat: return "Bat";
    case WeaponKind::Knife: return "Knife";
  }
  return "";
}

const char* modeName(EnemyMode mode) {
  switch (mode) {
    case EnemyMode::Idle: return "Idle";
    case EnemyMode::Patrol: return "Patrol";
    case EnemyMode::Standby: return "At post";
    case EnemyMode::Charge: return "Charge";
    case EnemyMode::Navigate: return "Path chase";
    case EnemyMode::Search: return "Search";
    case EnemyMode::Return: return "Return";
    case EnemyMode::SeekWeapon: return "Seek weapon";
    case EnemyMode::Aim: return "Aim";
    case EnemyMode::Rise: return "Get up";
    case EnemyMode::Eat: return "Eat";
    case EnemyMode::Flee: return "Flee";
    case EnemyMode::Surrender: return "Surrender";
  }
  return "";
}

// Draws into the part of the window that shows the room, at the places of the world.
class WorldOverlay {
public:
  WorldOverlay(const RoomSession& player, MTLViewport viewport, glm::vec2 viewSize)
      : camera_(player.camera()), rotation_(camera_.rotation()), viewport_(viewport), viewSize_(viewSize), scale_(ImGui::GetIO().DisplayFramebufferScale) {
    if (!ready()) return;
    const ImVec2 minimum(static_cast<f32>(viewport.originX / scale_.x), static_cast<f32>(viewport.originY / scale_.y));
    const ImVec2 maximum(static_cast<f32>((viewport.originX + viewport.width) / scale_.x), static_cast<f32>((viewport.originY + viewport.height) / scale_.y));
    draw_->PushClipRect(minimum, maximum, true);
  }
  ~WorldOverlay() {
    if (ready()) draw_->PopClipRect();
  }
  WorldOverlay(const WorldOverlay&) = delete;
  WorldOverlay& operator=(const WorldOverlay&) = delete;

  bool ready() const { return scale_.x > 0 && scale_.y > 0; }
  ImDrawList& list() const { return *draw_; }

  ImVec2 project(glm::vec2 world) const {
    const auto logical = (rotation_ * (world - camera_.center) + viewSize_ * 0.5F) / viewSize_;
    return ImVec2(static_cast<f32>((viewport_.originX + logical.x * viewport_.width) / scale_.x),
                  static_cast<f32>((viewport_.originY + logical.y * viewport_.height) / scale_.y));
  }

  // The camera can turn, so a box of the world is any quadrilateral on the screen.
  void outline(const CollisionShape& shape, ImU32 color) const {
    const auto corner = [&](f32 x, f32 y) { return project(shape.center + shape.axes * (shape.halfSize * glm::vec2(x, y))); };
    draw_->AddQuadFilled(corner(-1, -1), corner(1, -1), corner(1, 1), corner(-1, 1), (color & ~IM_COL32_A_MASK) | IM_COL32(0, 0, 0, 40));
    draw_->AddQuad(corner(-1, -1), corner(1, -1), corner(1, 1), corner(-1, 1), color);
  }
  void outline(const CollisionBox& box, ImU32 color) const { outline(collisionShape(box), color); }

private:
  const FollowCamera& camera_;
  glm::mat2 rotation_;
  MTLViewport viewport_;
  glm::vec2 viewSize_;
  ImVec2 scale_;
  ImDrawList* draw_ = ImGui::GetBackgroundDrawList();
};

void drawPaths(const RoomSession& player, const WorldOverlay& overlay) {
  for (const auto& enemy : player.state().enemies) {
    if (!enemy.active || enemy.knockedOut) continue;
    auto previous = overlay.project(enemy.position);
    for (usize waypoint = enemy.waypoint; waypoint < enemy.path.size(); ++waypoint) {
      const auto point = overlay.project(enemy.path[waypoint]);
      overlay.list().AddLine(previous, point, IM_COL32(255, 200, 60, 230), 2);
      overlay.list().AddCircleFilled(point, 3, IM_COL32(255, 200, 60, 230));
      previous = point;
    }
  }
}

// Everything that stops somebody: walls and furniture, the furniture that shots fly over, doors, the barriers of the exits,
// the closed stairs, and the bodies of the player and of the enemies.
void drawCollisions(const RoomSession& player, const WorldOverlay& overlay) {
  const auto& room = player.room();
  const auto& state = player.state();
  const auto geometry = room.geometry(state);
  for (usize index = 0; index < geometry.obstacles.size(); ++index) {
    const auto& obstacle = geometry.obstacles[index];
    const auto color = room.low(obstacle) ? IM_COL32(255, 150, 40, 230) : IM_COL32(60, 255, 120, 230);
    if (const auto* shape = geometry.collisions.turned(index)) overlay.outline(*shape, color);
    else overlay.outline(obstacle, color);
  }
  for (usize door = 0; door < state.doors.size(); ++door) overlay.outline(state.doors[door].shape(room.doors[door]), IM_COL32(80, 200, 255, 230));
  for (const auto& barrier : room.exitBarriers) overlay.outline(barrier.bounds, IM_COL32(255, 240, 60, 230));
  for (const auto& stairs : blockedStairs(room, state)) overlay.outline(stairs.trigger, IM_COL32(255, 240, 60, 230));
  for (const auto& enemy : state.enemies) {
    if (enemy.active) overlay.outline(enemyShape(room, enemy, enemy.position), IM_COL32(255, 70, 90, 230));
  }
  overlay.outline(collisionShape(room.playerMask, player.position()), IM_COL32(255, 255, 255, 230));
}

}

Inspector::Inspector(SDL_Window* window, id<MTLDevice> device, id<MTL4CommandQueue> queue) {
  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGui::GetIO().IniFilename = nullptr;
  // The app decides when the system cursor is visible.
  ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
  ImGui::StyleColorsDark();
  if (!ImGui_ImplSDL3_InitForMetal(window)) {
    ImGui::DestroyContext();
    throw RuntimeError("Could not initialize the SDL3 inspector");
  }
  if (!ImGui_ImplMetal4_Init(device, queue, static_cast<i32>(maxFramesInFlight))) {
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    throw RuntimeError("Could not initialize the Metal 4 inspector");
  }
}

Inspector::~Inspector() {
  ImGui_ImplMetal4_Shutdown();
  ImGui_ImplSDL3_Shutdown();
  ImGui::DestroyContext();
}

void Inspector::processEvent(const SDL_Event& event) {
  ImGui_ImplSDL3_ProcessEvent(&event);
}

void Inspector::toggle() {
  visible_ = !visible_;
  if (!visible_) paused_ = false;
}

bool Inspector::captureKeyboard() const {
  return visible_ && ImGui::GetIO().WantCaptureKeyboard;
}

bool Inspector::captureMouse() const {
  return visible_ && ImGui::GetIO().WantCaptureMouse;
}

void Inspector::render(MTL4RenderPassDescriptor* pass, id<MTL4CommandBuffer> commands,
                       id<MTL4RenderCommandEncoder> encoder, MTLViewport viewport, glm::vec2 viewSize,
                       const Room& room, const RoomSession* walk, usize slot) {
  ImGui_ImplMetal4_NewFrame(pass, static_cast<i32>(slot));
  ImGui_ImplSDL3_NewFrame();
  ImGui::NewFrame();
  if (!walk) paused_ = false;
  if (visible_ && walk) {
    const auto& player = *walk;
    ImGui::SetNextWindowPos(ImVec2(ImGui::GetIO().DisplaySize.x - 375, 12), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(360, 650), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Metro inspector", &visible_)) {
      const auto position = player.position();
      ImGui::Text("Player %.1f, %.1f", static_cast<f64>(position.x), static_cast<f64>(position.y));
      const auto inventory = player.inventory();
      if (inventory.briefcase) ImGui::Text("Carrying briefcase   Reload %d", player.reload());
      else ImGui::Text("%s  Ammo %d  Reload %d", weaponName(inventory.weapon), inventory.ammo, player.reload());
      if (player.executing()) ImGui::TextUnformatted("Executing");
      else if (player.attacking()) ImGui::TextUnformatted("Attacking");
      ImGui::Checkbox("Pause simulation", &paused_);
      ImGui::SameLine();
      ImGui::BeginDisabled(!paused_);
      if (ImGui::Button("Step")) request_.step = true;
      ImGui::EndDisabled();
      if (ImGui::Button("Reset room")) request_.reset = true;
      ImGui::Checkbox("Invulnerable", &invulnerable_);
      ImGui::SameLine();
      ImGui::Checkbox("Show paths", &showPaths_);
      ImGui::SameLine();
      ImGui::Checkbox("Show collisions", &showCollisions_);
      if (player.dead()) ImGui::TextColored(ImVec4(1, 0.4F, 0.3F, 1), "Player killed. R to retry.");

      const auto alley = findScene<AlleyScene>(player.state().scenes);
      if (!room.stairs.empty() || alley) {
        if (ImGui::Button("Score preview")) request_.runTrial = RunTrial::Score;
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Count up to 13,808 points and inspect grade C-.");
        ImGui::SameLine();
        if (ImGui::Button("Unlock preview")) request_.runTrial = RunTrial::Unlock;
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Replay results with 45,000 prior points. Reveal Rasmus and Samurai Sword.");
        if (ImGui::Button("Recording preview")) request_.runTrial = RunTrial::Recording;
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Match the score and details from 0:45 to 1:05 in the reference recording.");
      }
      if (chapterOf(room.id) == Chapter::Showdown) {
        constexpr std::array trials{std::pair{"Bodyguard", RunTrial::Bodyguard}, std::pair{"Last boss", RunTrial::LastBoss}, std::pair{"Old man", RunTrial::OldMan}};
        for (const auto& [label, trial] : trials) {
          if (ImGui::Button(label)) request_.runTrial = trial;
          if (trial != trials.back().second) ImGui::SameLine();
        }
      }
      const bool entrance = room.id == RoomId::StationEntrance;
      if (!room.stairs.empty()) {
        ImGui::SeparatorText("Stairs");
        ImGui::Text("%s   Enemies remaining %zu", player.stairsOpen() ? "Open" : "Blocked", player.remainingEnemies());
        if (entrance) {
          if (ImGui::Button("Clear and return")) {
            request_.runTrial = RunTrial::Stairs;
            paused_ = true;
            invulnerable_ = false;
          }
          if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Close the inspector. Hold W until blocked. Aim right and strike, then use W and S to return.");
          }
        }
      }
      if (!room.stairs.empty()) {
        if (const auto& item = player.state().briefcase) {
          ImGui::Text("Briefcase on floor (%.0f, %.0f)", static_cast<f64>(item->position.x),
                      static_cast<f64>(item->position.y));
        }
        if ((room.id == RoomId::StationEntrance || room.id == RoomId::StationDownstairs) && ImGui::Button("Briefcase pickup")) {
          request_.runTrial = RunTrial::Briefcase;
          paused_ = true;
          invulnerable_ = false;
        }
        if (ImGui::IsItemHovered()) {
          ImGui::SetTooltip("Close the inspector. Aim down and strike. Touch the case, press RMB, then walk S up the stairs.");
        }
      }
      if (const auto subway = findScene<SubwayScene>(player.state().scenes)) {
        ImGui::SeparatorText("Subway");
        if (ImGui::Button("Train ambush")) {
          request_.runTrial = RunTrial::Train;
          paused_ = true;
          invulnerable_ = true;
        }
        if (const auto& train = subway->train) {
          ImGui::Text("Step %d   Door frame %zu", train->ticks, train->doorFrame());
          if (train->controlsLocked()) ImGui::TextUnformatted("Controls paused for arrival");
          else if (train->cleared) ImGui::TextUnformatted("Wave cleared");
        }
      }
      if (room.car && !room.car->destination.empty()) {
        ImGui::SeparatorText("Car");
        if (ImGui::Button(alley ? "Alley departure" : "Car departure")) {
          if (alley) request_.runTrial = RunTrial::AlleyDeparture;
          else request_.runTrial = RunTrial::Car;
          paused_ = true;
          invulnerable_ = false;
        }
        if (ImGui::IsItemHovered()) {
          ImGui::SetTooltip("%s", alley ? "Close the inspector and walk north into the car." :
                                         "Close the inspector and walk south into the car.");
        }
        if (player.car().phase == CarPhase::Boarding) ImGui::TextUnformatted("Boarding");
        else if (player.car().phase == CarPhase::Departing) ImGui::TextUnformatted("Departing");
        else if (player.carReady()) ImGui::TextUnformatted("Ready to board");
        else ImGui::TextUnformatted(alley ? "Locked until the hobo is defeated" : "Locked until the wave is cleared");
      }
      if (alley) {
        ImGui::SeparatorText("Alley");
        if (ImGui::Button("Dumpster ambush")) {
          request_.runTrial = RunTrial::Alley;
          paused_ = true;
          invulnerable_ = false;
        }
        if (ImGui::IsItemHovered()) {
          ImGui::SetTooltip("Close the inspector. Aim up and click. Go south, then west around the building.");
        }
        if (alley->encounter && alley->encounter->depositing()) ImGui::TextUnformatted("Depositing briefcase");
        else if (player.missionDone()) ImGui::TextUnformatted("Alley cleared");
        else if (alley->encounter) ImGui::TextUnformatted("Defeat the hobo");
      }
      if (entrance || room.id == RoomId::StationDownstairs) {
        ImGui::SeparatorText("AI trials");
        if (ImGui::Button("Wall chase")) {
          request_.aiTrial = AiTrial::WallChase;
          paused_ = true;
          invulnerable_ = false;
        }
        if (entrance) {
          ImGui::SameLine();
          if (ImGui::Button("Melee attack")) {
            request_.aiTrial = AiTrial::MeleeAttack;
            paused_ = true;
            invulnerable_ = false;
          }
          ImGui::SameLine();
          if (ImGui::Button("Return to post")) {
            request_.aiTrial = AiTrial::ReturnToPost;
            paused_ = true;
            invulnerable_ = false;
          }
        } else {
          ImGui::SameLine();
          if (ImGui::Button("Lost target")) {
            request_.aiTrial = AiTrial::LostTarget;
            paused_ = true;
            invulnerable_ = false;
          }
        }
      }

      if (entrance) {
        ImGui::SeparatorText("Player combat trials");
        constexpr std::array choices{WeaponKind::None, WeaponKind::Club, WeaponKind::Pipe, WeaponKind::Bat, WeaponKind::Knife};
        ImGui::Combo("Weapon", &trialWeapon_, "Fists\0Club\0Pipe\0Bat\0Knife\0");
        const auto trial = [&](const char* name, CombatTrial type) {
          if (ImGui::Button(name)) {
            request_.combatTrial = std::pair(type, choices[static_cast<usize>(trialWeapon_)]);
            paused_ = true;
            invulnerable_ = false;
          }
        };
        trial("Strike", CombatTrial::Strike);
        ImGui::SameLine();
        trial("Execution", CombatTrial::Execution);
        ImGui::SameLine();
        trial("Pickup", CombatTrial::Pickup);
        ImGui::SameLine();
        trial("Throw", CombatTrial::Throw);
        ImGui::TextWrapped("Tab to resume. Aim right. LMB attack, Space execute, RMB pick up/throw, hold RMB to drop.");
      }
      ImGui::SeparatorText("Doors");
      for (usize index = 0; index < room.doors.size(); ++index) {
        const auto& door = room.doors[index];
        const auto& state = player.doors()[index];
        ImGui::PushID(static_cast<i32>(index));
        ImGui::Text("%c door (%.0f, %.0f)%s", door.horizontal ? 'H' : 'V',
                    static_cast<f64>(door.draw.position.x), static_cast<f64>(door.draw.position.y),
                    door.solid ? " locked" : "");
        ImGui::Text("Angle %.1f  Speed %.2f  Swinger %s", static_cast<f64>(state.angle),
                    static_cast<f64>(state.swingSpeed), swingerName(state.swinger));
        if (!door.solid && !room.enemies.empty()) {
          if (ImGui::Button("Enemy opens")) {
            request_.doorTrial = std::pair(index, DoorTrial::EnemyPush);
            paused_ = true;
            invulnerable_ = false;
          }
          ImGui::SameLine();
          if (ImGui::Button(door.horizontal ? "Player slam (W)" : "Player slam (D)")) {
            request_.doorTrial = std::pair(index, DoorTrial::PlayerSlam);
            paused_ = true;
            invulnerable_ = false;
          }
        }
        ImGui::PopID();
      }
      ImGui::SeparatorText("Enemies");
      for (const auto& enemy : player.state().enemies) {
        if (!enemy.active) continue;
        ImGui::Text("%s (%.0f, %.0f)", enemyName(enemy.kind),
                    static_cast<f64>(enemy.position.x), static_cast<f64>(enemy.position.y));
        if (enemy.corpse) ImGui::TextUnformatted("Dead");
        else if (enemy.executing) ImGui::TextUnformatted("Being executed");
        else if (enemy.knockedOut) {
          if (enemy.recovery > 0) ImGui::Text("Knocked out  Recovery %.0f", static_cast<f64>(enemy.recovery));
          else ImGui::TextUnformatted("Getting up");
        } else {
          ImGui::Text("%s  %s  Speed %.1f", modeName(enemy.mode),
                      weaponName(enemy.weapon), static_cast<f64>(enemy.speed));
          if (enemy.attacking) ImGui::Text("Attack frame %.1f / reload %d", static_cast<f64>(enemy.frame), enemy.attackReload);
          if (!enemy.path.empty()) ImGui::Text("Path %zu/%zu", enemy.waypoint, enemy.path.size());
        }
      }
      ImGui::SeparatorText("Dropped weapons");
      for (const auto& weapon : player.state().weapons) {
        ImGui::Text("%s (%.0f, %.0f)  %s", weaponName(weapon.kind),
                    static_cast<f64>(weapon.position.x), static_cast<f64>(weapon.position.y),
                    weapon.speed > 0 ? "Moving" : "On floor");
      }
    }
    ImGui::End();
    if (showPaths_ || showCollisions_) {
      const WorldOverlay overlay(player, viewport, viewSize);
      if (overlay.ready() && showCollisions_) drawCollisions(player, overlay);
      if (overlay.ready() && showPaths_) drawPaths(player, overlay);
    }
    if (!visible_) paused_ = false;
  }
  ImGui::Render();
  ImGui_ImplMetal4_RenderDrawData(ImGui::GetDrawData(), commands, encoder);
}

}
