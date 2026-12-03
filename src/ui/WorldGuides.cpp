#include "ui/WorldGuides.h"
#include "logic/Simulation.h"
#include "model/Scene.h"

static constexpr int RING_SEGMENTS = 48;         // 사거리 원을 이루는 상자 수.
static constexpr float TWO_PI = 6.28318531f;
static constexpr float MINIMAP_BEHIND = 6.0f;    // 미니맵에 보이는 플레이어 뒤쪽 거리(m).
static constexpr float MINIMAP_AHEAD = 40.0f;    // 미니맵에 보이는 플레이어 앞쪽 거리(m).
static constexpr float MINIMAP_HEIGHT = 30.0f;   // 미니맵 카메라 높이(m).
static constexpr float MINIMAP_ASPECT = 0.3f;    // 미니맵 폭 / 높이.

// ── 사거리 원·맞는 동물 화살표 ──
// 사거리 원: 플레이어 발밑 바닥에 반지름 r의 고리. 원 위의 점마다 접선 방향으로 길쭉한 반투명 상자를 놓는다.
static void DrawRangeRing(const PlayerState &player)
{
    // 점프 판정은 3차원 거리(동물 발바닥 ↔ 원숭이) ≤ JUMP_RANGE라서, 바닥에서의 반지름은 원숭이 높이만큼 줄어든다.
    float height = std::max(player.position.y, 0.0f);
    float radius = std::sqrt(std::max(JUMP_RANGE * JUMP_RANGE - height * height, 0.0f));
    float segmentLength = TWO_PI * radius / RING_SEGMENTS * 0.7f;
    for (int i = 0; i < RING_SEGMENTS; ++i)
    {
        float angle = TWO_PI * static_cast<float>(i) / RING_SEGMENTS;
        glm::vec3 point(player.position.x + std::cos(angle) * radius, 0.03f, player.position.z + std::sin(angle) * radius);
        if (std::abs(point.x) > CANYON_HALF_WIDTH + 0.4f) { continue; } // 절벽 안쪽은 건너뛴다.
        // 상자의 길이 방향(z축)을 원의 접선 (-sin, 0, cos)에 맞춘다: Y축으로 -angle 회전.
        glm::mat4 parent = glm::translate(glm::mat4(1.0f), point) *
                           glm::rotate(glm::mat4(1.0f), -angle, glm::vec3(0.0f, 1.0f, 0.0f));
        DrawTransparentCube(parent, glm::vec3(0.0f), glm::vec3(0.2f, 0.05f, segmentLength), glm::vec3(1.0f, 0.95f, 0.55f), 0.6f);
    }
}

// 아래를 가리키는 초록 화살표(줄기 + 넓은 판 + 좁은 판). Y축으로 천천히 돌고 위아래로 흔들린다.
static void DrawGuideArrow(const glm::vec3 &tip, float time)
{
    glm::vec3 position = tip + glm::vec3(0.0f, 0.15f * std::sin(time * 5.0f), 0.0f);
    glm::mat4 arrow = glm::translate(glm::mat4(1.0f), position) *
                      glm::rotate(glm::mat4(1.0f), time * 2.0f, glm::vec3(0.0f, 1.0f, 0.0f));
    const glm::vec3 green(0.3f, 1.0f, 0.35f);
    DrawGlowCube(arrow, {0.0f, 0.5f, 0.0f}, {0.14f, 0.4f, 0.14f}, green);
    DrawGlowCube(arrow, {0.0f, 0.24f, 0.0f}, {0.46f, 0.1f, 0.46f}, green);
    DrawGlowCube(arrow, {0.0f, 0.1f, 0.0f}, {0.24f, 0.1f, 0.24f}, green * 0.85f);
}

void DrawWorldGuides(const GameState &state, float time)
{
    const PlayerState &player = state.player;
    if (state.mode != GameMode::Playing || player.isJumping || player.respawnTimer > 0.0f) { return; }
    DrawRangeRing(player);

    // 다음 장애물에 맞는 동물: 이미 그 동물을 타고 있으면 표시하지 않는다.
    const Obstacle *next = NextObstacle(state);
    const Animal *mount = FindAnimal(state, player.mountedAnimalId);
    if (!next) { return; }
    AnimalType counter = CounterAnimal(next->type);
    if (mount && mount->type == counter) { return; }
    for (const Animal &animal : state.animals)
    {
        if (animal.id == player.mountedAnimalId || animal.type != counter) { continue; }
        if (animal.position.z > next->position.z) { continue; } // 장애물 너머의 동물은 아니다.
        if (glm::distance(animal.position, player.position) > JUMP_RANGE) { continue; } // StartJump와 같은 사거리 판정.
        glm::vec3 head = animal.position + glm::vec3(0.0f, AnimalBackHeight(animal.type) + animal.yOffset + 0.9f,
                                                     animal.halfSize.z * 0.4f);
        DrawGuideArrow(head, time);
    }
}

