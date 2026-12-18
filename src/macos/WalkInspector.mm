#include "WalkInspector.hpp"

#include <imgui.h>
#include <imgui_impl_metal4.h>
#include <imgui_impl_sdl3.h>

#include <stdexcept>

namespace openhotline {
namespace {

const char* enemyName(EnemyKind kind) {
  switch (kind) {
    case EnemyKind::Pee: return "Idle pee";
    case EnemyKind::Smoke: return "Idle smoke";
    case EnemyKind::Mobile: return "Melee mobile";
    case EnemyKind::Stationary: return "Melee stationary";
    case EnemyKind::Briefcase: return "Briefcase carrier";
    case EnemyKind::Unarmed: return "Unarmed";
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
    case WeaponKind::Club: return "Club";
    case WeaponKind::Pipe: return "Pipe";
    case WeaponKind::Bat: return "Bat";
    case WeaponKind::Knife: return "Knife";
  }
  return "";
}

}

WalkInspector::WalkInspector(SDL_Window* window, id<MTLDevice> device, id<MTL4CommandQueue> queue) {
  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGui::GetIO().IniFilename = nullptr;
  ImGui::StyleColorsDark();
  if (!ImGui_ImplSDL3_InitForMetal(window)) {
    ImGui::DestroyContext();
    throw std::runtime_error("Could not initialize the SDL3 inspector");
  }
  if (!ImGui_ImplMetal4_Init(device, queue, 1)) {
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    throw std::runtime_error("Could not initialize the Metal 4 inspector");
  }
}

WalkInspector::~WalkInspector() {
  ImGui_ImplMetal4_Shutdown();
  ImGui_ImplSDL3_Shutdown();
  ImGui::DestroyContext();
}

void WalkInspector::processEvent(const SDL_Event& event) {
  ImGui_ImplSDL3_ProcessEvent(&event);
}

void WalkInspector::toggle() {
  visible_ = !visible_;
  if (!visible_) paused_ = false;
}

bool WalkInspector::captureKeyboard() const {
  return visible_ && ImGui::GetIO().WantCaptureKeyboard;
}

bool WalkInspector::captureMouse() const {
  return visible_ && ImGui::GetIO().WantCaptureMouse;
}

void WalkInspector::render(MTL4RenderPassDescriptor* pass, id<MTL4CommandBuffer> commands,
                           id<MTL4RenderCommandEncoder> encoder, const WalkRoom& room, const WalkSession& player) {
  ImGui_ImplMetal4_NewFrame(pass, 0);
  ImGui_ImplSDL3_NewFrame();
  ImGui::NewFrame();
  if (visible_) {
    ImGui::SetNextWindowPos(ImVec2(ImGui::GetIO().DisplaySize.x - 375, 12), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(360, 540), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Metro inspector", &visible_)) {
      const auto position = player.position();
      ImGui::Text("Player %.1f, %.1f", static_cast<double>(position.x), static_cast<double>(position.y));
      ImGui::Checkbox("Pause simulation", &paused_);
      ImGui::SameLine();
      ImGui::BeginDisabled(!paused_);
      if (ImGui::Button("Step")) request_.step = true;
      ImGui::EndDisabled();
      if (ImGui::Button("Reset room")) request_.reset = true;

      ImGui::SeparatorText("Doors");
      for (std::size_t index = 0; index < room.doors.size(); ++index) {
        const auto& door = room.doors[index];
        const auto& state = player.doors()[index];
        ImGui::PushID(static_cast<int>(index));
        ImGui::Text("%c door (%.0f, %.0f)%s", door.horizontal ? 'H' : 'V',
                    static_cast<double>(door.draw.position.x), static_cast<double>(door.draw.position.y),
                    door.solid ? " locked" : "");
        ImGui::Text("Angle %.1f  Speed %.2f  Swinger %s", static_cast<double>(state.angle),
                    static_cast<double>(state.swingSpeed), swingerName(state.swinger));
        if (!door.solid && !room.enemies.empty()) {
          if (ImGui::Button("Enemy opens")) {
            request_.trial = std::pair(index, DoorTrial::EnemyPush);
            paused_ = true;
          }
          ImGui::SameLine();
          if (ImGui::Button(door.horizontal ? "Player slam (W)" : "Player slam (D)")) {
            request_.trial = std::pair(index, DoorTrial::PlayerSlam);
            paused_ = true;
          }
        }
        ImGui::PopID();
      }
      ImGui::SeparatorText("Enemies");
      for (const auto& enemy : player.state().enemies) {
        ImGui::Text("%s (%.0f, %.0f)", enemyName(enemy.kind),
                    static_cast<double>(enemy.position.x), static_cast<double>(enemy.position.y));
        if (enemy.knockedOut) {
          if (enemy.recovery > 0) ImGui::Text("Knocked out  Recovery %.0f", static_cast<double>(enemy.recovery));
          else ImGui::TextUnformatted("Getting up");
        } else {
          ImGui::Text("%s  %s  Speed %.1f", enemy.alert ? "Alert" : "Idle",
                      weaponName(enemy.weapon), static_cast<double>(enemy.speed));
        }
      }
      ImGui::SeparatorText("Dropped weapons");
      for (const auto& weapon : player.state().weapons) {
        ImGui::Text("%s (%.0f, %.0f)  %s", weaponName(weapon.kind),
                    static_cast<double>(weapon.position.x), static_cast<double>(weapon.position.y),
                    weapon.speed > 0 ? "Moving" : "On floor");
      }
    }
    ImGui::End();
    if (!visible_) paused_ = false;
  }
  ImGui::Render();
  ImGui_ImplMetal4_RenderDrawData(ImGui::GetDrawData(), commands, encoder);
}

}
