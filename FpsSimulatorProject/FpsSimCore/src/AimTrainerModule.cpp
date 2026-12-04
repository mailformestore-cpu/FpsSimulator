#include "AimTrainerModule.h"
#include "ConfigManager.h"
#include "Logger.h"
#include "RendererDX11.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr float kRadToDeg = 57.295779513f;
constexpr float kDegToRad = 0.01745329252f;
}

bool AimTrainerModule::Initialize(Logger* logger) {
    m_logger = logger;
    ResetStats();
    return true;
}

void AimTrainerModule::Shutdown() {
    m_logger = nullptr;
}

void AimTrainerModule::ResetStats() {
    m_stats = AimTrainerStats{};
    m_targetAcquireTime = 0.0f;
    m_reactionRecordedForTarget = false;
    m_lastTrackedTargetId = -1;
}

void AimTrainerModule::NotifyShotFired() {
    ++m_stats.shotsFired;
}

void AimTrainerModule::NotifyShotHit(int targetId, bool hitHead, bool killed, float worldElapsedTime) {
    ++m_stats.shotsHit;
    if (hitHead) {
        ++m_stats.headshots;
    }
    if (killed) {
        ++m_stats.totalKills;
    }

    if (targetId == m_lastTrackedTargetId && !m_reactionRecordedForTarget && m_targetAcquireTime > 0.0f) {
        const float reactionMs = std::clamp((worldElapsedTime - m_targetAcquireTime) * 1000.0f, 10.0f, 5000.0f);
        m_stats.lastReactionMs = reactionMs;
        const int n = m_stats.reactionSamples;
        m_stats.avgReactionMs = (m_stats.avgReactionMs * static_cast<float>(n) + reactionMs) / static_cast<float>(n + 1);
        m_stats.reactionSamples = n + 1;
        m_reactionRecordedForTarget = true;
    }
}

float AimTrainerModule::GetAccuracyPercent() const {
    if (m_stats.shotsFired <= 0) {
        return 0.0f;
    }
    return (static_cast<float>(m_stats.shotsHit) / static_cast<float>(m_stats.shotsFired)) * 100.0f;
}

float AimTrainerModule::WrapAngle180(float deg) {
    while (deg > 180.0f) deg -= 360.0f;
    while (deg < -180.0f) deg += 360.0f;
    return deg;
}

SimVec3 AimTrainerModule::SelectTargetPoint(const SimTargetEntity& target, int targetBoneMode) const {
    if (targetBoneMode == 0) {
        return target.bones[SIM_BONE_HEAD];
    }
    if (targetBoneMode == 1) {
        return target.bones[SIM_BONE_CHEST];
    }
    // Dynamic: aim for head when target health is high, body when low
    return (target.health > target.maxHealth * 0.45f) ? target.bones[SIM_BONE_HEAD] : target.bones[SIM_BONE_CHEST];
}

