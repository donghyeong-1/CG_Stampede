#include "model/Junction.h"
#include "logic/Simulation.h"
#include "logic/Stage.h"
#include "model/Scene.h"
#include "render/Renderer.h"
#include "render/Texture.h"

static const glm::vec3 AXIS_Y(0.0f, 1.0f, 0.0f);
static constexpr float GROUND_DEPTH = 1.0f; // 바위를 바닥 아래로 묻는 깊이(바닥과의 틈이 보이지 않게).

// 검증(--tracktest)용 기록: 켜져 있으면 그리지 않고 상자의 모델 행렬만 모은다.
static std::vector<glm::mat4> *boxRecord = nullptr;

// 바위 상자 하나: 기록 중이면 모델 행렬만, 아니면 그린다. DrawCube와 같은 parent · T · S.
static void RockBox(const glm::mat4 &parent, const glm::vec3 &position, const glm::vec3 &size, const glm::vec3 &color)
{
    if (boxRecord)
    {
        // 오른쪽부터 적용: 단위 상자의 크기를 맞추고(S) → 상자 자리로 옮겨(T) 부모 행렬을 적용한다.
        boxRecord->push_back(parent * glm::translate(glm::mat4(1.0f), position) * glm::scale(glm::mat4(1.0f), size));
        return;
    }
    DrawCube(parent, position, size, color);
}

// x0~x1, z0~z1 바닥 위로 height만큼 솟은 바위(바닥 아래로 GROUND_DEPTH 묻는다) + 윗면 띠.
static void RockSlab(float x0, float x1, float z0, float z1, float height, const glm::vec3 &color, const glm::vec3 &capColor)
{
    const glm::mat4 world(1.0f);
    float capH = std::min(0.6f, std::max(height * 0.28f, 0.25f));
    float bodyTop = height - capH;
    RockBox(world, {(x0 + x1) * 0.5f, (bodyTop - GROUND_DEPTH) * 0.5f, (z0 + z1) * 0.5f}, {x1 - x0, bodyTop + GROUND_DEPTH, z1 - z0}, color);
    RockBox(world, {(x0 + x1) * 0.5f, height - capH * 0.5f, (z0 + z1) * 0.5f}, {x1 - x0 + 0.1f, capH, z1 - z0 + 0.1f}, capColor);
}

// 벽 양식(숲/강기슭/협곡)에 맞는 갈림길 바위 본체 색과 윗면 띠 색.
// 숲은 밝은 사암 띠를 빼고 어두운 잿빛 둔덕에 맞추고, 강기슭은 젖은 흙·이끼 기운이 감도는 차분한 윗면으로 맞춘다.
static WallStyle JunctionWallStyle(const GameState &state)
{
    return CurrentStage(state).floorTexture == 1 ? WallStyle::Forest : WallStyle::Canyon;
}

static glm::vec3 JunctionRockColor(const GameState &state)
{
    const StageDef &stage = CurrentStage(state);
    if (stage.floorTexture == 1) { return stage.wallColor * 0.94f; } // 숲: 둔덕 벽 색과 같은 어두운 잿빛 갈색.
    return stage.wallColor;
}

static glm::vec3 JunctionCapColor(const GameState &state, const glm::vec3 &color)
{
    int floorTex = CurrentStage(state).floorTexture;
    if (floorTex == 1) { return glm::mix(color, glm::vec3(0.24f, 0.21f, 0.20f), 0.35f); } // 숲: 그을린 흙·재 윗면.
    if (floorTex == 2) { return glm::mix(color, glm::vec3(0.46f, 0.48f, 0.34f), 0.24f); } // 강기슭: 젖은 흙·이끼 윗면.
    return glm::mix(color, glm::vec3(0.85f, 0.75f, 0.6f), 0.22f);                          // 협곡: 햇볕에 바랜 사암 윗면.
}

// 정면 앞턱 윗면에 얹는 작은 바위 덩어리(평평한 판 느낌을 깨되 전체 높이는 기존 앞턱 높이 아래에 둔다).
static void RockCapChunk(float x, float baseY, float z, const glm::vec3 &size, float yawDeg, const glm::vec3 &color)
{
    // 오른쪽부터 적용: Y축 회전(R) → 윗면 자리(T).
    glm::mat4 model = glm::translate(glm::mat4(1.0f), glm::vec3(x, baseY + size.y * 0.5f, z)) *
                      glm::rotate(glm::mat4(1.0f), glm::radians(yawDeg), AXIS_Y);
    RockBox(model, glm::vec3(0.0f), size, color);
}

