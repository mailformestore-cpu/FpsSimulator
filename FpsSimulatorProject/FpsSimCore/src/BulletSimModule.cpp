#include "BulletSimModule.h"
#include "AimTrainerModule.h"
#include "ConfigManager.h"
#include "Logger.h"
#include "RendererDX11.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr float kDegToRad = 0.01745329252f;

SimVec3 Add(const SimVec3& a, const SimVec3& b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
SimVec3 Sub(const SimVec3& a, const SimVec3& b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
SimVec3 Mul(const SimVec3& a, float s) { return { a.x * s, a.y * s, a.z * s }; }
float Dot(const SimVec3& a, const SimVec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float LenSq(const SimVec3& a) { return Dot(a, a); }
SimVec3 Normalize(const SimVec3& a) {
    const float l = std::sqrt(LenSq(a));
    if (l < 1e-6f) return { 0.0f, 0.0f, 1.0f };
    return { a.x / l, a.y / l, a.z / l };
}
} // namespace

bool BulletSimModule::Initialize(Logger* logger) {
    m_logger = logger;
    m_bullets.clear();
    m_impacts.clear();
    m_bullets.reserve(128);
    m_impacts.reserve(64);
    m_activeCount = 0;
    return true;
}

void BulletSimModule::Shutdown() {
    m_bullets.clear();
    m_bullets.shrink_to_fit();
    m_impacts.clear();
    m_impacts.shrink_to_fit();
    m_activeCount = 0;
    m_aimTrainer = nullptr;
    m_logger = nullptr;
}

bool BulletSimModule::SegmentIntersectsAABB(
    const SimVec3& p0, const SimVec3& p1,
    const SimVec3& boxCenter, const SimVec3& halfExt,
    float& outT) {
    const SimVec3 d = Sub(p1, p0);
    float tmin = 0.0f;
    float tmax = 1.0f;

    const float pArr[3] = { p0.x, p0.y, p0.z };
    const float dArr[3] = { d.x, d.y, d.z };
    const float cArr[3] = { boxCenter.x, boxCenter.y, boxCenter.z };
    const float hArr[3] = { halfExt.x, halfExt.y, halfExt.z };

    for (int i = 0; i < 3; ++i) {
        const float bMin = cArr[i] - hArr[i];
        const float bMax = cArr[i] + hArr[i];
        if (std::fabs(dArr[i]) < 1e-6f) {
            if (pArr[i] < bMin || pArr[i] > bMax) {
                return false;
            }
        } else {
            const float invD = 1.0f / dArr[i];
            float t1 = (bMin - pArr[i]) * invD;
            float t2 = (bMax - pArr[i]) * invD;
            if (t1 > t2) std::swap(t1, t2);
            tmin = std::max(tmin, t1);
            tmax = std::min(tmax, t2);
            if (tmin > tmax) {
                return false;
            }
        }
    }

    outT = tmin;
    return true;
}

bool BulletSimModule::SegmentIntersectsSphere(
    const SimVec3& p0, const SimVec3& p1,
    const SimVec3& center, float radius,
    float& outT) {
    const SimVec3 d = Sub(p1, p0);
    const SimVec3 m = Sub(p0, center);
    const float a = Dot(d, d);
    if (a < 1e-8f) {
        return false;
    }
    const float b = Dot(m, d);
    const float c = Dot(m, m) - radius * radius;
    if (c > 0.0f && b > 0.0f) {
        return false;
    }
    const float discr = b * b - a * c;
    if (discr < 0.0f) {
        return false;
    }
    float t = (-b - std::sqrt(discr)) / a;
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) {
        return false;
    }
    outT = t;
    return true;
}

void BulletSimModule::SpawnProjectile(const ModuleContext& ctx) {
    const SimConfig& cfg = ctx.config->Get();
    const SimCameraState& cam = ctx.world->camera;

    std::uniform_real_distribution<float> distAngle(0.0f, 6.28318530718f);
    std::uniform_real_distribution<float> distUnit(0.0f, 1.0f);

    const float maxSpreadRad = cfg.bullet.spreadDegrees * kDegToRad;
    const float spreadMag = std::sqrt(distUnit(m_rng)) * maxSpreadRad;
    const float phi = distAngle(m_rng);

    const SimVec3 offsetRight = Mul(cam.right, std::cos(phi) * std::tan(spreadMag));
    const SimVec3 offsetUp = Mul(cam.up, std::sin(phi) * std::tan(spreadMag));
    const SimVec3 dir = Normalize(Add(cam.forward, Add(offsetRight, offsetUp)));

    const int maxProj = std::max(16, cfg.perf.maxActiveProjectiles);
    SimulatedBullet* slot = nullptr;
    for (SimulatedBullet& b : m_bullets) {
        if (!b.active) {
            slot = &b;
            break;
        }
    }
    if (!slot) {
        if (static_cast<int>(m_bullets.size()) < maxProj) {
            m_bullets.emplace_back();
            slot = &m_bullets.back();
        } else {
            slot = &m_bullets[0];
        }
    }

    slot->active = true;
    slot->origin = Add(cam.position, Mul(cam.forward, 0.35f));
    slot->pos = slot->origin;
    slot->vel = Mul(dir, cfg.bullet.bulletSpeed);
    slot->age = 0.0f;
    slot->maxLife = std::max(0.4f, cfg.bullet.tracerLifetime + 1.0f);
    slot->trail.clear();
    // Visual trail starts slightly below/right of camera so the tracer is clearly visible in flight
    slot->trail.push_back(Add(cam.position, Add(Mul(cam.forward, 0.5f), Add(Mul(cam.right, 0.14f), Mul(cam.up, -0.10f)))));
    slot->trail.push_back(slot->pos);

    if (m_aimTrainer) {
        m_aimTrainer->NotifyShotFired();
    }
}

void BulletSimModule::StepPhysics(const ModuleContext& ctx, float dt) {
    const BulletSimConfig& cfg = ctx.config->Get().bullet;
    const SimWorldState& world = *ctx.world;

    for (auto it = m_impacts.begin(); it != m_impacts.end();) {
        it->age += dt;
        if (it->age >= it->maxAge) {
            it = m_impacts.erase(it);
        } else {
            ++it;
        }
    }

    int active = 0;
    for (SimulatedBullet& b : m_bullets) {
        if (!b.active) continue;

        b.age += dt;
        if (b.age >= b.maxLife) {
            b.active = false;
            continue;
        }

        const SimVec3 prevPos = b.pos;
        b.vel.y -= cfg.gravity * dt;
        const float dragFactor = std::max(0.0f, 1.0f - cfg.drag * dt);
        b.vel = Mul(b.vel, dragFactor);
        const SimVec3 nextPos = Add(prevPos, Mul(b.vel, dt));

        // 1. Check floor plane y = 0
        float bestObstacleT = 2.0f;
        if (prevPos.y > 0.0f && nextPos.y <= 0.0f) {
            const float denom = prevPos.y - nextPos.y;
            if (denom > 1e-6f) {
                bestObstacleT = std::min(bestObstacleT, prevPos.y / denom);
            }
        }

        // 2. Check simulator obstacles
        const int obsCount = std::min(world.obstacleCount, SIM_MAX_OBSTACLES);
        for (int k = 0; k < obsCount; ++k) {
            float tObs = 2.0f;
            if (SegmentIntersectsAABB(prevPos, nextPos, world.obstacles[k].center, world.obstacles[k].halfExtents, tObs)) {
                bestObstacleT = std::min(bestObstacleT, tObs);
            }
        }

        // 3. Check targets (head sphere + torso AABB)
        int hitTargetIdx = -1;
        bool hitHead = false;
        float bestTargetT = bestObstacleT;

        const int tgtCount = std::min(world.targetCount, SIM_MAX_TARGETS);
        for (int i = 0; i < tgtCount; ++i) {
            const SimTargetEntity& tgt = world.targets[i];
            if (!tgt.active || !tgt.alive) continue;

            float tHead = 2.0f;
            if (SegmentIntersectsSphere(prevPos, nextPos, tgt.headPos, std::max(0.14f, tgt.headRadius), tHead)) {
                if (tHead < bestTargetT) {
                    bestTargetT = tHead;
                    hitTargetIdx = i;
                    hitHead = true;
                }
            }

            const float bodyH = std::max(0.8f, tgt.height - tgt.headRadius * 1.4f);
            const SimVec3 bodyCenter{ tgt.origin.x, tgt.origin.y + bodyH * 0.5f, tgt.origin.z };
            const SimVec3 bodyHalfExt{ tgt.bodyRadius, bodyH * 0.5f, tgt.bodyRadius };
            float tBody = 2.0f;
            if (SegmentIntersectsAABB(prevPos, nextPos, bodyCenter, bodyHalfExt, tBody)) {
                if (tBody < bestTargetT) {
                    bestTargetT = tBody;
                    hitTargetIdx = i;
                    hitHead = false;
                }
            }
        }

        if (hitTargetIdx >= 0) {
            const SimVec3 impact = Add(prevPos, Mul(Sub(nextPos, prevPos), bestTargetT));
            const SimTargetEntity& tgt = world.targets[hitTargetIdx];

            const float dist = std::sqrt(LenSq(Sub(impact, b.origin)));
            const float falloff = std::clamp(1.0f - (dist / 220.0f) * 0.35f, 0.5f, 1.0f);
            const float dmg = cfg.baseDamage * (hitHead ? cfg.headshotMultiplier : 1.0f) * falloff;

            if (ctx.frameOut && ctx.frameOut->damageEventCount < SIM_MAX_DAMAGE_EVENTS) {
                SimDamageEvent& ev = ctx.frameOut->damageEvents[ctx.frameOut->damageEventCount++];
                ev.targetId = tgt.id;
                ev.damage = dmg;
                ev.hitHead = hitHead ? 1 : 0;
                ev.impactPos = impact;
            }

            if (m_aimTrainer) {
                const bool wouldKill = (tgt.health - dmg) <= 0.0f;
                m_aimTrainer->NotifyShotHit(tgt.id, hitHead, wouldKill, world.elapsedTime);
            }

            m_impacts.push_back(BulletImpactMarker{ impact, true, hitHead, 0.0f, 0.85f });
            b.trail.push_back(impact);
            b.active = false;
            continue;
        }

        if (bestObstacleT <= 1.0f) {
            const SimVec3 impact = Add(prevPos, Mul(Sub(nextPos, prevPos), bestObstacleT));
            m_impacts.push_back(BulletImpactMarker{ impact, false, false, 0.0f, 0.65f });
            b.trail.push_back(impact);
            b.active = false;
            continue;
        }

        b.pos = nextPos;
        if (b.trail.size() < 24) {
            b.trail.push_back(nextPos);
        } else {
            b.trail.erase(b.trail.begin());
            b.trail.push_back(nextPos);
        }
        ++active;
    }
    m_activeCount = active;
}

void BulletSimModule::RenderTracersAndImpacts(const ModuleContext& ctx) {
    const SimConfig& fullCfg = ctx.config->Get();
    const BulletSimConfig& cfg = fullCfg.bullet;

    if (cfg.showTracers) {
        const SimColor baseCol = fullCfg.visual.colorTracer;
        for (const SimulatedBullet& b : m_bullets) {
            if (!b.active && b.age > cfg.tracerLifetime) continue;
            if (b.trail.size() < 2) continue;

            const float fade = std::clamp(1.0f - (b.age / std::max(0.1f, cfg.tracerLifetime)), 0.0f, 1.0f);
            if (fade <= 0.02f) continue;

            for (size_t i = 1; i < b.trail.size(); ++i) {
                SimVec2 s0{}, s1{};
                if (ctx.renderer->WorldToScreen(*ctx.world, b.trail[i - 1], s0) &&
                    ctx.renderer->WorldToScreen(*ctx.world, b.trail[i], s1)) {
                    const float segAlpha = fade * (static_cast<float>(i) / static_cast<float>(b.trail.size()));
                    SimColor col{ baseCol.r, baseCol.g, baseCol.b, baseCol.a * segAlpha };
                    ctx.renderer->DrawLine(s0.x, s0.y, s1.x, s1.y, 2.2f, col);
                }
            }
        }
    }

    if (cfg.showImpactMarkers) {
        for (const BulletImpactMarker& im : m_impacts) {
            SimVec2 scr{};
            if (!ctx.renderer->WorldToScreen(*ctx.world, im.pos, scr)) continue;
            const float fade = std::clamp(1.0f - (im.age / im.maxAge), 0.0f, 1.0f);
            SimColor col = im.hitTarget
                ? (im.hitHead ? SimColor{ 1.0f, 0.85f, 0.15f, fade } : SimColor{ 1.0f, 0.25f, 0.25f, fade })
                : SimColor{ 0.78f, 0.82f, 0.88f, fade * 0.8f };
            const float sz = im.hitTarget ? 7.0f : 4.5f;
            ctx.renderer->DrawCircle(scr.x, scr.y, sz * (0.7f + (1.0f - fade) * 0.6f), 12, 1.6f, col);
            if (im.hitTarget) {
                ctx.renderer->DrawLine(scr.x - sz, scr.y - sz, scr.x + sz, scr.y + sz, 1.6f, col);
                ctx.renderer->DrawLine(scr.x + sz, scr.y - sz, scr.x - sz, scr.y + sz, 1.6f, col);
            }
        }
    }
}

void BulletSimModule::OnTickAndRender(const ModuleContext& ctx) {
    if (!ctx.world || !ctx.input || !ctx.config || !ctx.renderer) {
        return;
    }

    const BulletSimConfig& cfg = ctx.config->Get().bullet;
    if (!cfg.enabled) {
        m_activeCount = 0;
        return;
    }

    if (!ctx.menuOpen && ctx.input->firePressed) {
        SpawnProjectile(ctx);
    }

    const float dt = std::clamp(ctx.world->deltaTime, 0.0001f, 0.05f);
    StepPhysics(ctx, dt);
    RenderTracersAndImpacts(ctx);
}
