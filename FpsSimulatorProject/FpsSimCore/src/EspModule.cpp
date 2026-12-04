#include "EspModule.h"
#include "ConfigManager.h"
#include "Logger.h"
#include "RendererDX11.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
struct BonePair {
    SimBoneId a;
    SimBoneId b;
};

constexpr BonePair kSkeletonPairs[] = {
    { SIM_BONE_HEAD, SIM_BONE_NECK },
    { SIM_BONE_NECK, SIM_BONE_CHEST },
    { SIM_BONE_CHEST, SIM_BONE_PELVIS },
    { SIM_BONE_NECK, SIM_BONE_L_SHOULDER },
    { SIM_BONE_L_SHOULDER, SIM_BONE_L_ELBOW },
    { SIM_BONE_L_ELBOW, SIM_BONE_L_HAND },
    { SIM_BONE_NECK, SIM_BONE_R_SHOULDER },
    { SIM_BONE_R_SHOULDER, SIM_BONE_R_ELBOW },
    { SIM_BONE_R_ELBOW, SIM_BONE_R_HAND },
    { SIM_BONE_PELVIS, SIM_BONE_L_HIP },
    { SIM_BONE_L_HIP, SIM_BONE_L_KNEE },
    { SIM_BONE_L_KNEE, SIM_BONE_L_FOOT },
    { SIM_BONE_PELVIS, SIM_BONE_R_HIP },
    { SIM_BONE_R_HIP, SIM_BONE_R_KNEE },
    { SIM_BONE_R_KNEE, SIM_BONE_R_FOOT }
};

float Distance3D(const SimVec3& a, const SimVec3& b) {
    const float dx = a.x - b.x;
    const float dy = a.y - b.y;
    const float dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}
} // namespace

bool EspModule::Initialize(Logger* logger) {
    m_logger = logger;
    return true;
}

void EspModule::Shutdown() {
    m_logger = nullptr;
}

bool EspModule::ComputeTargetScreenBounds(
    const ModuleContext& ctx,
    const SimTargetEntity& target,
    float& outMinX,
    float& outMinY,
    float& outMaxX,
    float& outMaxY) const {
    const float r = std::max(0.25f, target.bodyRadius);
    const float h = std::max(1.0f, target.height);
    const SimVec3& o = target.origin;

    const SimVec3 corners[8] = {
        { o.x - r, o.y,     o.z - r },
        { o.x + r, o.y,     o.z - r },
        { o.x - r, o.y,     o.z + r },
        { o.x + r, o.y,     o.z + r },
        { o.x - r, o.y + h, o.z - r },
        { o.x + r, o.y + h, o.z - r },
        { o.x - r, o.y + h, o.z + r },
        { o.x + r, o.y + h, o.z + r }
    };

    float minX = 1e9f, minY = 1e9f, maxX = -1e9f, maxY = -1e9f;
    int projected = 0;
    for (const SimVec3& c : corners) {
        SimVec2 scr{};
        if (ctx.renderer->WorldToScreen(*ctx.world, c, scr)) {
            minX = std::min(minX, scr.x);
            minY = std::min(minY, scr.y);
            maxX = std::max(maxX, scr.x);
            maxY = std::max(maxY, scr.y);
            ++projected;
        }
    }

    if (projected < 2) {
        return false;
    }

    const float w = static_cast<float>(ctx.renderer->GetWidth());
    const float sh = static_cast<float>(ctx.renderer->GetHeight());
    if (maxX < 0.0f || minX > w || maxY < 0.0f || minY > sh) {
        return false;
    }

    outMinX = minX;
    outMinY = minY;
    outMaxX = maxX;
    outMaxY = maxY;
    return (maxX - minX) >= 4.0f && (maxY - minY) >= 6.0f;
}

void EspModule::DrawTargetSkeleton(
    const ModuleContext& ctx,
    const SimTargetEntity& target,
    const SimColor& color,
    float thickness) const {
    SimVec2 boneScreen[SIM_BONE_COUNT]{};
    bool boneValid[SIM_BONE_COUNT]{};

    for (int i = 0; i < SIM_BONE_COUNT; ++i) {
        boneValid[i] = ctx.renderer->WorldToScreen(*ctx.world, target.bones[i], boneScreen[i]);
    }

    const SimColor outlineCol{ 0.0f, 0.0f, 0.0f, color.a * 0.65f };
    for (const BonePair& pair : kSkeletonPairs) {
        if (boneValid[pair.a] && boneValid[pair.b]) {
            ctx.renderer->DrawLine(
                boneScreen[pair.a].x, boneScreen[pair.a].y,
                boneScreen[pair.b].x, boneScreen[pair.b].y,
                thickness + 1.2f, outlineCol);
            ctx.renderer->DrawLine(
                boneScreen[pair.a].x, boneScreen[pair.a].y,
                boneScreen[pair.b].x, boneScreen[pair.b].y,
                thickness, color);
        }
    }

    if (boneValid[SIM_BONE_HEAD] && boneValid[SIM_BONE_NECK]) {
        const float headPx = std::clamp(
            std::fabs(boneScreen[SIM_BONE_NECK].y - boneScreen[SIM_BONE_HEAD].y) * 0.75f,
            3.0f, 22.0f);
        ctx.renderer->DrawCircle(boneScreen[SIM_BONE_HEAD].x, boneScreen[SIM_BONE_HEAD].y, headPx, 14, thickness, color);
    }
}