// 바위들의 배치(앞 구간의 규칙 좌표). zJ = 갈림길 지점.
static void BuildJunctionRocks(const GameState &state, int leg)
{
    if (leg < 1 || leg >= state.legCount) { return; }
    const float zJ = state.legs[leg].zStart, h = JUNCTION_HALF;
    const WallStyle style = JunctionWallStyle(state);
    const bool forest = style == WallStyle::Forest;
    const glm::vec3 rock = JunctionRockColor(state);
    auto slab = [&](float x0, float x1, float z0, float z1, float height, float shade) {
        glm::vec3 c = rock * shade;
        RockSlab(x0, x1, z0, z1, height, c, JunctionCapColor(state, c));
    };

    // 1) 정면 절벽: 길 쪽 앞턱은 낮게(꺾는 동안 카메라가 이 위를 지나간다), 그 뒤로 물러서며 높아지는 계단.
    //    오른쪽으로 꺾으면 오른쪽 날개(-17~-6) 앞턱이 새 구간의 카메라 쪽(+X) 벽이 되므로, 한 장의 넓은 평판처럼
    //    보이지 않게 z로 3단·x로 3구간 나누고 윗면에 작은 바위 덩어리를 얹는다(모든 높이는 기존 3.4~4.0m 이하).
    //    카메라는 꺾은 뒤에도 월드로는 zJ + 8보다 앞으로 나오지 않으므로 높은 단은 zJ + 10.5부터 세운다.
    const float frontZ = zJ + h - 0.2f;
    const float zMid1 = zJ + 6.8f, zMid2 = zJ + 8.8f, zBack = zJ + 10.5f;

    // 오른쪽 날개(-17 ~ -6): 오른쪽으로 꺾은 직후 화면 왼쪽 1/4을 차지하는 카메라 쪽 낮은 벽.
    const float rightXs[4]{-17.0f, -13.2f, -9.6f, -6.0f};
    const float rightH1[3]{forest ? 1.25f : 2.00f, forest ? 1.55f : 2.35f, forest ? 1.35f : 2.15f};
    const float rightH2[3]{forest ? 2.05f : 2.85f, forest ? 2.40f : 3.20f, forest ? 2.20f : 3.00f};
    const float rightH3[3]{forest ? 2.85f : 3.55f, forest ? 3.15f : 3.75f, forest ? 3.00f : 3.65f};
    const float rightShade[3]{0.91f, 0.99f, 0.94f};
    for (int i = 0; i < 3; ++i)
    {
        slab(rightXs[i], rightXs[i + 1], frontZ, zMid1, rightH1[i], rightShade[i] * 1.02f);
        slab(rightXs[i], rightXs[i + 1], zMid1, zMid2, rightH2[i], rightShade[i] * 0.94f);
        slab(rightXs[i], rightXs[i + 1], zMid2, zBack, rightH3[i], rightShade[i] * 0.87f);
        float cx = (rightXs[i] + rightXs[i + 1]) * 0.5f;
        RockCapChunk(cx + (i == 1 ? -0.45f : 0.35f), rightH1[i], frontZ + 1.15f,
                     {1.35f, forest ? 0.34f : 0.44f, 1.05f}, -16.0f + 18.0f * static_cast<float>(i),
                     JunctionCapColor(state, rock * rightShade[i]));
        RockCapChunk(cx - (i == 1 ? 0.30f : -0.40f), rightH2[i], zMid1 + 0.95f,
                     {1.55f, forest ? 0.36f : 0.42f, 0.95f}, 12.0f - 14.0f * static_cast<float>(i),
                     rock * (rightShade[i] * 0.86f));
    }

    // 가운데 앞턱(-6 ~ 6): 3단 계단으로 올려 쐐기 바위가 돋보이고 뒤 무너진 턱으로 이어진다.
    slab(-6.0f, 6.0f, frontZ, zMid1, forest ? 1.85f : 2.65f, 1.00f);
    slab(-6.0f, 6.0f, zMid1, zMid2, forest ? 2.60f : 3.45f, 0.94f);
    slab(-6.0f, 6.0f, zMid2, zBack, forest ? 3.25f : JUNCTION_LOW_HEIGHT, 0.89f);

    // 왼쪽 날개(6 ~ 17): 왼쪽으로 꺾은 뒤 건너편 벽. 3구간 × 3단으로 입체감을 맞춘다.
    const float leftXs[4]{6.0f, 9.6f, 13.2f, 17.0f};
    const float leftH1[3]{forest ? 1.35f : 2.15f, forest ? 1.50f : 2.30f, forest ? 1.25f : 1.95f};
    const float leftH2[3]{forest ? 2.15f : 2.85f, forest ? 2.35f : 3.05f, forest ? 2.00f : 2.70f};
    const float leftH3[3]{forest ? 2.90f : 3.40f, forest ? 3.05f : 3.40f, forest ? 2.75f : 3.25f};
    const float leftShade[3]{1.03f, 0.97f, 1.05f};
    for (int i = 0; i < 3; ++i)
    {
        slab(leftXs[i], leftXs[i + 1], frontZ, zMid1, leftH1[i], leftShade[i] * 1.01f);
        slab(leftXs[i], leftXs[i + 1], zMid1, zMid2, leftH2[i], leftShade[i] * 0.94f);
        slab(leftXs[i], leftXs[i + 1], zMid2, zBack, leftH3[i], leftShade[i] * 0.88f);
        float cx = (leftXs[i] + leftXs[i + 1]) * 0.5f;
        RockCapChunk(cx + (i == 0 ? 0.35f : -0.35f), leftH1[i], frontZ + 1.15f,
                     {1.35f, forest ? 0.32f : 0.40f, 1.05f}, 14.0f - 16.0f * static_cast<float>(i),
                     JunctionCapColor(state, rock * leftShade[i]));
    }

    // 뒤쪽 높은 단(zJ + 10.5 ~ 17.0): 숲은 둔덕 비례에 맞춰 낮추고 그 위에 불탄 나무가 정면 시야에 들어오게 세운다.
    const float highRight = forest ? 4.3f : 10.0f;
    const float highCenter = forest ? 4.8f : 12.5f;
    const float highLeft = forest ? 4.1f : 8.5f;
    slab(-19.0f, -5.0f, zBack, zJ + 17.0f, highRight, 0.90f);
    slab(-5.0f, 5.5f, zBack, zJ + 17.0f, highCenter, 0.97f);
    slab(5.5f, 19.0f, zBack, zJ + 17.0f, highLeft, 0.92f);
    slab(-3.0f, 3.5f, zJ + 9.0f, zBack, forest ? 3.8f : 6.0f, 0.85f); // 높은 단 아래의 무너진 턱.

    // 숲 스테이지 정면 절벽 높은 단 위의 불탄 나무(기존 Models.cpp DrawBurntTree 재사용, 새 모델 없음).
    if (forest && !boxRecord)
    {
        struct CliffTree
        {
            float x, y, dz, height;
            bool burning;
        };
        const CliffTree trees[8]{
            {-15.0f, highRight, 11.2f, 3.2f, false},
            {-10.2f, highRight, 11.6f, 3.6f, true},
            {-6.4f, highRight, 11.0f, 3.0f, false},
            {-2.6f, highCenter, 11.1f, 3.5f, true},
            {2.4f, highCenter, 11.3f, 3.3f, true},
            {7.0f, highLeft, 11.0f, 3.2f, true},
            {11.4f, highLeft, 11.5f, 3.5f, false},
            {15.4f, highLeft, 11.1f, 3.0f, false},
        };
        for (int i = 0; i < 8; ++i)
        {
            const CliffTree &t = trees[i];
            DrawBurntTree({t.x, t.y, zJ + t.dz}, t.height, t.burning, leg * 131 + i * 29 + 9100);
        }
    }

    // 2) 쐐기 바위: 길 가운데로 끝이 향하는 계단식 쐐기. 끝(zJ + 1.1)이 규칙의 판정 폭(|x| < 0.6) 정도이고 뒤로 갈수록 넓고 높다.
    //    꺾은 탑승 동물은 갈림길 가운데(zJ)에서 옆으로 나가므로(규칙이 x를 새 길 가운데로 맞춘다) 끝을 1m 넘게 띄운다.
    //    자리·크기·숯불 띠는 --tracktest 카메라 검사 기준이므로 유지하고 색만 벽 양식에 맞춘다.
    const glm::vec3 wedge = rock * 0.78f;
    for (int i = 0; i < 5; ++i)
    {
        float t = static_cast<float>(i);
        float width = 0.7f + t * 0.75f, height = 1.5f + t * 0.5f, z = zJ + 1.55f + t * 0.7f;
        RockBox(glm::mat4(1.0f), {0.0f, (height - GROUND_DEPTH) * 0.5f, z}, {width, height + GROUND_DEPTH, 0.9f},
                i % 2 == 0 ? wedge : wedge * 1.08f);
    }
    RockBox(glm::mat4(1.0f), {0.0f, 3.55f, zJ + 3.7f}, {1.2f, 0.5f, 1.8f}, JunctionCapColor(state, wedge));
    // 쐐기 앞면 아래의 숯불 띠(스스로 빛남): 밤에도 "가운데는 막혔다"가 먼저 읽히게 하는 빛 표시(level-design: 되돌릴 수 없는
    // 선택은 벽이 아니라 빛·랜드마크로 미리 알린다). 기록 중(검증)에는 빛 띠를 상자로 세지 않는다.
    if (!boxRecord)
    {
        const glm::vec3 ember(1.0f, 0.45f, 0.12f);
        DrawGlowCube(glm::mat4(1.0f), {0.0f, 0.12f, zJ + 1.05f}, {0.8f, 0.16f, 0.12f}, ember);
        for (float side : {-1.0f, 1.0f})
        {
            // 쐐기의 양옆 계단 아래를 따라 뒤로 이어지는 띠(오른쪽부터 적용: Y축으로 비스듬히 돌리고 → 자리로).
            glm::mat4 edge = glm::translate(glm::mat4(1.0f), glm::vec3(side * 1.1f, 0.1f, zJ + 2.6f)) *
                             glm::rotate(glm::mat4(1.0f), side * glm::radians(25.0f), AXIS_Y);
            DrawGlowCube(edge, glm::vec3(0.0f), {0.12f, 0.14f, 3.2f}, ember * 0.9f);
        }
    }

    // 3) 안쪽 모퉁이(들어오는 길의 양옆 × 옆으로 열린 길의 앞쪽): 두 구간의 절벽이 서로의 길 띠에 걸려 지워지는 자리를
    //    낮은 바위로 메운다. 카메라가 꺾으며 이 위를 지나가므로 높이(1.9~3.2m)와 범위를 유지하고 색만 벽 양식에 맞춘다.
    for (float side : {-1.0f, 1.0f})
    {
        float inner = CANYON_HALF_WIDTH + 0.15f;
        float x0 = side > 0.0f ? inner : -JUNCTION_CORNER, x1 = side > 0.0f ? JUNCTION_CORNER : -inner;
        slab(x0, x1, zJ - JUNCTION_CORNER, zJ - h + 0.2f, 1.9f, side > 0.0f ? 1.02f : 0.94f);
        float u0 = side > 0.0f ? 8.5f : -JUNCTION_CORNER, u1 = side > 0.0f ? JUNCTION_CORNER : -8.5f;
        slab(u0, u1, zJ - JUNCTION_CORNER, zJ - 8.5f, 3.2f, 0.90f); // 길에서 먼 쪽만 한 단 더.
    }
}

