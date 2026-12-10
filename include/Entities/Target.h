#pragma once
#include <SFML/Graphics.hpp>
#include <vector>

struct TargetHitResult {
  bool hit = false;
  int ring = 0;            // 5..10 (0 if miss)
  int damage = 0;          // 22..91
  float u = 0.0f;          // [0, 1] left to right
  float v = 0.0f;          // [0, 1] top to bottom
  float radiusNorm = 0.0f; // 0 at center, 1 at outer edge
  float distance = 0.0f;   // perpendicular distance from player
  bool destroyed = false;
  float remainingHealth = 0.0f;
};

struct TargetHitMark {
  float u = 0.5f;
  float v = 0.5f;
};

class Target {
public:
  Target(int id, sf::Vector2f startPos, sf::Vector2f endPos,
         float centerZ = 1.0f, float moveSpeed = 0.0f,
         float maxHealth = 100.0f, float halfHeightZ = 0.55f);

  void update(float deltaTime);
  void reset();

  static int calculateRingFromNormalizedRadius(float r);
  static int calculateDamageFromRing(int ring);

  TargetHitResult testRayHit(sf::Vector2f rayOrigin, float playerAngle,
                             float playerEyeZ, float raySlopeZ,
                             float maxDist) const;

  TargetHitResult applyHit(const TargetHitResult &hitResult);

  int getId() const { return id_; }
  sf::Vector2f getPosition() const { return position_; }
  sf::Vector2f getStartPos() const { return startPos_; }
  sf::Vector2f getEndPos() const { return endPos_; }
  float getCenterZ() const { return centerZ_; }
  float getHalfWidthXY() const { return halfWidthXY_; }
  float getHalfHeightZ() const { return halfHeightZ_; }
  float getHealth() const { return health_; }
  float getMaxHealth() const { return maxHealth_; }
  bool isAlive() const { return alive_; }
  bool isMoving() const { return moveSpeed_ > 0.001f && pathLength_ > 0.01f; }
  float getHitFlashTimer() const { return hitFlashTimer_; }
  float getMoveSpeed() const { return moveSpeed_; }
  const std::vector<TargetHitMark> &getHitMarks() const { return hitMarks_; }

private:
  int id_;
  sf::Vector2f startPos_;
  sf::Vector2f endPos_;
  sf::Vector2f position_;
  float pathLength_ = 0.0f;

  float centerZ_ = 1.0f;
  float halfHeightZ_ = 0.55f;
  float halfWidthXY_ = 22.0f; // halfHeightZ_ * 40.0f -> 1:1 circle on 480x300

  float moveSpeed_ = 0.0f;
  float moveProgress_ = 0.0f;
  int moveDir_ = 1;

  float maxHealth_ = 100.0f;
  float health_ = 100.0f;
  bool alive_ = true;
  float respawnTimer_ = 0.0f;
  float respawnDelay_ = 2.5f;
  float hitFlashTimer_ = 0.0f;

  std::vector<TargetHitMark> hitMarks_;
};
