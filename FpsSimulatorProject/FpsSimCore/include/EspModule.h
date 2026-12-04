#pragma once

#include "FeatureManager.h"

class EspModule : public IFeatureModule {
public:
    const char* GetName() const override { return "ESP"; }
    bool Initialize(Logger* logger) override;
    void Shutdown() override;
    void OnTickAndRender(const ModuleContext& ctx) override;

private:
    bool ComputeTargetScreenBounds(
        const ModuleContext& ctx,
        const SimTargetEntity& target,
        float& outMinX,
        float& outMinY,
        float& outMaxX,
        float& outMaxY) const;

    void DrawTargetSkeleton(const ModuleContext& ctx, const SimTargetEntity& target, const SimColor& color, float thickness) const;

    Logger* m_logger = nullptr;
};