void DrawJunction(const GameState &state, int leg)
{
    BuildJunctionRocks(state, leg);
}

void JunctionBoxes(const GameState &state, int leg, std::vector<glm::mat4> &boxes)
{
    boxRecord = &boxes;
    BuildJunctionRocks(state, leg);
    boxRecord = nullptr;
}

// ── 표지판 ──
bool ForkFirstObstacles(const GameState &state, int leg, ObstacleType &left, ObstacleType &right)
{
    // 규칙 쪽 조회 함수(NextForkObstacle)는 지금 구간 다음의 갈림길만 알려 준다. 그 갈림길이 아니면 그리지 않는다.
    if (leg != CurrentLegIndex(state) + 1) { return false; }
    return NextForkObstacle(state, -1, left) && NextForkObstacle(state, 1, right);
}

// 판 앞면(-Z 쪽)에 붙이는 그림. parent 좌표계의 xy 평면(z = front). -Z에서 볼 때 화면 왼쪽이 +X이므로
// 꼭짓점은 (왼위 → 왼아래 → 오른아래 → 오른위) = 보이는 쪽에서 반시계 방향. mirror면 그림을 좌우로 뒤집는다.
static void SignPicture(const glm::mat4 &parent, float centerX, float centerY, float size, GLuint texture, bool mirror)
{
    const float half = size * 0.5f, front = -0.06f;
    const glm::vec4 local[4]{{centerX + half, centerY + half, front, 1.0f}, {centerX + half, centerY - half, front, 1.0f},
                             {centerX - half, centerY - half, front, 1.0f}, {centerX - half, centerY + half, front, 1.0f}};
    glm::vec3 corners[4];
    for (int i = 0; i < 4; ++i) { corners[i] = glm::vec3(parent * local[i]); }
    float u0 = mirror ? 1.0f : 0.0f, u1 = mirror ? 0.0f : 1.0f;
    const glm::vec2 uvs[4]{{u0, 0}, {u0, 1}, {u1, 1}, {u1, 0}};
    DrawTransparentQuad(corners, uvs, texture, glm::vec3(1.0f), 1.0f, false); // 조명 없이 그림 색 그대로(밤에도 읽히게).
}

