#include "../../include/weapon/pistol.h"
#include "../../include/Core/ResourceManager.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>

Gun::Gun(const std::string &basePath, int frameCount) {
  std::vector<std::string> paths;
  paths.reserve(frameCount);

  for (int i = 1; i <= frameCount; ++i) {
    char buffer[256];
    snprintf(buffer, sizeof(buffer), "%s%04d.png", basePath.c_str(), i);
    paths.push_back(std::string(buffer));
  }

  loadFrames(paths);
}

Gun::Gun(const std::vector<std::string> &framePaths) { loadFrames(framePaths); }

void Gun::loadFrames(const std::vector<std::string> &paths) {
  for (const auto &path : paths) {
    auto *texture = ResourceManager::getInstance().getTexture(path);
    if (!texture) {
      std::cerr << "[Gun] Failed to load frame: " << path << std::endl;
    }
    frames_.push_back(texture);
  }

  // Инициализируем спрайт с первым кадром
  if (!frames_.empty() && frames_[0]) {
    sprite_ = std::make_unique<sf::Sprite>(*frames_[0]);
  }

  std::cout << "[Gun] Loaded " << frames_.size() << " animation frames"
            << std::endl;
}

void Gun::update(float deltaTime, float moveSpeedRatio, bool isSprinting,
                 bool isCrouching, float strafeInput, float landingDip,
                 float mouseDeltaX, float mouseDeltaY) {
  updateAnimation(deltaTime);
  updateBob(deltaTime, moveSpeedRatio, isSprinting, isCrouching, strafeInput,
            landingDip);
  updateSway(deltaTime, mouseDeltaX, mouseDeltaY);
  updateRecoil(deltaTime);
}

void Gun::updateBob(float deltaTime, float moveSpeedRatio, bool isSprinting,
                    bool isCrouching, float strafeInput, float landingDip) {
  float smooth = 1.0f - std::exp(-10.0f * deltaTime);

  // Smooth strafe lean, crouch tuck, and landing bounce
  float targetStrafeX = -strafeInput * 22.0f;
  currentStrafeX_ += (targetStrafeX - currentStrafeX_) * smooth;

  float targetCrouchY = isCrouching ? 24.0f : 0.0f;
  currentCrouchY_ += (targetCrouchY - currentCrouchY_) * smooth;

  float targetLandY = landingDip * -280.0f;
  currentLandY_ += (targetLandY - currentLandY_) * (1.0f - std::exp(-16.0f * deltaTime));

  if (!bobEnabled_) {
    currentBobX_ = 0.0f;
    currentBobY_ = 0.0f;
    return;
  }

  if (moveSpeedRatio > 0.08f) {
    float freq = isSprinting ? bobFrequency_ * 1.35f : bobFrequency_;
    if (isCrouching) {
      freq *= 0.7f;
    }
    float ampMultiplier = std::clamp(moveSpeedRatio, 0.25f, 1.5f);
    if (isCrouching) {
      ampMultiplier *= 0.55f;
    }

    bobPhase_ += deltaTime * freq;
    constexpr float TWO_PI = 2.0f * 3.14159265358979323846f;
    if (bobPhase_ >= TWO_PI) {
      bobPhase_ -= TWO_PI;
    }

    float targetBobX = std::sin(bobPhase_) * bobAmplitudeX_ * ampMultiplier;
    float targetBobY =
        std::abs(std::sin(bobPhase_ * 2.0f)) * bobAmplitudeY_ * ampMultiplier;
    currentBobX_ += (targetBobX - currentBobX_) * smooth;
    currentBobY_ += (targetBobY - currentBobY_) * smooth;
  } else {
    float decay = std::exp(-10.0f * deltaTime);
    currentBobX_ *= decay;
    currentBobY_ *= decay;
  }
}

void Gun::updateSway(float deltaTime, float mouseDeltaX, float mouseDeltaY) {
  if (!swayEnabled_) {
    currentSwayX_ = 0.0f;
    currentSwayY_ = 0.0f;
    return;
  }

  targetSwayX_ = std::clamp(-mouseDeltaX * swayAmountX_, -55.0f, 55.0f);
  targetSwayY_ = std::clamp(-mouseDeltaY * swayAmountY_, -40.0f, 40.0f);

  float lerpFactor = 1.0f - std::exp(-swaySmoothing_ * deltaTime);
  currentSwayX_ += (targetSwayX_ - currentSwayX_) * lerpFactor;
  currentSwayY_ += (targetSwayY_ - currentSwayY_) * lerpFactor;

  float targetDecay = std::exp(-14.0f * deltaTime);
  targetSwayX_ *= targetDecay;
  targetSwayY_ *= targetDecay;
}

void Gun::updateAnimation(float deltaTime) {
  if (frames_.empty() || !sprite_)
    return;

  if (state_ == GunState::Shooting) {
    animationTimer_ += deltaTime;

    // Вычисляем текущий кадр на основе времени
    size_t frameIndex = static_cast<size_t>(animationTimer_ / frameDuration_);

    if (frameIndex >= frames_.size()) {
      // Анимация закончилась
      state_ = GunState::Idle;
      currentFrame_ = 0;
      animationTimer_ = 0.f;
      if (frames_[0]) {
        sprite_->setTexture(*frames_[0]);
      }
    } else {
      currentFrame_ = frameIndex;
      if (frames_[currentFrame_]) {
        sprite_->setTexture(*frames_[currentFrame_]);
      }
    }
  }
}

bool Gun::shoot() {
  if (state_ == GunState::Idle) {
    state_ = GunState::Shooting;
    animationTimer_ = 0.f;
    currentFrame_ = 0;

    targetRecoilY_ += recoilForceY_;

    float randomDir = ((float)rand() / RAND_MAX) * 2.0f - 1.0f;
    targetRecoilX_ += randomDir * recoilForceX_;
    return true;
  }
  return false;
}

void Gun::updateRecoil(float deltaTime) {
  float LerpFactor = 1.0f - std::exp(-recoilRecoverySpeed_ * deltaTime);
  currentRecoilX_ += (targetRecoilX_ - currentRecoilX_) * LerpFactor;
  currentRecoilY_ += (targetRecoilY_ - currentRecoilY_) * LerpFactor;

  targetRecoilX_ *= std::exp(-recoilRecoverySpeed_ * 0.8f * deltaTime);
  targetRecoilY_ *= std::exp(-recoilRecoverySpeed_ * 0.8f * deltaTime);
}

void Gun::render(sf::RenderTarget &target, float screenWidth,
                 float screenHeight) {
  if (frames_.empty() || !frames_[currentFrame_] || !sprite_)
    return;

  // Позиционируем пистолет в центре-снизу экрана
  auto bounds = sprite_->getLocalBounds();
  sprite_->setScale({scale_, scale_});

  float scaledWidth = bounds.size.x * scale_;
  float scaledHeight = bounds.size.y * scale_;

  // Базовая позиция: центр-низ + пользовательский offset + тряска + инерция
  float posX = (screenWidth - scaledWidth) / 2.f + offsetX_ + currentBobX_ +
               currentStrafeX_ + currentSwayX_ + currentRecoilX_;
  float posY = screenHeight - scaledHeight + offsetY_ - currentBobY_ +
               currentCrouchY_ + currentLandY_ + currentSwayY_ +
               currentRecoilY_;

  sprite_->setPosition({posX, posY});
  target.draw(*sprite_);
}
