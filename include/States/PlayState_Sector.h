#pragma once
#include "../Core/GameSettings.h"
#include "../Core/GameState.h"
#include "../Core/ResourceManager.h"
#include "../Core/StateManager.h"
#include "../Entities/Target.h"
#include "../Entities/player.h"
#include "../Rendering/SectorRenderer.h"
#include "../Utils/settings.h"
#include "../World/MapLoader.h"
#include "../World/SectorMap.h"
#include "../World/Testmapbuilder.h"
#include "../weapon/pistol.h"
#include <SFML/Graphics.hpp>
#include <SFML/Window.hpp>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <memory>
#include <vector>

class PlayState : public GameState {
public:
  explicit PlayState(const std::string &mapPath) : mapFilePath_(mapPath) {}

  void onEnter() override {
    std::cout << "=== PlayState (Sector Engine): Entering ===" << std::endl;

    if (!renderTexture_.resize({INTERNAL_WIDTH, INTERNAL_HEIGHT})) {
      std::cerr << "ERROR: Failed to create render texture!" << std::endl;
    }
    renderTexture_.setSmooth(false);
    renderSprite_ = std::make_unique<sf::Sprite>(renderTexture_.getTexture());

    // Initialize circular rotating minimap render texture
    if (!minimapRT_.resize({MINIMAP_TEX_SIZE, MINIMAP_TEX_SIZE})) {
      std::cerr << "ERROR: Failed to create minimap render texture!"
                << std::endl;
    }
    minimapRT_.setSmooth(false);

    minimapCircle_.setRadius(MINIMAP_RADIUS);
    minimapCircle_.setPointCount(48);
    minimapCircle_.setPosition({MINIMAP_POS_X, MINIMAP_POS_Y});
    minimapCircle_.setTexture(&minimapRT_.getTexture());
    minimapCircle_.setTextureRect(
        sf::IntRect({0, 0}, {static_cast<int>(MINIMAP_TEX_SIZE),
                             static_cast<int>(MINIMAP_TEX_SIZE)}));
    minimapCircle_.setOutlineThickness(4.0f);
    minimapCircle_.setOutlineColor(sf::Color(175, 205, 225, 230));

    minimapOuterRing_.setRadius(MINIMAP_RADIUS + 5.0f);
    minimapOuterRing_.setPointCount(48);
    minimapOuterRing_.setPosition({MINIMAP_POS_X - 5.0f, MINIMAP_POS_Y - 5.0f});
    minimapOuterRing_.setFillColor(sf::Color::Transparent);
    minimapOuterRing_.setOutlineThickness(3.0f);
    minimapOuterRing_.setOutlineColor(sf::Color(10, 14, 20, 210));

    auto result = MapLoader::loadFromFile(mapFilePath_, sectorMap_, 1.0f);

    if (!result.success) {
      std::cerr << "[PlayState] Could not load map from file: " << result.error
                << std::endl;
      if (mapFilePath_.find("simple_step") != std::string::npos) {
        sectorMap_ = TestMapBuilder::buildSimpleStepMap();
      } else if (mapFilePath_.find("window_demo") != std::string::npos) {
        sectorMap_ = TestMapBuilder::buildWindowMap();
      } else if (mapFilePath_.find("complex") != std::string::npos) {
        sectorMap_ = TestMapBuilder::buildComplexMap();
      } else {
        sectorMap_ = TestMapBuilder::buildSimpleStepMap();
      }
    } else {
      std::cout << "[PlayState] Successfully loaded map from: " << mapFilePath_
                << std::endl;
      mapTextures_ = result.textureList;
    }

    if (!sectorMap_.validate()) {
      std::cerr << "ERROR: Sector map validation failed!" << std::endl;
    }

    // Load targets from map JSON
    targets_.clear();
    nextTargetId_ = 1;
    totalScore_ = 0;
    shotsFired_ = 0;
    targetsHit_ = 0;
    lastHitText_.clear();
    lastHitTimer_ = 0.0f;
    hitmarkerTimer_ = 0.0f;

    for (const auto &td : result.targets) {
      targets_.emplace_back(nextTargetId_++, sf::Vector2f(td.x, td.y),
                            sf::Vector2f(td.endX, td.endY), td.z, td.speed,
                            td.health);
    }

    // Spawn player: prefer playerSpawn -> sector 0 -> sector 1 -> first sector
    sf::Vector2f spawnPos(128.0f, 128.0f);
    float spawnAngle = 0.0f;
    if (result.playerSpawn.valid) {
      spawnPos = {result.playerSpawn.x, result.playerSpawn.y};
      spawnAngle = result.playerSpawn.angle;
    } else if (Sector *sector0 = sectorMap_.getSector(0)) {
      spawnPos = sector0->getCenter();
    } else if (Sector *sector1 = sectorMap_.getSector(1)) {
      spawnPos = sector1->getCenter();
    } else if (!sectorMap_.getSectors().empty()) {
      spawnPos = sectorMap_.getSectors().begin()->second.getCenter();
    }
    player_ = std::make_unique<Player>(spawnPos);
    player_->setViewAngle(spawnAngle);

    updatePlayerSector();
    if (currentSector_) {
      player_->setVerticalPos(currentSector_->getFloorHeight());
    }

    sectorRenderer_ =
        std::make_unique<SectorRenderer>(INTERNAL_WIDTH, INTERNAL_HEIGHT);
    sectorRenderer_->setRenderDistance(RAYCASTER_RENDER_DISTANCE);

    if (!mapTextures_.empty()) {
      for (const auto &texName : mapTextures_) {
        if (!texName.empty()) {
          std::string texPath = "assets/textures/walls/" + texName;
          sf::Texture *tex = ResourceManager::getInstance().getTexture(texPath);
          if (tex) {
            tex->setRepeated(true);
            tex->setSmooth(false);
          }
        }
      }
    }

    wallTexture_ =
        ResourceManager::getInstance().getTexture(Assets::WALL_TEXTURE);
    if (wallTexture_) {
      wallTexture_->setRepeated(true);
      wallTexture_->setSmooth(false);
      sectorRenderer_->setTexture(wallTexture_);
    }

    // Preload target, hitmaps, and HUD font
    ResourceManager::getInstance().getTexture(Assets::TARGET_TEXTURE);
    ResourceManager::getInstance().getTexture(Assets::HITMAP_WOOD);
    ResourceManager::getInstance().getTexture(Assets::HITMAP_METAL);
    ResourceManager::getInstance().getTexture(Assets::HITMAP_GLASS);
    hudFont_ = ResourceManager::getInstance().getFont(Assets::FONT_PRIMARY);

    currentFovDeg_ = GameSettings::getInstance().getFOV();
    mouseLocked_ = false;
    crouchToggle_ = false;
    rawMouseDeltaX_ = 0.0f;
    rawMouseDeltaY_ = 0.0f;
    lastMouseDeltaX_ = 0.0f;
    lastMouseDeltaY_ = 0.0f;
    lastStrafeInput_ = 0.0f;

    gun_ = std::make_unique<Gun>(Assets::PISTOL_FIRE_ANIM);

    std::cout << "=== PlayState: Ready ===" << std::endl;
  }

