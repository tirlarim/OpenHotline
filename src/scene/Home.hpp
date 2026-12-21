#pragma once
#include "Collision.hpp"
#include "GmxScene.hpp"
#include "Scene.hpp"
#include <types/types.h>
#include <glm/vec2.hpp>
#include <bitset>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace oh {

enum class PackageState : u8 { Closed, Open, Empty };

// What the player can read at home: the newsletter of the second day, newspaper cuttings of the later ones, and at last the files of the police.
enum class HomeNote : u8 { Newsletter, SixBodies, Monster, Massacre, Producer, Bomb, MaskMurders, ShootOut, PoliceFiles };

struct PaperSheet {
  HomeNote note;
  SpriteDraw sheet;
  CollisionBox bounds;
};

// The answering machine, and the mail of the day: a package with a mask, or papers that lie around.
struct HomeArt final : SceneArt {
  std::vector<SpriteDraw> machine;
  SpriteDraw machineOff;
  CollisionBox machineBounds;
  SpriteDraw box;
  std::vector<SpriteDraw> openBox;
  CollisionBox boxBounds;
  std::vector<SpriteDraw> arrow;
  std::vector<PaperSheet> papers;
  // The player holds the phone.
  std::vector<SpriteDraw> call;
  // Somebody has called. Later the player knows himself where to go.
  bool message = true;
  // objFatCorpseEat sits in the kitchen. He is one of the dead who talk to the player in the last chapters.
  std::optional<glm::vec2> corpse;

  xyz::polymorphic<Scene> start(RoomState& state) const override;
};

struct HomeState {
  // The new message, the call that is heard now, and the package.
  bool machineOn = true;
  bool onPhone = false;
  i32 phoneSteps = 0;
  PackageState package = PackageState::Closed;
  // By the order of the notes in the room.
  std::bitset<4> notesRead;
  // The dead man of this room has said what he thinks of the player.
  bool corpseMet = false;
};

class HomeScene final : public Scene {
public:
  explicit HomeScene(std::shared_ptr<const HomeArt> pictures) : art_(std::move(pictures)) {}

  HomeState home;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void hold(SceneHold& hold, const SceneFacts& facts) const override;
  void draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const override;
  std::optional<PlayerPose> playerPose(const SceneFacts& facts) const override;

  const HomeArt& art() const { return *art_; }

private:
  void live(const SceneWorld& world);
  void meetCorpse(const SceneWorld& world);
  void drawPapers(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const;
  void drawPackage(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const;
  // An arrow over something that the player has to use.
  void drawArrow(std::vector<SpriteDraw>& draws, glm::vec2 position, f32 frame, f32 ticks) const;

  std::shared_ptr<const HomeArt> art_;
};

}
