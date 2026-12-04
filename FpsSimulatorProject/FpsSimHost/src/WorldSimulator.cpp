#include "WorldSimulator.h"

#include <Windows.h>
#include <DirectXMath.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>

using namespace DirectX;

namespace {
constexpr float kDegToRad = 0.01745329252f;

bool SegmentHitsAABB(
    const SimVec3& p0, const SimVec3& p1,
    const SimVec3& center, const SimVec3& halfExt) {
    const float d[3] = { p1.x - p0.x, p1.y - p0.y, p1.z - p0.z };
    const float p[3] = { p0.x, p0.y, p0.z };
    const float c[3] = { center.x, center.y, center.z };
    const float h[3] = { halfExt.x, halfExt.y, halfExt.z };

    float tmin = 0.0f;
    float tmax = 1.0f;
    for (int i = 0; i < 3; ++i) {
        const float bmin = c[i] - h[i];
        const float bmax = c[i] + h[i];
        if (std::fabs(d[i]) < 1e-6f) {
            if (p[i] < bmin || p[i] > bmax) return false;
        } else {
            const float invD = 1.0f / d[i];
            float t1 = (bmin - p[i]) * invD;
            float t2 = (bmax - p[i]) * invD;
            if (t1 > t2) std::swap(t1, t2);
            tmin = std::max(tmin, t1);
            tmax = std::min(tmax, t2);
            if (tmin > tmax) return false;
        }
    }
    return true;
}
} // namespace

void WorldSimulator::Initialize() {
    std::memset(&m_world, 0, sizeof(m_world));
    m_world.camera.position = { 0.0f, 1.70f, -14.0f };
    m_world.camera.yawDegrees = 0.0f;
    m_world.camera.pitchDegrees = -1.5f;
    m_world.camera.fovDegrees = 70.0f;
    m_world.camera.nearPlane = 0.1f;
    m_world.camera.farPlane = 300.0f;

    SetupObstacles();
    SetupBots();
    UpdateCamera(0.016f, 1280, 720, SimInputState{}, true, 0.0f, 0.0f);
    UpdateBots(0.0f);
}

void WorldSimulator::SetupObstacles() {
    const SimObstacleBox boxes[] = {
        { { -5.0f, 1.1f,  2.0f }, { 1.6f, 1.1f, 0.7f } },
        { {  5.5f, 1.3f,  5.0f }, { 1.8f, 1.3f, 0.8f } },
        { {  0.0f, 0.9f,  9.5f }, { 2.2f, 0.9f, 0.7f } },
        { { -9.5f, 1.5f, 14.0f }, { 1.5f, 1.5f, 1.2f } },
        { {  9.5f, 1.5f, 16.0f }, { 1.5f, 1.5f, 1.2f } },
        { {  0.0f, 1.2f, 24.0f }, { 3.2f, 1.2f, 0.8f } }
    };
    m_world.obstacleCount = static_cast<int32_t>(std::size(boxes));
    for (int i = 0; i < m_world.obstacleCount; ++i) {
        m_world.obstacles[i] = boxes[i];
    }
}

void WorldSimulator::SetupBots() {
    struct BotSpec {
        const char* name;
        float x, z, amp, freq, phase;
    };
    const BotSpec specs[] = {
        { "Alpha-01",   -4.5f,  6.5f, 3.4f, 1.15f, 0.0f },
        { "Bravo-02",    5.2f, 10.5f, 3.8f, 1.35f, 1.2f },
        { "Charlie-03",  0.0f, 16.0f, 5.5f, 0.95f, 2.1f },
        { "Delta-04",   -9.0f, 21.0f, 3.2f, 1.45f, 0.7f },
        { "Echo-05",     9.0f, 25.0f, 3.6f, 1.20f, 3.0f },
        { "Foxtrot-06",  0.5f, 33.0f, 6.0f, 1.10f, 1.9f }
    };

    m_world.targetCount = static_cast<int32_t>(std::size(specs));
    for (int i = 0; i < m_world.targetCount; ++i) {
        SimTargetEntity& t = m_world.targets[i];
        std::memset(&t, 0, sizeof(t));
        t.id = i + 1;
        snprintf(t.name, SIM_MAX_NAME_LEN, "%s", specs[i].name);
        t.active = 1;
        t.alive = 1;
        t.health = 100.0f;
        t.maxHealth = 100.0f;
        t.bodyRadius = 0.38f;
        t.height = 1.80f;
        t.headRadius = 0.19f;
        t.origin = { specs[i].x, 0.0f, specs[i].z };

        m_botStates[i].baseX = specs[i].x;
        m_botStates[i].baseZ = specs[i].z;
        m_botStates[i].strafeAmp = specs[i].amp;
        m_botStates[i].strafeFreq = specs[i].freq;
        m_botStates[i].phase = specs[i].phase;
        m_botStates[i].respawnTimer = 0.0f;
    }
}

