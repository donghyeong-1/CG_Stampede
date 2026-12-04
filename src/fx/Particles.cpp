#include "fx/Particles.h"
#include "model/Track.h"

static Particle particles[MAX_PARTICLES]; // 수명이 0 이하인 칸은 비어 있다.
static int nextSlot = 0;                  // 빈 칸을 찾기 시작할 위치.
static int emitLeg = 0;                   // 새로 만드는 조각의 구간(SetParticleLeg).
static unsigned int randomSeed = 20261116u;
static const glm::vec3 WIND(0.5f, 0.0f, 0.3f); // 연기와 불티가 흘러가는 방향.

static float Random() // 0~1.
{
    randomSeed = randomSeed * 1664525u + 1013904223u; // 선형 합동 난수(매 실행 같은 순서).
    return static_cast<float>((randomSeed >> 8) & 0xFFFFu) / 65535.0f;
}

static float RandomRange(float low, float high)
{
    return low + (high - low) * Random();
}

static int CountFor(float perSecond, float dt)
{
    float expected = perSecond * dt;
    int count = static_cast<int>(expected);
    if (Random() < expected - static_cast<float>(count))
    {
        ++count;
    }
    return count;
}

// 빈 칸 하나에 조각을 넣는다. 빈 칸이 없으면(조각이 너무 많으면) 버린다.
static void Add(Particle particle)
{
    for (int tried = 0; tried < MAX_PARTICLES; ++tried)
    {
        Particle &slot = particles[nextSlot];
        nextSlot = (nextSlot + 1) % MAX_PARTICLES;
        if (slot.life > 0.0f)
        {
            continue;
        }
        // 조각마다 다른 축·속도로 돌게 해서 블록이 구르는 느낌을 준다.
        particle.spinAxis = glm::normalize(glm::vec3(RandomRange(-1.0f, 1.0f), RandomRange(-1.0f, 1.0f), RandomRange(-1.0f, 1.0f)) +
                                           glm::vec3(0.01f));
        particle.spinSpeed = RandomRange(120.0f, 420.0f);
        particle.leg = emitLeg;
        slot = particle;
        return;
    }
}

static void AddFromAnimal(Particle particle, const glm::mat4 &emitterToLeg)
{
    // 위치(w = 1)는 회전과 이동, 속도(w = 0)는 회전만 적용한다. 이후에는 조각이 생긴 구간에 남는다.
    particle.position = glm::vec3(emitterToLeg * glm::vec4(particle.position, 1.0f));
    particle.velocity = glm::vec3(emitterToLeg * glm::vec4(particle.velocity, 0.0f));
    Add(particle);
}

void UpdateParticles(float dt)
{
    for (Particle &p : particles)
    {
        if (p.life <= 0.0f)
        {
            continue;
        }
        p.life -= dt;
        p.velocity.y += p.lift * dt;
        p.velocity *= std::max(0.0f, 1.0f - p.drag * dt);
        p.position += p.velocity * dt;
    }
}

void ClearParticles()
{
    for (Particle &p : particles)
    {
        p.life = 0.0f;
    }
}

void SetParticleLeg(int leg)
{
    emitLeg = std::clamp(leg, 0, MAX_LEGS - 1);
}

void DrawParticles(const GameState &state)
{
    // 구간 행렬은 구간마다 한 번만 만든다. 정해지지 않은 구간의 조각은 그리지 않는다.
    glm::mat4 legBase[MAX_LEGS];
    bool legShown[MAX_LEGS]{};
    for (int leg = 0; leg < MAX_LEGS; ++leg)
    {
        legShown[leg] = leg < std::max(state.legCount, 1) && LegDecided(state, leg);
        legBase[leg] = LegMatrix(state, leg);
    }
    int lastLeg = -1;
    for (const Particle &p : particles)
    {
        if (p.life <= 0.0f || !legShown[p.leg])
        {
            continue;
        }
        if (p.leg != lastLeg) // 조각이 생긴 구간의 행렬을 부모로(같은 구간이 이어지면 다시 넘기지 않는다).
        {
            SetWorldBase(legBase[p.leg]);
            lastLeg = p.leg;
        }
        float t = 1.0f - p.life / p.maxLife; // 0(막 생김) → 1(사라짐).
        // 반투명 대신 크기로 나타나고 사라진다: 처음에 빠르게 커지고 마지막 30% 동안 0으로 줄어든다.
        float fade = std::min(std::min(1.0f, t * 10.0f), std::min(1.0f, (1.0f - t) / 0.3f));
        float size = glm::mix(p.sizeStart, p.sizeEnd, t) * fade;
        if (size <= 0.005f)
        {
            continue;
        }
        glm::vec3 color = glm::mix(p.colorStart, p.colorEnd, t);
        // 오른쪽부터 적용: 조각 축으로 돌리고(R) → 조각 위치로 옮긴다(T).
        glm::mat4 model = glm::translate(glm::mat4(1.0f), p.position) *
                          glm::rotate(glm::mat4(1.0f), glm::radians(p.spinSpeed * (p.maxLife - p.life)), p.spinAxis);
        if (p.glow)
        {
            DrawGlowCube(model, glm::vec3(0.0f), glm::vec3(size), color);
        }
        else
        {
            DrawCube(model, glm::vec3(0.0f), glm::vec3(size), color);
        }
    }
    SetWorldBase(glm::mat4(1.0f));
}

