#include "model/Sky.h"
#include "logic/Stage.h"
#include "model/Models.h"
#include "model/Scene.h"
#include "model/Track.h"
#include "render/Renderer.h"

// ── 불빛(보조 점광원) ──
static constexpr float FIRE_LIGHT_RANGE = 16.0f;  // 추적점에서 이 거리 안의 불만 광원 후보로 삼는다.
static constexpr float FIRE_LIGHT_FADE = 4.0f;    // 후보 범위 끝 4m에서는 세기를 0으로 줄여 들고 날 때 튀지 않게 한다.
static constexpr float FIRE_SWITCH_SPEED = 4.0f;  // 목록에 들고 나는 불의 세기가 0 ↔ 1로 바뀌는 빠르기(초당, 0.25초).
static const glm::vec3 FIRE_LIGHT_COLOR(1.0f, 0.55f, 0.22f);
static constexpr float FIRE_WALL_STRENGTH = 2.6f; // 불길 장벽(폭 8m, 가장 큰 불).
static constexpr float LOG_STRENGTH = 1.0f;       // 불붙은 통나무.
static constexpr float SPOT_STRENGTH = 0.8f;      // 불타는 나무·타는 구조물(× 불꽃 크기).
static constexpr float TITLE_FILL_STRENGTH = 2.2f; // 타이틀 인물 앞 불빛(약 2m 떨어진 인물에서 0.6 상한 가까이).

// 하늘 그라데이션: 고도 SKY_V0_DEG에서 텍스처 v = 0(지평선, 투명), SKY_V1_DEG에서 v = 1(위쪽 색).
static constexpr float SKY_V0_DEG = -4.0f, SKY_V1_DEG = 60.0f;

struct FireCandidate
{
    glm::vec3 position;
    float strength;
    float distance;
};

// 셰이더에 넘기는 불빛 자리. 같은 불은 같은 자리를 계속 쓰고, weight로 켜고 끈다.
struct FireSlot
{
    glm::vec3 position;
    float strength; // 그 불의 기본 세기(꺼지는 불길은 줄어든다).
    float weight;   // 0 ~ 1. 목록에 들어오면 1 쪽으로, 빠지면 0 쪽으로 움직인다.
    bool wanted;    // 이번 프레임에 가까운 불 MAX_FIRE_LIGHTS개 안에 들었다.
};
static FireSlot fireSlots[MAX_FIRE_LIGHTS]{};
static float lastFireTime = -1.0f;

static float Progress(const GameState &state)
{
    return std::clamp(state.player.progress, 0.0f, 1.0f);
}

