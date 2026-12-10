#pragma once

#include <SFML/Graphics.hpp>
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

class FireEffect {
public:
  // Дефолтные параметры под сетку 320x200 (pixelSize = 6 идеально заполняет
  // VIRTUAL 1920x1200)
  explicit FireEffect(int width = 320, int height = 200, int pixelSize = 6);
  ~FireEffect() = default;

  void update(float deltaTime = 1.0f / 60.0f);
  void render(sf::RenderWindow &window);
  void triggerFlash();

  void enableFuel();
  void disableFuel();

  bool isFlashActive() const;
  void resetFlash();

private:
  int width_, height_, pixelSize_;

  std::vector<uint8_t> firePixels_;
  std::vector<uint8_t> pixelBuffer_;
  std::array<sf::Color, 37> palette_;

  sf::Texture fireTexture_;
  std::unique_ptr<sf::Sprite> fireSprite_;

  bool flashActive_;
  int flashCounter_;
  int flashDuration_;
  bool fuelEnabled_;

  uint32_t rngState_;
  float accumulator_ = 0.0f;

  void initPalette();
  void fuel();
  void stepSimulation();
  void updateTexture();

  inline uint32_t fastRand() {
    uint32_t x = rngState_;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rngState_ = x;
    return x;
  }
};