// 갈림길 leg의 험한 쪽 길에서 기다리는 아기. 없으면 nullptr(험한 쪽이 없거나 그 길에 아기가 없다).
static const Baby *ForkBaby(const GameState &state, int leg)
{
    if (leg < 1 || leg >= MAX_LEGS || state.hardTurn[leg] == 0) { return nullptr; }
    for (int i = 0; i < std::clamp(state.babyCount, 0, BABIES_PER_STAGE); ++i)
    {
        const Baby &baby = state.babies[i];
        if (baby.leg == leg && baby.turn == state.hardTurn[leg]) { return &baby; }
    }
    return nullptr;
}

// 저장에 이미 구해 둔 아기인가(이야기 모드만. 기록 모드는 바퀴마다 새로 놓이므로 늘 우는 얼굴).
static bool ForkBabySaved(const GameState &state, const Baby &baby)
{
    if (state.playMode == PlayMode::Record || state.stageIndex < 0 || state.stageIndex >= PLAY_STAGE_COUNT || baby.leg < 1) { return false; }
    return ((state.save.rescued[state.stageIndex] >> (baby.leg - 1)) & 1) != 0;
}

// ── 벽에 건 표지판(사용자 지시 V5) ──
// 갈림길 정면 앞턱의 앞면(다가오는 플레이어를 마주 보는 벽)에, 쐐기 바위의 왼쪽(+X)에는 왼쪽 길의 표지, 오른쪽(-X)에는
// 오른쪽 길의 표지를 건다(각자 자기 길 입구 쪽). 판은 옛 길가 표지판의 약 2.2배.
// 높이: 플레이 카메라는 눈높이 약 9.3m에서 32° 내려다보고 세로 시야가 45°라 화면 위 가장자리가 수평 아래 약 10°다. 그래서
// 갈림길 벽(카메라에서 수평으로 9 + 거리 + 4.5m)의 높이 3.4m 아래만 20m 앞에서 보이고, 35m 앞에서는 벽 자체가 화면 밖이다.
// 판을 벽면 아래쪽(SIGN_BOTTOM ~ 약 3.2m)에 걸어 약 20m 앞부터 판 전체가 보이게 한다. 판은 길 가운데(쐐기 바위)에서
// 비켜 있어 달리는 동물·쐐기 바위에 가리지 않는다(카메라가 위에서 보므로 앞의 동물은 판보다 화면 아래에 놓인다).
// 기둥 대신 판 뒤 벽에 붙은 세로 받침 둘 + 위 가로대, 그리고 가로대에서 앞턱 윗면의 말뚝으로 넘어가는 밧줄 두 가닥으로 건다.
static constexpr float SIGN_BOTTOM = 0.45f;  // 판 아랫변의 높이(m).
static constexpr float SIGN_CENTER_X = 3.5f; // 폭 2.9m 판 가운데의 |x|(안쪽 끝 2.05m = 쐐기 바위 반폭 1.85m 밖. 넓은 판은 바깥쪽으로 늘린다).
static constexpr float SIGN_WALL_GAP = 0.3f; // 판 좌표계의 원점(판 앞면 바로 뒤)에서 벽면까지(받침이 그 사이에 낀다).

