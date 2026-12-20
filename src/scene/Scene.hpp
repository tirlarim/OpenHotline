#pragma once

#include "Collision.hpp"
#include "GmxScene.hpp"
#include "PlayerPose.hpp"
#include "SceneHold.hpp"
#include "Sound.hpp"

#include <polymorphic.h>
#include <types/types.h>

#include <glm/vec2.hpp>

#include <concepts>
#include <filesystem>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

// A scene is something that a few rooms have and all others do not: the van, the hospital. It lies in files of its own and
// answers the questions below. Nobody else knows its name.
namespace oh {

class DateTitle;
class Hud;
class MissionScore;
struct Bullet;
struct EnemyHit;
struct Player;
struct PlayerView;
struct PlayerWorld;
struct RiderKnife;
struct Talk;
struct WalkInput;
struct WalkRoom;
struct WalkRoomState;

// Where in the step a scene has its turn.
enum class SceneStage : u8 {
  // After the bullets, the water and the doors.
  Opening,
  // Before the exits of the house close and before anything in the room moves.
  Surroundings,
  // Goes on when the player is dead.
  Fixtures,
  // Before the player loses or gets the control.
  Talks,
  // Before the player walks by himself. A scene can make him walk instead.
  Walk,
  // Before the player fights. Taken: the press belongs to the scene.
  Press,
  // His hands are free, and he can use something. Taken: the press belongs to the scene, so he does not strike.
  Use,
  // After the enemies, also when the player is dead.
  Opponents,
  // Before the view follows the player. Taken: the scene has moved it.
  Camera,
  // After everybody else, also when the player is dead or on his way out.
  Finale,
  // No step at all: the dead player wants to try again. Taken: the story goes on in another way.
  Retry,
  // No step at all: the player has come in from another floor, and the room starts to move with the next step.
  Arrival
};

// Taken: the scene has done everything that was left of the step.
enum class Turn : u8 { Open, Taken };

// What the player does in a step without any keys.
struct ScriptedStep {
  glm::vec2 move{0, 0};
  // How fast his legs move.
  f32 stride = 0;
};

// What a scene can read while somebody asks it.
struct SceneFacts {
  const WalkRoom& room;
  const WalkRoomState& state;
  const Player& player;
  const PlayerView& view;
  const Talk& talk;
};

// What a scene can change in its turn. It must not touch the list of the scenes.
struct SceneWorld {
  const WalkRoom& room;
  WalkRoomState& state;
  Player& player;
  PlayerView& view;
  MissionScore& score;
  Hud& hud;
  Talk& talk;
  DateTitle& date;
  // The elevator that takes the player away.
  std::optional<usize>& ride;
  const WalkInput& input;
  // The first blow that hits the player in this step. He falls when everybody has had his turn.
  std::optional<EnemyHit>& blow;
  std::optional<ScriptedStep>& script;

  // For the rules of the player.
  PlayerWorld players() const;
  SceneFacts facts() const { return {room, state, player, view, talk}; }
};

// How far the player has come with the scenes. Empty answers are left to the rules of the room.
struct Progress {
  enum class Banner : u8 { None, Stage, Chapter, Mission };

  // The mission of the chapter is done, although nothing else has ended it.
  bool missionDone = false;
  // This stage is clear. What happens then.
  std::optional<bool> stageClear;
  std::optional<Banner> banner;
  // The player has reached what the sign at the edge of the view asks for.
  std::optional<bool> objectiveDone;
  std::optional<bool> stairsOpen;
  std::optional<bool> carReady;
  // The player hears everybody to the end before he drives away.
  bool hearsOut = false;
  // He is on his way through a hatch to this room.
  const std::filesystem::path* climbsTo = nullptr;
  bool shutsElevators = false;
  // The player cannot climb away yet.
  bool shutsHatch = false;
  // The police are near. The player hears them on all floors.
  bool siren = false;
  // A metal detector rings in this room.
  bool alarm = false;
  // Somebody has caught the player and sends him back to the last checkpoint as soon as nobody speaks.
  bool sendsBack = false;
  // How much of the picture fades in one step when the story of this room is over.
  std::optional<i32> fadeSpeed;
  // The story is over, and the credits follow.
  bool credits = false;
};

// Obstacles of the room that are gone, and those that have come.
struct RoomShape {
  std::vector<CollisionBox> opened;
  std::vector<CollisionBox> closed;
};

// The state of a scene. Checkpoints and drawing copy it with the state of the room.
class Scene {
public:
  virtual ~Scene() = default;