static float Smooth(float edge0, float edge1, float x)
{
    float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

glm::vec3 SunDirection(const GameState &state)
{
    const StageDef &stage = CurrentStage(state);
    float t = Progress(state);
    return SkyDirection(glm::mix(stage.sunAzimuthStart, stage.sunAzimuthEnd, t),
                        glm::mix(stage.sunElevationStart, stage.sunElevationEnd, t));
}

glm::vec3 StageHorizonColor(const GameState &state)
{
    const StageDef &stage = CurrentStage(state);
    glm::vec3 horizon = glm::mix(stage.skyColor, stage.horizonEnd, Progress(state));
    // 출구 40m 앞부터 안개색이 출구 빛 쪽으로 밝아진다(최대 35%).
    float nearExit = Smooth(state.stageLength - 40.0f, state.stageLength - 5.0f, state.player.position.z);
    return glm::mix(horizon, stage.exitGlowColor, nearExit * 0.35f);
}

// 가까운 불을 골라 light.firePos / fireColor를 채운다.
static void ChooseFireLights(const GameState &state, const glm::vec3 &focus, float time, float scale, Light &light)
{
    float dt = lastFireTime < 0.0f ? 1.0f : std::clamp(time - lastFireTime, 0.0f, 0.1f);
    lastFireTime = time;

    // 1) 후보: 꺼지지 않은 불길 장벽, 부서지지 않은 통나무, 불 위치 목록(불타는 나무·타는 구조물).
    static std::vector<FireCandidate> candidates; // 매 프레임 새로 할당하지 않도록 재사용한다.
    candidates.clear();
    // 불의 자리는 규칙 좌표라 그 구간의 구간 행렬로 월드로 옮긴다(focus와 셰이더의 firePos는 월드 좌표). 정해지지 않은 구간은 뺀다.
    auto consider = [&](const glm::vec3 &trackPosition, float strength)
    {
        if (strength <= 0.0f || std::abs(trackPosition.z - state.player.position.z) > FIRE_LIGHT_RANGE + 25.0f) { return; }
        int leg = LegOf(state, trackPosition.z);
        if (!LegDecided(state, leg)) { return; }
        glm::vec3 position = glm::vec3(LegMatrix(state, leg) * glm::vec4(trackPosition, 1.0f));
        float distance = glm::length(position - focus);
        if (distance < FIRE_LIGHT_RANGE) { candidates.push_back({position, strength, distance}); }
    };
    for (const Obstacle &obstacle : state.obstacles)
    {
        if (obstacle.type != ObstacleType::FireWall) { continue; }
        float burning = obstacle.consumed ? 1.0f - (state.time - obstacle.breakTime) / FIRE_FADE_TIME : 1.0f; // 꺼지는 동안 줄어든다.
        consider(glm::vec3(obstacle.position.x, 1.0f, obstacle.position.z), FIRE_WALL_STRENGTH * std::clamp(burning, 0.0f, 1.0f));
    }
    for (const Hazard &hazard : state.hazards)
    {
        if (!hazard.broken) { consider(hazard.position + glm::vec3(0.0f, 0.9f, 0.0f), LOG_STRENGTH); }
    }
    for (const FireSpot &spot : WorldFireSpots())
    {
        consider(spot.position, SPOT_STRENGTH * spot.scale);
    }
    // 타이틀에서만: 인물들 앞의 약한 불빛 하나(TitleFillLight, 월드 좌표). 거리 0으로 넣어 늘 목록에 든다.
    // 달·해가 인물 뒤에 있어 얼굴이 그늘지므로, 우는 아기와 웃는 아기들의 얼굴이 읽히게 앞에서 비춘다.
    if (state.mode == GameMode::Title) { candidates.push_back({TitleFillLight(), TITLE_FILL_STRENGTH, 0.0f}); }
    // 가까운 순으로 MAX_FIRE_LIGHTS개.
    size_t keep = std::min(candidates.size(), static_cast<size_t>(MAX_FIRE_LIGHTS));
    std::partial_sort(candidates.begin(), candidates.begin() + static_cast<std::ptrdiff_t>(keep), candidates.end(),
                      [](const FireCandidate &a, const FireCandidate &b) { return a.distance < b.distance; });

    // 2) 자리 맞추기: 이미 자리가 있는 불은 그대로 두고, 새 불은 빈 자리(세기 0)에 넣는다.
    for (FireSlot &slot : fireSlots) { slot.wanted = false; }
    for (size_t i = 0; i < keep; ++i)
    {
        const FireCandidate &c = candidates[i];
        float edge = Smooth(FIRE_LIGHT_RANGE, FIRE_LIGHT_RANGE - FIRE_LIGHT_FADE, c.distance); // 범위 끝에서 0.
        FireSlot *found = nullptr;
        for (FireSlot &slot : fireSlots)
        {
            if (slot.weight > 0.0f && glm::length(slot.position - c.position) < 0.05f) { found = &slot; }
        }
        if (!found)
        {
            for (FireSlot &slot : fireSlots)
            {
                if (slot.weight <= 0.0f && !slot.wanted && !found) { found = &slot; found->position = c.position; }
            }
        }
        if (found)
        {
            found->wanted = true;
            found->strength = c.strength * edge;
        }
    }

    // 3) 세기를 목표(목록 안 = 1, 밖 = 0)로 천천히 옮기고, 일렁임을 곱해 넘긴다.
    light.fireCount = 0;
    for (FireSlot &slot : fireSlots)
    {
        float target = slot.wanted ? 1.0f : 0.0f;
        float step = FIRE_SWITCH_SPEED * dt;
        slot.weight = slot.weight < target ? std::min(target, slot.weight + step) : std::max(target, slot.weight - step);
        if (slot.weight <= 0.0f) { continue; }
        // 일렁임: 느린 주기 두 개(약 2.7초, 1.6초)를 섞어 ±14% 안. 불마다 위상을 달리한다.
        float phase = slot.position.x * 1.7f + slot.position.z * 0.37f;
        float flicker = 1.0f + 0.08f * std::sin(time * 2.3f + phase) + 0.06f * std::sin(time * 3.9f + phase * 2.1f);
        light.firePos[light.fireCount] = slot.position;
        light.fireColor[light.fireCount] = FIRE_LIGHT_COLOR * (slot.strength * slot.weight * flicker * scale);
        ++light.fireCount;
    }
}

Light StageLight(const GameState &state, const glm::vec3 &focus, float time)
{
    const StageDef &stage = CurrentStage(state);
    float t = Progress(state);
    Light light;
    light.position = focus + SunDirection(state) * LIGHT_DISTANCE;
    light.color = glm::mix(stage.lightStart, stage.lightEnd, t) * glm::mix(LIGHT_INTENSITY_START, LIGHT_INTENSITY_END, t);
    light.ambient = glm::mix(stage.ambientStart, stage.ambientEnd, t);
    light.fogColor = StageHorizonColor(state);
    light.fogStart = stage.fogStart;
    light.fogRange = stage.fogRange;
    light.fogMax = stage.fogMax;
    ChooseFireLights(state, focus, time, stage.fireLightScale, light);
    return light;
}

// ── 하늘 배경 ──
// 화면 가운데 세로줄의 NDC y에서 시선이 향하는 고도(도). 투영·뷰 행렬을 거꾸로 따라간다(피킹 레이와 같은 방법).
static float ElevationAtScreenY(const glm::mat4 &inverseViewProjection, float ndcY)
{
    glm::vec4 nearPoint = inverseViewProjection * glm::vec4(0.0f, ndcY, -1.0f, 1.0f);
    glm::vec4 farPoint = inverseViewProjection * glm::vec4(0.0f, ndcY, 1.0f, 1.0f);
    glm::vec3 direction = glm::normalize(glm::vec3(farPoint) / farPoint.w - glm::vec3(nearPoint) / nearPoint.w);
    return glm::degrees(std::asin(std::clamp(direction.y, -1.0f, 1.0f)));
}

// 하늘의 한 점(eye에서 direction 쪽 먼 곳)을 화면 NDC로. 카메라 뒤면 false.
static bool SkyToScreen(const glm::mat4 &viewProjection, const glm::vec3 &eye, const glm::vec3 &direction, glm::vec2 &ndc)
{
    glm::vec4 clip = viewProjection * glm::vec4(eye + direction * 150.0f, 1.0f);
    if (clip.w <= 0.0f) { return false; }
    ndc = glm::vec2(clip) / clip.w; // 원근 나눗셈.
    return true;
}

void DrawSky(const GameState &state, const glm::mat4 &view, const glm::mat4 &projection, const glm::vec3 &eye, float time)
{
    const StageDef &stage = CurrentStage(state);
    float t = Progress(state);
    glm::mat4 viewProjection = projection * view;
    glm::mat4 inverseViewProjection = glm::inverse(viewProjection);
    float aspect = projection[1][1] / projection[0][0]; // 원근 투영 행렬의 (1,1)/(0,0) = 가로/세로 비.

    // 1) 그라데이션: 화면 아래·위 가장자리가 보는 고도를 텍스처 v로 바꿔, 하늘을 올려다볼수록 위쪽 색이 진해진다.
    //    지평선 아래(게임 화면 대부분)는 v < 0이라 투명 → 화면 지우는 색(지평선 = 안개색)이 그대로 보인다.
    float vBottom = (ElevationAtScreenY(inverseViewProjection, -1.0f) - SKY_V0_DEG) / (SKY_V1_DEG - SKY_V0_DEG);
    float vTop = (ElevationAtScreenY(inverseViewProjection, 1.0f) - SKY_V0_DEG) / (SKY_V1_DEG - SKY_V0_DEG);
    if (vTop > 0.0f)
    {
        const glm::vec2 uvs[4]{{0.0f, vBottom}, {1.0f, vBottom}, {1.0f, vTop}, {0.0f, vTop}};
        glm::vec3 top = glm::mix(stage.skyTopStart, stage.skyTopEnd, t);
        DrawBackgroundQuad({-1.0f, -1.0f}, {1.0f, 1.0f}, uvs, SkyTexture(SkyImage::Gradient), glm::vec4(top, 1.0f));
    }

    // 2) 해·달: 실제 광원 방향의 하늘에 스스로 빛나는 원반을 그린다. 배경이라 절벽·나무가 앞을 가린다.
    glm::vec3 sunDirection = SunDirection(state);
    glm::vec2 center;
    if (SkyToScreen(viewProjection, eye, sunDirection, center) && std::abs(center.x) < 1.3f && std::abs(center.y) < 1.3f)
    {
        float halfHeight = stage.moon ? 0.13f : 0.17f; // 그림 가장자리의 빛무리까지 포함한 크기(NDC).
        glm::vec2 half(halfHeight / aspect, halfHeight);
        float elevation = glm::degrees(std::asin(std::clamp(sunDirection.y, -1.0f, 1.0f)));
        glm::vec3 color = stage.moon ? glm::vec3(0.85f, 0.9f, 1.0f)
                                     : glm::mix(glm::vec3(1.0f, 0.72f, 0.45f), glm::vec3(1.0f, 0.97f, 0.88f), Smooth(3.0f, 35.0f, elevation));
        const glm::vec2 uvs[4]{{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};
        DrawBackgroundQuad(center - half, center + half, uvs, SkyTexture(stage.moon ? SkyImage::Moon : SkyImage::Sun), glm::vec4(color, 1.0f));
    }

    // 3) 연기·구름 띠 두 줄: 카메라가 보는 방위의 고도 [e0, e1] 구간에 화면 폭 전체로 깔고, u를 시간에 따라 민다.
    glm::vec3 forward = glm::vec3(glm::inverse(view) * glm::vec4(0.0f, 0.0f, -1.0f, 0.0f));
    float cameraAzimuth = glm::degrees(std::atan2(-forward.x, forward.z));
    struct Band { float e0, e1, speed, alphaScale, horizonMix; };
    const Band bands[2]{{2.0f, 12.0f, 0.006f, 0.8f, 0.35f}, {9.0f, 24.0f, 0.004f, 1.0f, 0.0f}};
    for (int i = 0; i < 2; ++i)
    {
        const Band &band = bands[i];
        glm::vec2 low, high;
        if (!SkyToScreen(viewProjection, eye, SkyDirection(cameraAzimuth, band.e0), low) ||
            !SkyToScreen(viewProjection, eye, SkyDirection(cameraAzimuth, band.e1), high))
        {
            continue;
        }
        if (low.y > 1.0f || high.y < -1.0f) { continue; } // 화면 밖.
        float u0 = cameraAzimuth / 90.0f + time * band.speed + static_cast<float>(i) * 0.37f;
        const glm::vec2 uvs[4]{{u0, 0.0f}, {u0 + 1.6f, 0.0f}, {u0 + 1.6f, 1.0f}, {u0, 1.0f}};
        glm::vec3 color = glm::mix(stage.cloudColor, StageHorizonColor(state), band.horizonMix);
        DrawBackgroundQuad({-1.0f, low.y}, {1.0f, high.y}, uvs, SkyTexture(SkyImage::Clouds), glm::vec4(color, stage.cloudAlpha * band.alphaScale));
    }
}

// ── 출구의 빛 ──
void DrawExitLight(const GameState &state, float time)
{
    const StageDef &stage = CurrentStage(state);
    float z0 = state.stageLength;
    float pulse = 1.0f + 0.08f * std::sin(time * 1.3f); // 느리게 숨 쉬듯(±8%).
    struct Layer { float offset, halfWidth, height, alpha; };
    const Layer layers[4]{{2.5f, 3.2f, 13.0f, 0.30f}, {5.5f, 4.0f, 15.0f, 0.24f}, {9.0f, 4.6f, 17.0f, 0.20f}, {12.0f, 5.2f, 18.0f, 0.16f}};
    const glm::vec2 uvs[4]{{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}}; // v = 0이 바닥(가장 밝다).
    for (const Layer &layer : layers)
    {
        float z = z0 + layer.offset;
        const glm::vec3 corners[4]{{-layer.halfWidth, 0.0f, z}, {layer.halfWidth, 0.0f, z}, {layer.halfWidth, layer.height, z},
                                   {-layer.halfWidth, layer.height, z}};
        DrawTransparentQuad(corners, uvs, SkyTexture(SkyImage::Beam), stage.exitGlowColor, layer.alpha * pulse, false, false);
    }
}

// ── 타이틀 카메라 ──
void TitleCamera(const GameState &state, const glm::vec3 &focus, glm::vec3 &eye, glm::vec3 &target)
{
    const StageDef &stage = CurrentStage(state);
    float t = Progress(state);
    float azimuth = glm::mix(stage.sunAzimuthStart, stage.sunAzimuthEnd, t);
    float elevation = glm::mix(stage.sunElevationStart, stage.sunElevationEnd, t);
    // 해가 화면 위쪽 오른편에 오도록 방위는 12° 덜 돌리고(길이 화면에 남게 ±40° 안), 고도는 해보다 17° 낮춰 본다.
    // 세로 시야가 45°라 해가 높으면(40°) 카메라도 22°쯤 올려다봐야 해가 화면 안에 든다. 그래서 눈을 땅에서 0.4m로
    // 낮춰 플레이어가 탄 동물 5.5m 뒤에 둔다: 올려다봐도 가까운 동물의 등과 머리, 양옆 협곡이 화면 아래 3분의 1에 남는다.
    // 해·달은 오른쪽 위, 나무 간판과 메뉴 판은 왼쪽에 와서 서로 가리지 않는다.
    float yaw = std::clamp(azimuth - 12.0f, -40.0f, 40.0f);
    float pitch = std::clamp(elevation - 17.0f, 3.0f, 24.0f);
    // 해가 지평선 가까이 낮으면(새벽 2°) 낮은 눈에서는 절벽·동물에 가리므로, 해가 낮을수록 눈을 올린다(최대 3m).
    float eyeHeight = std::clamp(3.0f - elevation * 0.1f, 0.4f, 3.0f);
    // 눈은 길 가운데보다 카메라 쪽(+X)으로 2.5m: 건너편 절벽 위 구조물이 해 방향(길 끝)과 덜 겹친다.
    eye = glm::vec3(2.5f, eyeHeight, focus.z - 5.5f); // 눈높이는 땅 기준(추적점 높이와 무관).
    target = eye + SkyDirection(yaw, pitch) * 10.0f;
}