// 판 하나 뒤의 받침: 벽에 붙은 세로 받침 둘(바닥부터 판 위까지), 판 위 가로대, 가로대에서 앞턱 윗면(ledgeTop)의 말뚝으로 넘어가는 밧줄 둘.
// sign 좌표계: 원점 = 판 가운데 아래의 바닥(y = 0), 판 앞면은 z = 0 근처에서 -Z를 보고 벽면은 z = SIGN_WALL_GAP.
static void SignBacking(const glm::mat4 &sign, float width, float top, float ledgeTop)
{
    const glm::vec3 beam(0.36f, 0.25f, 0.16f), rope(0.62f, 0.54f, 0.38f);
    for (float x : {-width * 0.32f, width * 0.32f})
    {
        DrawCube(sign, {x, (top + 0.2f) * 0.5f, 0.2f}, {0.2f, top + 0.2f, 0.18f}, beam); // 벽에 붙은 세로 받침.
        // 밧줄: 가로대 위(높이 top + 0.22)에서 벽 너머 뒤(+Z)로 1.6m 들어간 앞턱 윗면의 말뚝까지.
        // 오른쪽부터 적용: 가늘고 긴 상자(S) → X축으로 기울여 뒤 아래(또는 위)로 향하게(R) → 밧줄 가운데 자리로(T).
        const float y0 = top + 0.22f, z0 = 0.15f, y1 = ledgeTop + 0.25f, z1 = SIGN_WALL_GAP + 1.6f;
        const float length = std::sqrt((z1 - z0) * (z1 - z0) + (y1 - y0) * (y1 - y0)), pitch = std::atan2(y0 - y1, z1 - z0);
        glm::mat4 r = glm::translate(glm::mat4(1.0f), glm::vec3(x, (y0 + y1) * 0.5f, (z0 + z1) * 0.5f)) *
                      glm::rotate(glm::mat4(1.0f), pitch, glm::vec3(1.0f, 0.0f, 0.0f));
        DrawCube(sign * r, glm::vec3(0.0f), {0.07f, 0.07f, length}, rope);
        DrawCube(sign, {x, ledgeTop + 0.15f, z1}, {0.16f, 0.4f, 0.16f}, beam); // 말뚝(아래쪽은 앞턱 속).
    }
    DrawCube(sign, {0.0f, top + 0.1f, 0.12f}, {width + 0.3f, 0.2f, 0.2f}, beam); // 판 위 가로대.
}

