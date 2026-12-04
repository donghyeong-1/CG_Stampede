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
        boxRecord->push_back(parent * glm::translate(glm::mat4(1.0f), position) * glm::scale(glm::mat4(1.0f), size));
        return;
    }
    DrawCube(parent, position, size, color);
}

// x0~x1, z0~z1 바닥 위로 height만큼 솟은 바위(바닥 아래로 GROUND_DEPTH 묻는다) + 윗면의 햇볕에 바랜 띠.
static void RockSlab(float x0, float x1, float z0, float z1, float height, const glm::vec3 &color)
{
    const glm::mat4 world(1.0f);
    float bodyTop = height - 0.6f;
    RockBox(world, {(x0 + x1) * 0.5f, (bodyTop - GROUND_DEPTH) * 0.5f, (z0 + z1) * 0.5f}, {x1 - x0, bodyTop + GROUND_DEPTH, z1 - z0}, color);
    RockBox(world, {(x0 + x1) * 0.5f, height - 0.3f, (z0 + z1) * 0.5f}, {x1 - x0 + 0.1f, 0.6f, z1 - z0 + 0.1f},
            glm::mix(color, glm::vec3(0.85f, 0.75f, 0.6f), 0.22f));
}

static glm::vec3 JunctionRockColor(const GameState &state)
{
    return CurrentStage(state).wallColor;
}