void WorldSimulator::Update(
    float deltaTime,
    int viewportWidth,
    int viewportHeight,
    const SimInputState& input,
    bool menuOpen,
    float aimDeltaYawDeg,
    float aimDeltaPitchDeg) {
    const float dt = std::clamp(deltaTime, 0.0001f, 0.05f);
    m_world.deltaTime = dt;
    m_world.elapsedTime += dt;

    UpdateCamera(dt, viewportWidth, viewportHeight, input, menuOpen, aimDeltaYawDeg, aimDeltaPitchDeg);
    UpdateBots(dt);
}

void WorldSimulator::UpdateCamera(
    float dt,
    int viewportWidth,
    int viewportHeight,
    const SimInputState& input,
    bool menuOpen,
    float aimYaw,
    float aimPitch) {
    SimCameraState& cam = m_world.camera;

    if (!menuOpen) {
        const float mouseSens = 0.14f;
        cam.yawDegrees += input.mouseDeltaX * mouseSens + aimYaw;
        cam.pitchDegrees = std::clamp(cam.pitchDegrees - input.mouseDeltaY * mouseSens + aimPitch, -82.0f, 82.0f);
    }

    while (cam.yawDegrees > 180.0f) cam.yawDegrees -= 360.0f;
    while (cam.yawDegrees < -180.0f) cam.yawDegrees += 360.0f;

    const float yawRad = cam.yawDegrees * kDegToRad;
    const float pitchRad = cam.pitchDegrees * kDegToRad;

    const float cp = std::cos(pitchRad);
    const float sp = std::sin(pitchRad);
    const float sy = std::sin(yawRad);
    const float cy = std::cos(yawRad);

    cam.forward = { cp * sy, sp, cp * cy };

    const XMVECTOR fwdVec = XMVector3Normalize(XMVectorSet(cam.forward.x, cam.forward.y, cam.forward.z, 0.0f));
    const XMVECTOR worldUp = XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);
    const XMVECTOR rightVec = XMVector3Normalize(XMVector3Cross(worldUp, fwdVec));
    const XMVECTOR upVec = XMVector3Cross(fwdVec, rightVec);

    XMFLOAT3 f3{}, r3{}, u3{};
    XMStoreFloat3(&f3, fwdVec);
    XMStoreFloat3(&r3, rightVec);
    XMStoreFloat3(&u3, upVec);
    cam.forward = { f3.x, f3.y, f3.z };
    cam.right = { r3.x, r3.y, r3.z };
    cam.up = { u3.x, u3.y, u3.z };

    if (!menuOpen) {
        const float moveSpeed = 7.5f;
        float moveFwd = 0.0f;
        float moveRight = 0.0f;
        if (input.keysDown['W']) moveFwd += 1.0f;
        if (input.keysDown['S']) moveFwd -= 1.0f;
        if (input.keysDown['D']) moveRight += 1.0f;
        if (input.keysDown['A']) moveRight -= 1.0f;

        const float flatFwdX = sy;
        const float flatFwdZ = cy;
        const float flatRightX = cy;
        const float flatRightZ = -sy;

        cam.position.x += (flatFwdX * moveFwd + flatRightX * moveRight) * moveSpeed * dt;
        cam.position.z += (flatFwdZ * moveFwd + flatRightZ * moveRight) * moveSpeed * dt;
        cam.position.x = std::clamp(cam.position.x, -26.0f, 26.0f);
        cam.position.z = std::clamp(cam.position.z, -24.0f, 4.0f);
        cam.position.y = 1.70f;
    }

    const XMVECTOR eye = XMVectorSet(cam.position.x, cam.position.y, cam.position.z, 1.0f);
    const XMMATRIX view = XMMatrixLookToLH(eye, fwdVec, worldUp);
    const float aspect = static_cast<float>(std::max(1, viewportWidth)) / static_cast<float>(std::max(1, viewportHeight));
    const XMMATRIX proj = XMMatrixPerspectiveFovLH(cam.fovDegrees * kDegToRad, aspect, cam.nearPlane, cam.farPlane);

    XMStoreFloat4x4(reinterpret_cast<XMFLOAT4X4*>(cam.viewMatrix), view);
    XMStoreFloat4x4(reinterpret_cast<XMFLOAT4X4*>(cam.projMatrix), proj);
}