// 판 하나: 테두리(조명 받는 짙은 나무) + 판 면(조명 없이) + 그림(조명 없이). sign 좌표계의 x = cx, 아랫변 = SIGN_BOTTOM + lift.
static void SignBoard(const glm::mat4 &sign, float cx, float lift, float width, float height, const glm::vec3 &board,
                      const glm::vec3 &trim, GLuint picture, float pictureSize)
{
    float cy = SIGN_BOTTOM + lift + height * 0.5f;
    DrawCube(sign, {cx, cy, 0.05f}, {width, height, 0.1f}, trim);
    DrawGlowCube(sign, {cx, cy, 0.0f}, {width - 0.26f, height - 0.24f, 0.1f}, board);
    if (pictureSize > 0.0f) { SignPicture(sign, cx, cy, pictureSize, picture, false); }
}

// 험한 쪽 표지: 넓은 판 하나에 안쪽(쐐기 바위 쪽) = 위험 그림(노란 세모 안 달려드는 들소), 바깥쪽(길 입구 쪽) = 그 길 아기의 얼굴
// 패(크림색, 위아래로 살짝 흔들림). 따로 떨어진 판이면 바깥 판이 화면 위 구석의 HUD 판에 가려 한 판으로 모았다.
// 판은 붉은 기가 도는 짙은 나무. 판 면과 그림은 조명 없이 그려 밤에도 읽힌다.
static void DrawHardSign(const GameState &state, const glm::mat4 &sign, float side, const Baby *baby, int leg, float ledgeTop)
{
    const glm::vec3 board(0.50f, 0.24f, 0.18f), trim(0.34f, 0.15f, 0.11f);
    const float width = baby ? 4.5f : 2.9f, height = 2.6f;
    // 판 가운데를 바깥쪽으로 밀어 안쪽 끝이 쐐기 바위 밖(|x| 2.05m)에 오게 한다.
    const float shift = side * (width - 2.9f) * 0.5f;
    // 오른쪽부터 적용: 판 가운데 자리로 옆으로 옮긴다(T) → 표지판 좌표계.
    glm::mat4 plate = sign * glm::translate(glm::mat4(1.0f), glm::vec3(shift, 0.0f, 0.0f));
    SignBacking(plate, width, SIGN_BOTTOM + height, ledgeTop);
    SignBoard(plate, 0.0f, 0.0f, width, height, board * 0.9f, trim, 0, 0.0f);
    const float cy = SIGN_BOTTOM + height * 0.5f;
    const float dangerX = baby ? -side * (width * 0.5f - 1.4f) : 0.0f;
    SignPicture(plate, dangerX, cy, 2.2f, UiTexture(UiImage::SignDanger), false);
    // 아기 얼굴 패: 저장에 구해 둔 아기면 웃는 얼굴(기록 모드는 늘 우는 얼굴).
    if (baby)
    {
        float bob = 0.05f * std::sin(state.time * 4.0f + static_cast<float>(leg));
        float faceX = side * (width * 0.5f - 1.08f);
        // 오른쪽부터 적용: 흔들림만큼 위아래로 옮긴다(T) → 판 좌표계.
        glm::mat4 face = plate * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, bob, -0.05f));
        DrawGlowCube(face, {faceX, cy, 0.0f}, {1.85f, 1.85f, 0.06f}, glm::vec3(0.93f, 0.86f, 0.72f));
        bool happy = ForkBabySaved(state, *baby);
        int image = BabyFaceImage(baby->kind, happy);
        SignPicture(face, faceX, cy, 1.7f, uiTextures[image], false);
    }
}

