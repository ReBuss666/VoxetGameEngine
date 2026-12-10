#include "../../include/Rendering/SectorRenderer.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <vector>

SectorRenderer::SectorRenderer(int screenWidth, int screenHeight)
    : screenWidth_(screenWidth), screenHeight_(screenHeight),
      renderDistance_(RAYCASTER_RENDER_DISTANCE), currentPitch_(0.0f),
      wallTexture_(nullptr) {
  flatPixels_.assign(static_cast<size_t>(screenWidth_) *
                         static_cast<size_t>(screenHeight_) * 4,
                     0);
  if (flatTexture_.resize({static_cast<unsigned int>(screenWidth_),
                           static_cast<unsigned int>(screenHeight_)})) {
    flatTexture_.setSmooth(false);
    flatSprite_ = std::make_unique<sf::Sprite>(flatTexture_);
  }

  columnEvents_.resize(static_cast<size_t>(screenWidth_));
  for (auto &ev : columnEvents_) {
    ev.reserve(8);
  }
  visibleTargets_.reserve(32);
  targetVerts_.reserve(static_cast<size_t>(screenWidth_) * 6);
  markVerts_.reserve(256);

  std::cout << "[SectorRenderer] Created (" << screenWidth_ << "x"
            << screenHeight_ << ")" << std::endl;
}

void SectorRenderer::setTexture(const sf::Texture *texture) {
  wallTexture_ = texture;
}

void SectorRenderer::setRenderDistance(float distance) {
  renderDistance_ = distance;
}

const sf::Texture *
SectorRenderer::getTextureByName(const std::string &textureName) const {
  if (textureName.empty()) {
    return wallTexture_;
  }

  auto it = textureCache_.find(textureName);
  if (it != textureCache_.end()) {
    return it->second;
  }

  std::string texPath = "assets/textures/walls/" + textureName;
  const sf::Texture *tex = ResourceManager::getInstance().getTexture(texPath);

  if (tex) {
    const_cast<sf::Texture *>(tex)->setRepeated(true);
    const_cast<sf::Texture *>(tex)->setSmooth(false);
    textureCache_[textureName] = tex;
    return tex;
  }

  textureCache_[textureName] = wallTexture_;
  return wallTexture_;
}

const SectorRenderer::CachedPixelTexture *
SectorRenderer::getFlatPixelTexture(const std::string &textureName) const {
  if (textureName.empty()) {
    return nullptr;
  }

  if (textureName == lastFlatTexName_) {
    return lastFlatTexPtr_;
  }

  auto it = flatPixelCache_.find(textureName);
  if (it != flatPixelCache_.end()) {
    lastFlatTexName_ = textureName;
    lastFlatTexPtr_ = it->second.rgba.empty() ? nullptr : &it->second;
    return lastFlatTexPtr_;
  }

  CachedPixelTexture cached;
  sf::Image img;
  std::string texPath = "assets/textures/walls/" + textureName;
  if (img.loadFromFile(texPath)) {
    sf::Vector2u sz = img.getSize();
    if (sz.x > 0 && sz.y > 0) {
      cached.width = sz.x;
      cached.height = sz.y;
      const uint8_t *ptr = img.getPixelsPtr();
      cached.rgba.assign(ptr, ptr + static_cast<size_t>(sz.x) * sz.y * 4);
    }
  } else {
    std::cerr << "[SectorRenderer] Failed to load flat texture: " << texPath
              << std::endl;
  }

  auto [inserted, _] =
      flatPixelCache_.emplace(textureName, std::move(cached));
  lastFlatTexName_ = textureName;
  lastFlatTexPtr_ = inserted->second.rgba.empty() ? nullptr : &inserted->second;
  return lastFlatTexPtr_;
}

SurfaceMaterial
SectorRenderer::detectMaterial(const std::string &textureName) {
  std::string lower;
  lower.reserve(textureName.size());
  for (unsigned char c : textureName) {
    lower.push_back(static_cast<char>(std::tolower(c)));
  }

  if (lower.find("glass") != std::string::npos) {
    return SurfaceMaterial::Glass;
  }
  if (lower.find("wood") != std::string::npos ||
      lower.find("plank") != std::string::npos) {
    return SurfaceMaterial::Wood;
  }
  return SurfaceMaterial::Metal;
}