  void onExit() override {
    if (window_) {
      window_->setMouseCursorVisible(true);
      window_->setMouseCursorGrabbed(false);
    }

    if (sectorRenderer_) {
      sectorRenderer_->clearDecals();
    }
    targets_.clear();

    sectorRenderer_.reset();
    player_.reset();
    renderSprite_.reset();
    wallTexture_ = nullptr;
    currentSector_ = nullptr;
  }

  void handleInput(const sf::Event &event) override {
    if (const auto *keyPressed = event.getIf<sf::Event::KeyPressed>()) {
      if (keyPressed->code == sf::Keyboard::Key::Escape) {
        if (mouseLocked_) {
          unlockMouse();
        } else if (stateManager_) {
          stateManager_->pushState("Pause");
        }
      } else if (keyPressed->code == sf::Keyboard::Key::M) {
        if (!mouseLocked_) {
          lockMouse();
        } else {
          unlockMouse();
        }
      } else if (keyPressed->code == sf::Keyboard::Key::Space && player_) {
        crouchToggle_ = false;
        player_->jump();
      } else if (keyPressed->code == sf::Keyboard::Key::C) {
        crouchToggle_ = !crouchToggle_;
      } else if (keyPressed->code == sf::Keyboard::Key::F) {
        performShoot();
      } else if (keyPressed->code == sf::Keyboard::Key::T) {
        spawnTargetInFront(false);
      } else if (keyPressed->code == sf::Keyboard::Key::Y) {
        spawnTargetInFront(true);
      } else if (keyPressed->code == sf::Keyboard::Key::R) {
        resetRange();
      }
    }

    // True hardware relative mouse input (zero warp feedback, zero acceleration)
    if (const auto *rawMouse = event.getIf<sf::Event::MouseMovedRaw>()) {
      hasRawMouse_ = true;
      if (mouseLocked_) {
        rawMouseDeltaX_ +=
            std::clamp(static_cast<float>(rawMouse->delta.x), -250.0f, 250.0f);
        rawMouseDeltaY_ +=
            std::clamp(static_cast<float>(rawMouse->delta.y), -250.0f, 250.0f);
      }
    }

    if (const auto *mousePressed =
            event.getIf<sf::Event::MouseButtonPressed>()) {
      if (mousePressed->button == sf::Mouse::Button::Left) {
        if (!mouseLocked_) {
          lockMouse();
        } else {
          performShoot();
        }
      }
    }
  }