void AimTrainerModule::OnTickAndRender(const ModuleContext& ctx) {
    const SimConfig& fullCfg = ctx.config->Get();
    const AimConfig& cfg = fullCfg.aim;
    if (!ctx.world || !ctx.renderer || !ctx.input) {
        return;
    }

    const float cx = static_cast<float>(ctx.renderer->GetWidth()) * 0.5f;
    const float cy = static_cast<float>(ctx.renderer->GetHeight()) * 0.5f;

    // Effective parameters adjusted by difficulty preset
    float effFovDeg = cfg.fovDegrees;
    float effSmooth = cfg.smoothness;
    if (cfg.difficulty == 0) { // Easy
        effFovDeg = std::max(cfg.fovDegrees, 22.0f);
        effSmooth = std::min(cfg.smoothness, 4.5f);
    } else if (cfg.difficulty == 1) { // Medium
        effFovDeg = cfg.fovDegrees;
        effSmooth = cfg.smoothness;
    } else if (cfg.difficulty == 2) { // Hard
        effFovDeg = std::min(cfg.fovDegrees, 10.0f);
        effSmooth = std::max(cfg.smoothness, 12.0f);
    }

    const float halfScreenH = cy;
    const float camHalfFovRad = std::max(0.1f, ctx.world->camera.fovDegrees * 0.5f * kDegToRad);
    const float aimHalfFovRad = std::max(0.01f, effFovDeg * 0.5f * kDegToRad);
    const float fovRadiusPx = (std::tan(aimHalfFovRad) / std::tan(camHalfFovRad)) * halfScreenH;

    if (cfg.enabled && cfg.showFovCircle) {
        ctx.renderer->DrawCircle(cx, cy, fovRadiusPx, 48, 1.3f, fullCfg.visual.colorFovCircle);
    }

    m_stats.hasLockedTarget = false;
    m_stats.activeTargetId = -1;

    if (!cfg.enabled || ctx.menuOpen) {
        return;
    }

    const SimCameraState& cam = ctx.world->camera;
    const int count = std::min(ctx.world->targetCount, SIM_MAX_TARGETS);

    int bestIdx = -1;
    float bestAngDist = effFovDeg;
    SimVec3 bestPoint{};
    SimVec2 bestScreen{};

    for (int i = 0; i < count; ++i) {
        const SimTargetEntity& t = ctx.world->targets[i];
        if (!t.active || !t.alive) {
            continue;
        }
        if (cfg.requireVisibility && !t.visible) {
            continue;
        }

        const SimVec3 aimPt = SelectTargetPoint(t, cfg.targetBone);
        const float dx = aimPt.x - cam.position.x;
        const float dy = aimPt.y - cam.position.y;
        const float dz = aimPt.z - cam.position.z;
        const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (dist < 0.25f) {
            continue;
        }

        const float desiredYaw = std::atan2(dx, dz) * kRadToDeg;
        const float desiredPitch = std::asin(std::clamp(dy / dist, -0.999f, 0.999f)) * kRadToDeg;
        const float dYaw = WrapAngle180(desiredYaw - cam.yawDegrees);
        const float dPitch = desiredPitch - cam.pitchDegrees;
        const float angDist = std::sqrt(dYaw * dYaw + dPitch * dPitch);

        SimVec2 scr{};
        if (angDist < bestAngDist && ctx.renderer->WorldToScreen(*ctx.world, aimPt, scr)) {
            bestAngDist = angDist;
            bestIdx = i;
            bestPoint = aimPt;
            bestScreen = scr;
        }
    }

    if (bestIdx < 0) {
        m_lastTrackedTargetId = -1;
        m_reactionRecordedForTarget = false;
        return;
    }

    const SimTargetEntity& chosen = ctx.world->targets[bestIdx];
    m_stats.hasLockedTarget = true;
    m_stats.activeTargetId = chosen.id;

    if (chosen.id != m_lastTrackedTargetId) {
        m_lastTrackedTargetId = chosen.id;
        m_targetAcquireTime = ctx.world->elapsedTime;
        m_reactionRecordedForTarget = false;
    }

    // Draw target acquisition marker
    const SimColor lockCol = fullCfg.visual.colorAccent;
    ctx.renderer->DrawRectOutline(bestScreen.x - 5.0f, bestScreen.y - 5.0f, 10.0f, 10.0f, 1.5f, lockCol);

    const bool activeInput =
        (cfg.activationMode == 1) ||
        (cfg.activationMode == 2) ||
        (cfg.activationMode == 0 && ctx.input->rightMouseDown != 0);

    if (!activeInput || !ctx.frameOut) {
        return;
    }

    const float dx = bestPoint.x - cam.position.x;
    const float dy = bestPoint.y - cam.position.y;
    const float dz = bestPoint.z - cam.position.z;
    const float dist = std::max(0.25f, std::sqrt(dx * dx + dy * dy + dz * dz));

    const float desiredYaw = std::atan2(dx, dz) * kRadToDeg;
    const float desiredPitch = std::asin(std::clamp(dy / dist, -0.999f, 0.999f)) * kRadToDeg;
    const float dYaw = WrapAngle180(desiredYaw - cam.yawDegrees);
    const float dPitch = desiredPitch - cam.pitchDegrees;

    const float dt = std::clamp(ctx.world->deltaTime, 0.0001f, 0.05f);
    const float rate = (18.0f * cfg.sensitivity) / std::max(1.0f, effSmooth);
    const float alpha = 1.0f - std::exp(-rate * dt);

    ctx.frameOut->aimDeltaYawDegrees += dYaw * alpha;
    ctx.frameOut->aimDeltaPitchDegrees += dPitch * alpha;
}