WallRaycastHit SectorRenderer::raycastWall(const Sector *startSector,
                                           sf::Vector2f origin,
                                           float playerAngle, float playerEyeZ,
                                           float pitch, float fov) const {
  WallRaycastHit hitOut;
  if (!startSector) {
    return hitOut;
  }

  sf::Vector2f rayDir(std::cos(playerAngle), std::sin(playerAngle));
  float raySlopeZ = -(pitch * std::tan(fov * 0.5f)) / TILE_SIZE;

  const Sector *sector = startSector;
  sf::Vector2f rayOrigin = origin;
  float totalDistance = 0.0f;
  const float maxDistance = renderDistance_ * TILE_SIZE;
  const int maxPortals = 16;

  for (int portalDepth = 0; portalDepth < maxPortals && sector; ++portalDepth) {
    const RaycastResult result = findClosestWall(*sector, rayOrigin, rayDir);
    if (!result.hit || !result.wall) {
      break;
    }

    float hitDist = totalDistance + result.distance;
    if (hitDist > maxDistance) {
      break;
    }

    sf::Vector2f hitPoint = rayOrigin + rayDir * result.distance;
    float hitZ = playerEyeZ + raySlopeZ * hitDist;

    // Check floor hit before reaching the wall
    if (hitZ < sector->getFloorHeight() && raySlopeZ < -1e-6f) {
      float floorDist = (sector->getFloorHeight() - playerEyeZ) / raySlopeZ;
      if (floorDist >= 0.0f && floorDist <= hitDist) {
        hitOut.hit = true;
        hitOut.hitFloorOrCeiling = true;
        hitOut.sector = sector;
        hitOut.distance = floorDist;
        hitOut.hitZ = sector->getFloorHeight();
        hitOut.hitPoint = origin + rayDir * floorDist;
        return hitOut;
      }
    }

    // Check ceiling hit before reaching the wall
    if (hitZ > sector->getCeilingHeight() && raySlopeZ > 1e-6f) {
      float ceilDist = (sector->getCeilingHeight() - playerEyeZ) / raySlopeZ;
      if (ceilDist >= 0.0f && ceilDist <= hitDist) {
        hitOut.hit = true;
        hitOut.hitFloorOrCeiling = true;
        hitOut.sector = sector;
        hitOut.distance = ceilDist;
        hitOut.hitZ = sector->getCeilingHeight();
        hitOut.hitPoint = origin + rayDir * ceilDist;
        return hitOut;
      }
    }

    auto fillWallHit = [&](const std::string &texName) {
      hitOut.hit = true;
      hitOut.hitFloorOrCeiling = false;
      hitOut.wall = result.wall;
      hitOut.sector = sector;
      hitOut.hitPoint = hitPoint;
      hitOut.hitZ = hitZ;
      hitOut.distance = hitDist;
      hitOut.distAlongWall = calculateDistAlongWall(*result.wall, hitPoint);
      hitOut.textureName = texName;
      hitOut.material = detectMaterial(texName);
    };

    if (result.wall->isSolid() || !result.wall->getNeighborSector()) {
      fillWallHit(result.wall->getMiddleTexture());
      return hitOut;
    }

    Sector *neighbor = result.wall->getNeighborSector();
    if (neighbor->getCeilingHeight() < sector->getCeilingHeight() &&
        hitZ >= neighbor->getCeilingHeight()) {
      fillWallHit(result.wall->getUpperTexture());
      return hitOut;
    }

    if (neighbor->getFloorHeight() > sector->getFloorHeight() &&
        hitZ <= neighbor->getFloorHeight()) {
      fillWallHit(result.wall->getLowerTexture());
      return hitOut;
    }

    // Ray passes through portal opening
    totalDistance = hitDist;
    rayOrigin = hitPoint + rayDir * 0.1f;
    sector = neighbor;
  }

  return hitOut;
}

void SectorRenderer::addBulletDecal(const WallRaycastHit &hit) {
  if (!hit.hit || hit.hitFloorOrCeiling || !hit.wall) {
    return;
  }

  const char *hitmapPath = Assets::HITMAP_METAL;
  int gridCols = 8;
  int gridRows = 8;

  if (hit.material == SurfaceMaterial::Glass) {
    hitmapPath = Assets::HITMAP_GLASS;
    gridCols = 4;
    gridRows = 4;
  } else if (hit.material == SurfaceMaterial::Wood) {
    hitmapPath = Assets::HITMAP_WOOD;
    gridCols = 4;
    gridRows = 4;
  }

  sf::Texture *tex = ResourceManager::getInstance().getTexture(hitmapPath);
  if (!tex) {
    return;
  }
  tex->setSmooth(false);

  sf::Vector2u sz = tex->getSize();
  int cellW = static_cast<int>(sz.x) / gridCols;
  int cellH = static_cast<int>(sz.y) / gridRows;
  int totalCells = gridCols * gridRows;
  int idx = std::rand() % std::max(1, totalCells);
  int col = idx % gridCols;
  int row = idx / gridCols;

  BulletDecal decal;
  decal.wall = hit.wall;
  decal.distAlongWall = hit.distAlongWall;
  decal.worldZ = hit.hitZ;
  decal.halfWidthXY = (hit.material == SurfaceMaterial::Glass) ? 8.0f : 6.0f;
  decal.halfHeightZ = (hit.material == SurfaceMaterial::Glass) ? 0.20f : 0.15f;
  decal.texture = tex;
  decal.texRect = sf::IntRect({col * cellW, row * cellH}, {cellW, cellH});

  wallDecals_[hit.wall].push_back(decal);
  decalOrder_.push_back(hit.wall);

  while (decalOrder_.size() > MAX_DECALS) {
    const Wall *oldWall = decalOrder_.front();
    decalOrder_.pop_front();
    auto it = wallDecals_.find(oldWall);
    if (it != wallDecals_.end() && !it->second.empty()) {
      it->second.erase(it->second.begin());
      if (it->second.empty()) {
        wallDecals_.erase(it);
      }
    }
  }
}

void SectorRenderer::clearDecals() {
  wallDecals_.clear();
  decalOrder_.clear();
}