  void update(float deltaTime) override {
    if (player_) {
      // Poll crouch (Ctrl hold or C toggle) & sprint (Shift) live every frame
      const bool ctrlHeld =
          sf::Keyboard::isKeyPressed(sf::Keyboard::Key::LControl) ||
          sf::Keyboard::isKeyPressed(sf::Keyboard::Key::RControl);
      if (ctrlHeld) {
        crouchToggle_ = false;
      }
      const bool wantCrouch = ctrlHeld || crouchToggle_;
      player_->setCrouching(wantCrouch);

      float currentFloorHeight =
          currentSector_ ? currentSector_->getFloorHeight() : 0.0f;
      player_->updateVertical(deltaTime, currentFloorHeight);

      // Process mouse look (raw input primary, single-poll fallback if needed)
      updateMouseLook(deltaTime);

      // Keyboard arrow look
      player_->handleKeyboardRotation(deltaTime);

      // Velocity-based WASD movement + wall sliding
      updatePlayerMovement(deltaTime, wantCrouch);

      const float speedRatio = player_->getHorizontalSpeed() / PLAYER_SPEED;
      player_->updateHeadBob(deltaTime, speedRatio);

      updatePlayerSector();

      if (currentSector_) {
        float floorDiff =
            currentSector_->getFloorHeight() - player_->getVerticalPos();
        if (floorDiff > 0.0f && floorDiff <= MAX_STEP_HEIGHT &&
            player_->isGrounded()) {
          player_->setVerticalPos(currentSector_->getFloorHeight());
        }
      }

      // Smooth dynamic FOV (sprint boost & subtle crouch focus)
      const float baseFov = GameSettings::getInstance().getFOV();
      float targetFov = baseFov;
      if (player_->isSprinting() &&
          player_->getHorizontalSpeed() > PLAYER_SPEED * 0.8f) {
        targetFov += 6.5f;
      } else if (player_->isCrouching()) {
        targetFov -= 2.5f;
      }
      currentFovDeg_ +=
          (targetFov - currentFovDeg_) * (1.0f - std::exp(-10.0f * deltaTime));
    }

    if (gun_ && player_) {
      const float speedRatio = player_->getHorizontalSpeed() / PLAYER_SPEED;
      gun_->update(deltaTime, speedRatio, player_->isSprinting(),
                   player_->isCrouching(), lastStrafeInput_,
                   player_->getLandingDip(), lastMouseDeltaX_,
                   lastMouseDeltaY_);
    }

    for (auto &t : targets_) {
      t.update(deltaTime);
    }

    if (lastHitTimer_ > 0.0f) {
      lastHitTimer_ = std::max(0.0f, lastHitTimer_ - deltaTime);
    }
    if (hitmarkerTimer_ > 0.0f) {
      hitmarkerTimer_ = std::max(0.0f, hitmarkerTimer_ - deltaTime);
    }
  }

  void render(sf::RenderWindow &window) override {
    if (!window_) {
      window_ = &window;
    }

    const float activeFovRad = getActiveFovRadians();

    // 1. Render 3D scene into low-res retro buffer
    renderTexture_.clear(sf::Color::Black);
    if (sectorRenderer_ && player_ && currentSector_) {
      sectorRenderer_->render(renderTexture_, sectorMap_,
                              player_->getPosition(), player_->getViewAngle(),
                              currentSector_, activeFovRad,
                              player_->getEyeHeight(), player_->getPitchAngle(),
                              &targets_);
    }
    renderTexture_.display();

    // 2. Blit 3D scene to window
    window.setView(window.getDefaultView());
    if (renderSprite_) {
      float scaleX = static_cast<float>(window.getSize().x) /
                     static_cast<float>(INTERNAL_WIDTH);
      float scaleY = static_cast<float>(window.getSize().y) /
                     static_cast<float>(INTERNAL_HEIGHT);
      renderSprite_->setScale({scaleX, scaleY});
      window.draw(*renderSprite_);
    }

    // 3. GUI overlay at virtual 1920x1200
    sf::View guiView(
        sf::FloatRect({0.f, 0.f}, {VIRTUAL_WIDTH, VIRTUAL_HEIGHT}));
    window.setView(guiView);

    drawCrosshair(window);

    if (gun_) {
      gun_->render(window, VIRTUAL_WIDTH, VIRTUAL_HEIGHT);
    }

    drawMinimap(window, activeFovRad);
    drawHUD(window);
  }

private:
  static constexpr unsigned int MINIMAP_TEX_SIZE = 160;
  static constexpr float MINIMAP_RADIUS = 108.0f;
  static constexpr float MINIMAP_POS_X = 30.0f;
  static constexpr float MINIMAP_POS_Y = 30.0f;
  static constexpr float MINIMAP_ZOOM = 0.145f;