// 바위들의 배치(앞 구간의 규칙 좌표). zJ = 갈림길 지점.
static void BuildJunctionRocks(const GameState &state, int leg)
{
    if (leg < 1 || leg >= state.legCount) { return; }
    const float zJ = state.legs[leg].zStart, h = JUNCTION_HALF;
    const glm::vec3 rock = JunctionRockColor(state);
    // 1) 정면 절벽: 길 쪽 앞턱은 낮게(꺾는 동안 카메라가 이 위를 지나간다), 그 뒤로 물러서며 높아지는 계단.
    //    카메라는 꺾은 뒤에도 길의 왼쪽 뒤 위(구간 좌표로 x + 4, 높이 9.3, z - 9)에 있으므로 월드로는 zJ + 8보다 앞으로
    //    나오지 않는다. 높은 단은 zJ + 10.5부터 세운다.
    const float frontZ = zJ + h - 0.2f;
    RockSlab(-17.0f, -6.0f, frontZ, zJ + 10.5f, 3.8f, rock * 0.95f);
    RockSlab(-6.0f, 6.0f, frontZ, zJ + 10.5f, JUNCTION_LOW_HEIGHT, rock);
    RockSlab(6.0f, 17.0f, frontZ, zJ + 10.5f, 3.4f, rock * 1.05f);
    RockSlab(-19.0f, -5.0f, zJ + 10.5f, zJ + 17.0f, 10.0f, rock * 0.9f);
    RockSlab(-5.0f, 5.5f, zJ + 10.5f, zJ + 17.0f, 12.5f, rock * 0.97f);
    RockSlab(5.5f, 19.0f, zJ + 10.5f, zJ + 17.0f, 8.5f, rock * 0.92f);
    RockSlab(-3.0f, 3.5f, zJ + 9.0f, zJ + 10.5f, 6.0f, rock * 0.85f); // 높은 단 아래의 무너진 턱.

    // 2) 쐐기 바위: 길 가운데로 끝이 향하는 계단식 쐐기. 끝(zJ + 1.1)이 규칙의 판정 폭(|x| < 0.6) 정도이고 뒤로 갈수록 넓고 높다.
    //    꺾은 탑승 동물은 갈림길 가운데(zJ)에서 옆으로 나가므로(규칙이 x를 새 길 가운데로 맞춘다) 끝을 1m 넘게 띄운다.
    const glm::vec3 wedge = rock * 0.78f;
    for (int i = 0; i < 5; ++i)
    {
        float t = static_cast<float>(i);
        float width = 0.7f + t * 0.75f, height = 1.5f + t * 0.5f, z = zJ + 1.55f + t * 0.7f;
        RockBox(glm::mat4(1.0f), {0.0f, (height - GROUND_DEPTH) * 0.5f, z}, {width, height + GROUND_DEPTH, 0.9f},
                i % 2 == 0 ? wedge : wedge * 1.08f);
    }
    RockBox(glm::mat4(1.0f), {0.0f, 3.55f, zJ + 3.7f}, {1.2f, 0.5f, 1.8f}, glm::mix(wedge, glm::vec3(0.85f, 0.75f, 0.6f), 0.2f));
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
    //    낮은 바위로 메운다. 카메라가 꺾으며 이 위를 지나가므로 JUNCTION_LOW_HEIGHT 아래로 둔다.
    for (float side : {-1.0f, 1.0f})
    {
        float inner = CANYON_HALF_WIDTH + 0.15f;
        float x0 = side > 0.0f ? inner : -JUNCTION_CORNER, x1 = side > 0.0f ? JUNCTION_CORNER : -inner;
        RockSlab(x0, x1, zJ - JUNCTION_CORNER, zJ - h + 0.2f, 1.9f, rock * (side > 0.0f ? 1.02f : 0.94f));
        float u0 = side > 0.0f ? 8.5f : -JUNCTION_CORNER, u1 = side > 0.0f ? JUNCTION_CORNER : -8.5f;
        RockSlab(u0, u1, zJ - JUNCTION_CORNER, zJ - 8.5f, 3.2f, rock * 0.9f); // 길에서 먼 쪽만 한 단 더.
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

void DrawForkSigns(const GameState &state, int leg)
{
    ObstacleType types[2];
    if (!ForkFirstObstacles(state, leg, types[0], types[1])) { return; }
    const float zJ = state.legs[leg].zStart;
    // 갈림길 20m 앞. 구간이 짧으면 앞 갈림길의 모퉁이 바위에 걸리지 않게 앞 구간 시작 + 14m보다 뒤에 둔다.
    float z = std::max(zJ - FORK_SIGN_DISTANCE, state.legs[leg - 1].zStart + 14.0f);
    z = std::min(z, zJ - JUNCTION_CORNER - 1.0f);
    const glm::vec3 wood(0.62f, 0.46f, 0.30f), woodDark(0.40f, 0.29f, 0.19f), plank(0.74f, 0.58f, 0.40f);
    for (int i = 0; i < 2; ++i)
    {
        // i = 0: 왼쪽 길(+X 길가), i = 1: 오른쪽 길(-X 길가). 판은 다가오는 쪽(-Z)을 보되 길 가운데로 20° 돌린다.
        float side = i == 0 ? 1.0f : -1.0f;
        // 오른쪽부터 적용: Y축으로 돌리고(R) → 길가 자리로 옮긴다(T).
        glm::mat4 sign = glm::translate(glm::mat4(1.0f), glm::vec3(side * 3.75f, 0.0f, z)) *
                         glm::rotate(glm::mat4(1.0f), glm::radians(side * 20.0f), AXIS_Y);
        for (float x : {-0.6f, 0.6f}) { DrawCube(sign, {x, 1.0f, 0.06f}, {0.13f, 2.0f, 0.13f}, woodDark); }
        DrawCube(sign, {0.0f, 1.55f, 0.0f}, {1.75f, 1.05f, 0.09f}, plank);
        DrawCube(sign, {0.0f, 2.12f, 0.0f}, {1.85f, 0.1f, 0.12f}, wood); // 윗테.
        // 그림: 그 길의 첫 장애물에 맞는 동물 + 길 쪽을 가리키는 화살표(왼쪽 판은 화살표를 뒤집어 왼쪽을 가리킨다).
        int animal = static_cast<int>(UiImage::AnimalGazelle) + static_cast<int>(CounterAnimal(types[i]));
        float arrowX = side * 0.55f, pictureX = -side * 0.25f;
        SignPicture(sign, pictureX, 1.55f, 0.95f, uiTextures[animal], false);
        SignPicture(sign, arrowX, 1.55f, 0.5f, UiTexture(UiImage::Arrow), side > 0.0f);
    }
}

// ── 고르지 않은 길의 끝 ──
void DrawBranchBlock(const GameState &state, int leg)
{
    if (leg < 1 || leg >= state.legCount) { return; }
    const float zEnd = state.legs[leg].zStart + BRANCH_PREVIEW_LENGTH;
    const glm::vec3 rock = JunctionRockColor(state);
    // 낙석 더미: 크기·높이가 조금씩 다른 바위가 길 폭 전체(절벽 면까지)를 막는다.
    const float xs[7]{-5.2f, -3.5f, -1.7f, 0.0f, 1.8f, 3.6f, 5.3f};
    const float hs[7]{4.2f, 2.6f, 3.4f, 2.2f, 3.0f, 2.4f, 4.0f};
    for (int i = 0; i < 7; ++i)
    {
        float dz = (i % 2 == 0) ? 0.0f : 0.7f;
        RockBox(glm::mat4(1.0f), {xs[i], (hs[i] - GROUND_DEPTH) * 0.5f, zEnd + dz}, {2.1f, hs[i] + GROUND_DEPTH, 2.0f},
                rock * (0.82f + 0.05f * static_cast<float>(i % 3)));
    }
    RockBox(glm::mat4(1.0f), {0.0f, 2.5f, zEnd + 2.2f}, {12.0f, 7.0f, 2.4f}, rock * 0.75f); // 뒤쪽 더미.
    // 바닥에 흩어진 돌.
    for (int i = 0; i < 5; ++i)
    {
        float x = -3.6f + 1.8f * static_cast<float>(i);
        RockBox(glm::mat4(1.0f), {x, 0.2f, zEnd - 1.6f - 0.5f * static_cast<float>(i % 2)}, {0.6f, 0.5f, 0.6f}, rock * 0.8f);
    }
    // 흙먼지 안개: 지평선(안개) 색의 반투명 판 세 겹(먼 것부터 그려지도록 반투명 목록에 넣는다).
    // 안개색에 바위색을 조금 섞어(밝은 새벽 하늘에서 하얀 벽처럼 빛나지 않게) 뒤로 갈수록 진하게 겹친다.
    glm::vec3 haze = glm::mix(WorldSkyColor(state), rock, 0.35f);
    for (int i = 0; i < 3; ++i)
    {
        DrawTransparentCube(glm::mat4(1.0f), {0.0f, 2.4f, zEnd - 1.2f - 1.3f * static_cast<float>(i)}, {12.0f, 5.2f, 0.5f}, haze,
                            0.18f + 0.06f * static_cast<float>(2 - i), false);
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