void SectorRenderer::render(sf::RenderTarget &target, const SectorMap &map,
                            sf::Vector2f playerPos, float playerAngle,
                            const Sector *currentSector, float fov,
                            float playerHeight, float pitch,
                            const std::vector<Target> *targets) {
  (void)map;
  currentPitch_ = pitch;
  drawBackground(target, currentSector);

  if (!currentSector) {
    return;
  }

  for (auto &pair : textureBatches_) {
    pair.second.clear();
  }
  for (auto &pair : decalBatches_) {
    pair.second.clear();
  }
  std::memset(flatPixels_.data(), 0, flatPixels_.size());
  for (auto &evList : columnEvents_) {
    evList.clear();
  }

  const float tanHalfFov = std::tan(fov * 0.5f);
  RenderContext context;
  context.fov = fov;
  context.playerEyeZ = playerHeight;
  context.projectionDistance = (screenHeight_ * 0.5f) / tanHalfFov;
  float pitchOffset = pitch * screenHeight_ * 0.5f;
  context.screenCenterY = screenHeight_ * 0.5f - pitchOffset;

  // Camera-plane ray generation (eliminates 480x atan/tan/cos/sin per frame)
  const float dirX = std::cos(playerAngle);
  const float dirY = std::sin(playerAngle);
  const float planeX = -dirY * tanHalfFov;
  const float planeY = dirX * tanHalfFov;
  const float invWidth = 2.0f / static_cast<float>(screenWidth_);

  for (int x = 0; x < screenWidth_; ++x) {
    const float cameraX = static_cast<float>(x) * invWidth - 1.0f;
    const float rx = dirX + planeX * cameraX;
    const float ry = dirY + planeY * cameraX;
    const float invLen = 1.0f / std::sqrt(rx * rx + ry * ry);
    const sf::Vector2f rayDir(rx * invLen, ry * invLen);

    renderColumn(x, context, currentSector, playerPos, rayDir, invLen);
  }

  // Draw textured floor & ceiling layer
  if (flatSprite_) {
    flatTexture_.update(flatPixels_.data());
    target.draw(*flatSprite_);
  }

  // Draw all wall texture batches
  for (const auto &pair : textureBatches_) {
    const sf::Texture *tex = pair.first;
    const std::vector<sf::Vertex> &vertices = pair.second;
    if (!vertices.empty() && tex) {
      sf::RenderStates states;
      states.texture = tex;
      target.draw(vertices.data(), vertices.size(),
                  sf::PrimitiveType::Triangles, states);
    }
  }

  // Draw bullet hole decals over walls
  for (const auto &pair : decalBatches_) {
    const sf::Texture *tex = pair.first;
    const std::vector<sf::Vertex> &vertices = pair.second;
    if (!vertices.empty() && tex) {
      sf::RenderStates states;
      states.texture = tex;
      target.draw(vertices.data(), vertices.size(),
                  sf::PrimitiveType::Triangles, states);
    }
  }

  // Draw target entities with portal-accurate occlusion
  if (targets && !targets->empty()) {
    renderTargets(target, context, playerPos, playerAngle, *targets);
  }
}

void SectorRenderer::rasterizeFlatColumn(int x, int yStart, int yEnd,
                                         const RenderContext &context,
                                         const Sector &sector,
                                         sf::Vector2f playerPos,
                                         sf::Vector2f rayDir,
                                         float cosCorrection, bool isCeiling) {
  if (yStart > yEnd) {
    return;
  }

  const std::string &texName =
      isCeiling ? sector.getCeilingTexture() : sector.getFloorTexture();
  if (texName.empty()) {
    return;
  }

  const CachedPixelTexture *ftex = getFlatPixelTexture(texName);
  if (!ftex || ftex->width == 0 || ftex->height == 0) {
    return;
  }

  float eyeDelta = isCeiling ? (sector.getCeilingHeight() - context.playerEyeZ)
                             : (context.playerEyeZ - sector.getFloorHeight());
  if (eyeDelta <= 0.001f) {
    return;
  }

  const float lightFactor = sector.getLightLevel() / 255.0f;
  const float num = eyeDelta * context.projectionDistance * TILE_SIZE;
  const int texW = static_cast<int>(ftex->width);
  const int texH = static_cast<int>(ftex->height);
  const uint8_t *src = ftex->rgba.data();
  uint8_t *dst = flatPixels_.data();

  const float invCos = 1.0f / cosCorrection;
  const float stepX = rayDir.x * invCos;
  const float stepY = rayDir.y * invCos;
  const float invRenderDistTile = 1.0f / (renderDistance_ * TILE_SIZE);
  const bool potW = (texW & (texW - 1)) == 0;
  const bool potH = (texH & (texH - 1)) == 0;
  const int maskW = texW - 1;
  const int maskH = texH - 1;

  yStart = std::max(0, yStart);
  yEnd = std::min(screenHeight_ - 1, yEnd);

  for (int y = yStart; y <= yEnd; ++y) {
    float dy = isCeiling ? (context.screenCenterY - static_cast<float>(y))
                         : (static_cast<float>(y) - context.screenCenterY);
    if (dy <= 0.1f) {
      continue;
    }

    const float perpDist = num / dy;
    const float wx = playerPos.x + stepX * perpDist;
    const float wy = playerPos.y + stepY * perpDist;

    const int iwx = static_cast<int>(std::floor(wx));
    const int iwy = static_cast<int>(std::floor(wy));
    int tx = potW ? (iwx & maskW) : (iwx % texW);
    if (!potW && tx < 0)
      tx += texW;
    int ty = potH ? (iwy & maskH) : (iwy % texH);
    if (!potH && ty < 0)
      ty += texH;

    const float shade =
        std::max(0.25f, 1.0f - (perpDist * invRenderDistTile)) * lightFactor;

    const size_t srcIdx = (static_cast<size_t>(ty) * texW + tx) * 4;
    const size_t dstIdx =
        (static_cast<size_t>(y) * screenWidth_ + static_cast<size_t>(x)) * 4;

    dst[dstIdx + 0] = static_cast<uint8_t>(src[srcIdx + 0] * shade);
    dst[dstIdx + 1] = static_cast<uint8_t>(src[srcIdx + 1] * shade);
    dst[dstIdx + 2] = static_cast<uint8_t>(src[srcIdx + 2] * shade);
    dst[dstIdx + 3] = 255;
  }
}