  std::unique_ptr<Player> player_;
  SectorMap sectorMap_;
  Sector *currentSector_ = nullptr;
  std::unique_ptr<SectorRenderer> sectorRenderer_;
  std::unique_ptr<Gun> gun_;

  sf::RenderTexture renderTexture_;
  std::unique_ptr<sf::Sprite> renderSprite_;

  // Circular rotating minimap resources
  sf::RenderTexture minimapRT_;
  sf::CircleShape minimapCircle_;
  sf::CircleShape minimapOuterRing_;
  sf::VertexArray minimapWallLines_{sf::PrimitiveType::Lines};
  sf::VertexArray minimapFovCone_{sf::PrimitiveType::Triangles, 3};

  sf::Texture *wallTexture_ = nullptr;
  sf::Font *hudFont_ = nullptr;

  std::string mapFilePath_;
  std::vector<std::string> mapTextures_;
  sf::RenderWindow *window_ = nullptr;

  bool mouseLocked_ = false;
  bool hasRawMouse_ = false;
  bool skipNextPollMouse_ = false;
  bool crouchToggle_ = false;

  float rawMouseDeltaX_ = 0.0f;
  float rawMouseDeltaY_ = 0.0f;
  float lastMouseDeltaX_ = 0.0f;
  float lastMouseDeltaY_ = 0.0f;
  float lastStrafeInput_ = 0.0f;
  float currentFovDeg_ = FOV_DEGREES;

  // Targets & shooting range stats
  std::vector<Target> targets_;
  int nextTargetId_ = 1;
  int totalScore_ = 0;
  int shotsFired_ = 0;
  int targetsHit_ = 0;
  std::string lastHitText_;
  float lastHitTimer_ = 0.0f;
  sf::Color lastHitColor_ = sf::Color::Yellow;
  float hitmarkerTimer_ = 0.0f;

  float getActiveFovRadians() const {
    return currentFovDeg_ * static_cast<float>(M_PI) / 180.0f;
  }

  void updateMouseLook(float deltaTime) {
    if (mouseLocked_ && window_) {
      sf::Vector2u winSize = window_->getSize();
      sf::Vector2i center(static_cast<int>(winSize.x / 2),
                          static_cast<int>(winSize.y / 2));

      if (!hasRawMouse_) {
        // Fallback single-poll per frame when MouseMovedRaw is unavailable
        sf::Vector2i cur = sf::Mouse::getPosition(*window_);
        if (skipNextPollMouse_) {
          skipNextPollMouse_ = false;
        } else {
          rawMouseDeltaX_ +=
              std::clamp(static_cast<float>(cur.x - center.x), -250.0f, 250.0f);
          rawMouseDeltaY_ +=
              std::clamp(static_cast<float>(cur.y - center.y), -250.0f, 250.0f);
        }
        sf::Mouse::setPosition(center, *window_);
      } else {
        // Keep hidden cursor away from window edges without affecting raw input
        sf::Vector2i cur = sf::Mouse::getPosition(*window_);
        int marginX = std::max(32, static_cast<int>(winSize.x / 4));
        int marginY = std::max(32, static_cast<int>(winSize.y / 4));
        if (std::abs(cur.x - center.x) > marginX ||
            std::abs(cur.y - center.y) > marginY) {
          sf::Mouse::setPosition(center, *window_);
        }
      }
    }

    const float userSens = GameSettings::getInstance().getMouseSensitivity();
    if (mouseLocked_ &&
        (rawMouseDeltaX_ != 0.0f || rawMouseDeltaY_ != 0.0f)) {
      const float yawDelta = rawMouseDeltaX_ * MOUSE_SENSITIVITY * userSens;
      const float pitchDelta = rawMouseDeltaY_ * MOUSE_SENSITIVITY_Y * userSens;
      player_->setViewAngle(player_->getViewAngle() + yawDelta);
      player_->setPitchAngle(player_->getPitchAngle() + pitchDelta);

      lastMouseDeltaX_ =
          std::clamp(rawMouseDeltaX_ * userSens * 0.25f, -4.0f, 4.0f);
      lastMouseDeltaY_ =
          std::clamp(rawMouseDeltaY_ * userSens * 0.25f, -4.0f, 4.0f);
      rawMouseDeltaX_ = 0.0f;
      rawMouseDeltaY_ = 0.0f;
    } else {
      float decay = std::exp(-14.0f * deltaTime);
      lastMouseDeltaX_ *= decay;
      lastMouseDeltaY_ *= decay;
      rawMouseDeltaX_ = 0.0f;
      rawMouseDeltaY_ = 0.0f;
    }
  }

