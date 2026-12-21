#include "CollisionWorld.hpp"
#include <box2d/box2d.h>
#include <algorithm>
#include <array>
#include <bit>
#include <vector>

namespace oh {

struct CollisionWorld::World {
  b2WorldId id{};
  std::vector<CollisionBox> obstacles;
  std::vector<std::optional<CollisionShape>> turned;

  // What the exact tests compare with a shape.
  CollisionShape shapeOf(usize obstacle) const { return turned[obstacle] ? *turned[obstacle] : collisionShape(obstacles[obstacle]); }

  World() {
    auto definition = b2DefaultWorldDef();
    definition.gravity = {0, 0};
    // The world never steps, so nothing sleeps, wakes or touches.
    definition.enableSleep = false;
    definition.enableContinuous = false;
    id = b2CreateWorld(&definition);
  }
  ~World() { b2DestroyWorld(id); }
  World(const World&) = delete;
  World& operator=(const World&) = delete;
};

namespace {

// The index of an obstacle is the user data of its shape, one higher, so no shape has a null pointer.
void* tag(usize obstacle) { return std::bit_cast<void*>(obstacle + 1); }
usize obstacleOf(b2ShapeId shape) { return std::bit_cast<usize>(b2Shape_GetUserData(shape)) - 1; }

// The shape with rounded corners that reach the margin further.
b2ShapeProxy proxyOf(const CollisionShape& shape) {
  std::array<b2Vec2, 4> corners{};
  const std::array<glm::vec2, 4> signs{{{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}};
  for (usize index = 0; index < corners.size(); ++index) {
    const auto corner = shape.center + shape.axes * (shape.halfSize * signs[index]);
    corners[index] = {corner.x, corner.y};
  }
  return b2MakeProxy(corners.data(), static_cast<i32>(corners.size()), CollisionWorld::margin);
}

}

struct CollisionWorld::Overlap {
  const std::function<bool(usize)>* visit;
  const CollisionShape* shape;
  const World* world;
};

namespace {

bool overlapFound(b2ShapeId shape, void* context) {
  const auto& overlap = *static_cast<const CollisionWorld::Overlap*>(context);
  const auto obstacle = obstacleOf(shape);
  const auto& world = *overlap.world;
  const bool touches = world.turned[obstacle] ? overlaps(*overlap.shape, *world.turned[obstacle]) : overlaps(*overlap.shape, world.obstacles[obstacle]);
  return !touches || (*overlap.visit)(obstacle);
}

}

struct CollisionWorld::BoxOverlap {
  const std::function<bool(usize)>* counts;
  const CollisionBox* box;
  const World* world;
  bool found = false;
};

namespace {

bool boxOverlapFound(b2ShapeId shape, void* context) {
  auto& overlap = *static_cast<CollisionWorld::BoxOverlap*>(context);
  const auto obstacle = obstacleOf(shape);
  const auto& box = *overlap.box;
  const auto& world = *overlap.world;
  const auto& other = world.obstacles[obstacle];
  if (box.left >= other.right || box.right <= other.left || box.top >= other.bottom || box.bottom <= other.top) return true;
  if (world.turned[obstacle] && !overlaps(collisionShape(box), *world.turned[obstacle])) return true;
  overlap.found = (*overlap.counts)(obstacle);
  return !overlap.found;
}

f32 pathHit(b2ShapeId shape, b2Pos, b2Vec2, f32, void* context) {
  (*static_cast<const std::function<void(usize)>*>(context))(obstacleOf(shape));
  // 1 lets the cast go on to the end, so it finds every obstacle on the way.
  return 1;
}

}

CollisionWorld::CollisionWorld(std::span<const CollisionBox> obstacles, std::span<const std::optional<CollisionShape>> turned) {
  auto world = std::make_shared<World>();
  auto body = b2DefaultBodyDef();
  body.type = b2_staticBody;
  const auto ground = b2CreateBody(world->id, &body);
  world->obstacles.assign(obstacles.begin(), obstacles.end());
  world->turned.assign(turned.begin(), turned.end());
  world->turned.resize(obstacles.size());
  for (usize index = 0; index < obstacles.size(); ++index) {
    const auto placed = world->shapeOf(index);
    // The first axis of the shape is where its own x axis points in the room.
    const auto polygon = b2MakeOffsetBox(placed.halfSize.x, placed.halfSize.y, {placed.center.x, placed.center.y}, {placed.axes[0].x, placed.axes[0].y});
    auto shape = b2DefaultShapeDef();
    shape.userData = tag(index);
    shape.enableSensorEvents = false;
    b2CreatePolygonShape(ground, &shape, &polygon);
  }
  world_ = std::move(world);
}

void CollisionWorld::overlapping(const CollisionShape& shape, const std::function<bool(usize obstacle)>& visit) const {
  if (!world_) return;
  const auto proxy = proxyOf(shape);
  Overlap context{&visit, &shape, world_.get()};
  b2World_OverlapShape(world_->id, b2Pos_zero, &proxy, b2DefaultQueryFilter(), overlapFound, &context);
}

bool CollisionWorld::overlapsAny(const CollisionShape& shape, const std::function<bool(usize obstacle)>& counts) const {
  bool found = false;
  overlapping(shape, [&](usize obstacle) {
    found = counts(obstacle);
    return !found;
  });
  return found;
}

bool CollisionWorld::overlapsAny(const CollisionBox& box, const std::function<bool(usize obstacle)>& counts) const {
  if (!world_) return false;
  const b2AABB area{{box.left - margin, box.top - margin}, {box.right + margin, box.bottom + margin}};
  BoxOverlap context{&counts, &box, world_.get()};
  b2World_OverlapAABB(world_->id, b2Pos_zero, area, b2DefaultQueryFilter(), boxOverlapFound, &context);
  return context.found;
}

void CollisionWorld::along(const CollisionBox& body, glm::vec2 translation, const std::function<void(usize obstacle)>& visit) const {
  if (!world_ || translation == glm::vec2(0)) return;
  const auto proxy = proxyOf(collisionShape(body));
  auto context = visit;
  b2World_CastShape(world_->id, b2Pos_zero, &proxy, {translation.x, translation.y}, b2DefaultQueryFilter(), pathHit, &context);
}

const CollisionShape* CollisionWorld::turned(usize obstacle) const {
  return world_ && world_->turned[obstacle] ? &*world_->turned[obstacle] : nullptr;
}

}