void SectorRenderer::renderColumn(int x, const RenderContext &context,
                                  const Sector *currentSector,
                                  sf::Vector2f playerPos, sf::Vector2f rayDir,
                                  float cosCorrection) {
  ClipRegion clip{0.0f, static_cast<float>(screenHeight_)};

  const Sector *sector = currentSector;
  sf::Vector2f rayOrigin = playerPos;
  float totalDistance = 0.0f;
  const int maxPortals = 8;

  for (int portalDepth = 0; portalDepth < maxPortals && sector; ++portalDepth) {
    const RaycastResult result = findClosestWall(*sector, rayOrigin, rayDir);

    if (!result.hit) {
      // Still rasterize open floor/ceiling up to horizon
      int fyStart = std::max(static_cast<int>(std::floor(clip.top)),
                             static_cast<int>(std::ceil(context.screenCenterY)) +
                                 1);
      int fyEnd = std::min(screenHeight_ - 1,
                           static_cast<int>(std::ceil(clip.bottom)));
      rasterizeFlatColumn(x, fyStart, fyEnd, context, *sector, playerPos,
                          rayDir, cosCorrection, false);
      break;
    }

    totalDistance += result.distance;
    const float correctedDist = std::max(0.1f, totalDistance * cosCorrection);
    const sf::Vector2f hitPoint = rayOrigin + rayDir * result.distance;
    const float hitDistAlongWall =
        calculateDistAlongWall(*result.wall, hitPoint);
    const WallGeometry geom =
        calculateWallGeometry(context, correctedDist, *sector, *result.wall,
                              hitPoint, result.hitSide);
    const sf::Color color =
        calculateWallColor(correctedDist, *sector, result.hitSide);

    // Rasterize current sector's visible floor below geom.bottomY
    {
      int fyStart =
          std::max(static_cast<int>(std::floor(std::max(clip.top, geom.bottomY))) -
                       1,
                   static_cast<int>(std::ceil(context.screenCenterY)) + 1);
      int fyEnd = std::min(screenHeight_ - 1,
                           static_cast<int>(std::ceil(clip.bottom)));
      rasterizeFlatColumn(x, fyStart, fyEnd, context, *sector, playerPos,
                          rayDir, cosCorrection, false);
    }

    // Rasterize current sector's visible ceiling above geom.topY
    {
      int cyStart = std::max(0, static_cast<int>(std::floor(clip.top)));
      int cyEnd = std::min(
          static_cast<int>(std::ceil(std::min(clip.bottom, geom.topY))) + 1,
          static_cast<int>(std::floor(context.screenCenterY)) - 1);
      rasterizeFlatColumn(x, cyStart, cyEnd, context, *sector, playerPos,
                          rayDir, cosCorrection, true);
    }

    if (result.wall->isPortal()) {
      Sector *neighbor = result.wall->getNeighborSector();
      if (!neighbor) {
        renderSolidWall(x, clip, geom, color, result.wall, hitDistAlongWall,
                        correctedDist, context);
        columnEvents_[x].push_back({correctedDist, true, 0.0f, 0.0f});
        break;
      }

      renderPortalWalls(x, clip, context, *sector, *neighbor, geom, color,
                        correctedDist, result.wall, hitDistAlongWall);

      const float WORLD_SCALE = TILE_SIZE;
      const float neighborFloorY =
          context.screenCenterY -
          (neighbor->getFloorHeight() - context.playerEyeZ) *
              context.projectionDistance * WORLD_SCALE / correctedDist;
      const float neighborCeilingY =
          context.screenCenterY -
          (neighbor->getCeilingHeight() - context.playerEyeZ) *
              context.projectionDistance * WORLD_SCALE / correctedDist;

      const ClipRegion newClip = calculatePortalClip(
          clip, geom.topY, geom.bottomY, neighborCeilingY, neighborFloorY);

      columnEvents_[x].push_back(
          {correctedDist, false, newClip.top, newClip.bottom});

      if (newClip.isEmpty()) {
        break;
      }

      clip = newClip;
      rayOrigin = hitPoint + rayDir * 0.1f;
      sector = neighbor;
    } else {
      renderSolidWall(x, clip, geom, color, result.wall, hitDistAlongWall,
                      correctedDist, context);
      columnEvents_[x].push_back({correctedDist, true, 0.0f, 0.0f});
      break;
    }
  }
}

RaycastResult SectorRenderer::findClosestWall(const Sector &sector,
                                              sf::Vector2f origin,
                                              sf::Vector2f direction) const {
  RaycastResult result;
  result.distance = renderDistance_ * TILE_SIZE;
  result.sector = &sector;

  const float MIN_DISTANCE = 0.01f;

  for (const auto &wall : sector.getWalls()) {
    float dist = 0.0f;
    bool side = false;

    if (checkRayWallIntersection(origin, direction, wall, dist, side)) {
      if (dist > MIN_DISTANCE && dist < result.distance) {
        result.distance = dist;
        result.wall = &wall;
        result.hitSide = side;
        result.hit = true;
      }
    }
  }

  return result;
}

