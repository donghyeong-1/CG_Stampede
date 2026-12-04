#include "ui/WorldGuides.h"
#include "logic/Camera.h"
#include "logic/Simulation.h"
#include "logic/Stage.h"
#include "logic/Tutorial.h"
#include "model/Scene.h"
#include "model/Track.h"
#include "render/Texture.h"

static constexpr int RING_SEGMENTS = 48;         // 사거리 원을 이루는 상자 수.
static constexpr float TWO_PI = 6.28318531f;
static constexpr float MINIMAP_BEHIND = 6.0f;    // 미니맵에 보이는 플레이어 뒤쪽 거리(m).
static constexpr float MINIMAP_AHEAD = 40.0f;    // 미니맵에 보이는 플레이어 앞쪽 거리(m).
static constexpr float MINIMAP_HEIGHT = 30.0f;   // 미니맵 카메라 높이(m).
static constexpr float MINIMAP_ASPECT = 0.3f;    // 미니맵 폭 / 높이.
static constexpr float SPACE_BAND_LENGTH = 2.5f; // "여기서 Space" 띠의 길이(m): 장애물 앞 이만큼 안에서 Space.
// 월드 안내 색도 UI와 같은 바랜 잎 초록·불씨 주황 계열(스스로 빛나므로 조금 밝게).
static const glm::vec3 GUIDE_GREEN(0.62f, 0.86f, 0.38f);
static const glm::vec3 GUIDE_YELLOW(1.0f, 0.74f, 0.3f);
static const glm::vec3 GUIDE_ORANGE(0.95f, 0.46f, 0.16f);

