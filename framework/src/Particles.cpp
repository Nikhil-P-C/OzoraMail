// fw/gfx/Particles.cpp
#include "fw/gfx/Particles.h"
#include "fw/gfx/Draw.h"
#include <cmath>
#include <cstdlib>

namespace fw {

static float frand() { return (float)std::rand() / (float)RAND_MAX; }
static float rangef(float a, float b) { return a + (b - a) * frand(); }

void ParticleSystem::emit(float x, float y, float vx, float vy, const ParticleDef& def) {
    if (m_p.empty()) return;
    P& p = next();
    p.def = def;
    p.x = x + (def.spread > 0 ? rangef(-def.spread, def.spread) : 0.0f);
    p.y = y + (def.spread > 0 ? rangef(-def.spread, def.spread) : 0.0f);
    p.vx = vx; p.vy = vy;
    p.age = 0;
    p.life = def.life * (1.0f + rangef(-def.lifeJitter, def.lifeJitter));
    if (p.life < 0.01f) p.life = 0.01f;
}

void ParticleSystem::burst(float x, float y, int count, const ParticleDef& def) {
    for (int i = 0; i < count; ++i) {
        const float a = rangef(def.angleMin, def.angleMax);
        const float s = rangef(def.speedMin, def.speedMax);
        emit(x, y, std::cos(a) * s, std::sin(a) * s, def);
    }
}

void ParticleSystem::update(float dt) {
    for (P& p : m_p) {
        if (p.age >= p.life) continue;
        p.age += dt;
        p.vy += p.def.gravity * dt;
        if (p.def.drag > 0.0f) { const float k = std::exp(-p.def.drag * dt); p.vx *= k; p.vy *= k; }
        p.x += p.vx * dt;
        p.y += p.vy * dt;
    }
}

size_t ParticleSystem::alive() const {
    size_t n = 0;
    for (const P& p : m_p) if (p.age < p.life) ++n;
    return n;
}

void ParticleSystem::render(SDL_Renderer* r, float camX, float camY) const {
    static thread_local std::vector<SDL_Vertex> verts;
    verts.clear();
    const SDL_FPoint uv{0, 0};
    for (const P& p : m_p) {
        if (p.age >= p.life) continue;
        const float t = p.age / p.life;
        const float size = p.def.sizeStart + (p.def.sizeEnd - p.def.sizeStart) * t;
        if (size <= 0.05f) continue;
        SDL_Color c;
        c.r = (Uint8)(p.def.colorStart.r + (p.def.colorEnd.r - p.def.colorStart.r) * t);
        c.g = (Uint8)(p.def.colorStart.g + (p.def.colorEnd.g - p.def.colorStart.g) * t);
        c.b = (Uint8)(p.def.colorStart.b + (p.def.colorEnd.b - p.def.colorStart.b) * t);
        c.a = (Uint8)(p.def.colorStart.a + (p.def.colorEnd.a - p.def.colorStart.a) * t);
        const SDL_FColor col = draw::toF(c);
        const float h = size * 0.5f;
        const float x = p.x - camX, y = p.y - camY;
        const SDL_Vertex a{{x - h, y - h}, col, uv}, b{{x + h, y - h}, col, uv}, d{{x + h, y + h}, col, uv}, e{{x - h, y + h}, col, uv};
        verts.push_back(a); verts.push_back(b); verts.push_back(d);
        verts.push_back(a); verts.push_back(d); verts.push_back(e);
    }
    if (verts.empty()) return;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(r, nullptr, verts.data(), (int)verts.size(), nullptr, 0);
}

} // namespace fw
