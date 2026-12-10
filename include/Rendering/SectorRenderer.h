#pragma once
#include "../Core/ResourceManager.h"
#include "../Entities/Target.h"
#include "../Utils/settings.h"
#include "../World/Sector.h"
#include "../World/SectorMap.h"
#include "../World/Wall.h"
#include <SFML/Graphics.hpp>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

struct RenderContext {
  float projectionDistance;
  float screenCenterY;
  float playerEyeZ;
  float fov;
};

struct RaycastResult {
  const Wall *wall = nullptr;
  float distance = 0.0f;
  bool hitSide = false;
  const Sector *sector = nullptr;
  bool hit = false;
};

struct ClipRegion {
  float top;
  float bottom;

  bool isEmpty() const { return top >= bottom; }
};

struct WallGeometry {
  float topY;
  float bottomY;
  float textureX;
  float screenScaleFactor;
};

enum class SurfaceMaterial { Default, Wood, Glass, Metal };

struct WallRaycastHit {
  bool hit = false;
  const Wall *wall = nullptr;
  const Sector *sector = nullptr;
  sf::Vector2f hitPoint{0.0f, 0.0f};
  float hitZ = 0.0f;
  float distance = 0.0f;
  float distAlongWall = 0.0f;
  std::string textureName;
  SurfaceMaterial material = SurfaceMaterial::Default;
  bool hitFloorOrCeiling = false;
};

struct BulletDecal {
  const Wall *wall = nullptr;
  float distAlongWall = 0.0f;
  float worldZ = 0.0f;
  float halfWidthXY = 6.0f;  // 12 XY units wide
  float halfHeightZ = 0.15f; // 0.30 Z units tall (1:1 circle on 480x300)
  const sf::Texture *texture = nullptr;
  sf::IntRect texRect;
};

class SectorRenderer {
public:
  SectorRenderer(int screenWidth, int screenHeight);
  ~SectorRenderer() = default;

  void setTexture(const sf::Texture *texture);
  void setRenderDistance(float distance);

  const sf::Texture *getTextureByName(const std::string &textureName) const;

  void render(sf::RenderTarget &target, const SectorMap &map,
              sf::Vector2f playerPos, float playerAngle,
              const Sector *currentSector, float fov = FOV_RADIANS,
              float playerHeight = 0.5f, float pitch = 0.0f,
              const std::vector<Target> *targets = nullptr);

  WallRaycastHit raycastWall(const Sector *startSector, sf::Vector2f origin,
                             float playerAngle, float playerEyeZ, float pitch,
                             float fov = FOV_RADIANS) const;

  void addBulletDecal(const WallRaycastHit &hit);
  void clearDecals();
  size_t getDecalCount() const { return decalOrder_.size(); }

private:
  struct CachedPixelTexture {
    std::vector<uint8_t> rgba;
    unsigned int width = 0;
    unsigned int height = 0;
  };

  struct ColumnDepthEvent {
    float perpDist = 0.0f;
    bool isSolid = true;
    float portalTop = 0.0f;
    float portalBottom = 0.0f;
  };

  struct VisibleTarget {
    const Target *entity;
    float perpDist;
    float lateral;
  };

  int screenWidth_;
  int screenHeight_;
  float renderDistance_;
  float currentPitch_;
  const sf::Texture *wallTexture_;
  mutable sf::Texture *targetTexture_ = nullptr;

  mutable std::unordered_map<std::string, const sf::Texture *> textureCache_;
  mutable std::unordered_map<std::string, CachedPixelTexture> flatPixelCache_;
  mutable std::string lastFlatTexName_;
  mutable const CachedPixelTexture *lastFlatTexPtr_ = nullptr;

  std::unordered_map<const sf::Texture *, std::vector<sf::Vertex>>
      textureBatches_;
  std::unordered_map<const sf::Texture *, std::vector<sf::Vertex>>
      decalBatches_;

  std::vector<VisibleTarget> visibleTargets_;
  std::vector<sf::Vertex> targetVerts_;
  std::vector<sf::Vertex> markVerts_;

  std::unordered_map<const Wall *, std::vector<BulletDecal>> wallDecals_;
  std::deque<const Wall *> decalOrder_;
  static constexpr size_t MAX_DECALS = 256;

  std::vector<uint8_t> flatPixels_;
  sf::Texture flatTexture_;
  std::unique_ptr<sf::Sprite> flatSprite_;

  std::vector<std::vector<ColumnDepthEvent>> columnEvents_;

  void drawBackground(sf::RenderTarget &target, const Sector *sector);
  void renderColumn(int x, const RenderContext &context,
                    const Sector *currentSector, sf::Vector2f playerPos,
                    sf::Vector2f rayDir, float cosCorrection);

  void rasterizeFlatColumn(int x, int yStart, int yEnd,
                           const RenderContext &context,
                           const Sector &sector, sf::Vector2f playerPos,
                           sf::Vector2f rayDir, float cosCorrection,
                           bool isCeiling);

  const CachedPixelTexture *
  getFlatPixelTexture(const std::string &textureName) const;

  RaycastResult findClosestWall(const Sector &sector, sf::Vector2f origin,
                                sf::Vector2f direction) const;

  WallGeometry calculateWallGeometry(const RenderContext &context,
                                     float distance, const Sector &sector,
                                     const Wall &wall, sf::Vector2f hitPoint,
                                     bool hitSide) const;

  sf::Color calculateWallColor(float distance, const Sector &sector,
                               bool hitSide) const;

  void renderSolidWall(int x, const ClipRegion &clip, const WallGeometry &geom,
                       sf::Color color, const Wall *wall,
                       float hitDistAlongWall, float correctedDist,
                       const RenderContext &context);

  void renderPortalWalls(int x, const ClipRegion &clip,
                         const RenderContext &context,
                         const Sector &currentSector,
                         const Sector &neighborSector,
                         const WallGeometry &geom, sf::Color color,
                         float distance, const Wall *wall,
                         float hitDistAlongWall);

  void collectWallDecals(int x, float segTop, float segBottom, const Wall *wall,
                         float hitDistAlongWall, float correctedDist,
                         const RenderContext &context, sf::Color color);

  void renderTargets(sf::RenderTarget &target, const RenderContext &context,
                     sf::Vector2f playerPos, float playerAngle,
                     const std::vector<Target> &targets);

  ClipRegion calculatePortalClip(const ClipRegion &currentClip,
                                 float currentCeilingY, float currentFloorY,
                                 float neighborCeilingY,
                                 float neighborFloorY) const;

  void drawWallSegment(int x, float top, float bottom, const WallGeometry &geom,
                       sf::Color color);

  void drawWallSegmentWithTexture(int x, float top, float bottom,
                                  const WallGeometry &geom, sf::Color color,
                                  const sf::Texture *texture);

  bool checkRayWallIntersection(sf::Vector2f origin, sf::Vector2f direction,
                                const Wall &wall, float &distance,
                                bool &side) const;

  float calculateDistAlongWall(const Wall &wall, sf::Vector2f hitPoint) const;
  float calculateTextureX(const Wall &wall, sf::Vector2f hitPoint) const;
  static SurfaceMaterial detectMaterial(const std::string &textureName);
};