void EspModule::OnTickAndRender(const ModuleContext& ctx) {
    const EspConfig& cfg = ctx.config->Get().esp;
    if (!cfg.enabled || !ctx.world || !ctx.renderer) {
        return;
    }

    const int count = std::min(ctx.world->targetCount, SIM_MAX_TARGETS);
    for (int i = 0; i < count; ++i) {
        const SimTargetEntity& target = ctx.world->targets[i];
        if (!target.active || !target.alive) {
            continue;
        }

        const float dist = Distance3D(ctx.world->camera.position, target.origin);
        if (dist > cfg.maxDistance) {
            continue;
        }

        if (cfg.showSkeleton) {
            DrawTargetSkeleton(ctx, target, cfg.colorSkeleton, std::max(1.0f, cfg.lineThickness * 0.85f));
        }

        float minX = 0.0f, minY = 0.0f, maxX = 0.0f, maxY = 0.0f;
        if (!ComputeTargetScreenBounds(ctx, target, minX, minY, maxX, maxY)) {
            continue;
        }

        const float boxW = maxX - minX;
        const float boxH = maxY - minY;
        const SimColor boxCol = target.visible ? cfg.colorVisible : cfg.colorOccluded;
        const SimColor shadowCol{ 0.0f, 0.0f, 0.0f, 0.75f };

        if (cfg.showBoxes) {
            if (cfg.boxStyle == 0) {
                ctx.renderer->DrawRectOutline(minX - 1.0f, minY - 1.0f, boxW + 2.0f, boxH + 2.0f, cfg.lineThickness + 1.0f, shadowCol);
                ctx.renderer->DrawRectOutline(minX, minY, boxW, boxH, cfg.lineThickness, boxCol);
            } else {
                ctx.renderer->DrawCornerBox(minX - 1.0f, minY - 1.0f, boxW + 2.0f, boxH + 2.0f, cfg.lineThickness + 1.0f, shadowCol);
                ctx.renderer->DrawCornerBox(minX, minY, boxW, boxH, cfg.lineThickness, boxCol);
            }
        }

        if (cfg.showHealthBar) {
            const float hpRatio = std::clamp(target.health / std::max(1.0f, target.maxHealth), 0.0f, 1.0f);
            const float barW = 4.0f;
            const float barX = minX - barW - 4.0f;
            ctx.renderer->DrawFilledRect(barX - 1.0f, minY - 1.0f, barW + 2.0f, boxH + 2.0f, shadowCol);
            const float fillH = boxH * hpRatio;
            const SimColor hpCol{
                1.0f - hpRatio * 0.85f,
                0.2f + hpRatio * 0.75f,
                0.15f,
                1.0f
            };
            ctx.renderer->DrawFilledRect(barX, minY + (boxH - fillH), barW, fillH, hpCol);
        }

        if (cfg.showNames) {
            const SimVec2 textSz = ctx.renderer->MeasureText(target.name, 0.85f);
            const float tx = minX + (boxW - textSz.x) * 0.5f;
            const float ty = minY - textSz.y - 3.0f;
            ctx.renderer->DrawTextRaw(tx + 1.0f, ty + 1.0f, shadowCol, 0.85f, target.name);
            ctx.renderer->DrawTextRaw(tx, ty, cfg.colorText, 0.85f, target.name);
        }

        float bottomY = maxY + 3.0f;
        if (cfg.showDistance) {
            char distBuf[32]{};
            snprintf(distBuf, sizeof(distBuf), "%.1fm", dist);
            const SimVec2 dSz = ctx.renderer->MeasureText(distBuf, 0.78f);
            const float dx = minX + (boxW - dSz.x) * 0.5f;
            ctx.renderer->DrawTextRaw(dx + 1.0f, bottomY + 1.0f, shadowCol, 0.78f, distBuf);
            ctx.renderer->DrawTextRaw(dx, bottomY, cfg.colorText, 0.78f, distBuf);
            bottomY += dSz.y + 1.0f;
        }

        if (cfg.showVisibilityTag) {
            const char* tag = target.visible ? "VIS" : "HID";
            const SimVec2 tSz = ctx.renderer->MeasureText(tag, 0.72f);
            const float vx = minX + (boxW - tSz.x) * 0.5f;
            ctx.renderer->DrawTextRaw(vx + 1.0f, bottomY + 1.0f, shadowCol, 0.72f, tag);
            ctx.renderer->DrawTextRaw(vx, bottomY, boxCol, 0.72f, tag);
        }
    }
}