  void updatePlayerMovement(float deltaTime, bool wantCrouch) {
    float forwardInput = 0.0f;
    float strafeInput = 0.0f;

    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::W))
      forwardInput += 1.0f;
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::S))
      forwardInput -= 1.0f;
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D))
      strafeInput += 1.0f;
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A))
      strafeInput -= 1.0f;

    lastStrafeInput_ = strafeInput;

    const bool shiftHeld =
        sf::Keyboard::isKeyPressed(sf::Keyboard::Key::LShift) ||
        sf::Keyboard::isKeyPressed(sf::Keyboard::Key::RShift);
    const bool wantSprint = shiftHeld && !wantCrouch && (forwardInput > 0.1f);
    player_->setSprinting(wantSprint);

    const float viewAngle = player_->getViewAngle();
    const sf::Vector2f forward(std::cos(viewAngle), std::sin(viewAngle));
    const sf::Vector2f right(-std::sin(viewAngle), std::cos(viewAngle));

    sf::Vector2f wishDir = forward * forwardInput + right * strafeInput;
    const float wishLen = std::hypot(wishDir.x, wishDir.y);
    const bool hasInput = wishLen > 0.001f;
    if (hasInput) {
      wishDir /= wishLen;
    }

    const float maxSpeed = PLAYER_SPEED * player_->getSpeedMultiplier();
    sf::Vector2f vel = player_->getVelocity();

    if (player_->isGrounded()) {
      if (player_->isSliding()) {
        // Low-friction crouch slide decays smoothly toward crouch speed
        float slideDecay = std::exp(-PLAYER_SLIDE_FRICTION * deltaTime);
        vel *= slideDecay;
      } else if (hasInput) {
        sf::Vector2f targetVel = wishDir * maxSpeed;
        float accelBlend = 1.0f - std::exp(-PLAYER_GROUND_ACCEL * deltaTime);
        vel += (targetVel - vel) * accelBlend;
      } else {
        float stopDecay = std::exp(-PLAYER_GROUND_FRICTION * deltaTime);
        vel *= stopDecay;
        if (std::hypot(vel.x, vel.y) < 3.0f) {
          vel = {0.0f, 0.0f};
        }
      }
    } else {
      // Air control preserves jump/sprint momentum
      if (hasInput) {
        sf::Vector2f targetVel = wishDir * maxSpeed;
        float airBlend = 1.0f - std::exp(-PLAYER_AIR_ACCEL * deltaTime);
        vel += (targetVel - vel) * airBlend;
      } else {
        vel *= std::exp(-PLAYER_AIR_FRICTION * deltaTime);
      }
    }

    const sf::Vector2f currentPos = player_->getPosition();
    const bool isInAir = !player_->isGrounded();
    const sf::Vector2f newPos = sectorMap_.resolveMovement(
        currentPos, vel, deltaTime, PLAYER_WIDTH * 0.45f, isInAir);

    player_->setPosition(newPos);
    player_->setVelocity(vel);
  }

  void performShoot() {
    if (!gun_ || !player_ || !sectorRenderer_ || !currentSector_) {
      return;
    }
    if (!gun_->shoot()) {
      return;
    }

    shotsFired_++;

    const float activeFovRad = getActiveFovRadians();
    sf::Vector2f origin = player_->getPosition();
    float angle = player_->getViewAngle();
    float eyeZ = player_->getEyeHeight();
    float pitch = player_->getPitchAngle();
    float raySlopeZ = -(pitch * std::tan(activeFovRad * 0.5f)) / TILE_SIZE;

    WallRaycastHit wallHit = sectorRenderer_->raycastWall(
        currentSector_, origin, angle, eyeZ, pitch, activeFovRad);
    float maxTargetDist =
        wallHit.hit ? wallHit.distance : (RAYCASTER_RENDER_DISTANCE * TILE_SIZE);

    Target *bestTarget = nullptr;
    TargetHitResult bestHit;
    bestHit.distance = maxTargetDist;

    for (auto &t : targets_) {
      TargetHitResult res =
          t.testRayHit(origin, angle, eyeZ, raySlopeZ, bestHit.distance);
      if (res.hit && res.distance < bestHit.distance) {
        bestHit = res;
        bestTarget = &t;
      }
    }

    if (bestTarget) {
      TargetHitResult applied = bestTarget->applyHit(bestHit);
      targetsHit_++;
      totalScore_ += applied.ring;
      hitmarkerTimer_ = 0.16f;
      lastHitTimer_ = 2.5f;

      lastHitText_ = "RING " + std::to_string(applied.ring) + " | -" +
                     std::to_string(applied.damage) + " DMG";
      if (applied.destroyed) {
        lastHitText_ += " [DESTROYED!]";
      } else {
        lastHitText_ +=
            " (HP: " + std::to_string(static_cast<int>(applied.remainingHealth)) +
            ")";
      }

      if (applied.ring == 10) {
        lastHitColor_ = sf::Color(255, 80, 80);
      } else if (applied.ring >= 8) {
        lastHitColor_ = sf::Color(255, 230, 60);
      } else if (applied.ring >= 6) {
        lastHitColor_ = sf::Color(255, 160, 60);
      } else {
        lastHitColor_ = sf::Color(80, 210, 255);
      }

      std::cout << "[Shoot] Target #" << bestTarget->getId()
                << " HIT! UV=(" << applied.u << ", " << applied.v
                << "), r=" << applied.radiusNorm << ", Ring=" << applied.ring
                << ", Damage=" << applied.damage
                << ", HP=" << applied.remainingHealth << std::endl;
    } else if (wallHit.hit && !wallHit.hitFloorOrCeiling) {
      sectorRenderer_->addBulletDecal(wallHit);
    }
  }

  void spawnTargetInFront(bool moving) {
    if (!player_) {
      return;
    }
    sf::Vector2f origin = player_->getPosition();
    float angle = player_->getViewAngle();
    sf::Vector2f forward(std::cos(angle), std::sin(angle));
    sf::Vector2f right(-std::sin(angle), std::cos(angle));

    float dist = moving ? 224.0f : 192.0f;
    sf::Vector2f pos = origin + forward * dist;
    Sector *sec = sectorMap_.findSectorAt(pos);
    while (!sec && dist > 64.0f) {
      dist -= 32.0f;
      pos = origin + forward * dist;
      sec = sectorMap_.findSectorAt(pos);
    }
    if (!sec) {
      return;
    }

    float z = sec->getFloorHeight() + 1.0f;
    sf::Vector2f startPos = pos;
    sf::Vector2f endPos = pos;
    float speed = 0.0f;

    if (moving) {
      float leftSpan = 96.0f;
      sf::Vector2f leftPt = pos - right * leftSpan;
      while (!sectorMap_.findSectorAt(leftPt) && leftSpan > 24.0f) {
        leftSpan -= 16.0f;
        leftPt = pos - right * leftSpan;
      }
      float rightSpan = 96.0f;
      sf::Vector2f rightPt = pos + right * rightSpan;
      while (!sectorMap_.findSectorAt(rightPt) && rightSpan > 24.0f) {
        rightSpan -= 16.0f;
        rightPt = pos + right * rightSpan;
      }
      startPos = leftPt;
      endPos = rightPt;
      speed = 90.0f;
    }

    targets_.emplace_back(nextTargetId_++, startPos, endPos, z, speed, 100.0f);
  }

  void resetRange() {
    for (auto &t : targets_) {
      t.reset();
    }
    if (sectorRenderer_) {
      sectorRenderer_->clearDecals();
    }
    totalScore_ = 0;
    shotsFired_ = 0;
    targetsHit_ = 0;
    lastHitText_ = "RANGE RESET";
    lastHitColor_ = sf::Color::White;
    lastHitTimer_ = 1.5f;
  }

  void updatePlayerSector() {
    Sector *newSector = sectorMap_.findSectorAt(player_->getPosition());
    if (newSector != currentSector_) {
      currentSector_ = newSector;
    }
  }

  void lockMouse() {
    if (!window_)
      return;

    mouseLocked_ = true;
    rawMouseDeltaX_ = 0.0f;
    rawMouseDeltaY_ = 0.0f;
    skipNextPollMouse_ = true;

    window_->setMouseCursorVisible(false);
    window_->setMouseCursorGrabbed(true);

    sf::Vector2u windowSize = window_->getSize();
    sf::Mouse::setPosition(
        sf::Vector2i(static_cast<int>(windowSize.x / 2),
                     static_cast<int>(windowSize.y / 2)),
        *window_);

    if (player_) {
      player_->resetMouseTracking();
    }
  }

  void unlockMouse() {
    if (!window_)
      return;

    mouseLocked_ = false;
    rawMouseDeltaX_ = 0.0f;
    rawMouseDeltaY_ = 0.0f;
    window_->setMouseCursorVisible(true);
    window_->setMouseCursorGrabbed(false);
  }

  void drawMinimap(sf::RenderWindow &window, float activeFovRad) {
    if (!player_) {
      return;
    }

    const float halfSize = static_cast<float>(MINIMAP_TEX_SIZE) * 0.5f;
    const sf::Vector2f playerPos = player_->getPosition();
    const float angle = player_->getViewAngle();
    const sf::Vector2f forward(std::cos(angle), std::sin(angle));
    const sf::Vector2f right(-std::sin(angle), std::cos(angle));

    auto worldToMinimap = [&](sf::Vector2f p) -> sf::Vector2f {
      sf::Vector2f d = p - playerPos;
      float lx = d.x * right.x + d.y * right.y;
      float ly = d.x * forward.x + d.y * forward.y;
      return {halfSize + lx * MINIMAP_ZOOM, halfSize - ly * MINIMAP_ZOOM};
    };

    minimapRT_.clear(sf::Color(12, 16, 22, 228));

    // Subtle radar range rings
    for (float r : {34.0f, 66.0f}) {
      sf::CircleShape ring(r, 32);
      ring.setOrigin({r, r});
      ring.setPosition({halfSize, halfSize});
      ring.setFillColor(sf::Color::Transparent);
      ring.setOutlineThickness(1.0f);
      ring.setOutlineColor(sf::Color(55, 80, 95, 95));
      minimapRT_.draw(ring);
    }

    // Translucent FOV cone pointing UP (player heading)
    const float coneLen = 72.0f;
    const float halfFov = activeFovRad * 0.5f;
    minimapFovCone_[0].position = {halfSize, halfSize};
    minimapFovCone_[0].color = sf::Color(110, 220, 170, 75);
    minimapFovCone_[1].position = {halfSize - std::sin(halfFov) * coneLen,
                                   halfSize - std::cos(halfFov) * coneLen};
    minimapFovCone_[1].color = sf::Color(110, 220, 170, 10);
    minimapFovCone_[2].position = {halfSize + std::sin(halfFov) * coneLen,
                                   halfSize - std::cos(halfFov) * coneLen};
    minimapFovCone_[2].color = sf::Color(110, 220, 170, 10);
    minimapRT_.draw(minimapFovCone_);

    // Batch all map walls & target patrol lines into one draw call
    minimapWallLines_.clear();
    for (const auto &[id, sector] : sectorMap_.getSectors()) {
      for (const auto &wall : sector.getWalls()) {
        sf::Vector2f a = worldToMinimap(wall.getStart());
        sf::Vector2f b = worldToMinimap(wall.getEnd());
        sf::Color col = wall.isSolid() ? sf::Color(225, 235, 245, 240)
                                       : sf::Color(65, 175, 140, 140);
        sf::Vertex va;
        va.position = a;
        va.color = col;
        sf::Vertex vb;
        vb.position = b;
        vb.color = col;
        minimapWallLines_.append(va);
        minimapWallLines_.append(vb);
      }
    }
    for (const auto &t : targets_) {
      if (t.isMoving()) {
        sf::Vertex pa;
        pa.position = worldToMinimap(t.getStartPos());
        pa.color = sf::Color(245, 210, 60, 130);
        sf::Vertex pb;
        pb.position = worldToMinimap(t.getEndPos());
        pb.color = sf::Color(245, 210, 60, 130);
        minimapWallLines_.append(pa);
        minimapWallLines_.append(pb);
      }
    }
    minimapRT_.draw(minimapWallLines_);

    // Target dots
    for (const auto &t : targets_) {
      sf::Vector2f tp = worldToMinimap(t.getPosition());
      sf::CircleShape dot(3.5f, 12);
      dot.setOrigin({3.5f, 3.5f});
      dot.setPosition(tp);
      dot.setFillColor(t.isAlive() ? sf::Color(245, 65, 65)
                                   : sf::Color(110, 115, 125, 150));
      minimapRT_.draw(dot);
    }

    // Center player chevron pointing UP
    sf::ConvexShape arrow(3);
    arrow.setPoint(0, {halfSize, halfSize - 6.5f});
    arrow.setPoint(1, {halfSize - 4.5f, halfSize + 5.0f});
    arrow.setPoint(2, {halfSize + 4.5f, halfSize + 5.0f});
    arrow.setFillColor(sf::Color(90, 255, 130));
    arrow.setOutlineThickness(1.0f);
    arrow.setOutlineColor(sf::Color(15, 35, 20));
    minimapRT_.draw(arrow);

    minimapRT_.display();

    // Draw hardware-clipped circular minimap + bezel in GUI space
    window.draw(minimapOuterRing_);
    window.draw(minimapCircle_);

    // Rotating North ("N") compass marker orbiting the circular rim
    // World North = (0, -1): rotated into minimap local coords ->
    // lx = dot((0,-1), right) = -cos(angle), ly = dot((0,-1), forward) = -sin(angle)
    const float cx = MINIMAP_POS_X + MINIMAP_RADIUS;
    const float cy = MINIMAP_POS_Y + MINIMAP_RADIUS;
    const float nx = -std::cos(angle);
    const float ny = std::sin(angle); // screen Y down = -ly
    const float rimR = MINIMAP_RADIUS + 2.0f;
    const sf::Vector2f northPos(cx + nx * rimR, cy + ny * rimR);

    sf::CircleShape northBadge(13.0f, 16);
    northBadge.setOrigin({13.0f, 13.0f});
    northBadge.setPosition(northPos);
    northBadge.setFillColor(sf::Color(20, 26, 36, 235));
    northBadge.setOutlineThickness(2.0f);
    northBadge.setOutlineColor(sf::Color(255, 95, 85));
    window.draw(northBadge);

    if (hudFont_) {
      sf::Text nText(*hudFont_);
      nText.setString("N");
      nText.setCharacterSize(15);
      nText.setFillColor(sf::Color(255, 105, 95));
      sf::FloatRect nb = nText.getLocalBounds();
      nText.setOrigin(
          {nb.position.x + nb.size.x * 0.5f, nb.position.y + nb.size.y * 0.5f});
      nText.setPosition(northPos);
      window.draw(nText);
    }
  }

  void drawCrosshair(sf::RenderWindow &window) {
    sf::RectangleShape hLine({20.f, 2.f});
    hLine.setPosition({VIRTUAL_CENTER_X - 10.f, VIRTUAL_CENTER_Y - 1.f});
    hLine.setFillColor(sf::Color::White);

    sf::RectangleShape vLine({2.f, 20.f});
    vLine.setPosition({VIRTUAL_CENTER_X - 1.f, VIRTUAL_CENTER_Y - 10.f});
    vLine.setFillColor(sf::Color::White);

    window.draw(hLine);
    window.draw(vLine);

    if (hitmarkerTimer_ > 0.0f) {
      const float inner = 8.f;
      const float outer = 20.f;
      sf::Vertex lines[8];
      lines[0].position = {VIRTUAL_CENTER_X - outer, VIRTUAL_CENTER_Y - outer};
      lines[1].position = {VIRTUAL_CENTER_X - inner, VIRTUAL_CENTER_Y - inner};
      lines[2].position = {VIRTUAL_CENTER_X + outer, VIRTUAL_CENTER_Y - outer};
      lines[3].position = {VIRTUAL_CENTER_X + inner, VIRTUAL_CENTER_Y - inner};
      lines[4].position = {VIRTUAL_CENTER_X - outer, VIRTUAL_CENTER_Y + outer};
      lines[5].position = {VIRTUAL_CENTER_X - inner, VIRTUAL_CENTER_Y + inner};
      lines[6].position = {VIRTUAL_CENTER_X + outer, VIRTUAL_CENTER_Y + outer};
      lines[7].position = {VIRTUAL_CENTER_X + inner, VIRTUAL_CENTER_Y + inner};
      for (int i = 0; i < 8; ++i) {
        lines[i].color = lastHitColor_;
      }
      window.draw(lines, 8, sf::PrimitiveType::Lines);
    }

    if (lastHitTimer_ > 0.0f && !lastHitText_.empty() && hudFont_) {
      sf::Text hitText(*hudFont_);
      hitText.setString(lastHitText_);
      hitText.setCharacterSize(28);
      hitText.setFillColor(lastHitColor_);
      sf::FloatRect b = hitText.getLocalBounds();
      hitText.setOrigin({b.size.x / 2.f, b.size.y / 2.f});
      hitText.setPosition({VIRTUAL_CENTER_X, VIRTUAL_CENTER_Y - 70.f});
      window.draw(hitText);
    }
  }

  void drawHUD(sf::RenderWindow &window) {
    if (!hudFont_) {
      return;
    }

    sf::Text text(*hudFont_);

    std::string mouseText =
        mouseLocked_ ? "Mouse: LOCKED [ESC]" : "Click / [M] to lock mouse";

    std::string stateText;
    if (player_) {
      if (player_->isSliding())
        stateText += " [SLIDE]";
      else if (player_->isSprinting())
        stateText += " [SPRINT]";
      else if (player_->isCrouching())
        stateText += " [CROUCH]";
      if (!player_->isGrounded())
        stateText += " [AIR]";
    }

    size_t decals = sectorRenderer_ ? sectorRenderer_->getDecalCount() : 0;
    std::string rangeText =
        "\nScore: " + std::to_string(totalScore_) +
        " | Hits: " + std::to_string(targetsHit_) + "/" +
        std::to_string(shotsFired_) +
        " | Targets: " + std::to_string(targets_.size()) +
        " | Holes: " + std::to_string(decals);

    std::string controlsText =
        "\n[WASD] Move | [Shift] Sprint | [Ctrl] Crouch | [Space] Jump"
        "\n[LMB/F] Shoot | [T] Static Target | [Y] Moving Target | [R] Reset";

    text.setString(mouseText + stateText + rangeText + controlsText);
    text.setCharacterSize(19);
    text.setPosition({270.f, 26.f});
    text.setFillColor(sf::Color::White);

    sf::FloatRect textBounds = text.getGlobalBounds();
    sf::RectangleShape background;
    background.setSize({textBounds.size.x + 20.f, textBounds.size.y + 18.f});
    background.setPosition(
        {textBounds.position.x - 10.f, textBounds.position.y - 9.f});
    background.setFillColor(sf::Color(10, 14, 20, 165));

    window.draw(background);
    window.draw(text);
  }
};