void WorldSimulator::UpdateBots(float dt) {
    for (int i = 0; i < m_world.targetCount; ++i) {
        SimTargetEntity& t = m_world.targets[i];
        BotInternalState& st = m_botStates[i];
        if (!t.active) continue;

        if (!t.alive) {
            st.respawnTimer -= dt;
            if (st.respawnTimer <= 0.0f) {
                t.alive = 1;
                t.health = t.maxHealth;
                t.spawnTimestamp = m_world.elapsedTime;
            }
            continue;
        }

        const float angle = m_world.elapsedTime * st.strafeFreq + st.phase;
        const float prevX = t.origin.x;
        const float prevZ = t.origin.z;

        t.origin.x = st.baseX + std::sin(angle) * st.strafeAmp;
        t.origin.z = st.baseZ + std::cos(angle * 0.5f) * 1.4f;
        t.origin.y = 0.0f;

        if (dt > 1e-5f) {
            t.velocity.x = (t.origin.x - prevX) / dt;
            t.velocity.y = 0.0f;
            t.velocity.z = (t.origin.z - prevZ) / dt;
        }

        ComputeBotSkeleton(t, angle * 3.0f);
        t.headPos = t.bones[SIM_BONE_HEAD];
        t.visible = (IsLineOfSightClear(m_world.camera.position, t.headPos) ||
                     IsLineOfSightClear(m_world.camera.position, t.bones[SIM_BONE_CHEST])) ? 1 : 0;
    }
}

void WorldSimulator::ComputeBotSkeleton(SimTargetEntity& bot, float walkPhase) const {
    const SimVec3& o = bot.origin;
    const float swing = std::sin(walkPhase) * 0.22f;

    bot.bones[SIM_BONE_HEAD] = { o.x, o.y + 1.66f, o.z };
    bot.bones[SIM_BONE_NECK] = { o.x, o.y + 1.46f, o.z };
    bot.bones[SIM_BONE_CHEST] = { o.x, o.y + 1.22f, o.z };
    bot.bones[SIM_BONE_PELVIS] = { o.x, o.y + 0.92f, o.z };

    bot.bones[SIM_BONE_L_SHOULDER] = { o.x - 0.24f, o.y + 1.42f, o.z };
    bot.bones[SIM_BONE_L_ELBOW]    = { o.x - 0.30f, o.y + 1.15f, o.z + swing * 0.5f };
    bot.bones[SIM_BONE_L_HAND]     = { o.x - 0.32f, o.y + 0.90f, o.z + swing };

    bot.bones[SIM_BONE_R_SHOULDER] = { o.x + 0.24f, o.y + 1.42f, o.z };
    bot.bones[SIM_BONE_R_ELBOW]    = { o.x + 0.30f, o.y + 1.15f, o.z - swing * 0.5f };
    bot.bones[SIM_BONE_R_HAND]     = { o.x + 0.32f, o.y + 0.90f, o.z - swing };

    bot.bones[SIM_BONE_L_HIP]  = { o.x - 0.13f, o.y + 0.90f, o.z };
    bot.bones[SIM_BONE_L_KNEE] = { o.x - 0.15f, o.y + 0.48f, o.z - swing * 0.7f };
    bot.bones[SIM_BONE_L_FOOT] = { o.x - 0.15f, o.y + 0.05f, o.z - swing * 1.1f };

    bot.bones[SIM_BONE_R_HIP]  = { o.x + 0.13f, o.y + 0.90f, o.z };
    bot.bones[SIM_BONE_R_KNEE] = { o.x + 0.15f, o.y + 0.48f, o.z + swing * 0.7f };
    bot.bones[SIM_BONE_R_FOOT] = { o.x + 0.15f, o.y + 0.05f, o.z + swing * 1.1f };
}

bool WorldSimulator::IsLineOfSightClear(const SimVec3& from, const SimVec3& to) const {
    for (int i = 0; i < m_world.obstacleCount; ++i) {
        if (SegmentHitsAABB(from, to, m_world.obstacles[i].center, m_world.obstacles[i].halfExtents)) {
            return false;
        }
    }
    return true;
}

void WorldSimulator::ApplyDamageEvents(const SimFrameOutput& frameOut) {
    const int count = std::min(frameOut.damageEventCount, SIM_MAX_DAMAGE_EVENTS);
    for (int e = 0; e < count; ++e) {
        const SimDamageEvent& ev = frameOut.damageEvents[e];
        for (int i = 0; i < m_world.targetCount; ++i) {
            SimTargetEntity& t = m_world.targets[i];
            if (t.id == ev.targetId && t.alive) {
                t.health -= ev.damage;
                if (t.health <= 0.0f) {
                    t.health = 0.0f;
                    t.alive = 0;
                    m_botStates[i].respawnTimer = 1.8f;
                }
                break;
            }
        }
    }
}
