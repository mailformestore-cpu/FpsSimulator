#pragma once

#include "SimTypes.h"
#include <vector>

struct BotInternalState {
    float baseX = 0.0f;
    float baseZ = 0.0f;
    float strafeAmp = 3.0f;
    float strafeFreq = 1.2f;
    float phase = 0.0f;
    float respawnTimer = 0.0f;
};

class WorldSimulator {
public:
    WorldSimulator() = default;

    void Initialize();
    void Update(
        float deltaTime,
        int viewportWidth,
        int viewportHeight,
        const SimInputState& input,
        bool menuOpen,
        float aimDeltaYawDeg,
        float aimDeltaPitchDeg);

    void ApplyDamageEvents(const SimFrameOutput& frameOut);
    const SimWorldState& GetWorldState() const { return m_world; }

private:
    void SetupObstacles();
    void SetupBots();
    void UpdateCamera(float dt, int viewportWidth, int viewportHeight, const SimInputState& input, bool menuOpen, float aimYaw, float aimPitch);
    void UpdateBots(float dt);
    void ComputeBotSkeleton(SimTargetEntity& bot, float walkPhase) const;
    bool IsLineOfSightClear(const SimVec3& from, const SimVec3& to) const;

    SimWorldState m_world{};
    BotInternalState m_botStates[SIM_MAX_TARGETS]{};
};