// ── 사거리 원·맞는 동물 화살표 ──
// 사거리 원: 플레이어 발밑 바닥에 반지름 r의 고리. 원 위의 점마다 접선 방향으로 길쭉한 반투명 상자를 놓는다.
static void DrawRangeRing(const GameState &state)
{
    const PlayerState &player = state.player;
    // 점프 판정은 3차원 거리(동물 발바닥 ↔ 플레이어) ≤ JumpRange(원숭이 5.5m, 토끼 6.5m)라서, 바닥에서의 반지름은 플레이어 높이만큼 줄어든다.
    float range = JumpRange(state);
    float height = std::max(player.position.y, 0.0f);
    float radius = std::sqrt(std::max(range * range - height * height, 0.0f));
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

// 아래를 가리키는 화살표(줄기 + 넓은 판 + 좁은 판). Y축으로 천천히 돌고 위아래로 흔들린다(스스로 빛남).
// 맞는 동물은 초록·보통 크기, 튜토리얼 강조는 노랑·주황에 scale을 키워 구별한다.
static void DrawGuideArrow(const glm::vec3 &tip, float time, const glm::vec3 &color, float scale)
{
    glm::vec3 position = tip + glm::vec3(0.0f, 0.15f * scale * std::sin(time * 5.0f), 0.0f);
    glm::mat4 arrow = glm::translate(glm::mat4(1.0f), position) *
                      glm::rotate(glm::mat4(1.0f), time * 2.0f, glm::vec3(0.0f, 1.0f, 0.0f)) *
                      glm::scale(glm::mat4(1.0f), glm::vec3(scale));
    DrawGlowCube(arrow, {0.0f, 0.5f, 0.0f}, {0.14f, 0.4f, 0.14f}, color);
    DrawGlowCube(arrow, {0.0f, 0.24f, 0.0f}, {0.46f, 0.1f, 0.46f}, color);
    DrawGlowCube(arrow, {0.0f, 0.1f, 0.0f}, {0.24f, 0.1f, 0.24f}, color * 0.85f);
}

// 동물 머리 위 화살표 끝 위치.
static glm::vec3 AnimalArrowTip(const Animal &animal)
{
    return animal.position + glm::vec3(0.0f, AnimalBackHeight(animal.type) + animal.yOffset + 0.9f, animal.halfSize.z * 0.4f);
}

// 통나무 위 화살표 끝 위치.
static glm::vec3 HazardArrowTip(const Hazard &hazard)
{
    return hazard.position + glm::vec3(0.0f, hazard.halfSize.y * 2.0f + 1.1f, 0.0f);
}

// "여기서 Space" 띠의 가운데(장애물 앞 SPACE_BAND_LENGTH 구간의 바닥).
static glm::vec3 SpaceBandCenter(const Obstacle &obstacle)
{
    float front = obstacle.position.z - obstacle.halfSize.z;
    return {0.0f, 0.03f, front - SPACE_BAND_LENGTH * 0.5f - 0.1f};
}

// 튜토리얼 강조: 대상이 지금 그릴 만한지(장애물은 아직 앞에 있고 지나가지 않았는지) 확인해 돌려준다.
static const Obstacle *FocusObstacle(const GameState &state, const TutorialFocus &focus)
{
    if (focus.obstacleIndex < 0 || focus.obstacleIndex >= static_cast<int>(state.obstacles.size())) { return nullptr; }
    const Obstacle &obstacle = state.obstacles[static_cast<size_t>(focus.obstacleIndex)];
    if (obstacle.consumed || state.player.position.z > obstacle.position.z - obstacle.halfSize.z) { return nullptr; }
    return &obstacle;
}

static const Hazard *FocusHazard(const GameState &state, const TutorialFocus &focus)
{
    if (focus.hazardIndex < 0 || focus.hazardIndex >= static_cast<int>(state.hazards.size())) { return nullptr; }
    const Hazard &hazard = state.hazards[static_cast<size_t>(focus.hazardIndex)];
    if (hazard.broken || state.player.position.z > hazard.position.z + hazard.halfSize.z) { return nullptr; }
    return &hazard;
}

// 튜토리얼 강조(plan_final.md 6장 "화면 강조"): 갈아탈 동물 위 노란 큰 화살표, 피할 통나무 위 주황 화살표,
// 균열·바위 앞 바닥에 "여기서 Space" 띠(조명 없이 빛나는 반투명 상자, 알파가 sin으로 깜빡인다).
static void DrawTutorialFocus(const GameState &state, const TutorialFocus &focus, float time)
{
    if (const Animal *animal = focus.animalId >= 0 ? FindAnimal(state, focus.animalId) : nullptr)
    {
        SetWorldBase(AnimalDrawBase(state, *animal));
        if (animal->id != state.player.mountedAnimalId) { DrawGuideArrow(AnimalArrowTip(*animal) + glm::vec3(0.0f, 0.2f, 0.0f), time, GUIDE_YELLOW, 1.6f); }
    }
    if (const Hazard *hazard = FocusHazard(state, focus))
    {
        SetWorldBase(PointLegMatrix(state, hazard->position));
        DrawGuideArrow(HazardArrowTip(*hazard), time, GUIDE_ORANGE, 1.5f);
    }
    if (const Obstacle *obstacle = FocusObstacle(state, focus))
    {
        SetWorldBase(PointLegMatrix(state, obstacle->position));
        float alpha = 0.35f + 0.15f * std::sin(time * 6.0f);
        glm::mat4 band = glm::translate(glm::mat4(1.0f), SpaceBandCenter(*obstacle));
        DrawTransparentCube(band, glm::vec3(0.0f), {CANYON_HALF_WIDTH * 2.0f, 0.04f, SPACE_BAND_LENGTH}, GUIDE_YELLOW, alpha, false);
        // 띠의 앞·뒤 가장자리 선(조금 더 진하게).
        for (float edge : {-0.5f, 0.5f})
        {
            DrawTransparentCube(band, {0.0f, 0.01f, edge * SPACE_BAND_LENGTH}, {CANYON_HALF_WIDTH * 2.0f, 0.05f, 0.12f}, GUIDE_YELLOW,
                                0.75f, false);
        }
    }
}

void DrawWorldGuides(const GameState &state, float time)
{
    const PlayerState &player = state.player;
    if (state.mode != GameMode::Playing || player.isJumping || player.respawnTimer > 0.0f) { return; }
    // 안내 표시는 규칙 좌표로 만들고, 그 대상이 있는 구간의 행렬(SetWorldBase)로 꺾인 길 위에 놓는다.
    SetWorldBase(PlayerDrawBase(state));
    DrawRangeRing(state);
    TutorialFocus focus = TutorialHighlight(state); // 튜토리얼이 아니면 모두 -1.
    DrawTutorialFocus(state, focus, time);

    // 다음 장애물에 맞는 동물: 이미 그 동물을 타고 있으면 표시하지 않는다. 튜토리얼 강조 동물은 노란 화살표만.
    const Obstacle *next = NextObstacle(state);
    const Animal *mount = FindAnimal(state, player.mountedAnimalId);
    if (!next) { SetWorldBase(glm::mat4(1.0f)); return; }
    AnimalType counter = CounterAnimal(next->type);
    if (mount && mount->type == counter) { SetWorldBase(glm::mat4(1.0f)); return; }
    // 훈련장의 조향·피하기 단계에서는 갈아타기를 아직 배우지 않았으므로 초록 화살표를 숨긴다.
    if (state.tutorial.active && (state.tutorial.step == TutorialStep::Steer || state.tutorial.step == TutorialStep::Dodge))
    {
        SetWorldBase(glm::mat4(1.0f));
        return;
    }
    for (const Animal &animal : state.animals)
    {
        if (animal.id == player.mountedAnimalId || animal.id == focus.animalId || animal.type != counter) { continue; }
        if (animal.position.z > next->position.z) { continue; } // 장애물 너머의 동물은 아니다.
        if (glm::distance(animal.position, player.position) > JumpRange(state)) { continue; } // StartJump와 같은 사거리 판정.
        SetWorldBase(AnimalDrawBase(state, animal));
        DrawGuideArrow(AnimalArrowTip(animal), time, GUIDE_GREEN, 1.0f);
    }
    SetWorldBase(glm::mat4(1.0f));
}

// 월드 좌표 → 화면 픽셀(좌상단 원점). 카메라 뒤면 false. 그릴 때와 같은 projection * view를 곱하고 w로 나눈다.
static bool WorldToScreen(const GameState &state, const glm::vec3 &world, float &x, float &y)
{
    glm::vec4 clip = ProjectionMatrix(state.framebufferWidth, state.framebufferHeight) * ViewMatrix() * glm::vec4(world, 1.0f);
    if (clip.w <= 0.01f) { return false; }
    glm::vec3 ndc = glm::vec3(clip) / clip.w;
    x = (ndc.x * 0.5f + 0.5f) * static_cast<float>(state.framebufferWidth);
    y = (0.5f - ndc.y * 0.5f) * static_cast<float>(state.framebufferHeight);
    return ndc.z < 1.0f;
}

// 월드 점 위에 외곽선 글자(바탕 없이 떠 있는 글자는 짙은 갈색 외곽선으로 읽히게 한다). key가 있으면 글자 오른쪽에 키 그림.
// point는 규칙 좌표이고 base(그 대상의 구간 행렬)로 월드로 옮긴 뒤 화면에 투영한다.
static void WorldLabel(const GameState &state, const glm::mat4 &base, const glm::vec3 &point, const std::string &text,
                       const glm::vec4 &color, const char *key = nullptr)
{
    float x = 0.0f, y = 0.0f;
    glm::vec3 world = glm::vec3(base * glm::vec4(point, 1.0f));
    if (!WorldToScreen(state, world, x, y)) { return; }
    float u = UiUnit(state.framebufferWidth, state.framebufferHeight), size = u * 0.045f;
    float keyH = u * 0.05f, keyW = key ? std::max(keyH, TextWidth(key, keyH * 0.44f) + keyH * 0.55f) : 0.0f;
    float textW = TextWidth(text, size), total = textW + (key ? keyW + u * 0.012f : 0.0f);
    glm::mat4 frame = UiPivot(x - total * 0.5f, y - size * 1.4f, -3.0f);
    OutlinedLabel(frame, text, 0.0f, 0.0f, size, color, TextAlign::Left);
    if (key) { DrawKey(frame, key, textW + u * 0.012f, size * 0.12f, keyH); }
}

void DrawWorldGuideLabels(const GameState &state)
{
    const PlayerState &player = state.player;
    if (state.mode != GameMode::Playing || state.tutorial.panelOpen || player.isJumping || player.respawnTimer > 0.0f) { return; }
    TutorialFocus focus = TutorialHighlight(state);
    const glm::vec4 light(1.0f, 0.84f, 0.5f, 1.0f), orange(0.98f, 0.62f, 0.3f, 1.0f);
    if (const Animal *animal = focus.animalId >= 0 ? FindAnimal(state, focus.animalId) : nullptr)
    {
        if (animal->id != player.mountedAnimalId) { WorldLabel(state, AnimalDrawBase(state, *animal), AnimalArrowTip(*animal) + glm::vec3(0.0f, 1.2f, 0.0f), "클릭!", light); }
    }
    if (const Hazard *hazard = FocusHazard(state, focus)) { WorldLabel(state, PointLegMatrix(state, hazard->position), HazardArrowTip(*hazard) + glm::vec3(0.0f, 1.0f, 0.0f), "비켜!", orange); }
    if (const Obstacle *obstacle = FocusObstacle(state, focus))
    {
        WorldLabel(state, PointLegMatrix(state, obstacle->position), SpaceBandCenter(*obstacle) + glm::vec3(0.0f, 0.3f, 0.0f), "여기서", light, "Space");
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

// 위에서 내려다보는 카메라: 플레이어 앞쪽을 가운데에 두고, 화면 위쪽이 늘 지금 구간의 진행 방향이 되게 up을 돌린다.
// 꺾이는 길: 길 가운데(규칙 좌표 (0, 0, z))를 플레이어의 구간 행렬로 월드로 옮기고, 진행 방향은 카메라 방향각을 쓴다
// (꺾을 때 미니맵도 카메라와 함께 0.4초에 걸쳐 돈다). 꺾인 길은 ㄱ자로 보인다.
static void MinimapMatrices(const GameState &state, glm::mat4 &view, glm::mat4 &projection, glm::vec3 &eye)
{
    float halfLength = (MINIMAP_BEHIND + MINIMAP_AHEAD) * 0.5f;
    float halfWidth = halfLength * MINIMAP_ASPECT;
    float yaw = CameraYaw();
    glm::vec3 forward(std::sin(yaw), 0.0f, std::cos(yaw)); // 방향각 yaw로 돌린 +Z.
    glm::vec3 lane = glm::vec3(PlayerDrawBase(state) * glm::vec4(0.0f, 0.0f, state.player.position.z, 1.0f));
    glm::vec3 center = lane + forward * ((MINIMAP_AHEAD - MINIMAP_BEHIND) * 0.5f);
    eye = center + glm::vec3(0.0f, MINIMAP_HEIGHT, 0.0f);
    view = glm::lookAt(eye, center, forward);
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
    Light minimapLight = light;
    minimapLight.fogMax = 0.0f; // 위에서 내려다보는 미니맵은 바닥까지 30m라 안개를 끈다(숲의 짙은 안개가 길을 덮지 않게).
    // 미니맵은 위에서 보므로 길 밖의 빈 곳(갈림길 정면 절벽 너머 등)이 하늘색으로 뚫려 보이지 않게 어두운 바위색으로 지운다.
    BeginScene(view, projection, eye, minimapLight, CurrentStage(state).wallColor * 0.45f);
    DrawWorld(state, time, false); // 미니맵에서는 장식을 그리지 않는다.
    DrawTransparentObjects();
    EndViewport(state.framebufferWidth, state.framebufferHeight);
}

void DrawMinimapFrame(const GameState &state)
{
    float u = UiUnit(state.framebufferWidth, state.framebufferHeight);
    UiRect r = MinimapRect(state.framebufferWidth, state.framebufferHeight);
    // 나무 틀: 짙은 널빤지 네 장(위·아래는 가로, 양옆은 90° 돌려 세운다), 귀퉁이에 못.
    float t = u * 0.024f;
    DrawPlank(UiPivot(r.CenterX(), r.y - t * 0.4f, -0.8f), r.w + t * 2.2f, t, WoodTone::Dark, 201, false, 0);
    DrawPlank(UiPivot(r.CenterX(), r.y + r.h + t * 0.4f, 0.6f), r.w + t * 2.2f, t, WoodTone::Dark, 202, false, 0);
    DrawPlank(UiPivot(r.x - t * 0.4f, r.CenterY(), 90.4f), r.h + t * 1.6f, t, WoodTone::Dark, 203, false, 0);
    DrawPlank(UiPivot(r.x + r.w + t * 0.4f, r.CenterY(), 89.6f), r.h + t * 1.6f, t, WoodTone::Dark, 204, false, 0);
    glm::mat4 screen(1.0f);
    for (int i = 0; i < 4; ++i)
    {
        float nx = i % 2 == 0 ? r.x - t * 0.4f : r.x + r.w + t * 0.4f, ny = i < 2 ? r.y - t * 0.4f : r.y + r.h + t * 0.4f;
        DrawIcon(screen, static_cast<int>(UiImage::Nail), nx, ny, t * 0.8f);
    }

    // 플레이어 위치: 월드 좌표를 미니맵의 투영·뷰 행렬로 바꿔 영역 안의 픽셀로 옮긴다(직교 투영이라 w = 1).
    glm::mat4 view, projection;
    glm::vec3 eye;
    MinimapMatrices(state, view, projection, eye);
    glm::vec4 clip = projection * view * PlayerDrawBase(state) * glm::vec4(state.player.position, 1.0f);
    float px = r.x + (clip.x * 0.5f + 0.5f) * r.w;
    float py = r.y + (0.5f - clip.y * 0.5f) * r.h;
    // 원숭이는 지금까지의 작은 얼굴 그림, 토끼는 토끼 얼굴(HUD 진행 밧줄의 표식과 같은 규칙).
    int marker = state.character == Character::Rabbit ? CharacterImage(state.character) : static_cast<int>(UiImage::Monkey);
    DrawIcon(screen, marker, px, py, std::max(14.0f, u * 0.04f));
}
