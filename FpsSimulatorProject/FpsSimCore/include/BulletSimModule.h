#pragma once

#include "FeatureManager.h"
#include <array>
#include <random>
#include <vector>

class AimTrainerModule;

struct SimulatedBullet {
    bool active = false;
    SimVec3 pos{};
    SimVec3 vel{};
    SimVec3 origin{};
    float age = 0.0f;
    float maxLife = 3.0f;
    std::vector<SimVec3> trail;
};

struct BulletImpactMarker {
    SimVec3 pos{};
    bool hitTarget = false;
    bool hitHead = false;
    float age = 0.0f;
    float maxAge = 0.85f;
};

class BulletSimModule : public IFeatureModule {
public:
    const char* GetName() const override { return "BulletSimulation"; }
    bool Initialize(Logger* logger) override;
    void Shutdown() override;
    void OnTickAndRender(const ModuleContext& ctx) override;

    void SetAimTrainer(AimTrainerModule* aimTrainer) { m_aimTrainer = aimTrainer; }
    int GetActiveProjectileCount() const { return m_activeCount; }

private:
    void SpawnProjectile(const ModuleContext& ctx);
    void StepPhysics(const ModuleContext& ctx, float dt);
    void RenderTracersAndImpacts(const ModuleContext& ctx);

    static bool SegmentIntersectsAABB(
        const SimVec3& p0, const SimVec3& p1,
        const SimVec3& boxCenter, const SimVec3& halfExt,
        float& outT);
    static bool SegmentIntersectsSphere(
        const SimVec3& p0, const SimVec3& p1,
        const SimVec3& center, float radius,
        float& outT);

    Logger* m_logger = nullptr;
    AimTrainerModule* m_aimTrainer = nullptr;
    std::vector<SimulatedBullet> m_bullets;
    std::vector<BulletImpactMarker> m_impacts;
    std::mt19937 m_rng{ 1337u };
    int m_activeCount = 0;
};