WallGeometry SectorRenderer::calculateWallGeometry(
    const RenderContext &context, float distance, const Sector &sector,
    const Wall &wall, sf::Vector2f hitPoint, bool hitSide) const {
  (void)hitSide;
  const float WORLD_SCALE = TILE_SIZE;
  const float floorHeight = sector.getFloorHeight();
  const float ceilingHeight = sector.getCeilingHeight();

  WallGeometry geom;
  geom.bottomY = context.screenCenterY - (floorHeight - context.playerEyeZ) *
                                             context.projectionDistance *
                                             WORLD_SCALE / distance;
  geom.topY = context.screenCenterY - (ceilingHeight - context.playerEyeZ) *
                                          context.projectionDistance *
                                          WORLD_SCALE / distance;

  const float wallScreenHeight = std::max(0.1f, geom.bottomY - geom.topY);
  const float textureHeight =
      wallTexture_ ? static_cast<float>(wallTexture_->getSize().y) : 64.f;
  const float zoomFactor = 2.f;
  geom.screenScaleFactor = (textureHeight * zoomFactor) / wallScreenHeight;
  geom.textureX = calculateTextureX(wall, hitPoint);

  return geom;
}

sf::Color SectorRenderer::calculateWallColor(float distance,
                                             const Sector &sector,
                                             bool hitSide) const {
  const float worldDist = distance / TILE_SIZE;
  float brightness = std::max(0.3f, 1.0f - (worldDist / renderDistance_));

  if (hitSide) {
    brightness *= 0.7f;
  }

  brightness *= (sector.getLightLevel() / 255.0f);
  const uint8_t colorValue = static_cast<uint8_t>(255 * brightness);

  return sf::Color(colorValue, colorValue, colorValue);
}

void SectorRenderer::collectWallDecals(int x, float segTop, float segBottom,
                                       const Wall *wall, float hitDistAlongWall,
                                       float correctedDist,
                                       const RenderContext &context,
                                       sf::Color color) {
  if (!wall || segTop >= segBottom) {
    return;
  }

  auto it = wallDecals_.find(wall);
  if (it == wallDecals_.end() || it->second.empty()) {
    return;
  }

  const float left = static_cast<float>(x);
  const float right = left + 1.0f;

  for (const auto &decal : it->second) {
    if (!decal.texture) {
      continue;
    }

    float u = (hitDistAlongWall - (decal.distAlongWall - decal.halfWidthXY)) /
              (2.0f * decal.halfWidthXY);
    if (u < 0.0f || u > 1.0f) {
      continue;
    }

    float decTopY = context.screenCenterY -
                    (decal.worldZ + decal.halfHeightZ - context.playerEyeZ) *
                        context.projectionDistance * TILE_SIZE / correctedDist;
    float decBotY = context.screenCenterY -
                    (decal.worldZ - decal.halfHeightZ - context.playerEyeZ) *
                        context.projectionDistance * TILE_SIZE / correctedDist;

    float drawTop = std::max(segTop, decTopY);
    float drawBot = std::min(segBottom, decBotY);
    if (drawTop >= drawBot) {
      continue;
    }

    float denom = std::max(0.001f, decBotY - decTopY);
    float vStart = (drawTop - decTopY) / denom;
    float vEnd = (drawBot - decTopY) / denom;

    float tx = static_cast<float>(decal.texRect.position.x) +
               u * static_cast<float>(decal.texRect.size.x);
    float ty0 = static_cast<float>(decal.texRect.position.y) +
                vStart * static_cast<float>(decal.texRect.size.y);
    float ty1 = static_cast<float>(decal.texRect.position.y) +
                vEnd * static_cast<float>(decal.texRect.size.y);

    auto &batch = decalBatches_[decal.texture];
    sf::Vertex v1, v2, v3, v4, v5, v6;
    v1.position = {left, drawTop};
    v1.color = color;
    v1.texCoords = {tx, ty0};
    v2.position = {left, drawBot};
    v2.color = color;
    v2.texCoords = {tx, ty1};
    v3.position = {right, drawTop};
    v3.color = color;
    v3.texCoords = {tx, ty0};
    v4.position = {right, drawTop};
    v4.color = color;
    v4.texCoords = {tx, ty0};
    v5.position = {left, drawBot};
    v5.color = color;
    v5.texCoords = {tx, ty1};
    v6.position = {right, drawBot};
    v6.color = color;
    v6.texCoords = {tx, ty1};

    batch.push_back(v1);
    batch.push_back(v2);
    batch.push_back(v3);
    batch.push_back(v4);
    batch.push_back(v5);
    batch.push_back(v6);
  }
}

void SectorRenderer::renderSolidWall(int x, const ClipRegion &clip,
                                     const WallGeometry &geom, sf::Color color,
                                     const Wall *wall, float hitDistAlongWall,
                                     float correctedDist,
                                     const RenderContext &context) {
  const float wallTop = std::max(clip.top, geom.topY);
  const float wallBottom = std::min(clip.bottom, geom.bottomY);

  if (wallTop < wallBottom) {
    if (wall) {
      const std::string &texName = wall->getMiddleTexture();
      const sf::Texture *currentTex = getTextureByName(texName);
      if (currentTex) {
        drawWallSegmentWithTexture(x, wallTop, wallBottom, geom, color,
                                   currentTex);
      } else {
        drawWallSegment(x, wallTop, wallBottom, geom, color);
      }
      collectWallDecals(x, wallTop, wallBottom, wall, hitDistAlongWall,
                        correctedDist, context, color);
      return;
    }
    drawWallSegment(x, wallTop, wallBottom, geom, color);
  }
}