// 쉬운 쪽 표지: 풀빛 판에 안전 그림(해·완만한 언덕·굽은 길·새싹).
static void DrawEasySign(const glm::mat4 &sign, float ledgeTop)
{
    const glm::vec3 board(0.42f, 0.62f, 0.30f), trim(0.27f, 0.42f, 0.18f);
    SignBacking(sign, 3.0f, SIGN_BOTTOM + 2.8f, ledgeTop);
    SignBoard(sign, 0.0f, 0.0f, 3.0f, 2.8f, board * 0.9f, trim, UiTexture(UiImage::SignSafe), 2.5f);
}

// 험한 쪽이 없는 갈림길: 그 길의 첫 장애물에 맞는 동물 그림 + 길 쪽 화살표(왼쪽 판은 화살표를 뒤집는다).
static void DrawAnimalSign(const glm::mat4 &sign, float side, ObstacleType type, float ledgeTop)
{
    const glm::vec3 plank(0.74f, 0.58f, 0.40f), trim(0.40f, 0.29f, 0.19f);
    SignBacking(sign, 3.4f, SIGN_BOTTOM + 2.3f, ledgeTop);
    int animal = static_cast<int>(UiImage::AnimalGazelle) + static_cast<int>(CounterAnimal(type));
    SignBoard(sign, 0.0f, 0.0f, 3.4f, 2.3f, plank * 0.9f, trim, 0, 0.0f); // 그림은 아래에서 두 장(동물, 화살표).
    float cy = SIGN_BOTTOM + 1.15f;
    SignPicture(sign, -side * 0.5f, cy, 1.9f, uiTextures[animal], false);
    SignPicture(sign, side * 1.15f, cy, 0.95f, UiTexture(UiImage::Arrow), side > 0.0f);
}

void ForkSignCenters(const GameState &state, int leg, glm::vec3 centers[2])
{
    const float zJ = state.legs[leg].zStart;
    const float frontZ = zJ + JUNCTION_HALF - 0.2f;
    const int hard = leg < MAX_LEGS ? state.hardTurn[leg] : 0;
    const bool baby = ForkBaby(state, leg) != nullptr;
    for (int i = 0; i < 2; ++i)
    {
        float side = i == 0 ? 1.0f : -1.0f;
        // 넓은 위험 판(아기 얼굴 패 포함, 폭 4.5m)은 가운데가 바깥쪽으로 (4.5 - 2.9) / 2 밀린다(DrawHardSign의 shift).
        float shift = hard != 0 && side == -static_cast<float>(hard) && baby ? (4.5f - 2.9f) * 0.5f : 0.0f;
        centers[i] = glm::vec3(side * (SIGN_CENTER_X + shift), SIGN_BOTTOM + 1.3f, frontZ - SIGN_WALL_GAP);
    }
}

