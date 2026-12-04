// fw/gfx/Particles.h - small pooled particle system drawn as coloured quads (one draw call per render()).
//
//   fw::ParticleSystem fx(2000);                 // capacity; the oldest particle is recycled when full
//   fx.burst(x, y, 24, fw::ParticleDef{});       // 24 particles with the default look
//   fw::ParticleDef spark; spark.speedMin = 80; spark.speedMax = 260; spark.gravity = 600; spark.life = 0.5f;
//   spark.colorStart = {255,220,120,255}; spark.colorEnd = {255,60,0,0};
//   fx.burst(x, y, 16, spark);
//   fx.update(dt);                  // every frame
//   fx.render(renderer, camX, camY);// world -> screen by subtracting the camera; pass 0,0 for screen-space effects
#pragma once
#include <SDL3/SDL.h>
#include <vector>

namespace fw {

struct ParticleDef {
    float angleMin = 0.0f, angleMax = 6.2831853f;   // radians; 0 = right, pi/2 = down (screen space)
    float speedMin = 40.0f, speedMax = 160.0f;       // px/s
    float life = 0.7f, lifeJitter = 0.3f;            // seconds, +/- fraction
    float sizeStart = 6.0f, sizeEnd = 0.0f;          // px edge length
    float gravity = 0.0f;                            // px/s^2 (positive = falls)
    float drag = 0.0f;                               // 0 = none; 2 = loses ~86 % of its speed per second
    SDL_Color colorStart{255, 255, 255, 255};
    SDL_Color colorEnd{255, 255, 255, 0};
    float spread = 0.0f;                             // random start-position scatter, px
};

class ParticleSystem {
public:
    explicit ParticleSystem(size_t capacity = 1024) : m_p(capacity) {}

    void burst(float x, float y, int count, const ParticleDef& def);
    void emit(float x, float y, float vx, float vy, const ParticleDef& def);   // one particle with an explicit velocity
    void update(float dt);
    void render(SDL_Renderer* r, float camX = 0.0f, float camY = 0.0f) const;
    void clear() { for (auto& p : m_p) p.age = p.life; }
    size_t alive() const;

private:
    struct P {
        float x = 0, y = 0, vx = 0, vy = 0, age = 0, life = 0;   // age >= life = dead
        ParticleDef def;
    };
    P& next() { P& p = m_p[m_next]; m_next = (m_next + 1) % m_p.size(); return p; }
    std::vector<P> m_p;
    size_t m_next = 0;
};

} // namespace fw
