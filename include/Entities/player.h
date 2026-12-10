#pragma once
#include <SFML/Graphics.hpp>
#include "../Utils/settings.h"
#include <iostream>
#include <cmath>
#include <algorithm>

class Player {
public:
    Player(sf::Vector2f position)
        : viewAngle_(0.0f)
        , pitchAngle_(0.0f)
        , mouseSensitivity_(MOUSE_SENSITIVITY)
        , lastMouseX_(0.f)
        , lastMouseY_(0.f)
        , firstMouse_(true)
        , verticalPos_(0.0f)
        , verticalVelocity_(0.0f)
        , isGrounded_(true)
        , isJumping_(false)
        , isSprinting_(false)
        , isCrouching_(false)
        , currentEyeHeight_(PLAYER_STAND_HEIGHT)
        , targetEyeHeight_(PLAYER_STAND_HEIGHT)
        , bobPhase_(0.0f)
        , bobVertical_(0.0f)
        , bobHorizontal_(0.0f)
        , isMoving_(false)
    {
        shape_.setSize({PLAYER_WIDTH, PLAYER_HEIGHT}); 
        shape_.setOrigin({PLAYER_WIDTH / 2.f, PLAYER_HEIGHT / 2.f});
        shape_.setPosition(position);
        shape_.setFillColor(sf::Color(0, 255, 0));

        velocity_ = sf::Vector2f(0.f, 0.f);
        maxSpeed_ = PLAYER_SPEED;     
        acceleration_ = PLAYER_ACCELERATION;
        friction_ = PLAYER_FRICTION; 
        
        std::cout << "[Player] Created at (" << position.x << ", " << position.y << ")" << std::endl;
    }

    void updateVertical(float deltaTime, float floorHeight) {
        bool wasGrounded = isGrounded_;
        float preImpactVel = verticalVelocity_;

        if (!isGrounded_) {
            verticalVelocity_ -= PLAYER_GRAVITY * deltaTime;
            
            if (verticalVelocity_ < -PLAYER_MAX_FALL_SPEED) {
                verticalVelocity_ = -PLAYER_MAX_FALL_SPEED;
            }
        }

        verticalPos_ += verticalVelocity_ * deltaTime;

        if (verticalPos_ <= floorHeight) {
            verticalPos_ = floorHeight;
            verticalVelocity_ = 0.0f;
            isGrounded_ = true;
            isJumping_ = false;
            if (!wasGrounded && preImpactVel < -1.2f) {
                landingDip_ = std::clamp(preImpactVel * 0.018f, -0.11f, -0.02f);
            }
        } else {
            isGrounded_ = false;
        }

        // Smooth exponential crouch transition
        float crouchLerp = 1.0f - std::exp(-PLAYER_CROUCH_TRANSITION * deltaTime);
        currentEyeHeight_ += (targetEyeHeight_ - currentEyeHeight_) * crouchLerp;
        if (std::abs(targetEyeHeight_ - currentEyeHeight_) < 0.0005f) {
            currentEyeHeight_ = targetEyeHeight_;
        }

        // Spring landing dip back to 0
        if (std::abs(landingDip_) > 0.0002f) {
            landingDip_ *= std::exp(-12.0f * deltaTime);
        } else {
            landingDip_ = 0.0f;
        }

        if (slideTimer_ > 0.0f) {
            slideTimer_ = std::max(0.0f, slideTimer_ - deltaTime);
            if (!isCrouching_ || !isGrounded_) {
                slideTimer_ = 0.0f;
            }
        }
    }

