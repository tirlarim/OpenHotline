#include "Home.hpp"
#include "DateTitle.hpp"
#include "Palette.hpp"
#include "Player.hpp"
#include "PlayerMovement.hpp"
#include "Talk.hpp"
#include "Texts.hpp"
#include "errors/RuntimeError.hpp"
#include <glm/geometric.hpp>
#include <cmath>
#include <string>

namespace oh {
namespace {

constexpr f32 corpseSight = 80;

const std::vector<std::string>& phoneMessage(RoomId home) {
  switch (home) {
    case RoomId::SecondHome: return texts().speeches->phone_babysitter;
    case RoomId::ThirdHome: return texts().speeches->phone_clinic;
    case RoomId::FourthHome: return texts().speeches->phone_date;
    case RoomId::FifthHome: return texts().speeches->phone_outage;
    case RoomId::SixthHome: return texts().speeches->phone_vermin;
    case RoomId::SeventhHome: return texts().speeches->phone_hotel;
    case RoomId::EighthHome: return texts().speeches->phone_flood;
    case RoomId::NinthHome: return texts().speeches->phone_club;
    case RoomId::TenthHome: return texts().speeches->phone_open_house;
    case RoomId::EleventhHome: return texts().speeches->phone_sauna;
    case RoomId::TwelfthHome: return texts().speeches->phone_office;
    case RoomId::BikerHome: return texts().speeches->phone_parcel;
    case RoomId::SecondBikerHome: return texts().speeches->phone_jane;
    case RoomId::ThirdBikerHome: return texts().speeches->phone_tombstone;
    case RoomId::Apartment: return texts().speeches->phone_bakery;
    default: throw RuntimeError("The answering machine in {} has no message", roomName(home));
  }
}

Speech noteText(HomeNote note) {
  switch (note) {
    case HomeNote::SixBodies: return {texts().speeches->cutting_six_bodies, Face::Cutting};
    case HomeNote::Monster: return {texts().speeches->cutting_monster, Face::Cutting};
    case HomeNote::Massacre: return {texts().speeches->cutting_massacre, Face::Cutting};
    case HomeNote::Producer: return {texts().speeches->cutting_producer, Face::Cutting};
    case HomeNote::Bomb: return {texts().speeches->cutting_bomb, Face::Cutting};
    case HomeNote::ShootOut: return {texts().speeches->cutting_shoot_out, Face::Cutting};
    case HomeNote::MaskMurders: return {texts().speeches->cutting_mask_murders, Face::Cutting};
    case HomeNote::PoliceFiles: return {texts().speeches->police_files, Face::Files};
    case HomeNote::Newsletter: break;
  }
  return {texts().speeches->newsletter, Face::Form};
}

}

xyz::polymorphic<Scene> HomeArt::start(RoomState&) const {
  auto scene = makeScene<HomeScene>(*this);
  dynamic_cast<HomeScene&>(*scene).home.machineOn = message;
  return scene;
}

Turn HomeScene::step(SceneStage stage, const SceneWorld& world) {
  if (stage == SceneStage::Talks) live(world);
  return Turn::Open;
}

std::optional<PlayerPose> HomeScene::playerPose(const SceneFacts& facts) const {
  const auto& player = facts.player;
  if (!home.onPhone || player.maskSlip) return std::nullopt;
  PlayerPose pose{.parts = {}, .light = player.muzzleLight, .lightDepth = std::nullopt};
  pose.parts.push_back({.sprite = &facts.room.legs[static_cast<usize>(player.stride)], .direction = player.strideDirection});
  pose.parts.push_back({.sprite = &art_->call[std::min(callFrame(home.phoneSteps), art_->call.size() - 1)], .direction = player.facing, .side = player.scaleY});
  return pose;
}

void HomeScene::meetCorpse(const SceneWorld& world) {
  if (!art_->corpse || home.corpseMet || world.talk.talking()) return;
  if (glm::distance(world.player.position, *art_->corpse) >= corpseSight) return;
  home.corpseMet = true;
  world.talk.say(world.player, {texts().speeches->kitchen_corpse, Face::KitchenCorpse});
}

void HomeScene::live(const SceneWorld& world) {
  const auto& input = world.input;
  if (home.onPhone) {
    ++home.phoneSteps;
    if (!world.talk.talking()) {
      home.onPhone = false;
      home.machineOn = false;
    }
  }
  meetCorpse(world);
  if (!input.acts() || world.talk.conversation || world.date.shown()) return;
  const auto& art = *art_;
  // In the source the biker takes the call up to 32 pixels above his telephone, even with his back to it, but not from its
  // other sides. Here he reaches for it like the first player.
  if (home.machineOn && overlaps(reach(world.player, world.room), art.machineBounds)) {
    const bool first = world.room.id == RoomId::Apartment;
    world.talk.say(world.player, {phoneMessage(world.room.id), Face::Phone});
    // Only the first order comes with the mail. Later the message itself opens the car.
    if (!first) world.player.inventory.order = true;
    home.onPhone = true;
    home.phoneSteps = 0;
    world.state.sounds.push_back(Sound::Phone);
    return;
  }
  for (usize index = 0; index < art.papers.size(); ++index) {
    const auto& paper = art.papers[index];
    const bool files = paper.note == HomeNote::PoliceFiles;
    // The player stands in the middle of the files.
    if (home.notesRead.test(index) || !overlaps(files ? collisionShape(world.room.playerMask, world.player.position) : reach(world.player, world.room), paper.bounds)) continue;
    home.notesRead.set(index);
    world.talk.say(world.player, noteText(paper.note));
    // Nobody calls any more. The address of the club is in the files.
    if (files) world.player.inventory.order = true;
    return;
  }
  if (art.openBox.empty() || home.package == PackageState::Empty || !overlaps(reach(world.player, world.room), art.boxBounds)) return;
  if (home.package == PackageState::Closed) {
    home.package = PackageState::Open;
    world.state.sounds.push_back(Sound::Box);
  } else {
    home.package = PackageState::Empty;
    world.player.inventory.order = true;
    world.talk.say(world.player, {texts().speeches->letter_order, Face::Letter});
    world.state.sounds.push_back(Sound::PickUp);
  }
}

void HomeScene::hold(SceneHold& hold, const SceneFacts& facts) const {
  if (facts.talk.conversation) return;
  const auto& art = *art_;
  const auto hand = reach(facts.player, facts.room);
  if (home.machineOn && overlaps(hand, art.machineBounds)) {
    hold.picture.use = UseAction::Phone;
    return;
  }
  for (usize index = 0; index < art.papers.size(); ++index) {
    const auto& paper = art.papers[index];
    const bool files = paper.note == HomeNote::PoliceFiles;
    if (!home.notesRead.test(index) && overlaps(files ? collisionShape(facts.room.playerMask, facts.player.position) : hand, paper.bounds)) {
      hold.picture.use = UseAction::Take;
      return;
    }
  }
  if (!art.openBox.empty() && home.package != PackageState::Empty && overlaps(hand, art.boxBounds)) {
    hold.picture.use = home.package == PackageState::Closed ? UseAction::Open : UseAction::Take;
  }
}

void HomeScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const {
  const auto& art = *art_;
  const auto ticks = static_cast<f32>(facts.state.effects.ticks);
  const auto frame = home.machineOn ? static_cast<usize>(ticks * 0.5F) % art.machine.size() : 0;
  const auto& machine = home.onPhone ? art.machineOff : art.machine[frame];
  if (home.machineOn) {
    constexpr auto size = static_cast<f32>(lightTextureSize);
    draws.push_back({.texture = lightTexture, .position = machine.position, .origin = glm::vec2(size * 0.5F),
                     .scale = glm::vec2(45 / size), .color = gm::pack(gm::darkGray), .depth = machine.depth});
  }
  auto shade = machine;
  shade.position += glm::vec2(1, 1);
  shade.color = 0x80000000;
  draws.push_back(std::move(shade));
  draws.push_back(machine);
  if (home.machineOn && !home.onPhone) drawArrow(draws, machine.position, static_cast<f32>(frame * 2), ticks);
  drawPapers(draws, facts);
  if (!art.openBox.empty()) drawPackage(draws, facts);
}

void HomeScene::drawPapers(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const {
  const auto& art = *art_;
  const auto ticks = static_cast<f32>(facts.state.effects.ticks);
  for (usize index = 0; index < art.papers.size(); ++index) {
    auto sheet = art.papers[index].sheet;
    const bool files = art.papers[index].note == HomeNote::PoliceFiles;
    const bool near = files ? overlaps(collisionShape(facts.room.playerMask, facts.player.position), art.papers[index].bounds) : glm::distance(facts.player.position, sheet.position) < 24;
    if (files && !near && !home.notesRead.test(index)) {
      auto sign = art.arrow.front();
      sign.position = sheet.position + glm::vec2(9 + 3 * gm::cosine(ticks * 4), 0);
      sign.rotation = -90;
      draws.push_back(std::move(sign));
    }
    if (!home.notesRead.test(index) && near) {
      auto below = sheet;
      below.color = 0x80000000;
      draws.push_back(std::move(below));
      sheet.position.y -= std::abs(1.5F * gm::cosine(ticks * 4));
    }
    draws.push_back(std::move(sheet));
  }
}

void HomeScene::drawPackage(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const {
  const auto& art = *art_;
  const auto ticks = static_cast<f32>(facts.state.effects.ticks);
  // The closed box floats over its shadow after the message has been heard.
  const bool closed = home.package == PackageState::Closed;
  const auto& box = closed ? art.box : art.openBox.at(home.package == PackageState::Open ? 1 : 0);
  if (closed && !home.machineOn) {
    appendTreasure(draws, box, ticks * 4);
    drawArrow(draws, box.position, ticks, ticks);
    return;
  }
  auto shadow = box;
  if (home.package == PackageState::Empty) shadow.position += glm::vec2(1, 1);
  shadow.color = 0x80000000;
  draws.push_back(std::move(shadow));
  auto pose = box;
  if (home.package != PackageState::Empty) pose.position += glm::vec2(-1);
  draws.push_back(std::move(pose));
  if (!home.machineOn && home.package != PackageState::Empty) drawArrow(draws, box.position, ticks, ticks);
}

void HomeScene::drawArrow(std::vector<SpriteDraw>& draws, glm::vec2 position, f32 frame, f32 ticks) const {
  auto sign = art_->arrow[static_cast<usize>(frame) % art_->arrow.size()];
  sign.position = position + glm::vec2(0, 3 * gm::cosine(ticks * 6) - 16);
  draws.push_back(std::move(sign));
}

}