  virtual Turn step(SceneStage, const SceneWorld&) { return Turn::Open; }
  virtual void hold(SceneHold&, const SceneFacts&) const {}
  // Anybody may ask at any time, also about a room that the player has left.
  virtual void report(Progress&, const WalkRoomState&) const {}
  // WalkRoom::updateGeometry asks for it, so the scene calls that after a change.
  virtual void reshape(RoomShape&) const {}
  virtual void draw(std::vector<SpriteDraw>&, const SceneFacts&) const {}
  // Over the room and below the interface, from the top-left corner of the view.
  virtual void drawOver(std::vector<SpriteDraw>&, const SceneFacts&, glm::vec2 /*viewSize*/) const {}
  // Empty if the scene leaves the player alone. A pose without parts hides him.
  virtual std::optional<PlayerPose> playerPose(const SceneFacts&) const { return std::nullopt; }
  // Moves this state back towards the previous one, which is always of the same type. An amount of 1 changes nothing.
  virtual void blend(const Scene& /*previous*/, f32 /*amount*/) {}
  // The places of everybody that the player can aim at. Whoever is out of the game keeps his place in the list, but it is empty.
  virtual std::vector<std::optional<glm::vec2>> targets() const { return {}; }
  // A bullet of the player touches something at this place. Returns true if it goes no further.
  virtual bool stopBullet(const Bullet&, const CollisionShape&, const WalkRoom&, WalkRoomState&) { return false; }
  // The same for a knife that the biker has thrown.
  virtual bool stopKnife(const RiderKnife&, const SceneWorld&) { return false; }
  virtual std::optional<Music> music(const WalkRoomState&) const { return std::nullopt; }
  // How loud the music of the room is, whoever has chosen the track. The quietest scene counts.
  virtual f32 musicVolume() const { return 1; }
};

using Scenes = std::vector<xyz::polymorphic<Scene>>;

// The pictures and the places of a scene, loaded once with the room.
class SceneArt : public std::enable_shared_from_this<SceneArt> {
public:
  virtual ~SceneArt() = default;
  // The scene keeps these pictures, because its state can outlive the room.
  virtual xyz::polymorphic<Scene> start(WalkRoomState& state) const = 0;
};

// A scene at its beginning. All it needs are its pictures.
template <std::derived_from<Scene> Made, std::derived_from<SceneArt> Art>
xyz::polymorphic<Scene> makeScene(const Art& art) {
  return xyz::polymorphic<Scene>(std::in_place_type<Made>, std::static_pointer_cast<const Art>(art.shared_from_this()));
}

// For the rare places that know which scene they want, such as tests.
template <std::derived_from<Scene> Wanted>
std::optional<Wanted&> findScene(Scenes& scenes) {
  for (auto& scene : scenes) {
    if (auto* const found = dynamic_cast<Wanted*>(&*scene)) return *found;
  }
  return std::nullopt;
}

template <std::derived_from<Scene> Wanted>
std::optional<const Wanted&> findScene(const Scenes& scenes) {
  for (const auto& scene : scenes) {
    if (const auto* const found = dynamic_cast<const Wanted*>(&*scene)) return *found;
  }
  return std::nullopt;
}

// The same for the pictures of a room.
template <std::derived_from<SceneArt> Wanted>
std::optional<const Wanted&> findArt(const std::vector<std::shared_ptr<const SceneArt>>& scenes) {
  for (const auto& scene : scenes) {
    if (const auto* const found = dynamic_cast<const Wanted*>(scene.get())) return *found;
  }
  return std::nullopt;
}

}