    void updateHeadBob(float deltaTime, float speedRatio) {
        isMoving_ = speedRatio > 0.08f;

        if (isMoving_ && isGrounded_ && !isSliding()) {
            float frequency = BOB_FREQUENCY_WALK;
            float amplitudeMultiplier = std::clamp(speedRatio, 0.2f, 1.4f);

            if (isSprinting_) {
                frequency = BOB_FREQUENCY_SPRINT;
                amplitudeMultiplier *= BOB_SPRINT_MULTIPLIER / PLAYER_SPRINT_MULTIPLIER;
            } else if (isCrouching_) {
                frequency = BOB_FREQUENCY_CROUCH;
                amplitudeMultiplier *= BOB_CROUCH_MULTIPLIER;
            }

            bobPhase_ += frequency * deltaTime * 2.0f * static_cast<float>(M_PI);

            while (bobPhase_ >= 2.0f * static_cast<float>(M_PI)) {
                bobPhase_ -= 2.0f * static_cast<float>(M_PI);
            }

            bobVertical_ = std::abs(std::sin(bobPhase_)) * BOB_AMPLITUDE_VERTICAL * amplitudeMultiplier;
            bobHorizontal_ = std::sin(bobPhase_ * 0.5f) * BOB_AMPLITUDE_HORIZONTAL * amplitudeMultiplier;
        } else {
            float decay = std::exp(-12.0f * deltaTime);
            bobVertical_ *= decay;
            bobHorizontal_ *= decay;

            if (std::abs(bobVertical_) < 0.0005f) bobVertical_ = 0.0f;
            if (std::abs(bobHorizontal_) < 0.0005f) bobHorizontal_ = 0.0f;
        }
    }

    void jump() {
        if (isGrounded_) {
            if (isCrouching_) {
                setCrouching(false);
            }
            slideTimer_ = 0.0f;
            verticalVelocity_ = PLAYER_JUMP_VELOCITY;
            isGrounded_ = false;
            isJumping_ = true;
        }
    }

    void setSprinting(bool sprinting) {
        if (sprinting && isCrouching_) {
            isSprinting_ = false;
            return;
        }
        isSprinting_ = sprinting;
    }

    void setCrouching(bool crouching) {
        if (crouching && !isCrouching_) {
            isCrouching_ = true;
            isSprinting_ = false;
            targetEyeHeight_ = PLAYER_CROUCH_HEIGHT;
            // Crouch-slide boost when crouching at sprint speed
            float speed = getHorizontalSpeed();
            if (isGrounded_ && speed > PLAYER_SPEED * 1.15f) {
                sf::Vector2f dir = velocity_ / speed;
                velocity_ += dir * PLAYER_SLIDE_BOOST;
                slideTimer_ = PLAYER_SLIDE_DURATION;
            }
        } else if (!crouching && isCrouching_) {
            isCrouching_ = false;
            slideTimer_ = 0.0f;
            targetEyeHeight_ = PLAYER_STAND_HEIGHT;
        }
    }

    void toggleCrouch() {
        setCrouching(!isCrouching_);
    }

    float getSpeedMultiplier() const {
        if (isCrouching_) return PLAYER_CROUCH_SPEED_MULT;
        if (isSprinting_) return PLAYER_SPRINT_MULTIPLIER;
        return 1.0f;
    }

    float getEyeHeight() const {
        return currentEyeHeight_ + verticalPos_ + bobVertical_ + landingDip_;
    }

    float getLandingDip() const {
        return landingDip_;
    }

    bool isSliding() const {
        return slideTimer_ > 0.0f;
    }

    float getHorizontalSpeed() const {
        return std::hypot(velocity_.x, velocity_.y);
    }

    void setVelocity(sf::Vector2f vel) {
        velocity_ = vel;
    }

    float getHorizontalBob() const {
        return bobHorizontal_;
    }

    bool isMoving() const {
        return isMoving_;
    }