void EmitFire(const glm::vec3 &position, float scale, float dt)
{
    // 불꽃: 노란 블록이 위로 오르며 주황 → 빨강으로 바뀌고 작아진다.
    for (int i = CountFor(16.0f, dt); i > 0; --i)
    {
        Particle p;
        p.position = position + glm::vec3(RandomRange(-0.3f, 0.3f), RandomRange(0.0f, 0.3f), RandomRange(-0.3f, 0.3f)) * scale;
        p.velocity = glm::vec3(RandomRange(-0.3f, 0.3f), RandomRange(1.4f, 2.6f), RandomRange(-0.3f, 0.3f)) * scale;
        p.life = p.maxLife = RandomRange(0.5f, 0.95f);
        p.sizeStart = RandomRange(0.22f, 0.36f) * scale;
        p.sizeEnd = 0.08f * scale;
        p.colorStart = {1.0f, 0.86f, 0.3f};
        p.colorEnd = {0.85f, 0.12f, 0.03f};
        p.lift = 1.2f;
        p.glow = true;
        Add(p);
    }
    // 연기: 검은 블록이 불꽃 위에서 천천히 커지며 바람에 흘러간다.
    for (int i = CountFor(2.5f, dt); i > 0; --i)
    {
        Particle p;
        p.position = position + glm::vec3(RandomRange(-0.2f, 0.2f), RandomRange(0.7f, 1.3f), RandomRange(-0.2f, 0.2f)) * scale;
        p.velocity = glm::vec3(RandomRange(-0.2f, 0.2f), RandomRange(1.0f, 1.7f), RandomRange(-0.2f, 0.2f)) + WIND;
        p.life = p.maxLife = RandomRange(1.6f, 2.6f);
        p.sizeStart = 0.16f * scale;
        p.sizeEnd = RandomRange(0.3f, 0.45f) * scale;
        p.colorStart = {0.1f, 0.08f, 0.08f};
        p.colorEnd = {0.3f, 0.27f, 0.26f};
        p.drag = 0.2f;
        Add(p);
    }
}

void EmitEmbers(const GameState &state, const glm::vec3 &center, float dt)
{
    for (int i = CountFor(10.0f, dt); i > 0; --i)
    {
        Particle p;
        p.position = center + glm::vec3(RandomRange(-7.0f, 7.0f), RandomRange(0.5f, 7.0f), RandomRange(-6.0f, 34.0f));
        // 추적점에서 앞뒤로 퍼지므로 조각마다 실제 생성점이 속하는 구간에서 내보낸다.
        int leg = LegOf(state, p.position.z);
        if (!LegDecided(state, leg)) { continue; }
        SetParticleLeg(leg);
        p.velocity = glm::vec3(RandomRange(-0.5f, 0.5f), RandomRange(0.3f, 1.4f), RandomRange(-0.5f, 0.5f)) + WIND * 2.0f;
        p.life = p.maxLife = RandomRange(1.8f, 3.2f);
        p.sizeStart = RandomRange(0.05f, 0.09f);
        p.sizeEnd = 0.03f;
        p.colorStart = {1.0f, 0.7f, 0.25f};
        p.colorEnd = {1.0f, 0.2f, 0.0f};
        p.glow = true;
        Add(p);
    }
}

void EmitDust(const glm::vec3 &position, const glm::mat4 &emitterToLeg, float perSecond, float dt)
{
    for (int i = CountFor(perSecond, dt); i > 0; --i)
    {
        Particle p;
        p.position = position + glm::vec3(RandomRange(-0.3f, 0.3f), RandomRange(0.05f, 0.15f), RandomRange(-0.2f, 0.2f));
        p.velocity = glm::vec3(RandomRange(-0.8f, 0.8f), RandomRange(1.0f, 2.2f), RandomRange(-1.8f, -0.4f)); // 뒤쪽 위로 튄다.
        p.life = p.maxLife = RandomRange(0.45f, 0.85f);
        p.sizeStart = RandomRange(0.1f, 0.17f);
        p.sizeEnd = RandomRange(0.14f, 0.22f);
        p.colorStart = {0.97f, 0.9f, 0.76f}; // 바닥보다 밝은 색이어야 눈에 띈다.
        p.colorEnd = {0.86f, 0.74f, 0.58f};
        p.lift = -4.5f; // 흙 조각은 튀었다가 다시 떨어진다.
        p.drag = 0.8f;
        AddFromAnimal(p, emitterToLeg);
    }
}

