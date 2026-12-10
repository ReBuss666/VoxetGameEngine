#include "../../include/Entities/Target.h"
#include <algorithm>
#include <cmath>

Target::Target(int id, sf::Vector2f startPos, sf::Vector2f endPos,
               float centerZ, float moveSpeed, float maxHealth,
               float halfHeightZ)
    : id_(id), startPos_(startPos), endPos_(endPos), position_(startPos),
      centerZ_(centerZ), halfHeightZ_(halfHeightZ),
      halfWidthXY_(halfHeightZ * 40.0f), moveSpeed_(moveSpeed),
      maxHealth_(maxHealth), health_(maxHealth), alive_(true) {
  sf::Vector2f delta = endPos_ - startPos_;
  pathLength_ = std::sqrt(delta.x * delta.x + delta.y * delta.y);
}

void Target::update(float deltaTime) {
  if (hitFlashTimer_ > 0.0f) {
    hitFlashTimer_ = std::max(0.0f, hitFlashTimer_ - deltaTime);
  }

  if (!alive_) {
    respawnTimer_ -= deltaTime;
    if (respawnTimer_ <= 0.0f) {
      reset();
    }
    return;
  }

  if (moveSpeed_ > 0.001f && pathLength_ > 0.01f) {
    float step = (moveSpeed_ / pathLength_) * deltaTime * static_cast<float>(moveDir_);
    moveProgress_ += step;
    if (moveProgress_ >= 1.0f) {
      moveProgress_ = 1.0f - (moveProgress_ - 1.0f);
      moveDir_ = -1;
    } else if (moveProgress_ <= 0.0f) {
      moveProgress_ = -moveProgress_;
      moveDir_ = 1;
    }
    moveProgress_ = std::clamp(moveProgress_, 0.0f, 1.0f);
    position_ = startPos_ + (endPos_ - startPos_) * moveProgress_;
  }
}

void Target::reset() {
  health_ = maxHealth_;
  alive_ = true;
  respawnTimer_ = 0.0f;
  hitFlashTimer_ = 0.0f;
  hitMarks_.clear();
}

int Target::calculateRingFromNormalizedRadius(float r) {
  if (r < 0.0f || r > 1.0f)
    return 0;
  if (r <= 0.105f)
    return 10;
  if (r <= 0.251f)
    return 9;
  if (r <= 0.405f)
    return 8;
  if (r <= 0.595f)
    return 7;
  if (r <= 0.817f)
    return 6;
  return 5;
}

int Target::calculateDamageFromRing(int ring) {
  if (ring < 5 || ring > 10)
    return 0;
  return static_cast<int>(
      std::round(22.0f + static_cast<float>(ring - 5) * (91.0f - 22.0f) / 5.0f));
}

TargetHitResult Target::testRayHit(sf::Vector2f rayOrigin, float playerAngle,
                                   float playerEyeZ, float raySlopeZ,
                                   float maxDist) const {
  TargetHitResult result;
  if (!alive_)
    return result;

  sf::Vector2f forward(std::cos(playerAngle), std::sin(playerAngle));
  sf::Vector2f right(-std::sin(playerAngle), std::cos(playerAngle));

  sf::Vector2f rel = position_ - rayOrigin;
  float perpDist = rel.x * forward.x + rel.y * forward.y;

  if (perpDist <= 0.1f || perpDist >= maxDist)
    return result;

  float lateral = rel.x * right.x + rel.y * right.y;
  float u = 0.5f + (-lateral) / (2.0f * halfWidthXY_);

  float hitZ = playerEyeZ + raySlopeZ * perpDist;
  float v = ((centerZ_ + halfHeightZ_) - hitZ) / (2.0f * halfHeightZ_);

  if (u < 0.0f || u > 1.0f || v < 0.0f || v > 1.0f)
    return result;

  float du = (u - 0.5f) * 2.0f;
  float dv = (v - 0.5f) * 2.0f;
  float r = std::sqrt(du * du + dv * dv);

  int ring = calculateRingFromNormalizedRadius(r);
  if (ring == 0)
    return result;

  result.hit = true;
  result.ring = ring;
  result.damage = calculateDamageFromRing(ring);
  result.u = u;
  result.v = v;
  result.radiusNorm = r;
  result.distance = perpDist;
  result.remainingHealth = health_;
  return result;
}

TargetHitResult Target::applyHit(const TargetHitResult &hitResult) {
  TargetHitResult applied = hitResult;
  if (!alive_ || !hitResult.hit)
    return applied;

  health_ -= static_cast<float>(hitResult.damage);
  hitFlashTimer_ = 0.14f;

  if (hitMarks_.size() >= 24) {
    hitMarks_.erase(hitMarks_.begin());
  }
  hitMarks_.push_back({hitResult.u, hitResult.v});

  if (health_ <= 0.0f) {
    health_ = 0.0f;
    alive_ = false;
    respawnTimer_ = respawnDelay_;
    applied.destroyed = true;
  }

  applied.remainingHealth = health_;
  return applied;
}