void SectorRenderer::renderPortalWalls(
    int x, const ClipRegion &clip, const RenderContext &context,
    const Sector &currentSector, const Sector &neighborSector,
    const WallGeometry &geom, sf::Color color, float distance, const Wall *wall,
    float hitDistAlongWall) {
  const float WORLD_SCALE = TILE_SIZE;
  const float neighborFloor = neighborSector.getFloorHeight();
  const float neighborCeiling = neighborSector.getCeilingHeight();

  const float neighborFloorY =
      context.screenCenterY - (neighborFloor - context.playerEyeZ) *
                                  context.projectionDistance * WORLD_SCALE /
                                  distance;
  const float neighborCeilingY =
      context.screenCenterY - (neighborCeiling - context.playerEyeZ) *
                                  context.projectionDistance * WORLD_SCALE /
                                  distance;

  if (neighborCeiling < currentSector.getCeilingHeight()) {
    const float upperTop = std::max(clip.top, geom.topY);
    const float upperBottom = std::min(clip.bottom, neighborCeilingY);

    if (upperTop < upperBottom) {
      if (wall) {
        const std::string &upperTexName = wall->getUpperTexture();
        const sf::Texture *upperTex = getTextureByName(upperTexName);
        if (upperTex) {
          drawWallSegmentWithTexture(x, upperTop, upperBottom, geom, color,
                                     upperTex);
        } else {
          drawWallSegment(x, upperTop, upperBottom, geom, color);
        }
        collectWallDecals(x, upperTop, upperBottom, wall, hitDistAlongWall,
                          distance, context, color);
      } else {
        drawWallSegment(x, upperTop, upperBottom, geom, color);
      }
    }
  }

  if (neighborFloor > currentSector.getFloorHeight()) {
    const float lowerTop = std::max(clip.top, neighborFloorY);
    const float lowerBottom = std::min(clip.bottom, geom.bottomY);

    if (lowerTop < lowerBottom) {
      if (wall) {
        const std::string &lowerTexName = wall->getLowerTexture();
        const sf::Texture *lowerTex = getTextureByName(lowerTexName);
        if (lowerTex) {
          drawWallSegmentWithTexture(x, lowerTop, lowerBottom, geom, color,
                                     lowerTex);
        } else {
          drawWallSegment(x, lowerTop, lowerBottom, geom, color);
        }
        collectWallDecals(x, lowerTop, lowerBottom, wall, hitDistAlongWall,
                          distance, context, color);
      } else {
        drawWallSegment(x, lowerTop, lowerBottom, geom, color);
      }
    }
  }
}