// ── 미니맵 ──
UiRect MinimapRect(int framebufferWidth, int framebufferHeight)
{
    float u = UiUnit(framebufferWidth, framebufferHeight);
    float height = std::floor(u * 0.5f), width = std::floor(height * MINIMAP_ASPECT), margin = std::floor(u * 0.03f);
    return {static_cast<float>(framebufferWidth) - margin - width, static_cast<float>(framebufferHeight) - margin - height, width,
            height};
}

// 위에서 내려다보는 카메라: 플레이어 앞쪽을 가운데에 두고, 화면 위쪽이 진행 방향(+Z)이 되게 up = (0, 0, 1).
static void MinimapMatrices(const GameState &state, glm::mat4 &view, glm::mat4 &projection, glm::vec3 &eye)
{
    float halfLength = (MINIMAP_BEHIND + MINIMAP_AHEAD) * 0.5f;
    float halfWidth = halfLength * MINIMAP_ASPECT;
    float centerZ = state.player.position.z + (MINIMAP_AHEAD - MINIMAP_BEHIND) * 0.5f;
    eye = glm::vec3(0.0f, MINIMAP_HEIGHT, centerZ);
    view = glm::lookAt(eye, glm::vec3(0.0f, 0.0f, centerZ), glm::vec3(0.0f, 0.0f, 1.0f));
    projection = glm::ortho(-halfWidth, halfWidth, -halfLength, halfLength, 1.0f, MINIMAP_HEIGHT + 10.0f);
}

void DrawMinimapWorld(const GameState &state, float time, const Light &light)
{
    UiRect r = MinimapRect(state.framebufferWidth, state.framebufferHeight);
    int x = static_cast<int>(r.x), width = static_cast<int>(r.w), height = static_cast<int>(r.h);
    int y = state.framebufferHeight - static_cast<int>(r.y) - height; // UI(좌상단 원점) → 뷰포트(좌하단 원점).
    if (width <= 0 || height <= 0) { return; }

    glm::mat4 view, projection;
    glm::vec3 eye;
    MinimapMatrices(state, view, projection, eye);
    BeginViewport(x, y, width, height); // 이 영역만 지우고 그린다.
    BeginScene(view, projection, eye, light, WorldSkyColor(state));
    DrawWorld(state, time);
    DrawTransparentObjects();
    EndViewport(state.framebufferWidth, state.framebufferHeight);
}

void DrawMinimapFrame(const GameState &state)
{
    float u = UiUnit(state.framebufferWidth, state.framebufferHeight);
    UiRect r = MinimapRect(state.framebufferWidth, state.framebufferHeight);
    DrawFrame({r.x - 2.0f, r.y - 2.0f, r.w + 4.0f, r.h + 4.0f}, 2.0f, {0.95f, 0.9f, 0.8f, 0.85f});
    Label("미니맵 · M", r.x + r.w * 0.5f, r.y - u * 0.035f, u * 0.022f, {1.0f, 1.0f, 1.0f, 0.85f}, TextAlign::Center);

    // 플레이어 위치: 월드 좌표를 미니맵의 투영·뷰 행렬로 바꿔 영역 안의 픽셀로 옮긴다(직교 투영이라 w = 1).
    glm::mat4 view, projection;
    glm::vec3 eye;
    MinimapMatrices(state, view, projection, eye);
    glm::vec4 clip = projection * view * glm::vec4(state.player.position, 1.0f);
    float px = r.x + (clip.x * 0.5f + 0.5f) * r.w;
    float py = r.y + (0.5f - clip.y * 0.5f) * r.h;
    float s = std::max(6.0f, u * 0.018f);
    DrawRect(px - s * 0.5f - 1.0f, py - s * 0.5f - 1.0f, s + 2.0f, s + 2.0f, {0.0f, 0.0f, 0.0f, 0.9f});
    DrawRect(px - s * 0.5f, py - s * 0.5f, s, s, UI_YELLOW);
    DrawRect(px - s * 0.15f, py - s * 1.3f, s * 0.3f, s * 0.7f, UI_YELLOW); // 진행 방향 표시.
}