void DrawForkSigns(const GameState &state, int leg, float sink)
{
    if (leg < 1 || leg >= state.legCount) { return; }
    const int hard = leg < MAX_LEGS ? state.hardTurn[leg] : 0;
    ObstacleType types[2]{};
    // 험한 쪽이 없는 갈림길은 첫 장애물 그림이 필요하고, 그 조회는 다가가는 갈림길만 된다(꺾은 뒤에는 그리지 않는다).
    if (hard == 0 && !ForkFirstObstacles(state, leg, types[0], types[1])) { return; }
    const float zJ = state.legs[leg].zStart;
    const float frontZ = zJ + JUNCTION_HALF - 0.2f; // 정면 앞턱의 앞면(BuildJunctionRocks의 frontZ).
    // 밧줄을 묶는 앞턱 윗면의 높이(BuildJunctionRocks의 가운데 앞턱 첫 단과 같은 값).
    const bool forest = JunctionWallStyle(state) == WallStyle::Forest;
    const float ledgeTop = forest ? 1.85f : 2.65f;
    const Baby *baby = ForkBaby(state, leg);
    for (int i = 0; i < 2; ++i)
    {
        // i = 0: 왼쪽 길(+X 쪽 벽), i = 1: 오른쪽 길(-X 쪽 벽). 판은 다가오는 쪽(-Z)을 본다.
        float side = i == 0 ? 1.0f : -1.0f;
        // 오른쪽부터 적용: 꺾은 뒤 가라앉힘(아래로 sink)까지 더해 벽면 앞 자리로 옮긴다(T).
        glm::mat4 sign = glm::translate(glm::mat4(1.0f), glm::vec3(side * SIGN_CENTER_X, -sink, frontZ - SIGN_WALL_GAP));
        // 험한 쪽이 정해진 갈림길(state.hardTurn: -1 왼쪽 = +X 판, +1 오른쪽 = -X 판): 위험 / 안전 표지(사용자 지시).
        if (hard != 0)
        {
            if (side == -static_cast<float>(hard)) { DrawHardSign(state, sign, side, baby, leg, ledgeTop); }
            else { DrawEasySign(sign, ledgeTop); }
            continue;
        }
        DrawAnimalSign(sign, side, types[i], ledgeTop);
    }
}

// ── 미리 보기 길의 끝 ──
// 들어갈 수 있는 길 위에 낙석 더미를 두면 넘는 순간 사라져야 하므로 두지 않는다. 미리 보기 끝(BRANCH_VIEW_LENGTH)만
// 지평선(안개) 색의 반투명 판 네 겹으로 가린다(먼 것부터 그려지도록 반투명 목록에 넣는다).
void DrawBranchBlock(const GameState &state, int leg)
{
    if (leg < 1 || leg >= state.legCount) { return; }
    const float zEnd = state.legs[leg].zStart + BRANCH_VIEW_LENGTH;
    // 안개색에 바위색을 조금 섞어(밝은 새벽 하늘에서 하얀 벽처럼 빛나지 않게) 끝으로 갈수록 진하게 겹친다.
    glm::vec3 haze = glm::mix(WorldSkyColor(state), JunctionRockColor(state), 0.3f);
    for (int i = 0; i < 4; ++i)
    {
        DrawTransparentCube(glm::mat4(1.0f), {0.0f, 4.0f, zEnd - 0.6f - 1.6f * static_cast<float>(i)}, {22.0f, 8.5f, 0.5f}, haze,
                            0.2f + 0.08f * static_cast<float>(3 - i), false);
    }
}

int JunctionWallGaps(const GameState &state, WallGap *gaps, int maxCount)
{
    int count = 0;
    for (int leg = 1; leg < state.legCount; ++leg)
    {
        float zJ = state.legs[leg].zStart;
        for (int side : {-1, 1})
        {
            if (count < maxCount) { gaps[count++] = WallGap{side, zJ - JUNCTION_HALF, zJ + JUNCTION_HALF}; }
        }
    }
    return count;
}
