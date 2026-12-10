#include "../../include/Rendering/FireEffect.h"
#include "../../include/Utils/settings.h"
#include <algorithm>
#include <iostream>

FireEffect::FireEffect(int width, int height, int pixelSize)
    : width_(width), height_(height), pixelSize_(pixelSize),
      firePixels_(static_cast<size_t>(width) * static_cast<size_t>(height), 0),
      pixelBuffer_(
          static_cast<size_t>(width) * static_cast<size_t>(height) * 4, 0),
      flashActive_(true), flashCounter_(0), flashDuration_(FLASH_DURATION),
      fuelEnabled_(true), rngState_(0x9E3779B9u) {
  initPalette();

  if (fireTexture_.resize({static_cast<unsigned int>(width_),
                           static_cast<unsigned int>(height_)})) {
    fireTexture_.setSmooth(false);
    fireSprite_ = std::make_unique<sf::Sprite>(fireTexture_);
    fireSprite_->setScale({static_cast<float>(pixelSize_),
                           static_cast<float>(pixelSize_)});
  }

  triggerFlash();
  updateTexture();

  std::cout << "[FireEffect] Initialized " << width << "x" << height
            << " (texture-backed)" << std::endl;
}

void FireEffect::initPalette() {
  palette_[0] = sf::Color(0, 0, 0, 0);
  palette_[1] = sf::Color(7, 7, 7, 0);
  palette_[2] = sf::Color(15, 15, 15, 20);
  palette_[3] = sf::Color(31, 15, 7, 60);
  palette_[4] = sf::Color(47, 15, 7);
  palette_[5] = sf::Color(71, 31, 7);
  palette_[6] = sf::Color(87, 31, 7);
  palette_[7] = sf::Color(103, 31, 7);
  palette_[8] = sf::Color(119, 39, 7);
  palette_[9] = sf::Color(143, 47, 7);
  palette_[10] = sf::Color(159, 47, 7);
  palette_[11] = sf::Color(175, 55, 15);
  palette_[12] = sf::Color(191, 63, 15);
  palette_[13] = sf::Color(199, 63, 15);
  palette_[14] = sf::Color(223, 71, 15);
  palette_[15] = sf::Color(223, 71, 15);
  palette_[16] = sf::Color(215, 95, 15);
  palette_[17] = sf::Color(215, 79, 7);
  palette_[18] = sf::Color(215, 87, 7);
  palette_[19] = sf::Color(215, 95, 7);
  palette_[20] = sf::Color(215, 103, 15);
  palette_[21] = sf::Color(207, 111, 15);
  palette_[22] = sf::Color(207, 119, 15);
  palette_[23] = sf::Color(207, 127, 15);
  palette_[24] = sf::Color(199, 135, 23);
  palette_[25] = sf::Color(199, 143, 23);
  palette_[26] = sf::Color(199, 151, 31);
  palette_[27] = sf::Color(191, 159, 31);
  palette_[28] = sf::Color(191, 167, 39);
  palette_[29] = sf::Color(191, 175, 39);
  palette_[30] = sf::Color(191, 183, 47);
  palette_[31] = sf::Color(183, 191, 47);
  palette_[32] = sf::Color(183, 191, 55);
  palette_[33] = sf::Color(183, 191, 63);
  palette_[34] = sf::Color(183, 191, 71);
  palette_[35] = sf::Color(255, 255, 255);
  palette_[36] = sf::Color(255, 255, 255);
}

void FireEffect::fuel() {
  const uint8_t val = fuelEnabled_ ? 36 : 0;
  const size_t base = static_cast<size_t>(height_ - 1) * width_;
  for (int x = 0; x < width_; ++x) {
    firePixels_[base + x] = val;
  }
}

void FireEffect::stepSimulation() {
  if (flashActive_) {
    flashCounter_++;
    if (flashCounter_ > flashDuration_) {
      flashActive_ = false;
    }
  }

  fuel();

  uint8_t *pixels = firePixels_.data();
  for (int y = 1; y < height_; ++y) {
    const int rowOffset = y * width_;
    const int dstRowOffset = (y - 1) * width_;
    for (int x = 0; x < width_; ++x) {
      const uint8_t heat = pixels[rowOffset + x];
      if (heat == 0) {
        pixels[dstRowOffset + x] = 0;
        continue;
      }

      const uint32_t r = fastRand();
      const int decay = static_cast<int>(r & 1u);
      const int drift = static_cast<int>((r >> 1) % 3u) - 1;
      const int destX = x + drift;
      if (destX >= 0 && destX < width_) {
        pixels[dstRowOffset + destX] =
            (heat > decay) ? static_cast<uint8_t>(heat - decay) : 0;
      }
    }
  }
}

void FireEffect::update(float deltaTime) {
  constexpr float FIXED_STEP = 1.0f / 60.0f;
  accumulator_ += std::min(deltaTime, 0.05f);

  bool stepped = false;
  int steps = 0;
  while (accumulator_ >= FIXED_STEP && steps < 2) {
    stepSimulation();
    accumulator_ -= FIXED_STEP;
    stepped = true;
    steps++;
  }

  if (stepped) {
    updateTexture();
  }
}

void FireEffect::updateTexture() {
  const size_t total = static_cast<size_t>(width_) * static_cast<size_t>(height_);
  uint8_t *dst = pixelBuffer_.data();
  const uint8_t *src = firePixels_.data();

  for (size_t i = 0; i < total; ++i) {
    const sf::Color &c = palette_[std::min<uint8_t>(src[i], 36)];
    const size_t idx = i * 4;
    dst[idx + 0] = c.r;
    dst[idx + 1] = c.g;
    dst[idx + 2] = c.b;
    dst[idx + 3] = c.a;
  }

  fireTexture_.update(dst);
}

void FireEffect::triggerFlash() {
  for (auto &px : firePixels_) {
    px = static_cast<uint8_t>(20u + (fastRand() % 17u));
  }
  flashActive_ = true;
  flashCounter_ = 0;
}

void FireEffect::render(sf::RenderWindow &window) {
  if (fireSprite_) {
    window.draw(*fireSprite_);
  }
}

void FireEffect::enableFuel() { fuelEnabled_ = true; }
void FireEffect::disableFuel() { fuelEnabled_ = false; }
void FireEffect::resetFlash() {
  flashActive_ = true;
  flashCounter_ = 0;
}
bool FireEffect::isFlashActive() const { return flashActive_; }
