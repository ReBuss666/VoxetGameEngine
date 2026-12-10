#pragma once
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

inline constexpr float VIRTUAL_WIDTH = 1920.0f;
inline constexpr float VIRTUAL_HEIGHT = 1200.0f;

inline constexpr float VIRTUAL_CENTER_X = VIRTUAL_WIDTH / 2.0f;
inline constexpr float VIRTUAL_CENTER_Y = VIRTUAL_HEIGHT / 2.0f;

inline constexpr int WINDOW_WIDTH = 1920;
inline constexpr int WINDOW_HEIGHT = 1080;
inline constexpr float WINDOW_CENTER_X = WINDOW_WIDTH / 2.0f;
inline constexpr float WINDOW_CENTER_Y = WINDOW_HEIGHT / 2.0f;

inline constexpr int TARGET_FPS = 60;
inline constexpr float FPS_UPDATE_INTERVAL = 0.3f;

inline constexpr float FOV_DEGREES = 65.0f;
inline constexpr float FOV_RADIANS =
    FOV_DEGREES * 3.14159265358979323846f / 180.0f;

inline constexpr float RAYCASTER_RENDER_DISTANCE = 28.0f;
inline constexpr float RAYCASTER_WALL_HEIGHT = 64.0f;

inline constexpr unsigned char SKY_R = 70;
inline constexpr unsigned char SKY_G = 130;
inline constexpr unsigned char SKY_B = 180;

inline constexpr unsigned char FLOOR_R = 50;
inline constexpr unsigned char FLOOR_G = 50;
inline constexpr unsigned char FLOOR_B = 50;

inline constexpr float MOUSE_SENSITIVITY = 0.0012f;
inline constexpr float MOUSE_SENSITIVITY_Y = 0.0018f;

inline constexpr float PITCH_MAX = 0.9f;
inline constexpr float PITCH_MIN = -0.9f;

inline constexpr float KEYBOARD_ROTATION_SPEED = 2.5f;

inline constexpr int window_HEIGHT = 300;
inline constexpr int window_WIDTH = 480;
inline constexpr int PixelSize = WINDOW_WIDTH / window_WIDTH;
inline constexpr int FLASH_DURATION = 180;

static constexpr unsigned int INTERNAL_WIDTH = 480;
static constexpr unsigned int INTERNAL_HEIGHT = 300;

inline constexpr float LOGO_SPEED = 120.0f;
inline constexpr float LOGO_OFFSET_Y = 60.0f;

inline constexpr float MENU_BUTTON_START_Y = 550.0f;
inline constexpr float MENU_BUTTON_SPACING = 80.0f;
inline constexpr float MENU_BUTTON_WIDTH = 300.0f;
inline constexpr float MENU_BUTTON_HEIGHT = 60.0f;

inline constexpr float PLAYER_SPEED = 290.0f;
inline constexpr float PLAYER_ACCELERATION = 1000.0f;
inline constexpr float PLAYER_FRICTION = 10.0f;

inline constexpr float PLAYER_GROUND_ACCEL = 14.0f;
inline constexpr float PLAYER_GROUND_FRICTION = 11.0f;
inline constexpr float PLAYER_AIR_ACCEL = 3.8f;
inline constexpr float PLAYER_AIR_FRICTION = 0.8f;
inline constexpr float PLAYER_SLIDE_BOOST = 140.0f;
inline constexpr float PLAYER_SLIDE_FRICTION = 3.2f;
inline constexpr float PLAYER_SLIDE_DURATION = 0.35f;

inline constexpr float PLAYER_WIDTH = 40.0f;
inline constexpr float PLAYER_HEIGHT = 40.0f;

inline constexpr float COLLISION_BUFFER = 1.0f;

inline constexpr float PLAYER_VIEW_HEIGHT = 32.0f;
inline constexpr float PLAYER_EYE_HEIGHT = 0.55f;

inline constexpr float MAX_STEP_HEIGHT = 0.4f;

inline constexpr float PLAYER_SPRINT_MULTIPLIER = 1.65f;

inline constexpr float PLAYER_JUMP_VELOCITY = 4.2f;
inline constexpr float PLAYER_GRAVITY = 12.5f;
inline constexpr float PLAYER_MAX_FALL_SPEED = 10.0f;

inline constexpr float PLAYER_CROUCH_HEIGHT = 0.26f;
inline constexpr float PLAYER_STAND_HEIGHT = 0.55f;
inline constexpr float PLAYER_CROUCH_SPEED_MULT = 0.52f;
inline constexpr float PLAYER_CROUCH_TRANSITION = 14.0f;

inline constexpr float BOB_FREQUENCY_WALK = 2.1f;
inline constexpr float BOB_FREQUENCY_SPRINT = 2.9f;
inline constexpr float BOB_FREQUENCY_CROUCH = 1.4f;
inline constexpr float BOB_AMPLITUDE_VERTICAL = 0.024f;
inline constexpr float BOB_AMPLITUDE_HORIZONTAL = 0.012f;
inline constexpr float BOB_SPRINT_MULTIPLIER = 1.35f;
inline constexpr float BOB_CROUCH_MULTIPLIER = 0.55f;

inline constexpr float TILE_SIZE = 64.0f;
inline constexpr float TILE_PADDING = 2.0f;

inline constexpr float GRAVITY = 980.0f;
inline constexpr float MAX_FALL_SPEED = 1000.0f;

namespace Assets {
inline constexpr const char *LOGO_TEXTURE = "assets/VOXET.png";
inline constexpr const char *WALL_TEXTURE = "assets/textures/walls/brick.png";

inline constexpr const char *FONT_PRIMARY = "assets/fonts/Orbitron-Black.ttf";
inline constexpr const char *FONT_FALLBACK_1 = "C:/Windows/Fonts/arial.ttf";
inline constexpr const char *FONT_FALLBACK_2 = "C:/Windows/Fonts/calibri.ttf";
inline constexpr const char *FONT_FALLBACK_3 = "C:/Windows/Fonts/segoeui.ttf";

inline constexpr const char *SOUND_MENU_CLICK =
    "../assets/sounds/menu_click.wav";
inline constexpr const char *SOUND_BUTTON_HOVER =
    "../assets/sounds/button_hover.wav";

inline constexpr const char *PISTOL_FIRE_ANIM = "assets/weapons/pistol/";
inline constexpr const char *TARGET_TEXTURE =
    "assets/textures/entity/target/target.png";
inline constexpr const char *HITMAP_WOOD =
    "assets/weapons/hitmaps/bullet_hole_wood.png";
inline constexpr const char *HITMAP_METAL =
    "assets/weapons/hitmaps/bullet_hole_metal.png";
inline constexpr const char *HITMAP_GLASS =
    "assets/weapons/hitmaps/bullet_hole_glass.png";
inline constexpr const char *DEFAULT_MAP = "assets/maps/polygon.json";
} // namespace Assets

#ifdef _DEBUG
inline constexpr bool DEBUG_DRAW_COLLISION = true;
inline constexpr bool DEBUG_SHOW_FPS = true;
inline constexpr bool DEBUG_LOG_RESOURCE_LOADING = true;
#else
inline constexpr bool DEBUG_DRAW_COLLISION = false;
inline constexpr bool DEBUG_SHOW_FPS = false;
inline constexpr bool DEBUG_LOG_RESOURCE_LOADING = false;
#endif