void SectorRenderer::renderTargets(sf::RenderTarget &target,
                                   const RenderContext &context,
                                   sf::Vector2f playerPos, float playerAngle,
                                   const std::vector<Target> &targets) {
  if (!targetTexture_) {
    targetTexture_ =
        ResourceManager::getInstance().getTexture(Assets::TARGET_TEXTURE);
    if (targetTexture_) {
      targetTexture_->setSmooth(false);
    }
  }
  sf::Texture *targetTex = targetTexture_;
  if (!targetTex) {
    return;
  }

  const float texW = static_cast<float>(targetTex->getSize().x);
  const float texH = static_cast<float>(targetTex->getSize().y);
  const float tanHalfFov = std::tan(context.fov * 0.5f);
  const sf::Vector2f forward(std::cos(playerAngle), std::sin(playerAngle));
  const sf::Vector2f right(-std::sin(playerAngle), std::cos(playerAngle));

  visibleTargets_.clear();
  const float maxDist = renderDistance_ * TILE_SIZE;

  for (const auto &t : targets) {
    if (!t.isAlive()) {
      continue;
    }
    sf::Vector2f rel = t.getPosition() - playerPos;
    float perpDist = rel.x * forward.x + rel.y * forward.y;
    if (perpDist <= 0.1f || perpDist >= maxDist) {
      continue;
    }
    float lateral = rel.x * right.x + rel.y * right.y;
    visibleTargets_.push_back({&t, perpDist, lateral});
  }

  // Painter's algorithm: far to near
  std::sort(visibleTargets_.begin(), visibleTargets_.end(),
            [](const VisibleTarget &a, const VisibleTarget &b) {
              return a.perpDist > b.perpDist;
            });

  targetVerts_.clear();
  markVerts_.clear();
  auto &targetVerts = targetVerts_;
  auto &markVerts = markVerts_;
  auto &visible = visibleTargets_;

  auto getColumnClipAtDepth = [&](int x, float depth, float &visTop,
                                  float &visBottom) {
    visTop = 0.0f;
    visBottom = static_cast<float>(screenHeight_);
    for (const auto &ev : columnEvents_[x]) {
      if (ev.perpDist >= depth) {
        break;
      }
      if (ev.isSolid) {
        visTop = visBottom;
        return;
      }
      visTop = std::max(visTop, ev.portalTop);
      visBottom = std::min(visBottom, ev.portalBottom);
      if (visTop >= visBottom) {
        return;
      }
    }
  };

  for (const auto &vt : visible) {
    const Target &ent = *vt.entity;
    const float perpDist = vt.perpDist;

    const float screenCenterX =
        screenWidth_ * 0.5f * (1.0f + (vt.lateral / perpDist) / tanHalfFov);
    const float halfScreenW =
        (ent.getHalfWidthXY() / perpDist) * (screenWidth_ * 0.5f / tanHalfFov);
    const float screenLeft = screenCenterX - halfScreenW;
    const float screenRight = screenCenterX + halfScreenW;

    const float screenTopY =
        context.screenCenterY -
        ((ent.getCenterZ() + ent.getHalfHeightZ()) - context.playerEyeZ) *
            context.projectionDistance * TILE_SIZE / perpDist;
    const float screenBotY =
        context.screenCenterY -
        ((ent.getCenterZ() - ent.getHalfHeightZ()) - context.playerEyeZ) *
            context.projectionDistance * TILE_SIZE / perpDist;

    if (screenRight < 0.0f || screenLeft >= static_cast<float>(screenWidth_) ||
        screenBotY <= screenTopY) {
      continue;
    }

    int startX = std::max(0, static_cast<int>(std::floor(screenLeft)));
    int endX =
        std::min(screenWidth_ - 1, static_cast<int>(std::ceil(screenRight)));

    const float worldDist = perpDist / TILE_SIZE;
    float brightness = std::max(0.35f, 1.0f - (worldDist / renderDistance_));
    uint8_t cVal = static_cast<uint8_t>(255.0f * brightness);
    sf::Color tint(cVal, cVal, cVal);
    if (ent.getHitFlashTimer() > 0.0f) {
      tint = sf::Color(255, 165, 165);
    }

    const float spanW = std::max(0.001f, screenRight - screenLeft);
    const float spanH = std::max(0.001f, screenBotY - screenTopY);

    for (int x = startX; x <= endX; ++x) {
      float visTop = 0.0f;
      float visBot = 0.0f;
      getColumnClipAtDepth(x, perpDist, visTop, visBot);
      if (visTop >= visBot) {
        continue;
      }

      float drawTop = std::max(visTop, screenTopY);
      float drawBot = std::min(visBot, screenBotY);
      if (drawTop >= drawBot) {
        continue;
      }

      float u = ((static_cast<float>(x) + 0.5f) - screenLeft) / spanW;
      if (u < 0.0f || u > 1.0f) {
        continue;
      }

      float v0 = (drawTop - screenTopY) / spanH;
      float v1 = (drawBot - screenTopY) / spanH;

      float tx = u * texW;
      float ty0 = v0 * texH;
      float ty1 = v1 * texH;

      float left = static_cast<float>(x);
      float rightX = left + 1.0f;

      sf::Vertex q1, q2, q3, q4, q5, q6;
      q1.position = {left, drawTop};
      q1.color = tint;
      q1.texCoords = {tx, ty0};
      q2.position = {left, drawBot};
      q2.color = tint;
      q2.texCoords = {tx, ty1};
      q3.position = {rightX, drawTop};
      q3.color = tint;
      q3.texCoords = {tx, ty0};
      q4.position = {rightX, drawTop};
      q4.color = tint;
      q4.texCoords = {tx, ty0};
      q5.position = {left, drawBot};
      q5.color = tint;
      q5.texCoords = {tx, ty1};
      q6.position = {rightX, drawBot};
      q6.color = tint;
      q6.texCoords = {tx, ty1};

      targetVerts.push_back(q1);
      targetVerts.push_back(q2);
      targetVerts.push_back(q3);
      targetVerts.push_back(q4);
      targetVerts.push_back(q5);
      targetVerts.push_back(q6);
    }

    // Bullet marks directly on the target
    const float markHalf = std::clamp(halfScreenW * 0.055f, 1.0f, 3.0f);
    for (const auto &m : ent.getHitMarks()) {
      float mx = screenLeft + m.u * spanW;
      float my = screenTopY + m.v * spanH;
      int ix = static_cast<int>(std::floor(mx));
      if (ix < 0 || ix >= screenWidth_) {
        continue;
      }
      float visTop = 0.0f;
      float visBot = 0.0f;
      getColumnClipAtDepth(ix, perpDist, visTop, visBot);
      if (my < visTop || my > visBot) {
        continue;
      }

      float x0 = mx - markHalf;
      float x1 = mx + markHalf;
      float y0 = my - markHalf;
      float y1 = my + markHalf;
      sf::Color holeCol(15, 15, 15, 235);

      sf::Vertex a, b, c, d, e, f;
      a.position = {x0, y0};
      a.color = holeCol;
      b.position = {x0, y1};
      b.color = holeCol;
      c.position = {x1, y0};
      c.color = holeCol;
      d.position = {x1, y0};
      d.color = holeCol;
      e.position = {x0, y1};
      e.color = holeCol;
      f.position = {x1, y1};
      f.color = holeCol;

      markVerts.push_back(a);
      markVerts.push_back(b);
      markVerts.push_back(c);
      markVerts.push_back(d);
      markVerts.push_back(e);
      markVerts.push_back(f);
    }
  }

  if (!targetVerts.empty()) {
    sf::RenderStates states;
    states.texture = targetTex;
    target.draw(targetVerts.data(), targetVerts.size(),
                sf::PrimitiveType::Triangles, states);
  }

  if (!markVerts.empty()) {
    target.draw(markVerts.data(), markVerts.size(),
                sf::PrimitiveType::Triangles);
  }
}

ClipRegion SectorRenderer::calculatePortalClip(const ClipRegion &currentClip,
                                               float currentCeilingY,
                                               float currentFloorY,
                                               float neighborCeilingY,
                                               float neighborFloorY) const {
  ClipRegion newClip;
  newClip.top =
      std::max(currentClip.top, std::max(currentCeilingY, neighborCeilingY));
  newClip.bottom =
      std::min(currentClip.bottom, std::min(currentFloorY, neighborFloorY));
  return newClip;
}

