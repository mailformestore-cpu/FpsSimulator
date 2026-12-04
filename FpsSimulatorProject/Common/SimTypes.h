#pragma once

#include <cstdint>

#define SIM_API_VERSION 1
#define SIM_MAX_TARGETS 32
#define SIM_MAX_OBSTACLES 32
#define SIM_MAX_DAMAGE_EVENTS 16
#define SIM_MAX_NAME_LEN 32
#define SIM_MAX_PATH_LEN 260

enum SimStatusCode : int32_t {
    SIM_OK = 0,
    SIM_ERR_INVALID_ARG = -1,
    SIM_ERR_VERSION_MISMATCH = -2,
    SIM_ERR_NOT_INITIALIZED = -3,
    SIM_ERR_D3D_INIT_FAILED = -4,
    SIM_ERR_CONFIG_IO = -5,
    SIM_ERR_INTERNAL = -6
};

enum SimBoneId : int32_t {
    SIM_BONE_HEAD = 0,
    SIM_BONE_NECK = 1,
    SIM_BONE_CHEST = 2,
    SIM_BONE_PELVIS = 3,
    SIM_BONE_L_SHOULDER = 4,
    SIM_BONE_L_ELBOW = 5,
    SIM_BONE_L_HAND = 6,
    SIM_BONE_R_SHOULDER = 7,
    SIM_BONE_R_ELBOW = 8,
    SIM_BONE_R_HAND = 9,
    SIM_BONE_L_HIP = 10,
    SIM_BONE_L_KNEE = 11,
    SIM_BONE_L_FOOT = 12,
    SIM_BONE_R_HIP = 13,
    SIM_BONE_R_KNEE = 14,
    SIM_BONE_R_FOOT = 15,
    SIM_BONE_COUNT = 16
};

struct SimVec2 {
    float x;
    float y;
};

struct SimVec3 {
    float x;
    float y;
    float z;
};

struct SimColor {
    float r;
    float g;
    float b;
    float a;
};

struct SimTargetEntity {
    int32_t id;
    char name[SIM_MAX_NAME_LEN];
    uint8_t active;
    uint8_t alive;
    uint8_t visible;
    uint8_t padding0;
    float health;
    float maxHealth;
    float bodyRadius;
    float height;
    float headRadius;
    float spawnTimestamp;
    SimVec3 origin;
    SimVec3 velocity;
    SimVec3 headPos;
    SimVec3 bones[SIM_BONE_COUNT];
};

struct SimObstacleBox {
    SimVec3 center;
    SimVec3 halfExtents;
};

struct SimCameraState {
    SimVec3 position;
    SimVec3 forward;
    SimVec3 right;
    SimVec3 up;
    float yawDegrees;
    float pitchDegrees;
    float fovDegrees;
    float nearPlane;
    float farPlane;
    float viewMatrix[16];
    float projMatrix[16];
};

struct SimWorldState {
    float deltaTime;
    float elapsedTime;
    int32_t targetCount;
    int32_t obstacleCount;
    SimCameraState camera;
    SimTargetEntity targets[SIM_MAX_TARGETS];
    SimObstacleBox obstacles[SIM_MAX_OBSTACLES];
};

struct SimInputState {
    int32_t viewportWidth;
    int32_t viewportHeight;
    float mouseX;
    float mouseY;
    float mouseDeltaX;
    float mouseDeltaY;
    uint8_t leftMouseDown;
    uint8_t leftMousePressed;
    uint8_t rightMouseDown;
    uint8_t firePressed;
    uint8_t menuTogglePressed;
    uint8_t reserved[3];
    uint8_t keysDown[256];
};

struct SimDamageEvent {
    int32_t targetId;
    float damage;
    uint8_t hitHead;
    uint8_t padding[3];
    SimVec3 impactPos;
};

struct SimFrameOutput {
    float aimDeltaYawDegrees;
    float aimDeltaPitchDegrees;
    uint8_t menuOpen;
    uint8_t drawOverlayCrosshair;
    uint8_t padding[2];
    int32_t damageEventCount;
    SimDamageEvent damageEvents[SIM_MAX_DAMAGE_EVENTS];
};

struct SimStatsSnapshot {
    float fps;
    float frameTimeMs;
    int32_t drawCalls;
    int32_t activeProjectiles;
    int32_t shotsFired;
    int32_t shotsHit;
    int32_t headshots;
    int32_t totalKills;
    float accuracyPercent;
    float lastReactionMs;
    float avgReactionMs;
    uint8_t espEnabled;
    uint8_t aimEnabled;
    uint8_t bulletSimEnabled;
    uint8_t menuOpen;
};