    void updateSimple(float deltaTime, bool mode3D = false) {
        sf::Vector2f inputDir{0.f, 0.f};

        if (mode3D) {
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::W)) {
                inputDir.x += std::cos(viewAngle_);
                inputDir.y += std::sin(viewAngle_);
            }
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::S)) {
                inputDir.x -= std::cos(viewAngle_);
                inputDir.y -= std::sin(viewAngle_);
            }
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A)) {
                inputDir.x += std::cos(viewAngle_ - M_PI / 2.f);
                inputDir.y += std::sin(viewAngle_ - M_PI / 2.f);
            }
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D)) {
                inputDir.x += std::cos(viewAngle_ + M_PI / 2.f);
                inputDir.y += std::sin(viewAngle_ + M_PI / 2.f);
            }
        } else {
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::W)) inputDir.y -= 1.f;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::S)) inputDir.y += 1.f;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A)) inputDir.x -= 1.f;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D)) inputDir.x += 1.f;
        }

        if (inputDir.x != 0.f || inputDir.y != 0.f) {
            float length = std::sqrt(inputDir.x * inputDir.x + inputDir.y * inputDir.y);
            inputDir /= length; 
            velocity_ += inputDir * acceleration_ * deltaTime;
        }

        velocity_ -= velocity_ * friction_ * deltaTime;

        float currentSpeed = std::sqrt(velocity_.x * velocity_.x + velocity_.y * velocity_.y);
        if (currentSpeed > maxSpeed_) {
            velocity_ = (velocity_ / currentSpeed) * maxSpeed_;
        }

        shape_.move({velocity_.x * deltaTime, velocity_.y * deltaTime});
    }

    void handleMouseLook(float mouseX) {
        if (firstMouse_) {
            lastMouseX_ = mouseX;
            firstMouse_ = false;
            return;
        }
        
        float deltaX = mouseX - lastMouseX_;
        lastMouseX_ = mouseX;

        viewAngle_ += deltaX * mouseSensitivity_;

        while (viewAngle_ < 0) viewAngle_ += 2.0f * M_PI;
        while (viewAngle_ >= 2.0f * M_PI) viewAngle_ -= 2.0f * M_PI;
    }

    void handleKeyboardRotation(float deltaTime) {
        float rotationSpeed = KEYBOARD_ROTATION_SPEED;

        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left)) {
            viewAngle_ -= rotationSpeed * deltaTime;
        }
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right)) {
            viewAngle_ += rotationSpeed * deltaTime;
        }
        
        float pitchSpeed = rotationSpeed * 0.5f;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Up)) {
            pitchAngle_ = std::clamp(pitchAngle_ - pitchSpeed * deltaTime, PITCH_MIN, PITCH_MAX);
        }
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Down)) {
            pitchAngle_ = std::clamp(pitchAngle_ + pitchSpeed * deltaTime, PITCH_MIN, PITCH_MAX);
        }

        while (viewAngle_ < 0) viewAngle_ += 2.0f * M_PI;
        while (viewAngle_ >= 2.0f * M_PI) viewAngle_ -= 2.0f * M_PI;
    }

    void draw(sf::RenderWindow& window) {
        window.draw(shape_);
    }

    sf::Vector2f getPosition() const { return shape_.getPosition(); }
    sf::Vector2f getVelocity() const { return velocity_; }
    float getViewAngle() const { return viewAngle_; }
    float getPitchAngle() const { return pitchAngle_; }
    float getVerticalPos() const { return verticalPos_; }
    float getVerticalVelocity() const { return verticalVelocity_; }
    bool isGrounded() const { return isGrounded_; }
    bool isJumping() const { return isJumping_; }
    bool isSprinting() const { return isSprinting_; }
    bool isCrouching() const { return isCrouching_; }
    float getCurrentEyeHeight() const { return currentEyeHeight_; }
    
    void setPosition(sf::Vector2f pos) { 
        shape_.setPosition(pos); 
    }
    
    void setVerticalPos(float z) { verticalPos_ = z; }
    void setGrounded(bool grounded) { isGrounded_ = grounded; }
    
    void setViewAngle(float angle) {
        constexpr float TWO_PI = 2.0f * static_cast<float>(M_PI);
        viewAngle_ = std::fmod(angle, TWO_PI);
        if (viewAngle_ < 0.0f) viewAngle_ += TWO_PI;
    }
    void setPitchAngle(float pitch) { 
        pitchAngle_ = std::clamp(pitch, PITCH_MIN, PITCH_MAX); 
    }
    void setMouseSensitivity(float sensitivity) { mouseSensitivity_ = sensitivity; }
    void resetMouseTracking() { firstMouse_ = true; }

private:
    sf::Vector2f velocity_;
    sf::RectangleShape shape_;
    float maxSpeed_;
    float acceleration_;    
    float friction_;
    float viewAngle_;
    float pitchAngle_;
    float mouseSensitivity_;
    float lastMouseX_;
    float lastMouseY_;
    bool firstMouse_;
    float verticalPos_;
    float verticalVelocity_;
    bool isGrounded_;
    bool isJumping_;
    bool isSprinting_;
    bool isCrouching_;
    float currentEyeHeight_;
    float targetEyeHeight_;
    float bobPhase_;
    float bobVertical_;
    float bobHorizontal_;
    bool isMoving_;
    float landingDip_ = 0.0f;
    float slideTimer_ = 0.0f;
};