void SectorRenderer::drawWallSegmentWithTexture(int x, float top, float bottom,
                                                const WallGeometry &geom,
                                                sf::Color color,
                                                const sf::Texture *texture) {
  if (top >= bottom)
    return;
  if (!texture)
    texture = wallTexture_;
  if (!texture) {
    return;
  }

  float textureWidth = static_cast<float>(texture->getSize().x);
  float texX = geom.textureX * textureWidth;

  float texYStart = (top - geom.topY) * geom.screenScaleFactor;
  float texYEnd = (bottom - geom.topY) * geom.screenScaleFactor;

  float left = static_cast<float>(x);
  float right = left + 1.f;

  auto &batch = textureBatches_[texture];
  if (batch.empty()) {
    batch.reserve(screenWidth_ * 6);
  }

  sf::Vertex v1, v2, v3, v4, v5, v6;

  v1.position = sf::Vector2f(left, top);
  v1.color = color;
  v1.texCoords = sf::Vector2f(texX, texYStart);

  v2.position = sf::Vector2f(left, bottom);
  v2.color = color;
  v2.texCoords = sf::Vector2f(texX, texYEnd);

  v3.position = sf::Vector2f(right, top);
  v3.color = color;
  v3.texCoords = sf::Vector2f(texX, texYStart);

  v4.position = sf::Vector2f(right, top);
  v4.color = color;
  v4.texCoords = sf::Vector2f(texX, texYStart);

  v5.position = sf::Vector2f(left, bottom);
  v5.color = color;
  v5.texCoords = sf::Vector2f(texX, texYEnd);

  v6.position = sf::Vector2f(right, bottom);
  v6.color = color;
  v6.texCoords = sf::Vector2f(texX, texYEnd);

  batch.push_back(v1);
  batch.push_back(v2);
  batch.push_back(v3);
  batch.push_back(v4);
  batch.push_back(v5);
  batch.push_back(v6);
}

void SectorRenderer::drawWallSegment(int x, float top, float bottom,
                                     const WallGeometry &geom,
                                     sf::Color color) {
  drawWallSegmentWithTexture(x, top, bottom, geom, color, wallTexture_);
}

void SectorRenderer::drawBackground(sf::RenderTarget &target,
                                    const Sector *sector) {
  (void)sector;
  float pitchOffset = currentPitch_ * screenHeight_ * 0.5f;
  float horizonY = screenHeight_ / 2.0f - pitchOffset;

  sf::RectangleShape sky;
  sky.setSize({static_cast<float>(screenWidth_), std::max(0.0f, horizonY)});
  sky.setFillColor(sf::Color(SKY_R, SKY_G, SKY_B));
  target.draw(sky);

  sf::VertexArray floorGradient(sf::PrimitiveType::Triangles, 6);

  sf::Color farColor(FLOOR_R / 4, FLOOR_G / 4, FLOOR_B / 4);
  sf::Color nearColor(FLOOR_R, FLOOR_G, FLOOR_B);

  const float screenWidthF = static_cast<float>(screenWidth_);
  const float screenHeightF = static_cast<float>(screenHeight_);

  floorGradient[0].position = sf::Vector2f(0.f, horizonY);
  floorGradient[0].color = farColor;

  floorGradient[1].position = sf::Vector2f(0.f, screenHeightF);
  floorGradient[1].color = nearColor;

  floorGradient[2].position = sf::Vector2f(screenWidthF, horizonY);
  floorGradient[2].color = farColor;

  floorGradient[3].position = sf::Vector2f(screenWidthF, horizonY);
  floorGradient[3].color = farColor;

  floorGradient[4].position = sf::Vector2f(0.f, screenHeightF);
  floorGradient[4].color = nearColor;

  floorGradient[5].position = sf::Vector2f(screenWidthF, screenHeightF);
  floorGradient[5].color = nearColor;

  target.draw(floorGradient);
}

bool SectorRenderer::checkRayWallIntersection(sf::Vector2f origin,
                                              sf::Vector2f direction,
                                              const Wall &wall, float &distance,
                                              bool &side) const {
  const sf::Vector2f wallDir = wall.getEnd() - wall.getStart();
  const float denom = direction.x * wallDir.y - direction.y * wallDir.x;

  const float EPSILON = 0.0001f;
  if (std::abs(denom) < EPSILON) {
    return false;
  }

  const sf::Vector2f diff = wall.getStart() - origin;
  const float t = (diff.x * wallDir.y - diff.y * wallDir.x) / denom;
  const float s = (diff.x * direction.y - diff.y * direction.x) / denom;

  const bool validIntersection = (t > 0.0f) && (s >= 0.0f) && (s <= 1.0f);
  if (!validIntersection) {
    return false;
  }

  distance = t;
  const sf::Vector2f normal = wall.getNormal();
  side = (direction.x * normal.x + direction.y * normal.y) > 0;
  return true;
}

float SectorRenderer::calculateDistAlongWall(const Wall &wall,
                                             sf::Vector2f hitPoint) const {
  const sf::Vector2f wallDir = wall.getEnd() - wall.getStart();
  const float wallLengthSq = wallDir.x * wallDir.x + wallDir.y * wallDir.y;

  const float EPSILON = 0.0001f;
  if (wallLengthSq < EPSILON) {
    return 0.0f;
  }

  const sf::Vector2f toHit = hitPoint - wall.getStart();
  const float wallLength = std::sqrt(wallLengthSq);
  return (toHit.x * wallDir.x + toHit.y * wallDir.y) / wallLength;
}

float SectorRenderer::calculateTextureX(const Wall &wall,
                                        sf::Vector2f hitPoint) const {
  const float distAlongWall = calculateDistAlongWall(wall, hitPoint);
  float wallX = std::fmod(distAlongWall, TILE_SIZE) / TILE_SIZE;
  if (wallX < 0.0f) {
    wallX += 1.0f;
  }
  return wallX;
}