void BurstDust(const glm::vec3 &position, int count, float power)
{
    for (int i = 0; i < count; ++i)
    {
        float angle = RandomRange(0.0f, 6.2831853f);
        glm::vec3 outward(std::cos(angle), 0.0f, std::sin(angle));
        Particle p;
        p.position = position + outward * RandomRange(0.0f, 0.4f) * power;
        p.position.y = RandomRange(0.05f, 0.3f * power);
        p.velocity = (outward * RandomRange(1.0f, 3.2f) + glm::vec3(0.0f, RandomRange(1.5f, 3.6f), 0.0f)) * power;
        p.life = p.maxLife = RandomRange(0.5f, 1.1f);
        p.sizeStart = RandomRange(0.12f, 0.2f) * power;
        p.sizeEnd = RandomRange(0.16f, 0.26f) * power;
        p.colorStart = {0.97f, 0.9f, 0.76f};
        p.colorEnd = {0.84f, 0.72f, 0.56f};
        p.lift = -6.0f;
        p.drag = 1.0f;
        Add(p);
    }
}

void EmitSmoke(const glm::vec3 &position, float scale, float dt)
{
    // EmitFire의 연기와 같은 모양이지만 조금 더 자주, 불꽃 없이 낸다.
    for (int i = CountFor(4.0f, dt); i > 0; --i)
    {
        Particle p;
        p.position = position + glm::vec3(RandomRange(-0.4f, 0.4f), RandomRange(0.1f, 0.5f), RandomRange(-0.3f, 0.3f)) * scale;
        p.velocity = glm::vec3(RandomRange(-0.2f, 0.2f), RandomRange(0.8f, 1.4f), RandomRange(-0.2f, 0.2f)) + WIND;
        p.life = p.maxLife = RandomRange(1.6f, 2.6f);
        p.sizeStart = 0.18f * scale;
        p.sizeEnd = RandomRange(0.35f, 0.5f) * scale;
        p.colorStart = {0.14f, 0.12f, 0.12f};
        p.colorEnd = {0.38f, 0.36f, 0.35f};
        p.drag = 0.2f;
        Add(p);
    }
}

void EmitWater(const glm::vec3 &position, const glm::vec3 &direction, const glm::mat4 &emitterToLeg, float perSecond, float dt)
{
    // 물줄기: 코끝 방향으로 빠르게 날아가다 중력으로 떨어진다.
    glm::vec3 forward = glm::normalize(direction);
    for (int i = CountFor(perSecond, dt); i > 0; --i)
    {
        Particle p;
        p.position = position + glm::vec3(RandomRange(-0.08f, 0.08f), RandomRange(-0.08f, 0.08f), RandomRange(-0.08f, 0.08f));
        p.velocity = forward * RandomRange(6.0f, 8.0f) + glm::vec3(RandomRange(-0.5f, 0.5f), RandomRange(-0.3f, 0.5f), RandomRange(-0.5f, 0.5f));
        p.life = p.maxLife = RandomRange(0.6f, 0.9f);
        p.sizeStart = RandomRange(0.1f, 0.16f);
        p.sizeEnd = RandomRange(0.16f, 0.24f); // 날아가며 퍼진다.
        p.colorStart = {0.6f, 0.85f, 1.0f};
        p.colorEnd = {0.3f, 0.6f, 0.95f};
        p.lift = -9.8f;
        p.drag = 0.3f;
        p.glow = true; // 붉은 산불 조명 아래에서도 물빛이 흐려지지 않게 조명 없이 색 그대로 그린다.
        AddFromAnimal(p, emitterToLeg);
    }
}

void EmitSplash(const glm::vec3 &position, float perSecond, float dt)
{
    // 물보라: 몸 둘레에서 위로 튀었다가 떨어진다. 흰 거품과 파란 물이 섞인다.
    for (int i = CountFor(perSecond, dt); i > 0; --i)
    {
        float angle = RandomRange(0.0f, 6.2831853f);
        glm::vec3 outward(std::cos(angle), 0.0f, std::sin(angle));
        bool foam = Random() < 0.5f;
        Particle p;
        p.position = position + outward * RandomRange(0.5f, 0.9f);
        p.velocity = outward * RandomRange(0.4f, 1.2f) + glm::vec3(0.0f, RandomRange(1.2f, 2.4f), 0.0f);
        p.life = p.maxLife = RandomRange(0.4f, 0.7f);
        p.sizeStart = RandomRange(0.08f, 0.14f);
        p.sizeEnd = RandomRange(0.05f, 0.1f);
        p.colorStart = foam ? glm::vec3(0.95f, 0.98f, 1.0f) : glm::vec3(0.45f, 0.7f, 0.95f);
        p.colorEnd = foam ? glm::vec3(0.8f, 0.9f, 1.0f) : glm::vec3(0.3f, 0.55f, 0.85f);
        p.lift = -9.8f;
        p.drag = 0.5f;
        Add(p);
    }
}
