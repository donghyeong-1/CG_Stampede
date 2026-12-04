#include "model/Shadows.h"
#include "model/Sky.h"
#include "model/Track.h"
#include "render/Renderer.h"

static constexpr float SHADOW_Y = 0.02f;          // 바닥(y = 0) 바로 위. 바닥과 겹쳐 깜빡이지 않을 만큼만 띄운다.
static constexpr float SHADOW_ALPHA = 0.55f;      // 땅에 붙어 있을 때의 진하기.
static constexpr float SHADOW_FADE_HEIGHT = 3.5f; // 이 높이까지 떠오르면 가장 옅어진다.
static constexpr float SHADOW_BEHIND = 14.0f, SHADOW_AHEAD = 55.0f; // 추적점 기준으로 그리는 z 구간(화면에 보이는 만큼).
static constexpr float GAP_MARGIN = 0.1f;
static constexpr float MAX_SHADOW_SHIFT = 1.4f;   // 해가 낮아도 그림자를 이 이상 밀지 않는다(m).

// 토끼 뜀 높이(src/model/Rabbit.cpp와 같은 식: |sin(7t)| × 0.35m × 크기 1.7).
static float RabbitHopHeight(float time)
{
    return std::abs(std::sin(time * 7.0f)) * 0.35f * 1.7f;
}

// 그림자 사각형(z 범위 [z - halfZ, z + halfZ])이 균열·강 자리에 걸치는가. 걸치면 구멍 위에 그림자가 떠 보이므로 그리지 않는다.
static bool OverGap(const GameState &state, float z, float halfZ)
{
    for (const Obstacle &obstacle : state.obstacles)
    {
        float gapHalf = 0.0f;
        if (obstacle.type == ObstacleType::Crack) { gapHalf = obstacle.halfSize.z; }
        if (obstacle.type == ObstacleType::River) { gapHalf = RIVER_HALF_LENGTH; }
        if (gapHalf > 0.0f && std::abs(z - obstacle.position.z) < gapHalf + halfZ + GAP_MARGIN) { return true; }
    }
    return false;
}

// 바닥 위 (x, z)에 반크기 (halfX, halfZ)의 그림자 하나. height(m)만큼 떠 있으면 작아지고 옅어진다.
// 그림자는 해 반대쪽으로 민다: 밀리는 거리 = (물체 중심 높이 + 뜬 높이) / tan(해의 고도), 최대 MAX_SHADOW_SHIFT.
// 해가 앞쪽(출구 쪽) 하늘에 있으므로 그림자가 카메라 쪽으로 비어져 나와 몸에 가려지지 않는다.
// base는 그 물체를 그리는 구간 행렬이다. 해는 월드에 고정되어 있으므로 해 방향을 구간 쪽 좌표로 되돌려(회전의 역) 민다.
static void DrawBlob(const GameState &state, const glm::mat4 &base, float x, float z, float halfX, float halfZ, float height,
                     float bodyHeight, float strength)
{
    float lift = std::max(height, 0.0f);
    float scale = 1.0f / (1.0f + 0.35f * lift);                                                      // 높을수록 작게.
    float alpha = SHADOW_ALPHA * strength * std::clamp(1.0f - lift / SHADOW_FADE_HEIGHT, 0.3f, 1.0f); // 높을수록 옅게.
    halfX *= scale;
    halfZ *= scale;
    // 회전만 있는 행렬의 역행렬 = 전치. 월드의 해 방향을 이 구간의 규칙 좌표 방향으로 바꾼다.
    glm::vec3 sun = glm::transpose(glm::mat3(base)) * SunDirection(state);
    glm::vec2 away(-sun.x, -sun.z); // 바닥에서 해 반대쪽.
    float flat = glm::length(away);
    if (flat > 0.001f)
    {
        float shift = std::min((bodyHeight + lift) * flat / std::max(sun.y, 0.05f), MAX_SHADOW_SHIFT); // 높이 / tan(고도).
        away = away / flat * shift * 0.6f; // 사각형 중심은 그만큼까지는 옮기지 않는다(몸 바로 아래에서부터 이어지게).
        x += away.x;
        z += away.y;
        halfX += std::abs(away.x) * 0.5f; // 미는 방향으로 조금 늘인다.
        halfZ += std::abs(away.y) * 0.5f;
    }
    if (OverGap(state, z, halfZ)) { return; }
    // 바닥 정점과 같은 방향(위에서 볼 때 반시계)으로 네 꼭짓점을 놓는다.
    const glm::vec3 corners[4]{{x - halfX, SHADOW_Y, z - halfZ}, {x - halfX, SHADOW_Y, z + halfZ}, {x + halfX, SHADOW_Y, z + halfZ},
                               {x + halfX, SHADOW_Y, z - halfZ}};
    const glm::vec2 uvs[4]{{0.0f, 0.0f}, {0.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, 0.0f}};
    SetWorldBase(base);
    DrawTransparentQuad(corners, uvs, SkyTexture(SkyImage::Shadow), glm::vec3(0.0f), alpha, false, true);
}

