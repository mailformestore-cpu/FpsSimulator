#pragma once

#include "FeatureManager.h"

struct AimTrainerStats {
    int shotsFired = 0;
    int shotsHit = 0;
    int headshots = 0;
    int totalKills = 0;
    float lastReactionMs = 0.0f;
    float avgReactionMs = 0.0f;
    int reactionSamples = 0;
    int activeTargetId = -1;
    bool hasLockedTarget = false;
};

class AimTrainerModule : public IFeatureModule {
public:
    const char* GetName() const override { return "AimTrainer"; }
    bool Initialize(Logger* logger) override;
    void Shutdown() override;
    void OnTickAndRender(const ModuleContext& ctx) override;

    void NotifyShotFired();
    void NotifyShotHit(int targetId, bool hitHead, bool killed, float worldElapsedTime);
    void ResetStats();

    const AimTrainerStats& GetStats() const { return m_stats; }
    float GetAccuracyPercent() const;

private:
    SimVec3 SelectTargetPoint(const SimTargetEntity& target, int targetBoneMode) const;
    static float WrapAngle180(float deg);

    Logger* m_logger = nullptr;
    AimTrainerStats m_stats{};
    float m_targetAcquireTime = 0.0f;
    bool m_reactionRecordedForTarget = false;
    int m_lastTrackedTargetId = -1;
};
