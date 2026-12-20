#include "HospitalLoader.hpp"

#include "scene/Hospital.hpp"

#include <string_view>
#include <utility>

namespace oh::gmx {

HospitalArt& HospitalLoader::hospital(const RoomDraft& draft) {
  if (hospital_) return *hospital_;
  auto& resources = draft.resources;
  // Every room of the hospital has a patient with a headache.
  draft.room.dizzy = true;
  const auto& patient = resources.object("objPlayerHospital");
  const auto& doctor = resources.object("objDoctorPatrol");
  const auto& police = resources.object("objPoliceRead");
  const auto self = [&](std::string_view sprite) { return resources.animation(sprite, patient.depth); };
  hospital_ = std::make_shared<HospitalArt>();
  auto& art = *hospital_;
  art.walk = self(patient.sprite);
  art.legs = self("sprLegsLimp");
  art.headache = self("sprPHospitalHeadache");
  art.unlock = self("sprPKeyLockOpen");
  art.staffMask = resources.sprite(doctor.mask).mask;
  art.doctorWalk = resources.animation(doctor.sprite, doctor.depth);
  art.doctorLegs = resources.animation("sprELegs", doctor.depth);
  art.doctorPoint = resources.animation("sprDoctorPoint", doctor.depth);
  art.policeRead = resources.animation(police.sprite, police.depth);
  art.policePoint = resources.animation("sprPolicePoint", police.depth);
  art.noise = resources.animation("sprNoise", 0);
  art.arrow = resources.animation("sprArrow", patient.depth).front();
  return art;
}

bool HospitalLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  auto& room = draft.room;
  auto& resources = draft.resources;
  if (!inHospital(room.id)) return false;
  if (instance.name == "objPlayerHospital" || instance.name == "objHospitalTalk") {
    // The camera stands where nobody plays.
    const auto& patient = resources.object("objPlayerHospital");
    room.spawn = instance.draw.position;
    room.body = resources.animation(patient.sprite, patient.depth);
    room.playerMask = resources.sprite(patient.mask).mask;
    return true;
  }
  auto& draw = instance.draw;
  const auto placed = [&](std::string_view sprite, i32 depth) {
    auto frames = resources.animation(sprite, depth);
    for (auto& frame : frames) {
      frame.position = draw.position;
      frame.rotation = draw.rotation;
    }
    return frames;
  };
  if (instance.name == "objDoorH" || instance.name == "objDoorV") {
    // The code of the rooms changes the picture of all doors. On the lower floor it gives the upright ones the wrong one.
    instance.sprite = instance.name == "objDoorH" ? "sprHospitalDoorH" : "sprHospitalDoorV";
    instance.mask = instance.sprite;
    return false;
  }
  if (instance.name == "objLockedDoor") {
    hospital(draft).lockedDoor = room.doors.size();
    return false;
  }
  if (instance.name == "objDoctorPatrol" || instance.name == "objPoliceRead") {
    hospital(draft).staff.push_back({draw.position, instance.placement.direction().value_or(0), instance.name == "objPoliceRead"});
    return true;
  }
  if (instance.name == "objKeycard") {
    auto card = placed(instance.sprite, draw.depth).front();
    // It lies in another direction every time. A fixed one looks the same on every visit.
    card.rotation = 20;
    const auto bounds = placedMask(resources.sprite(instance.sprite).mask, card);
    hospital(draft).keycard = Keycard{std::move(card), bounds};
    return true;
  }
  if (instance.name == "objDoctorTalk" || instance.name == "objPoliceTalk") {
    auto& talk = hospital(draft).talk;
    if (!talk) talk.emplace();
    (instance.name == "objDoctorTalk" ? talk->doctor : talk->police) = placed(instance.sprite, draw.depth);
    return true;
  }
  if (instance.name == "objHospitalEntranceDoors") {
    const auto bounds = draft.maskBounds(instance);
    hospital(draft).exit = SlidingDoors{placed(instance.sprite, draw.depth), {bounds.left, draw.position.y, bounds.right, draw.position.y + 64}};
    room.obstacles.push_back(hospital(draft).exit->bounds);
    return true;
  }
  if (instance.name == "objWindowOpen") {
    // This one has been open for a while.
    draw.color = 0x66ffffff;
    return false;
  }
  // The only window that the patient can open.
  if (room.id == RoomId::HospitalEntrance || instance.name != "objWindowV" || draw.position != glm::vec2(32, 352)) return false;
  const auto depth = resources.object("objPWalkWindow").depth;
  auto touch = draft.maskBounds(instance);
  room.obstacles.push_back(touch);
  touch.left += 16;
  touch.right += 16;
  hospital(draft).window = WardWindow{touch, placed(instance.sprite, draw.depth).front(), placed("sprWindowSill", draw.depth).front(),
                                 placed("sprWindowOpen", resources.object("objWindowOpen").depth), resources.animation("sprArrow", draw.depth).front(),
                                 draw.position + glm::vec2(16, 16), resources.animation("sprPExitWindow", depth), resources.animation("sprPWalkWindow", depth),
                                 resources.animation("sprEnterWindow", depth)};
  return true;
}

std::shared_ptr<const SceneArt> HospitalLoader::finish(const RoomDraft&) { return std::move(hospital_); }

}