void DrawShadows(const GameState &state, float time)
{
    const PlayerState &player = state.player;
    float focusZ = player.position.z;
    auto visible = [focusZ](float z) { return z > focusZ - SHADOW_BEHIND && z < focusZ + SHADOW_AHEAD; };

    for (const Animal &animal : state.animals)
    {
        // 물에 잠겼거나(헤엄) 균열로 떨어지는 중(yOffset < 0)이면 그리지 않는다. 도약 중(yOffset > 0)에는 작고 옅게.
        if (animal.yOffset < -0.05f || !visible(animal.position.z)) { continue; }
        DrawBlob(state, AnimalDrawBase(state, animal), animal.position.x, animal.position.z, animal.halfSize.x * 1.4f, animal.halfSize.z * 1.2f, animal.yOffset,
                 animal.halfSize.y, 1.0f);
    }
    // 원숭이: 동물 등에 타고 있을 때는 동물 그림자에 묻히므로 점프 중에만. 높이는 바닥에서 원숭이까지.
    if (player.isJumping && player.position.y > 0.0f)
    {
        DrawBlob(state, PointLegMatrix(state, player.position), player.position.x, player.position.z, 0.32f, 0.32f, player.position.y, 0.3f, 0.9f);
    }
    // 훈련장 토끼(DrawWorld가 원숭이 옆에 그리는 자리와 같다).
    if (state.stageIndex == TUTORIAL_STAGE)
    {
        DrawBlob(state, PointLegMatrix(state, player.position), CANYON_HALF_WIDTH - 0.7f, player.position.z + 1.2f, 0.35f, 0.5f, RabbitHopHeight(time), 0.3f, 0.8f);
    }
    // 바위 장벽: 부서지기 전에만(파편이 날아가는 동안은 그리지 않는다).
    for (const Obstacle &obstacle : state.obstacles)
    {
        if (obstacle.type != ObstacleType::Rock || obstacle.consumed || !visible(obstacle.position.z)) { continue; }
        if (!LegDecided(state, LegOf(state, obstacle.position.z))) { continue; }
        DrawBlob(state, PointLegMatrix(state, obstacle.position), obstacle.position.x, obstacle.position.z, obstacle.halfSize.x + 0.4f, obstacle.halfSize.z * 1.6f + 0.5f, 0.0f,
                 obstacle.halfSize.y, 0.8f);
    }
    // 불붙은 통나무.
    for (const Hazard &hazard : state.hazards)
    {
        if (hazard.broken || !visible(hazard.position.z)) { continue; }
        if (!LegDecided(state, LegOf(state, hazard.position.z))) { continue; }
        DrawBlob(state, PointLegMatrix(state, hazard.position), hazard.position.x, hazard.position.z, hazard.halfSize.x + 0.35f, hazard.halfSize.z + 0.35f, 0.0f, hazard.halfSize.y, 0.8f);
    }
}
