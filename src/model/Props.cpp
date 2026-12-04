#include "model/Props.h"
#include "logic/Simulation.h"
#include "logic/Stage.h"
#include "model/Babies.h"
#include "model/Junction.h"
#include "render/Renderer.h"
#include <cstdio>

// 맵 구조물. 배치(BuildProps)와 그리기(DrawProps)를 나눈다.
//  - 배치: 스테이지를 만들 때 한 번, 장애물·복귀 지점의 z(state.obstacles)와 절벽 덩어리 모양(CanyonWallBlockShape),
//          고정 무늬(PropHash)로 자리를 정해 props[] 고정 배열에 담는다. 매 실행 같은 모양이 된다.
//  - 그리기: 실습19 TankModel()처럼 구조물 좌표계(T · R · S)를 만들고 그 위에 상자를 붙인다. 깃발은 깃대 → 깃발 조각
//          4개를 부모 행렬로 이어 붙여 조각마다 sin으로 돌린다(실습23의 팔다리 계층 회전과 같은 방식).
// 행렬은 모두 단위행렬에서 만든 translate · rotate · scale의 곱이며, 곱셈은 오른쪽부터 정점에 적용된다.

static const glm::vec3 AXIS_X(1, 0, 0), AXIS_Y(0, 1, 0), AXIS_Z(0, 0, 1);

// 구조물 종류. PROP_KIND_NAMES와 순서가 같다.
enum class PropKind
{
    CheckpointSign, ExitFlags, Plateau, Backdrop, EdgeStone, RockShelf, RockTower, DryBush, Cactus, Bones, RockPile,
    BurningGiant, Stump, BurningBush, BrokenFence, CartWreck, CharcoalPile, Reeds, Cattails, RiverRock, BridgeWreck,
    GrassTuft, Flowers, Fence, HayBale, LeaningTree, CliffBaby, Count
};
static constexpr int PROP_KIND_COUNT = static_cast<int>(PropKind::Count);
static const char *const PROP_KIND_NAMES[PROP_KIND_COUNT]{
    "체크포인트 푯말", "출구 깃발", "절벽 뒤 땅", "원경", "가장자리 돌", "바위 선반", "바위 탑", "마른 덤불", "선인장",
    "동물 뼈", "낙석 더미", "타는 고목", "그루터기", "타는 덤불", "부서진 울타리", "수레 잔해", "숯 더미", "갈대", "부들",
    "강가 바위", "나무다리 잔해", "풀", "꽃", "울타리", "건초 더미", "큰 바위와 기운 나무", "절벽 아기"};

// 구조물 하나. position은 밑면 가운데(월드), size는 원경·땅처럼 크기를 직접 정하는 상자에만 쓴다.
struct Prop
{
    PropKind kind = PropKind::EdgeStone;
    glm::vec3 position{0.0f};
    float yaw = 0.0f;           // Y축 회전(도).
    float scale = 1.0f;
    glm::vec3 size{1.0f};       // 원경·땅 상자 크기, 또는 그리기 범위를 거를 때의 z 길이(size.z).
    glm::vec3 color{1.0f};
    glm::vec3 anchor{0.0f};     // 두 번째 자리(체크포인트 표지판 판의 자리).
    float side = -1.0f;         // -1: 건너편(-X), +1: 카메라 쪽(+X).
    float ledge = 0.0f;         // 절벽 턱 높이(나무다리 잔해의 다리 판 높이).
    int seed = 0;
    int index = 0;              // 체크포인트 번호.
    int picture = -1, icon = -1; // 표지판 그림(UiImage 번호). -1이면 없음.
    bool farReach = false;           // true: 큰 구조물(앞 90m까지 그림), false: 작은 구조물(앞 50m까지).
};

static constexpr int MAX_PROPS = 1600;
static constexpr int MAX_SIGNS = 16;
static Prop props[MAX_PROPS];
static int propCount = 0;
static int propOverflow = 0;                // 배열이 꽉 차 버린 구조물 수(검증에서 위반으로 센다).
static float flagRaise[MAX_SIGNS]{};        // 체크포인트 깃발이 올라간 정도(0 = 내려감, 1 = 꼭대기).
static float lastDrawTime = -1.0f;          // 깃발이 올라가는 속도를 시간 기준으로 맞추기 위한 이전 그리기 시각.

static constexpr float NEAR_BEHIND = 12.0f, NEAR_AHEAD = 50.0f, FAR_AHEAD = 90.0f; // 그리는 범위(추적점 기준).
static constexpr float SIGN_POLE_X = -3.95f;     // 체크포인트 깃대의 x(건너편 길가, 절벽 면에 붙여 내려간 깃발도 길 밖에 둔다).
static constexpr float SIGN_YAW = -50.0f;        // 표지판이 카메라(+X 뒤쪽)를 향하도록 돌리는 각도(넓은 판이 턱에 걸치게).
static constexpr float FLAG_PIECE_WIDTH = 0.35f; // 깃발 조각 하나의 폭(4조각 = 1.4m).
static constexpr float WALL_Z_START_FOR_TEST = -30.0f; // Scene.cpp WORLD_Z_START와 같은 값(검증에서 절벽 모양을 만들 때).

// 스테이지 테마: 0 협곡, 1 숲, 2 강기슭, 3 훈련장.
enum class PropTheme { Canyon, Forest, River, Training };
static PropTheme theme = PropTheme::Canyon;
static glm::vec3 rockColor(0.5f), groundSky(0.6f);

// ── 검증용 기록(--proptest) ──
// recordBoxes가 켜져 있으면 PropCube 등은 그리지 않고 상자의 월드 AABB만 모은다. OpenGL 없이 놓는 규칙을 검사한다.
struct PropBox
{
    glm::vec3 min, max;
};
static bool recordBoxes = false;
static std::vector<PropBox> recordedBoxes;

static void RecordModel(const glm::mat4 &model)
{
    PropBox box{glm::vec3(1e9f), glm::vec3(-1e9f)};
    for (int i = 0; i < 8; ++i) // 단위 육면체의 꼭짓점 8개를 월드로 옮겨 최소·최대를 잡는다.
    {
        glm::vec4 corner(i & 1 ? 0.5f : -0.5f, i & 2 ? 0.5f : -0.5f, i & 4 ? 0.5f : -0.5f, 1.0f);
        glm::vec3 p = glm::vec3(model * corner);
        box.min = glm::min(box.min, p);
        box.max = glm::max(box.max, p);
    }
    recordedBoxes.push_back(box);
}

static glm::mat4 BoxModel(const glm::mat4 &parent, const glm::vec3 &position, const glm::vec3 &size)
{
    // 오른쪽부터 적용: 단위 육면체를 size로 늘리고(S) → position으로 옮기고(T) → 부모 좌표계에 붙인다.
    return parent * glm::translate(glm::mat4(1.0f), position) * glm::scale(glm::mat4(1.0f), size);
}

static void PropCube(const glm::mat4 &parent, const glm::vec3 &position, const glm::vec3 &size, const glm::vec3 &color)
{
    if (recordBoxes) { RecordModel(BoxModel(parent, position, size)); }
    else { DrawCube(parent, position, size, color); }
}

static void PropGlowCube(const glm::mat4 &parent, const glm::vec3 &position, const glm::vec3 &size, const glm::vec3 &color)
{
    if (recordBoxes) { RecordModel(BoxModel(parent, position, size)); }
    else { DrawGlowCube(parent, position, size, color); }
}

// 그림 사각형: parent 좌표계의 xy 평면(z = front)에 붙이고 -Z 쪽을 향한다. -Z에서 볼 때 화면 왼쪽이 +X이므로
// 꼭짓점은 (왼위 → 왼아래 → 오른아래 → 오른위) = 보이는 쪽에서 반시계 방향이다. UI 그림처럼 v = 0이 그림 위쪽.
static void PropPicture(const glm::mat4 &parent, float centerX, float centerY, float width, float height, float front, GLuint texture)
{
    const glm::vec4 local[4]{{centerX + width * 0.5f, centerY + height * 0.5f, front, 1.0f},
                             {centerX + width * 0.5f, centerY - height * 0.5f, front, 1.0f},
                             {centerX - width * 0.5f, centerY - height * 0.5f, front, 1.0f},
                             {centerX - width * 0.5f, centerY + height * 0.5f, front, 1.0f}};
    glm::vec3 corners[4];
    for (int i = 0; i < 4; ++i)
    {
        corners[i] = glm::vec3(parent * local[i]);
    }
    if (recordBoxes)
    {
        PropBox box{corners[0], corners[0]};
        for (const glm::vec3 &p : corners)
        {
            box.min = glm::min(box.min, p);
            box.max = glm::max(box.max, p);
        }
        recordedBoxes.push_back(box);
        return;
    }
    const glm::vec2 uvs[4]{{0, 0}, {0, 1}, {1, 1}, {1, 0}};
    // 조명을 받지 않고 그림 색 그대로 그린다(lit = false): 밤이나 판이 그늘진 쪽을 향해도 HUD와 같은 색으로 읽힌다.
    DrawTransparentQuad(corners, uvs, texture, glm::vec3(1.0f), 1.0f, false);
}

// 정수에서 0~1 난수 비슷한 값(Models.cpp의 Hash와 같은 식). 매 실행 같은 배치를 만든다.
static float PropHash(int n)
{
    float s = std::sin(static_cast<float>(n) * 12.9898f) * 43758.5453f;
    return s - std::floor(s);
}

// 구조물 좌표계: 밑면 가운데로 옮기고 Y축으로 돌린 뒤 크기를 맞춘다.
static glm::mat4 PropModel(const Prop &prop)
{
    // 오른쪽부터 적용: 크기(S) → Y축 회전(R) → 자리로 이동(T).
    return glm::translate(glm::mat4(1.0f), prop.position) * glm::rotate(glm::mat4(1.0f), glm::radians(prop.yaw), AXIS_Y) *
           glm::scale(glm::mat4(1.0f), glm::vec3(prop.scale));
}

// 부모 좌표계의 pivot에서 축 axis로 angleDeg만큼 돌린 자식 좌표계(풀잎·갈대·깃발 조각·기운 판자).
static glm::mat4 PivotModel(const glm::mat4 &parent, const glm::vec3 &pivot, float angleDeg, const glm::vec3 &axis)
{
    // 오른쪽부터 적용: 축으로 돌리고(R) → 피벗으로 옮긴다(T) → 부모 좌표계.
    return parent * glm::translate(glm::mat4(1.0f), pivot) * glm::rotate(glm::mat4(1.0f), glm::radians(angleDeg), axis);
}

// ── 깃발(체크포인트·출구 공용) ──
// root는 깃대 꼭대기(깃발이 매달리는 점)의 좌표계. baseYaw로 깃발이 뻗는 방향을 정하고, 내려가 있으면(raise < 1)
// 깃대를 따라 아래로 늘어뜨린다. 조각 i의 좌표계 = 조각 i-1 좌표계 · T(폭, 0, 0) · R_y(흔들림 i).
static void DrawFlag(const glm::mat4 &root, float baseYaw, float raise, float time, float phase, const glm::vec3 &color)
{
    float droop = (1.0f - raise) * 70.0f;
    // 올라가는 동안(raise가 0~1 사이) 크게 펄럭였다가 꼭대기에서 잦아든다.
    float amplitude = 2.0f + 7.0f * raise + 24.0f * raise * (1.0f - raise);
    glm::mat4 piece = root * glm::rotate(glm::mat4(1.0f), glm::radians(baseYaw), AXIS_Y) *
                      glm::rotate(glm::mat4(1.0f), glm::radians(-droop), AXIS_Z);
    const float height = 0.7f;
    for (int i = 0; i < 4; ++i)
    {
        float sway = amplitude * std::sin(time * 6.0f - static_cast<float>(i) * 0.9f + phase);
        piece = PivotModel(piece, {i == 0 ? 0.0f : FLAG_PIECE_WIDTH, 0.0f, 0.0f}, sway, AXIS_Y);
        float pieceHeight = height * (1.0f - 0.07f * static_cast<float>(i)); // 끝으로 갈수록 조금 좁아진다.
        PropCube(piece, {FLAG_PIECE_WIDTH * 0.5f, -pieceHeight * 0.5f, 0.0f}, {FLAG_PIECE_WIDTH + 0.01f, pieceHeight, 0.04f},
                 color * (1.0f - 0.05f * static_cast<float>(i % 2)));
    }
}

// ── 체크포인트 푯말 ──
// 길가의 깃대(깃발이 지나면 올라감) + 절벽 턱 위 나무 표지판(다음 장애물 그림 → 맞는 동물 그림).
static void DrawCheckpointSign(const Prop &prop, float time, float raise)
{
    const glm::vec3 wood(0.62f, 0.46f, 0.30f), woodDark(0.40f, 0.29f, 0.19f), stone(0.46f, 0.44f, 0.42f);
    const glm::vec3 cloth(0.40f, 0.66f, 0.42f), cream(0.86f, 0.82f, 0.70f);
    const glm::mat4 pole = glm::translate(glm::mat4(1.0f), prop.position);
    const float poleHeight = 5.0f;
    PropCube(pole, {0, 0.15f, 0}, {0.5f, 0.3f, 0.5f}, stone);
    PropCube(pole, {0, poleHeight * 0.5f, 0}, {0.13f, poleHeight, 0.13f}, woodDark);
    PropCube(pole, {0, poleHeight + 0.08f, 0}, {0.22f, 0.22f, 0.22f}, cream);
    float flagY = 1.9f + (poleHeight - 0.1f - 1.9f) * raise;
    // 깃발은 건너편 절벽 쪽(-X)과 앞쪽(+Z) 사이로 날린다: 흔들려도 길 안(+X)으로 넘어오지 않고,
    // 뒤쪽의 표지판 그림을 가리지 않는다.
    DrawFlag(pole * glm::translate(glm::mat4(1.0f), glm::vec3(0, flagY, 0)), -135.0f, raise, time, prop.index * 1.3f, cloth);

    // 표지판: 턱 위에 두 기둥으로 세우고 카메라 쪽으로 돌린다. 오른쪽부터 적용 — Y축 회전(R) → 턱 위 자리(T).
    // 판은 HUD 오른쪽 위 꼬리표와 같은 순서로 [다음 장애물 그림] → [맞는 동물 그림]을 붙인다(-Z에서 볼 때 왼쪽이 +X).
    glm::mat4 sign = glm::translate(glm::mat4(1.0f), prop.anchor) * glm::rotate(glm::mat4(1.0f), glm::radians(SIGN_YAW), AXIS_Y);
    for (float x : {-1.2f, 1.2f})
    {
        PropCube(sign, {x, 1.2f, 0.08f}, {0.14f, 2.4f, 0.14f}, woodDark);
    }
    // 판: UI의 나무판처럼 색이 조금씩 다른 널빤지 세 장. 그림은 판 앞(-Z)에 텍스처 사각형으로 붙인다.
    // 그림끼리는 겹치지 않게 둔다(반투명 목록은 가운데 거리로 정렬하므로 겹치면 순서가 바뀔 수 있다).
    const float boardY = 1.55f, boardWidth = 3.2f, plankHeight = 0.56f;
    const glm::vec3 planks[3]{{0.74f, 0.58f, 0.40f}, {0.69f, 0.53f, 0.36f}, {0.76f, 0.60f, 0.42f}};
    for (int i = 0; i < 3; ++i)
    {
        PropCube(sign, {0, boardY + (plankHeight + 0.02f) * static_cast<float>(i - 1), 0}, {boardWidth, plankHeight, 0.09f}, planks[i]);
    }
    if (prop.icon >= 0) // 장애물 → 동물.
    {
        PropPicture(sign, 1.0f, boardY, 1.05f, 1.05f, -0.055f, uiTextures[prop.icon]);
        PropPicture(sign, 0.24f, boardY, 0.42f, 0.42f, -0.055f, UiTexture(UiImage::Arrow));
        PropPicture(sign, -0.66f, boardY + 0.05f, 1.55f, 1.55f, -0.055f, uiTextures[prop.picture]);
    }
    else if (prop.picture >= 0) // 마지막 구간: 출구 깃발.
    {
        PropPicture(sign, 0.0f, boardY, 1.4f, 1.4f, -0.055f, uiTextures[prop.picture]);
    }
}

// ── 출구 깃발 ──  문(Models.cpp DrawExitMarker)의 -X 기둥 위 깃대와 가로대 앞에 매단 삼각기.
static void DrawExitFlags(const Prop &prop, float time)
{
    const glm::vec3 woodDark(0.40f, 0.29f, 0.19f), cloth(0.40f, 0.66f, 0.42f);
    const glm::vec3 pennantColors[3]{{0.86f, 0.82f, 0.70f}, {0.45f, 0.62f, 0.45f}, {0.48f, 0.58f, 0.70f}};
    const float postX = CANYON_HALF_WIDTH + 0.3f, postTop = 6.4f;
    glm::mat4 pole = glm::translate(glm::mat4(1.0f), prop.position + glm::vec3(-postX, postTop, 0.0f));
    PropCube(pole, {0, 1.2f, 0}, {0.12f, 2.4f, 0.12f}, woodDark);
    DrawFlag(pole * glm::translate(glm::mat4(1.0f), glm::vec3(0, 2.35f, 0)), -150.0f, 1.0f, time, 0.4f, cloth);
    int n = 0;
    for (float x : {-3.3f, -2.3f, 2.3f, 3.3f})
    {
        // 삼각기: 가로대 앞면에서 X축으로 앞뒤로 흔들린다. 넓은 윗조각 + 좁은 아랫조각으로 삼각형처럼 보이게 한다.
        float sway = 10.0f * std::sin(time * 3.2f + x * 1.7f);
        glm::mat4 pennant = PivotModel(glm::translate(glm::mat4(1.0f), prop.position), {x, 5.7f, -0.34f}, sway, AXIS_X);
        const glm::vec3 &color = pennantColors[n++ % 3];
        PropCube(pennant, {0, -0.15f, 0}, {0.36f, 0.3f, 0.04f}, color);
        PropCube(pennant, {0, -0.42f, 0}, {0.16f, 0.26f, 0.04f}, color);
    }
}

// ── 원경·땅 ──
// 원경 실루엣의 몸통은 땅(position.y) 아래 8m까지 내려 그린다: 절벽 뒤 땅이 끝난 너머에서도 떠 보이지 않게.
static void DrawBackdrop(const Prop &prop)
{
    const glm::mat4 model = glm::translate(glm::mat4(1.0f), prop.position);
    const glm::vec3 &s = prop.size;
    const float sink = 8.0f;
    float h = PropHash(prop.seed + 11);
    switch (theme)
    {
    case PropTheme::Canyon: // 평평한 꼭대기의 메사(탁자 모양 바위산): 몸통 + 한 층 좁은 꼭대기.
        PropCube(model, {0, (s.y - sink) * 0.5f, 0}, {s.x, s.y + sink, s.z}, prop.color);
        PropCube(model, {(h - 0.5f) * s.x * 0.3f, s.y + s.y * 0.15f, 0}, {s.x * 0.55f, s.y * 0.3f, s.z * 0.7f}, prop.color * 1.04f);
        break;
    case PropTheme::Forest: // 불탄 숲: 잎이 다 탄 키 큰 줄기 세 개가 하늘을 배경으로 선다(띠로 막으면 밤하늘이 가려진다).
        for (int i = 0; i < 3; ++i)
        {
            float x = (PropHash(prop.seed + i * 5) - 0.5f) * s.x, z = (PropHash(prop.seed + i * 9) - 0.5f) * s.z;
            float height = s.y * (0.8f + 0.7f * PropHash(prop.seed + i * 7)), width = 0.6f + 0.4f * PropHash(prop.seed + i * 3);
            PropCube(model, {x, (height - sink) * 0.5f, z}, {width, height + sink, width}, prop.color * (0.9f + 0.1f * i));
        }
        // 가지 하나: 가운데 줄기 높이에서 Z축으로 40도 기운다.
        PropCube(PivotModel(model, {0, s.y * 0.7f, 0}, 40.0f, AXIS_Z), {0, s.y * 0.2f, 0}, {0.35f, s.y * 0.4f, 0.35f}, prop.color);
        break;
    default: // 강기슭·훈련장: 둥근 언덕(넓고 낮은 상자 + 위의 작은 상자).
        PropCube(model, {0, (s.y - sink) * 0.5f, 0}, {s.x, s.y + sink, s.z}, prop.color);
        PropCube(model, {(h - 0.5f) * s.x * 0.25f, s.y * 1.15f, 0}, {s.x * 0.55f, s.y * 0.3f, s.z * 0.6f}, prop.color * 1.03f);
        break;
    }
}

// ── 작은 구조물 ──
static void DrawEdgeStone(const Prop &prop)
{
    const glm::mat4 model = PropModel(prop);
    if (theme == PropTheme::Forest) // 숲: 낮은 흙더미 + 돌 하나.
    {
        PropCube(model, {0, 0.14f, 0}, {1.0f, 0.3f, 1.3f}, prop.color);
        PropCube(model, {0.1f, 0.16f, 0.6f}, {0.4f, 0.3f, 0.4f}, rockColor * 0.7f);
        return;
    }
    PropCube(model, {0, 0.26f, 0}, {1.0f, 0.6f, 1.2f}, prop.color);
    PropCube(PivotModel(model, {0.05f, 0.0f, 0.75f}, 30.0f, AXIS_Y), {0, 0.18f, 0}, {0.55f, 0.4f, 0.6f}, prop.color * 0.9f);
}

static void DrawDryBush(const Prop &prop, bool burning)
{
    const glm::mat4 model = PropModel(prop);
    glm::vec3 color = burning ? glm::vec3(0.16f, 0.12f, 0.10f) : glm::vec3(0.50f, 0.43f, 0.30f);
    PropCube(model, {0, 0.17f, 0}, {0.72f, 0.34f, 0.62f}, color * 0.85f);
    for (int i = 0; i < 3; ++i) // 비스듬히 뻗은 잔가지: Y축으로 돌린 뒤 Z축으로 30도 눕힌다.
    {
        glm::mat4 twig = PivotModel(PivotModel(model, {0, 0.1f, 0}, 120.0f * static_cast<float>(i) + prop.seed * 37.0f, AXIS_Y),
                                    {0, 0, 0}, 30.0f, AXIS_Z);
        PropCube(twig, {0, 0.32f, 0}, {0.06f, 0.64f, 0.06f}, color);
    }
    if (burning) // 덤불 속의 달아오른 숯불(위험의 색).
    {
        PropGlowCube(model, {0, 0.36f, 0}, {0.48f, 0.12f, 0.42f}, {1.0f, 0.45f, 0.12f});
    }
}

static void DrawCactus(const Prop &prop)
{
    const glm::mat4 model = PropModel(prop);
    const glm::vec3 green(0.36f, 0.46f, 0.30f);
    PropCube(model, {0, 0.75f, 0}, {0.34f, 1.5f, 0.34f}, green);
    PropCube(model, {0.3f, 0.7f, 0}, {0.42f, 0.2f, 0.2f}, green * 0.95f); // 오른팔(가로 → 세로).
    PropCube(model, {0.45f, 0.98f, 0}, {0.2f, 0.5f, 0.2f}, green * 0.95f);
    PropCube(model, {-0.27f, 0.48f, 0}, {0.34f, 0.18f, 0.18f}, green * 0.9f); // 왼팔.
    PropCube(model, {-0.38f, 0.7f, 0}, {0.18f, 0.4f, 0.18f}, green * 0.9f);
}

static void DrawBones(const Prop &prop)
{
    const glm::mat4 model = PropModel(prop);
    const glm::vec3 bone(0.72f, 0.69f, 0.61f);
    PropCube(model, {0, 0.13f, 0.5f}, {0.32f, 0.26f, 0.4f}, bone);      // 머리뼈.
    PropCube(model, {0, 0.07f, -0.05f}, {0.1f, 0.1f, 0.9f}, bone * 0.95f); // 등뼈.
    for (int i = 0; i < 3; ++i) // 갈비뼈: 등뼈를 가로질러 조금씩 기운다.
    {
        glm::mat4 rib = PivotModel(model, {0, 0.1f, -0.35f + 0.25f * static_cast<float>(i)}, 12.0f - 12.0f * static_cast<float>(i), AXIS_Y);
        PropCube(rib, {0, 0.06f, 0}, {0.62f, 0.07f, 0.07f}, bone * 0.9f);
    }
}

static void DrawRockPile(const Prop &prop)
{
    const glm::mat4 model = PropModel(prop);
    const glm::vec3 pieces[4][2]{{{0, 0.3f, 0}, {0.9f, 0.6f, 1.0f}},
                                 {{0.22f, 0.78f, 0.15f}, {0.6f, 0.45f, 0.6f}},
                                 {{-0.32f, 0.18f, 0.55f}, {0.5f, 0.36f, 0.5f}},
                                 {{0.2f, 0.15f, -0.6f}, {0.36f, 0.3f, 0.36f}}};
    for (int i = 0; i < 4; ++i)
    {
        glm::mat4 rock = PivotModel(model, pieces[i][0], PropHash(prop.seed + i) * 60.0f, AXIS_Y);
        PropCube(rock, {0, 0, 0}, pieces[i][1], prop.color * (0.85f + 0.2f * PropHash(prop.seed + i + 7)));
    }
}

static void DrawStump(const Prop &prop)
{
    const glm::mat4 model = PropModel(prop);
    const glm::vec3 bark(0.24f, 0.18f, 0.13f), cut(0.55f, 0.43f, 0.30f);
    PropCube(model, {0, 0.25f, 0}, {0.6f, 0.5f, 0.6f}, bark);
    PropCube(model, {0, 0.51f, 0}, {0.48f, 0.03f, 0.48f}, cut);
    PropCube(PivotModel(model, {0, 0.07f, 0}, 25.0f, AXIS_Y), {0, 0, 0}, {1.0f, 0.14f, 0.24f}, bark * 0.9f); // 뿌리.
}

static void DrawBrokenFence(const Prop &prop)
{
    const glm::mat4 model = PropModel(prop);
    const glm::vec3 wood(0.40f, 0.33f, 0.26f);
    const float postZ[3]{-1.1f, 0.0f, 1.1f}, postHeight[3]{1.0f, 0.62f, 0.92f};
    for (int i = 0; i < 3; ++i)
    {
        PropCube(model, {0, postHeight[i] * 0.5f, postZ[i]}, {0.14f, postHeight[i], 0.14f}, wood * (0.9f + 0.1f * i));
    }
    PropCube(model, {0, 0.8f, -0.55f}, {0.08f, 0.1f, 1.2f}, wood);                                   // 남은 윗가로대.
    PropCube(PivotModel(model, {0, 0.42f, 0.0f}, 20.0f, AXIS_X), {0, 0, 0.55f}, {0.08f, 0.1f, 1.2f}, wood * 0.9f); // 처진 아랫가로대.
}

static void DrawCartWreck(const Prop &prop)
{
    const glm::mat4 model = PropModel(prop);
    const glm::vec3 wood(0.36f, 0.27f, 0.19f), dark(0.18f, 0.14f, 0.11f);
    // 바퀴 하나가 빠져 한쪽으로 기운 짐칸: Z축으로 14도 기울인다.
    glm::mat4 bed = PivotModel(model, {0, 0.45f, 0}, 14.0f, AXIS_Z);
    PropCube(bed, {0, 0, 0}, {1.3f, 0.12f, 2.0f}, wood);
    PropCube(bed, {0.62f, 0.2f, 0}, {0.08f, 0.35f, 2.0f}, wood * 0.9f);
    PropCube(bed, {-0.62f, 0.2f, 0}, {0.08f, 0.35f, 2.0f}, dark);       // 그을린 쪽 판.
    PropCube(model, {0.72f, 0.45f, 0.55f}, {0.1f, 0.9f, 0.9f}, wood * 0.8f); // 남은 바퀴.
    PropCube(model, {0.78f, 0.45f, 0.55f}, {0.1f, 0.24f, 0.24f}, dark);    // 바퀴통.
    PropCube(model, {-0.95f, 0.05f, -0.75f}, {0.9f, 0.1f, 0.9f}, wood * 0.75f); // 빠져 누운 바퀴.
}

static void DrawCharcoalPile(const Prop &prop)
{
    const glm::mat4 model = PropModel(prop);
    const glm::vec3 coal(0.12f, 0.10f, 0.09f);
    PropCube(model, {0, 0.15f, 0}, {0.7f, 0.3f, 0.6f}, coal);
    PropCube(PivotModel(model, {0.15f, 0.36f, 0.05f}, 30.0f, AXIS_Y), {0, 0, 0}, {0.45f, 0.22f, 0.4f}, coal * 1.3f);
    PropCube(model, {-0.3f, 0.1f, 0.35f}, {0.34f, 0.2f, 0.34f}, coal * 1.1f);
    PropGlowCube(model, {-0.1f, 0.31f, -0.12f}, {0.2f, 0.06f, 0.2f}, {0.55f, 0.2f, 0.06f}); // 식어 가는 숯불.
}

// 바람에 흔들리는 줄기 하나: 밑동(pivot)에서 Z축으로 기울이고(lean + 흔들림) 위로 뻗는다.
static glm::mat4 StemModel(const glm::mat4 &parent, const glm::vec3 &pivot, float lean, float time, float phase)
{
    float sway = 6.0f * std::sin(time * 1.7f + phase) + 2.0f * std::sin(time * 2.9f + phase * 1.7f); // 느린 주기 두 개를 섞는다.
    return PivotModel(parent, pivot, lean + sway, AXIS_Z);
}

static void DrawReeds(const Prop &prop, float time, bool cattails)
{
    const glm::mat4 model = PropModel(prop);
    const glm::vec3 reed(0.50f, 0.55f, 0.32f), head(0.38f, 0.26f, 0.16f);
    int count = cattails ? 3 : 5;
    for (int i = 0; i < count; ++i)
    {
        float a = static_cast<float>(i) * 2.4f + prop.seed;
        glm::vec3 pivot(std::cos(a) * 0.22f, 0, std::sin(a) * 0.22f);
        float height = (cattails ? 1.2f : 1.0f) + 0.5f * PropHash(prop.seed * 7 + i);
        glm::mat4 stem = StemModel(model, pivot, (PropHash(prop.seed + i * 3) - 0.5f) * 14.0f, time, a);
        PropCube(stem, {0, height * 0.5f, 0}, {0.05f, height, 0.05f}, reed * (0.9f + 0.2f * PropHash(prop.seed + i)));
        if (cattails) { PropCube(stem, {0, height + 0.12f, 0}, {0.11f, 0.3f, 0.11f}, head); } // 부들 이삭.
    }
}

static void DrawRiverRock(const Prop &prop)
{
    const glm::mat4 model = PropModel(prop);
    PropCube(model, {0, 0.2f, 0}, {0.9f, 0.45f, 0.7f}, prop.color);
    PropCube(PivotModel(model, {0.35f, 0.14f, 0.45f}, 40.0f, AXIS_Y), {0, 0, 0}, {0.5f, 0.3f, 0.45f}, prop.color * 0.9f);
}

static void DrawGrassTuft(const Prop &prop, float time, bool flowers)
{
    const glm::mat4 model = PropModel(prop);
    const glm::vec3 green(0.36f, 0.52f, 0.30f);
    const glm::vec3 petals[2]{{0.88f, 0.84f, 0.60f}, {0.84f, 0.78f, 0.84f}};
    for (int i = 0; i < 3; ++i)
    {
        float a = static_cast<float>(i) * 2.1f + prop.seed;
        glm::mat4 turned = PivotModel(model, {0, 0, 0}, glm::degrees(a), AXIS_Y);
        glm::mat4 blade = StemModel(turned, {0.08f, 0, 0}, -14.0f + 14.0f * static_cast<float>(i), time, a);
        float height = 0.35f + 0.2f * PropHash(prop.seed + i);
        PropCube(blade, {0, height * 0.5f, 0}, {0.07f, height, 0.025f}, green * (0.9f + 0.15f * static_cast<float>(i)));
        if (flowers && i < 2) { PropCube(blade, {0, height + 0.05f, 0}, {0.15f, 0.1f, 0.15f}, petals[(prop.seed + i) % 2]); }
    }
}

static void DrawFence(const Prop &prop)
{
    const glm::mat4 model = PropModel(prop);
    const glm::vec3 wood(0.62f, 0.48f, 0.32f);
    for (float z : {-1.6f, 1.6f})
    {
        PropCube(model, {0, 0.55f, z}, {0.16f, 1.1f, 0.16f}, wood * 0.85f);
    }
    PropCube(model, {0, 0.45f, 0}, {0.08f, 0.12f, 3.4f}, wood);
    PropCube(model, {0, 0.85f, 0}, {0.08f, 0.12f, 3.4f}, wood);
}

static void DrawHayBale(const Prop &prop)
{
    const glm::mat4 model = PropModel(prop);
    const glm::vec3 hay(0.76f, 0.66f, 0.42f), twine(0.52f, 0.42f, 0.28f);
    PropCube(model, {0, 0.35f, 0}, {1.0f, 0.7f, 0.75f}, hay);
    for (float x : {-0.25f, 0.25f})
    {
        PropCube(model, {x, 0.35f, 0}, {0.06f, 0.72f, 0.77f}, twine);
    }
}

// ── 큰 구조물 ──
// 바위 선반: 건너편 위층 절벽 꼭대기에서 길 쪽으로 튀어나온 판 + 그 아래 받침 바위.
static void DrawRockShelf(const Prop &prop)
{
    const glm::mat4 model = glm::translate(glm::mat4(1.0f), prop.position); // position = 선반 판 안쪽 끝의 아래 가운데.
    PropCube(model, {-0.75f, 0.25f, 0}, {1.5f, 0.5f, 2.8f}, glm::mix(prop.color, glm::vec3(0.85f, 0.75f, 0.6f), 0.15f));
    PropCube(model, {-0.95f, -0.3f, 0.2f}, {0.9f, 0.6f, 1.8f}, prop.color * 0.85f);
}

// ── 랜드마크(구간 가운데, 건너편 절벽 턱) ──  "어디쯤 왔는지"를 알려 주는 큰 구조물. position = 턱 위 밑면 가운데.
// 플레이 카메라에서 건너편 물체는 10m보다 멀면 화면 오른쪽 위(HUD 꼬리표 자리)나 화면 밖으로 가고, 3~10m 앞일 때
// 화면 오른쪽 가운데에 턱 위 5~6m까지 보인다. 그래서 키를 키우는 대신 길 방향(z)으로 7m쯤 길게 늘여 화면에 머무는
// 시간을 늘리고, 그 높이 안에서 절벽과 색·모양이 크게 다르게 만든다(밝은 사암 문, 불, 밝은 회색 바위).
// 아래 부분은 턱 아래로 3m 내려 그려 이웃 덩어리의 턱이 더 낮아도 떠 보이지 않게 한다.
// 바위 문(협곡): 밝은 사암 기둥 둘과 그 위에 얹힌 넓은 돌, 붉은 지층 줄. 길을 가로지르지 않고 절벽을 따라 선다.
static void DrawRockTower(const Prop &prop)
{
    const glm::mat4 model = glm::translate(glm::mat4(1.0f), prop.position);
    const glm::vec3 pale(0.88f, 0.76f, 0.58f), band(0.64f, 0.30f, 0.20f), shade(0.74f, 0.60f, 0.44f);
    for (float z : {-2.6f, 2.6f})
    {
        PropCube(model, {0, 0.6f, z}, {1.6f, 7.2f, 1.8f}, z < 0.0f ? pale : shade); // 기둥(y -3 ~ 4.2).
        PropCube(model, {0, 1.6f, z}, {1.7f, 0.3f, 1.9f}, band);
    }
    PropCube(model, {0.1f, 4.7f, 0}, {2.0f, 1.0f, 7.4f}, pale);  // 얹힌 돌(y 4.2 ~ 5.2).
    PropCube(model, {0.1f, 4.3f, 0}, {2.1f, 0.25f, 7.5f}, band);
    PropCube(model, {0.1f, 5.4f, -1.0f}, {1.4f, 0.4f, 3.0f}, shade);
    PropCube(PivotModel(model, {0.9f, 0.35f, 0.4f}, 25.0f, AXIS_Y), {0, 0, 0}, {0.9f, 0.7f, 0.9f}, pale * 0.9f); // 굴러떨어진 바위.
}

// 타는 고목(숲): 턱 위에 선 굵은 고목(줄기 한가운데가 갈라져 탄다) + 그 앞으로 쓰러져 타는 통나무.
static void DrawBurningGiant(const Prop &prop)
{
    const glm::mat4 model = glm::translate(glm::mat4(1.0f), prop.position);
    const glm::vec3 charred(0.13f, 0.10f, 0.08f), glow(1.0f, 0.55f, 0.16f), ember(0.95f, 0.32f, 0.08f);
    glm::mat4 trunk = glm::translate(model, glm::vec3(-0.2f, 0, -2.2f));
    PropCube(trunk, {0, 1.0f, 0}, {1.5f, 8.0f, 1.5f}, charred);               // 줄기(y -3 ~ 5).
    PropGlowCube(trunk, {0.76f, 2.2f, 0.0f}, {0.06f, 2.0f, 0.8f}, ember);     // 길 쪽 줄기의 갈라진 틈(불씨).
    PropGlowCube(trunk, {0.45f, 2.6f, 0.0f}, {0.7f, 0.9f, 0.9f}, glow);       // 틈 속의 큰 불.
    // 가지: 오른쪽부터 적용 — 피벗에서 축으로 기울이고(R) → 줄기 높이로 옮긴다(T).
    glm::mat4 outward = PivotModel(trunk, {0, 4.2f, 0}, 40.0f, AXIS_Z);  // 바깥(-X)으로.
    glm::mat4 forward = PivotModel(trunk, {0, 4.6f, 0}, 38.0f, AXIS_X);  // 앞(+Z)으로.
    PropCube(outward, {0, 1.2f, 0}, {0.45f, 2.4f, 0.45f}, charred);
    PropCube(forward, {0, 1.0f, 0}, {0.4f, 2.0f, 0.4f}, charred);
    PropGlowCube(trunk, {0, 5.2f, 0}, {1.1f, 0.5f, 1.1f}, glow); // 타오르는 꼭대기와 가지 끝.
    PropGlowCube(forward, {0, 2.1f, 0}, {0.6f, 0.35f, 0.6f}, glow);
    // 쓰러진 통나무: 오른쪽부터 적용 — Y축으로 12° 비틀고(R) → 고목 앞 턱 위로(T). 길 방향으로 눕는다.
    glm::mat4 log = PivotModel(model, {-0.3f, 0.45f, 1.4f}, 12.0f, AXIS_Y);
    PropCube(log, {0, 0, 0}, {0.9f, 0.9f, 4.6f}, charred * 1.2f);
    PropGlowCube(log, {0.46f, 0.05f, 0.4f}, {0.04f, 0.5f, 2.8f}, ember);     // 길 쪽 면의 숯불 줄.
    PropGlowCube(log, {0, 0.5f, 1.2f}, {0.5f, 0.2f, 1.2f}, glow);
}

// 큰 바위와 기운 나무(강기슭): 밝은 회색 큰 바위 셋이 길 방향으로 늘어서고, 그 사이에서 길 쪽으로 기운 나무.
static void DrawLeaningTree(const Prop &prop)
{
    const glm::mat4 model = glm::translate(glm::mat4(1.0f), prop.position);
    const glm::vec3 stone(0.66f, 0.68f, 0.70f), moss(0.42f, 0.55f, 0.33f), bark(0.36f, 0.27f, 0.19f), leaf(0.44f, 0.60f, 0.34f);
    const float zs[3]{-2.6f, 0.2f, 2.8f}, hs[3]{2.6f, 1.6f, 2.0f};
    for (int i = 0; i < 3; ++i)
    {
        glm::mat4 boulder = PivotModel(model, {0.1f * static_cast<float>(i), 0, zs[i]}, 15.0f + 20.0f * static_cast<float>(i), AXIS_Y);
        PropCube(boulder, {0, (hs[i] - 3.0f) * 0.5f, 0}, {2.2f, hs[i] + 3.0f, 2.2f}, stone * (0.92f + 0.05f * static_cast<float>(i)));
        PropCube(boulder, {0, hs[i] + 0.05f, 0}, {1.8f, 0.15f, 1.8f}, moss);
    }
    // 기운 나무: 오른쪽부터 적용 — 길 쪽으로 16°(Z축) → 앞으로 10°(X축) → 밑동 자리.
    glm::mat4 lean = PivotModel(PivotModel(model, {-0.5f, 0, -1.2f}, 10.0f, AXIS_X), {0, 0, 0}, -16.0f, AXIS_Z);
    PropCube(lean, {0, 1.7f, 0}, {0.42f, 3.4f, 0.42f}, bark);
    PropCube(PivotModel(lean, {0, 2.4f, 0}, 40.0f, AXIS_Z), {0, 0.5f, 0}, {0.18f, 1.0f, 0.18f}, bark);
    PropCube(lean, {0, 3.6f, 0.1f}, {2.6f, 1.1f, 2.4f}, leaf);
    PropCube(lean, {0.3f, 4.4f, -0.1f}, {1.6f, 0.7f, 1.5f}, leaf * 1.1f);
}

// 나무다리 잔해: 강가 절벽 앞에 남은 말뚝 두 개 + 가로대 + 턱 위에 걸린 다리 판자(가운데는 무너져 없다).
static void DrawBridgeWreck(const Prop &prop)
{
    const glm::mat4 model = glm::translate(glm::mat4(1.0f), prop.position); // position = 말뚝 줄의 가운데(x는 절벽 면 바깥).
    const glm::vec3 wood(0.40f, 0.31f, 0.22f), wet(0.28f, 0.22f, 0.17f);
    // 카메라 쪽(+X) 말뚝은 부러져 턱 높이 아래에서 끝난다(길 끝을 달리는 원숭이를 향한 시선을 가리지 않게).
    float top = prop.ledge + (prop.side > 0.0f ? -0.2f : 2.0f), bottom = -RIVER_BED_DEPTH;
    for (float z : {-0.9f, 0.9f})
    {
        PropCube(model, {0, (top + bottom) * 0.5f, z}, {0.4f, top - bottom, 0.4f}, wet);
        PropCube(model, {0, 0.25f, z}, {0.46f, 0.12f, 0.46f}, wood * 0.6f); // 물에 젖은 자국.
    }
    PropCube(model, {0, top - 0.4f, 0}, {0.26f, 0.24f, 2.3f}, wood);
    PropCube(PivotModel(model, {0, (top + bottom) * 0.5f, 0}, 32.0f, AXIS_X), {0, 0, 0}, {0.16f, 0.16f, 2.0f}, wood * 0.85f); // 엇갈린 버팀대.
    for (int i = 0; i < 3; ++i) // 턱 위 판자: 조금씩 비뚤고 하나는 부러져 짧다.
    {
        float z = -0.5f + 0.4f * static_cast<float>(i), length = i == 1 ? 0.6f : 1.0f;
        glm::mat4 plank = PivotModel(model, {prop.side * (0.45f + length * 0.5f - 0.5f), prop.ledge + 0.05f, z},
                                     (PropHash(prop.seed + i) - 0.5f) * 14.0f, AXIS_Y);
        PropCube(plank, {0, 0, 0}, {length, 0.08f, 0.28f}, wood * (0.9f + 0.1f * static_cast<float>(i)));
    }
}

// 절벽 턱 위의 우는 아기 장식(건너편 -X, 높이 2.5m 이상). 숲처럼 둔덕이 낮은 자리면 prop.ledge만큼 바위 받침을 세운다.
static void DrawCliffBaby(const Prop &prop, float time)
{
    if (prop.ledge > 0.05f)
    {
        // 낮은 숲 둔덕 위에 2.5m 턱을 만들어 아기가 떠 보이지 않게 받친다.
        glm::mat4 base = glm::translate(glm::mat4(1.0f), prop.position);
        PropCube(base, {0.0f, -prop.ledge * 0.5f, 0.0f}, {1.05f, prop.ledge, 1.05f}, prop.color);
        PropCube(base, {0.0f, -0.08f, 0.0f}, {1.15f, 0.16f, 1.15f}, prop.color * 1.12f);
    }
    const glm::mat4 model = PropModel(prop);
    BabyKind type = static_cast<BabyKind>(std::clamp(prop.index, 0, BABY_KIND_COUNT - 1));
    float phase = time + static_cast<float>(prop.seed % 11) * 0.43f;
    if (recordBoxes)
    {
        std::vector<glm::mat4> boxes;
        SetBabyBoxRecorder(&boxes);
        DrawBaby(model, type, false, phase);
        SetBabyBoxRecorder(nullptr);
        for (const glm::mat4 &boxModel : boxes) { RecordModel(boxModel); }
        return;
    }
    DrawBaby(model, type, false, phase);
}

// 구조물 하나 그리기. raise는 체크포인트 깃발이 올라간 정도.
static void DrawProp(const Prop &prop, float time, float raise)
{
    switch (prop.kind)
    {
    case PropKind::CheckpointSign: DrawCheckpointSign(prop, time, raise); break;
    case PropKind::ExitFlags: DrawExitFlags(prop, time); break;
    case PropKind::Plateau: PropCube(glm::translate(glm::mat4(1.0f), prop.position), {0, -prop.size.y * 0.5f, 0}, prop.size, prop.color); break;
    case PropKind::Backdrop: DrawBackdrop(prop); break;
    case PropKind::EdgeStone: DrawEdgeStone(prop); break;
    case PropKind::RockShelf: DrawRockShelf(prop); break;
    case PropKind::RockTower: DrawRockTower(prop); break;
    case PropKind::DryBush: DrawDryBush(prop, false); break;
    case PropKind::BurningBush: DrawDryBush(prop, true); break;
    case PropKind::Cactus: DrawCactus(prop); break;
    case PropKind::Bones: DrawBones(prop); break;
    case PropKind::RockPile: DrawRockPile(prop); break;
    case PropKind::BurningGiant: DrawBurningGiant(prop); break;
    case PropKind::LeaningTree: DrawLeaningTree(prop); break;
    case PropKind::Stump: DrawStump(prop); break;
    case PropKind::BrokenFence: DrawBrokenFence(prop); break;
    case PropKind::CartWreck: DrawCartWreck(prop); break;
    case PropKind::CharcoalPile: DrawCharcoalPile(prop); break;
    case PropKind::Reeds: DrawReeds(prop, time, false); break;
    case PropKind::Cattails: DrawReeds(prop, time, true); break;
    case PropKind::RiverRock: DrawRiverRock(prop); break;
    case PropKind::BridgeWreck: DrawBridgeWreck(prop); break;
    case PropKind::GrassTuft: DrawGrassTuft(prop, time, false); break;
    case PropKind::Flowers: DrawGrassTuft(prop, time, true); break;
    case PropKind::Fence: DrawFence(prop); break;
    case PropKind::HayBale: DrawHayBale(prop); break;
    case PropKind::CliffBaby: DrawCliffBaby(prop, time); break;
    default: break;
    }
}

// ── 배치 ──
static Prop &AddProp(PropKind kind, const glm::vec3 &position, int seed)
{
    static Prop discard; // 배열이 꽉 차면 여기에 쓰고 버린다.
    if (propCount >= MAX_PROPS)
    {
        ++propOverflow;
        discard = Prop{};
        return discard;
    }
    Prop &prop = props[propCount++];
    prop = Prop{};
    prop.kind = kind;
    prop.position = position;
    prop.seed = seed;
    return prop;
}

// 구조물 종류별 수평 반경(크기 1 기준. 흔들림·회전까지 넉넉히). 길가에 놓을 때 길 안으로 넘지 않게 x를 정하는 데 쓴다.
static float KindRadius(PropKind kind)
{
    switch (kind)
    {
    case PropKind::EdgeStone: return 1.1f;
    case PropKind::DryBush: case PropKind::BurningBush: return 0.6f;
    case PropKind::Cactus: case PropKind::Bones: case PropKind::Stump: case PropKind::CharcoalPile: return 0.62f;
    case PropKind::RockPile: return 0.85f;
    case PropKind::BrokenFence: case PropKind::Fence: return 0.35f;
    case PropKind::Reeds: case PropKind::Cattails: return 0.72f;
    case PropKind::RiverRock: return 0.8f;
    case PropKind::GrassTuft: case PropKind::Flowers: return 0.45f;
    case PropKind::HayBale: return 0.65f;
    case PropKind::CartWreck: return 1.5f;
    case PropKind::CliffBaby: return 0.55f;
    default: return 1.0f;
    }
}

// z가 갈림길 경계(구간 끝, 마지막 출구 제외) 앞뒤 margin 안에 있는가.
static bool NearFork(const GameState &state, float z, float margin)
{
    for (int i = 0; i + 1 < state.legCount; ++i)
    {
        float forkZ = state.legs[i].zEnd;
        if (z >= forkZ - margin && z <= forkZ + margin) { return true; }
    }
    return false;
}

// 구간 [zMin, zMax]가 갈림길 경계(구간 끝, 마지막 출구 제외) 앞뒤 margin 안에 걸치는가.
static bool NearForkRange(const GameState &state, float zMin, float zMax, float margin)
{
    for (int i = 0; i + 1 < state.legCount; ++i)
    {
        float forkZ = state.legs[i].zEnd;
        if (zMax > forkZ - margin && zMin < forkZ + margin) { return true; }
    }
    return false;
}

// 갈림길 leg(1 이상) 앞 표지판 두 장이 서는 z(Junction.cpp DrawForkSigns와 같은 식).
static float ForkSignZ(const GameState &state, int leg)
{
    float zJ = state.legs[leg].zStart;
    float z = std::max(zJ - FORK_SIGN_DISTANCE, state.legs[leg - 1].zStart + 14.0f);
    return std::min(z, zJ - JUNCTION_CORNER - 1.0f);
}

// 구간 [zMin, zMax]가 갈림길 표지판 자리 앞뒤 margin 안에 걸치는가. 걸치면 그 표지판의 z를 hitSignZ에 돌려준다.
static bool NearForkSignRange(const GameState &state, float zMin, float zMax, float margin, float *hitSignZ = nullptr)
{
    for (int leg = 1; leg < state.legCount; ++leg)
    {
        float signZ = ForkSignZ(state, leg);
        if (zMax > signZ - margin && zMin < signZ + margin)
        {
            if (hitSignZ) { *hitSignZ = signZ; }
            return true;
        }
    }
    return false;
}

// z가 장애물 자리 ± PROP_OBSTACLE_CLEARANCE 안에 걸치는가(길가 구조물을 두지 않는 구간).
static bool NearObstacle(const GameState &state, float zMin, float zMax)
{
    for (const Obstacle &obstacle : state.obstacles)
    {
        float front = obstacle.position.z - obstacle.halfSize.z - PROP_OBSTACLE_CLEARANCE;
        float back = obstacle.position.z + obstacle.halfSize.z + PROP_OBSTACLE_CLEARANCE;
        if (zMax > front && zMin < back) { return true; }
    }
    return false;
}

// 장애물 직전 dangerLength 안인가(타는 덤불을 놓는 곳).
static bool BeforeObstacle(const GameState &state, float z, float dangerLength)
{
    for (const Obstacle &obstacle : state.obstacles)
    {
        float front = obstacle.position.z - obstacle.halfSize.z;
        if (z > front - dangerLength && z < front) { return true; }
    }
    return false;
}

// 강 가까운 물가(강 앞뒤 2~10m)인가.
static bool NearRiverBank(const GameState &state, float z)
{
    for (const Obstacle &obstacle : state.obstacles)
    {
        if (obstacle.type != ObstacleType::River) { continue; }
        float front = obstacle.position.z - obstacle.halfSize.z, back = obstacle.position.z + obstacle.halfSize.z;
        if ((z > front - 10.0f && z < front - 2.0f) || (z > back + 2.0f && z < back + 10.0f)) { return true; }
    }
    return false;
}

// 절벽 아래 길가 자리의 x: 절벽 안쪽 면에 반쯤 묻히되 길(|x| < PROP_LANE_HALF_WIDTH) 안으로는 넘지 않게.
static float FootX(float side, const WallShape &shape, float radius)
{
    return side * std::max(shape.inner - 0.1f - radius, PROP_LANE_HALF_WIDTH + 0.15f + radius);
}

// z가 들어 있는 덩어리의 모양.
static WallShape ShapeAt(float z, int sideIndex)
{
    WallShape first = CanyonWallBlockShape(0, sideIndex);
    int index = std::clamp(static_cast<int>(std::floor((z - first.z) / WALL_BLOCK_LENGTH)), 0, std::max(CanyonWallBlockCount() - 1, 0));
    return CanyonWallBlockShape(index, sideIndex);
}

// 체크포인트 k의 복귀 지점 z(Stage.cpp SpawnHerd와 같은 식: 0은 시작 위치, 그 뒤는 장애물 k-1 뒤 CHECKPOINT_MARGIN).
static float CheckpointZ(const GameState &state, int k)
{
    if (k == 0) { return CurrentStage(state).startZ; }
    const Obstacle &passed = state.obstacles[static_cast<size_t>(k - 1)];
    return passed.position.z + passed.halfSize.z + CHECKPOINT_MARGIN;
}

static constexpr float FORK_SIGN_AVOID_MARGIN = 6.0f; // 갈림길 표지판 앞뒤 이 거리 안에는 체크포인트 표지판을 두지 않는다.

// 체크포인트 k의 표지판(signZ)과 깃대(poleZ) 자리를 정한다. 갈림길 앞뒤 JUNCTION_CORNER나 갈림길 표지판 앞뒤 6m에 걸치면
// 달려온 쪽(-Z)으로 옮겨 보고, 직전 장애물과 겹쳐 옮길 자리가 없으면 false를 돌려줘 세우지 않는다.
static bool ResolveCheckpointSignZ(const GameState &state, int k, float &outSignZ, float &outPoleZ)
{
    auto clampOnBlock = [](float candidateZ) {
        WallShape shape = ShapeAt(candidateZ, 0);
        // 판은 비스듬히(-50°) 서서 z로 ±1.2m에 걸치지만, 가운데에서 0.7m 넘게 떨어진 곳은 판이 턱의 앞이나 뒤로 비껴가
        // 나무와 부딪히지 않는다. 판 가운데는 덩어리 안쪽에 두어 옆 덩어리(높이가 다른 턱)에 덜 묻히게 한다.
        if (std::abs(shape.treeZ - candidateZ) < 0.8f) { candidateZ = shape.treeZ + 0.9f; }
        return std::clamp(candidateZ, shape.z + 0.9f, shape.z + WALL_BLOCK_LENGTH - 0.9f);
    };
    auto overlapsForbidden = [&state](float signZ, float poleZ, float *hitForkSign) {
        // 판 반폭(회전 포함 약 1.3m)과 깃대+깃발(+Z로 약 1.6m)을 모두 포함한다.
        float zMin = signZ - 1.35f, zMax = poleZ + 1.65f;
        if (NearForkRange(state, zMin, zMax, JUNCTION_CORNER)) { return true; }
        return NearForkSignRange(state, zMin, zMax, FORK_SIGN_AVOID_MARGIN, hitForkSign);
    };

    float z = CheckpointZ(state, k);
    float signZ = clampOnBlock(z + 2.3f);
    float poleZ = signZ + 1.9f;
    float hitForkSign = 0.0f;
    if (!overlapsForbidden(signZ, poleZ, &hitForkSign))
    {
        outSignZ = signZ;
        outPoleZ = poleZ;
        return true;
    }

    // 달려온 쪽(-Z)으로 옮길 수 있는 가장 앞 한계: 직전 장애물 뒤(또는 출발점 뒤) 여유를 넘지 않아야 한다.
    float minSignZ = CurrentStage(state).startZ + 1.5f;
    if (k > 0)
    {
        const Obstacle &passed = state.obstacles[static_cast<size_t>(k - 1)];
        minSignZ = passed.position.z + passed.halfSize.z + PROP_OBSTACLE_CLEARANCE + 1.5f;
    }
    float targetSignZ = hitForkSign > 0.0f ? (hitForkSign - FORK_SIGN_AVOID_MARGIN - 1.65f - 1.9f) : (signZ - 8.0f);
    for (int leg = 1; leg < state.legCount; ++leg)
    {
        float forkZ = state.legs[leg].zStart;
        if (signZ + 3.55f > forkZ - JUNCTION_CORNER && signZ - 1.35f < forkZ + JUNCTION_CORNER)
        {
            targetSignZ = std::min(targetSignZ, forkZ - JUNCTION_CORNER - 1.65f - 1.9f);
        }
    }
    if (targetSignZ < minSignZ) { return false; }

    float movedSignZ = clampOnBlock(targetSignZ);
    float movedPoleZ = movedSignZ + 1.9f;
    if (movedSignZ < minSignZ || overlapsForbidden(movedSignZ, movedPoleZ, nullptr)) { return false; }
    outSignZ = movedSignZ;
    outPoleZ = movedPoleZ;
    return true;
}

static void PlaceCheckpointSigns(const GameState &state)
{
    int count = std::min(static_cast<int>(state.obstacles.size()) + 1, MAX_SIGNS);
    for (int k = 0; k < count; ++k)
    {
        flagRaise[k] = k == 0 ? 1.0f : 0.0f; // 시작 지점의 깃발은 처음부터 올라가 있다.
        float signZ = 0.0f, poleZ = 0.0f;
        if (!ResolveCheckpointSignZ(state, k, signZ, poleZ)) { continue; }
        Prop &prop = AddProp(PropKind::CheckpointSign, {SIGN_POLE_X, 0.0f, poleZ}, k * 13 + 1);
        prop.index = k;
        prop.size = glm::vec3(1.0f, 1.0f, 4.0f);
        WallShape shape = ShapeAt(signZ, 0);
        prop.anchor = glm::vec3(-(shape.inner + 0.55f), shape.height, signZ);
        if (k < static_cast<int>(state.obstacles.size()))
        {
            ObstacleType next = state.obstacles[static_cast<size_t>(k)].type;
            prop.picture = static_cast<int>(UiImage::AnimalGazelle) + static_cast<int>(CounterAnimal(next));
            prop.icon = static_cast<int>(UiImage::IconCrack) + static_cast<int>(next);
        }
        else
        {
            prop.picture = static_cast<int>(UiImage::Flag); // 마지막 구간: 출구.
        }
    }
}

// 해(달)를 가리지 않는 높이(월드 y). 진행도 0 / 0.5 / 1의 해 방향을 그때의 플레이 눈(길 가운데, 높이 2m)과
// 타이틀 눈(Sky.cpp TitleCamera와 같은 자리: 출발점 뒤 5.5m, 해가 낮을수록 높다)에서 본다. 방위가 7° 안인 눈마다
// "해보다 4° 낮은 선"의 높이를 구해 가장 낮은 값을 돌려준다. 해 쪽이 아니면 아주 큰 값.
static float SunClearHeight(const GameState &state, const glm::vec3 &base)
{
    const StageDef &stage = CurrentStage(state);
    float clear = 1000.0f;
    for (int view = 0; view < 4; ++view)
    {
        float t = view == 3 ? 0.0f : 0.5f * static_cast<float>(view);
        float azimuth = glm::mix(stage.sunAzimuthStart, stage.sunAzimuthEnd, t);
        float elevation = glm::mix(stage.sunElevationStart, stage.sunElevationEnd, t);
        glm::vec3 eye(0.0f, 2.0f, glm::mix(stage.startZ, state.stageLength, t));
        if (view == 3) { eye = glm::vec3(2.5f, std::clamp(3.0f - elevation * 0.1f, 0.4f, 3.0f), stage.startZ - 5.5f); }
        glm::vec3 toward = base - eye;
        if (toward.z <= 1.0f) { continue; } // 해는 앞(+Z) 하늘에 있다.
        float distance = std::sqrt(toward.x * toward.x + toward.z * toward.z);
        float pieceAzimuth = glm::degrees(std::atan2(-toward.x, toward.z)); // 0 = +Z, 90 = -X(SkyDirection과 같은 약속).
        if (std::abs(pieceAzimuth - azimuth) > 7.0f) { continue; } // 해 원반 반지름(약 3°) + 여유.
        clear = std::min(clear, eye.y + distance * std::tan(glm::radians(elevation - 4.0f)));
    }
    return clear;
}

// 타이틀 눈에서 본 상자(boxMin ~ boxMax)가 해(달) 원반(반지름 약 3°)에 걸치는가. 꼭짓점 8개의 방위·고도 범위를
// 해 원반 반지름 + 여유(3.5°)만큼 넓혀 해의 방위·고도가 그 안에 드는지 본다(랜드마크 자리를 고를 때 쓴다).
static bool HidesSunFromTitle(const GameState &state, const glm::vec3 &boxMin, const glm::vec3 &boxMax)
{
    const StageDef &stage = CurrentStage(state);
    float elevation = stage.sunElevationStart, azimuth = stage.sunAzimuthStart;
    glm::vec3 eye(2.5f, std::clamp(3.0f - elevation * 0.1f, 0.4f, 3.0f), stage.startZ - 5.5f);
    float azMin = 1e9f, azMax = -1e9f, elMin = 1e9f, elMax = -1e9f;
    for (int i = 0; i < 8; ++i)
    {
        glm::vec3 corner(i & 1 ? boxMax.x : boxMin.x, i & 2 ? boxMax.y : boxMin.y, i & 4 ? boxMax.z : boxMin.z);
        glm::vec3 toward = corner - eye;
        float distance = std::sqrt(toward.x * toward.x + toward.z * toward.z);
        float az = glm::degrees(std::atan2(-toward.x, toward.z)), el = glm::degrees(std::atan2(toward.y, distance));
        azMin = std::min(azMin, az);
        azMax = std::max(azMax, az);
        elMin = std::min(elMin, el);
        elMax = std::max(elMax, el);
    }
    const float margin = 3.5f;
    return azimuth > azMin - margin && azimuth < azMax + margin && elevation > elMin - margin && elevation < elMax + margin;
}

// 원경 하나가 해(달)를 가리면 키를 낮춘다(최소 1m).
static float BackdropHeightUnderSun(const GameState &state, const glm::vec3 &base, float height)
{
    return std::min(height, std::max(SunClearHeight(state, base) - base.y, 1.0f));
}

// S5 원경 두 겹과 절벽 뒤 땅. 건너편(-X)이 길 너머로 보이는 쪽이라 거기 둔다. 색은 하늘색에 섞어 멀어 보이게 한다.
static void PlaceBackdrop(const GameState &state)
{
    const float zFrom = -20.0f, zTo = state.stageLength + 60.0f;
    glm::vec3 nearColor, farColor, groundColor;
    // 높이는 플레이 화면 오른쪽 위(건너편 너머 하늘)에 실루엣의 윗선이 보이고 그 위로 하늘이 남도록 낮게 잡는다.
    float groundTop = 1.5f, nearHeight = 3.0f, farHeight = 4.5f;
    switch (theme)
    {
    case PropTheme::Canyon:
        nearColor = rockColor * 0.95f;
        farColor = rockColor * 0.8f;
        groundColor = rockColor * 0.8f;
        break;
    case PropTheme::Forest:
        nearColor = glm::vec3(0.2f, 0.16f, 0.14f);
        farColor = glm::vec3(0.26f, 0.21f, 0.19f);
        groundColor = glm::vec3(0.22f, 0.19f, 0.17f);
        groundTop = 0.2f;
        nearHeight = 6.0f;
        farHeight = 7.0f;
        break;
    case PropTheme::River:
        nearColor = glm::vec3(0.34f, 0.42f, 0.32f);
        farColor = glm::vec3(0.42f, 0.48f, 0.56f);
        groundColor = glm::vec3(0.36f, 0.42f, 0.30f);
        groundTop = 1.0f;
        nearHeight = 2.5f;
        farHeight = 5.0f;
        break;
    default:
        nearColor = glm::vec3(0.42f, 0.55f, 0.34f);
        farColor = glm::vec3(0.5f, 0.6f, 0.5f);
        groundColor = glm::vec3(0.48f, 0.56f, 0.36f);
        groundTop = 1.0f;
        nearHeight = 2.5f;
        farHeight = 3.5f;
        break;
    }
    nearColor = glm::mix(nearColor, groundSky, 0.25f);
    farColor = glm::mix(farColor, groundSky, 0.5f);
    // 절벽 뒤 땅(양쪽, +X 쪽은 낮게)은 가까운 겹까지만 깐다. 그 너머는 비워 두어 먼 겹 사이로 하늘이 보이게 한다.
    for (float z = zFrom; z < zTo; z += 40.0f)
    {
        float leftWidth = theme == PropTheme::Forest ? 8.5f : 14.5f; // 숲은 줄기 사이로 밤하늘이 보이도록 땅을 좁게.
        Prop &left = AddProp(PropKind::Plateau, {-9.5f - leftWidth * 0.5f, groundTop, z + 20.0f}, 0);
        left.size = glm::vec3(leftWidth, 8.0f, 40.2f);
        left.color = groundColor;
        left.farReach = true;
        Prop &right = AddProp(PropKind::Plateau, {15.0f, std::min(groundTop, 1.0f), z + 20.0f}, 0);
        right.size = glm::vec3(11.0f, 8.0f, 40.2f);
        right.color = groundColor;
        right.farReach = true;
    }
    int seed = 300;
    for (float z = zFrom; z < zTo; z += 9.0f, ++seed) // 가까운 겹.
    {
        float h = PropHash(seed);
        Prop &prop = AddProp(PropKind::Backdrop, {-(20.0f + 4.0f * h), groundTop, z + 4.0f * PropHash(seed + 50)}, seed);
        prop.size = glm::vec3(6.0f + 4.0f * PropHash(seed + 70), nearHeight * (0.6f + 0.8f * PropHash(seed + 90)), 8.0f + 4.0f * h);
        prop.size.y = BackdropHeightUnderSun(state, prop.position, prop.size.y * 1.3f) / 1.3f; // 꼭대기 상자까지 1.3배.
        prop.color = nearColor * (0.92f + 0.16f * PropHash(seed + 110));
        prop.farReach = true;
    }
    for (float z = zFrom; z < zTo; z += 20.0f, ++seed) // 먼 겹: 사이사이로 하늘이 보이게 띄엄띄엄.
    {
        float h = PropHash(seed);
        Prop &prop = AddProp(PropKind::Backdrop, {-(34.0f + 6.0f * h), groundTop, z + 6.0f * PropHash(seed + 50)}, seed);
        prop.size = glm::vec3(6.0f + 4.0f * PropHash(seed + 70), farHeight * (0.6f + 0.8f * PropHash(seed + 90)), 9.0f + 5.0f * h);
        prop.size.y = BackdropHeightUnderSun(state, prop.position, prop.size.y * 1.5f) / 1.5f; // 숲 줄기는 1.5배까지 솟는다.
        prop.color = farColor * (0.94f + 0.12f * PropHash(seed + 110));
        prop.farReach = true;
    }
}

// 길가(절벽 발치)에 구조물 하나. radius로 길 안 침범을 막는다.
static void AddFootProp(PropKind kind, float side, const WallShape &shape, float z, int seed, float scale, const glm::vec3 &color)
{
    Prop &prop = AddProp(kind, {FootX(side, shape, KindRadius(kind) * scale), 0.0f, z}, seed);
    prop.yaw = (PropHash(seed + 3) - 0.5f) * (kind == PropKind::BrokenFence || kind == PropKind::Fence ? 10.0f : 60.0f);
    prop.scale = scale;
    prop.side = side;
    prop.color = color;
}

// 절벽 턱 위(아래층 윗면, 폭 1.2m)에 구조물 하나.
static void AddLedgeProp(PropKind kind, float side, const WallShape &shape, float z, int seed, float scale)
{
    Prop &prop = AddProp(kind, {side * (shape.inner + 0.6f), shape.height, z}, seed);
    prop.yaw = PropHash(seed + 3) * 360.0f;
    prop.scale = scale;
    prop.side = side;
    prop.color = rockColor;
}

// 랜드마크 자리: 장애물 i-1과 i 사이 구간의 가운데(level-design: 고비 앞이 아니라 쉬는 구간에 "어디쯤 왔는지" 표지).
// 협곡은 구간 1·2·3, 숲·강기슭은 1·3·5를 먼저 고른다. 훈련장은 없다.
static constexpr int MAX_LANDMARKS = 4;
static float landmarkZ[MAX_LANDMARKS];
static int landmarkCount = 0;

static void FindLandmarkSpots(const GameState &state)
{
    landmarkCount = 0;
    if (theme == PropTheme::Training) { return; }
    // 앞의 것부터 고르되, 해(달)를 가리는 자리와 이미 고른 자리의 이웃 구간은 건너뛴다(협곡은 구간이 넷뿐이라 이웃도 허용).
    // 구간 0(출발점 ~ 첫 장애물)은 맨 나중 후보다. 새벽 강기슭은 해가 길 끝 지평선(방위 5°, 고도 2°)에 있어 먼 랜드마크가
    // 타이틀에서 해를 가리므로 가까운 구간이 뽑힌다.
    const int canyonOrder[5]{1, 2, 3, 4, 0}, otherOrder[8]{1, 3, 5, 2, 4, 6, 7, 0};
    const int *order = theme == PropTheme::Canyon ? canyonOrder : otherOrder;
    int orderCount = theme == PropTheme::Canyon ? 5 : 8;
    int chosen[MAX_LANDMARKS]{};
    for (int k = 0; k < orderCount && landmarkCount < 3; ++k)
    {
        int segment = order[k];
        size_t i = static_cast<size_t>(segment);
        if (i >= state.obstacles.size()) { continue; }
        float segmentStart = i == 0 ? CurrentStage(state).startZ + 4.0f : state.obstacles[i - 1].position.z; // 구간 0은 출발 푯말 뒤부터.
        float z = (segmentStart + state.obstacles[i].position.z) * 0.5f;
        // 랜드마크(z ±4.5m)가 다음 장애물 앞 2m 안에 들면 그만큼 앞(-Z)으로 당긴다(장애물이 또렷이 보이게).
        float nextFront = state.obstacles[i].position.z - state.obstacles[i].halfSize.z - PROP_OBSTACLE_CLEARANCE;
        z = std::min(z, nextFront - 4.6f); // 회전한 바위 모서리까지 4.5m.
        bool neighbor = false;
        for (int c = 0; c < landmarkCount; ++c)
        {
            neighbor = neighbor || (theme != PropTheme::Canyon && std::abs(chosen[c] - segment) == 1);
        }
        float inner = ShapeAt(z, 0).inner, ledgeY = ShapeAt(z, 0).height;
        glm::vec3 boxMin(-(inner + 2.6f), ledgeY, z - 3.8f), boxMax(-(inner - 0.8f), ledgeY + 6.0f, z + 3.8f); // 랜드마크 둘레.
        if (neighbor || NearFork(state, z, JUNCTION_CORNER + 4.8f) || HidesSunFromTitle(state, boxMin, boxMax)) { continue; }
        chosen[landmarkCount] = segment;
        landmarkZ[landmarkCount++] = z;
    }
    std::sort(landmarkZ, landmarkZ + landmarkCount);
}

// 건너편 쪽 z가 랜드마크 근처(±4.5m)인가(작은 구조물을 비운다).
static bool NearLandmark(float z)
{
    for (int i = 0; i < landmarkCount; ++i)
    {
        if (std::abs(landmarkZ[i] - z) < 4.5f) { return true; }
    }
    return false;
}

// 절벽 덩어리마다: 가장자리 돌(S6) 두 개 + 길가 자리 하나 + 턱 자리 하나를 테마별 표로 채운다.
static void PlaceWallProps(const GameState &state)
{
    const float zMin = -12.0f, zMax = state.stageLength + 38.0f;
    int blockCount = CanyonWallBlockCount();
    for (int index = 0; index < blockCount; ++index)
    {
        for (int sideIndex = 0; sideIndex < 2; ++sideIndex)
        {
            WallShape shape = CanyonWallBlockShape(index, sideIndex);
            if (shape.z < zMin || shape.z > zMax) { continue; }
            WallBlockKind blockKind = CanyonWallBlockKind(index, sideIndex);
            bool openFace = blockKind == WallBlockKind::Cave || blockKind == WallBlockKind::Waterfall ||
                            blockKind == WallBlockKind::Alcove;
            bool featureWall = blockKind == WallBlockKind::Pillar || blockKind == WallBlockKind::Cave ||
                               blockKind == WallBlockKind::Waterfall;
            float side = sideIndex == 0 ? -1.0f : 1.0f;
            int seed = index * 40 + sideIndex * 17 + 1000;

            // S6 가장자리: 절벽과 바닥이 만나는 직선을 돌·흙더미로 가린다. 장애물·갈림길(JUNCTION_CORNER) 근처와 굴·폭포·움푹 입구는 비운다.
            int stoneCount = openFace ? 0 : (theme == PropTheme::Training ? 1 : 2);
            for (int i = 0; i < stoneCount; ++i)
            {
                float z = shape.z + 1.25f + 2.5f * static_cast<float>(i) + (PropHash(seed + i) - 0.5f) * 1.2f;
                float scale = 0.35f + 0.35f * PropHash(seed + i + 5);
                float halfSpan = KindRadius(PropKind::EdgeStone) * scale + 0.15f;
                if (NearObstacle(state, z - 1.5f, z + 1.5f) || NearForkRange(state, z - halfSpan, z + halfSpan, JUNCTION_CORNER)) { continue; }
                glm::vec3 color = theme == PropTheme::Forest ? glm::vec3(0.24f, 0.2f, 0.17f) : rockColor * (0.8f + 0.2f * PropHash(seed + i + 9));
                AddFootProp(PropKind::EdgeStone, side, shape, z, seed + i, scale, color);
            }

            // 길가 자리 하나(굴·폭포·움푹·기둥 앞은 입구와 조형이 가려지지 않게 비운다).
            float footZ = shape.z + 2.5f + (PropHash(seed + 20) - 0.5f) * 1.6f;
            float roll = PropHash(seed + 21);
            PropKind foot = PropKind::Count;
            bool danger = BeforeObstacle(state, footZ, 10.0f); // 복귀 지점 뒤 8m(차분한 구간)와 겹치지 않게 10m.
            bool meadow = theme == PropTheme::River && footZ > state.stageLength - 25.0f;
            if (!openFace && blockKind != WallBlockKind::Pillar)
            {
                switch (theme)
                {
                case PropTheme::Canyon:
                    if (danger && roll < 0.35f) { foot = PropKind::BurningBush; }
                    else if (roll < 0.25f) { foot = PropKind::DryBush; }
                    else if (roll < 0.4f) { foot = PropKind::Bones; }
                    else if (roll < 0.6f) { foot = PropKind::RockPile; }
                    break;
                case PropTheme::Forest:
                    if (danger && !NearFork(state, footZ, JUNCTION_CORNER) && roll < 0.30f) { foot = PropKind::BurningBush; }
                    else if (roll < 0.3f) { foot = PropKind::Stump; }
                    else if (roll < 0.5f) { foot = PropKind::CharcoalPile; }
                    else if (roll < 0.65f) { foot = PropKind::BrokenFence; }
                    break;
                case PropTheme::River:
                    if (NearRiverBank(state, footZ)) { foot = roll < 0.55f ? PropKind::Reeds : PropKind::Cattails; }
                    else if (meadow) { foot = roll < 0.5f ? PropKind::Flowers : PropKind::GrassTuft; }
                    else if (roll < 0.3f) { foot = PropKind::RiverRock; }
                    else if (roll < 0.65f) { foot = PropKind::GrassTuft; }
                    break;
                case PropTheme::Training:
                    foot = PropKind::Fence;
                    break;
                }
            }
            float footScale = foot == PropKind::Fence || foot == PropKind::BrokenFence ? 1.0f : 0.85f + 0.35f * PropHash(seed + 22);
            float footHalfZ = foot == PropKind::Fence ? 1.85f : (foot == PropKind::BrokenFence ? 1.35f : KindRadius(foot) * footScale + 0.15f);
            if (foot != PropKind::Count && !NearObstacle(state, footZ - 1.8f, footZ + 1.8f) &&
                !NearForkRange(state, footZ - footHalfZ, footZ + footHalfZ, JUNCTION_CORNER))
            {
                // 체크포인트 깃대(건너편 길가) 바로 옆은 비운다.
                bool nearSign = false;
                for (int k = 0; k <= static_cast<int>(state.obstacles.size()) && sideIndex == 0; ++k)
                {
                    float sZ = 0.0f, pZ = 0.0f;
                    if (ResolveCheckpointSignZ(state, k, sZ, pZ) && std::abs(pZ - footZ) < 2.6f) { nearSign = true; }
                }
                if (!nearSign) { AddFootProp(foot, side, shape, footZ, seed + 23, footScale, rockColor * (0.85f + 0.15f * PropHash(seed + 24))); }
                if (meadow || (theme == PropTheme::River && foot == PropKind::Reeds)) // 물가·초원은 한 포기 더.
                {
                    float z2 = footZ + 1.4f;
                    if (!NearObstacle(state, z2 - 1.0f, z2 + 1.0f) && !NearForkRange(state, z2 - 0.85f, z2 + 0.85f, JUNCTION_CORNER))
                    {
                        AddFootProp(meadow ? PropKind::GrassTuft : PropKind::Cattails, side, shape, z2, seed + 25, 0.9f, rockColor);
                    }
                }
            }

            // 턱 위 자리 하나(협곡 나무와 겹치지 않게, 갈림길 JUNCTION_CORNER 안은 비운다).
            float ledgeZ = shape.z + 1.0f + 3.0f * PropHash(seed + 30);
            if (std::abs(shape.treeZ - ledgeZ) < 1.0f) { ledgeZ = shape.treeZ + (ledgeZ < shape.treeZ ? -1.1f : 1.1f); }
            ledgeZ = std::clamp(ledgeZ, shape.z + 0.7f, shape.z + WALL_BLOCK_LENGTH - 0.7f);
            float ledgeRoll = PropHash(seed + 31);
            PropKind ledge = PropKind::Count;
            switch (theme)
            {
            case PropTheme::Canyon: ledge = ledgeRoll < 0.3f ? PropKind::Cactus : (ledgeRoll < 0.5f ? PropKind::DryBush : PropKind::Count); break;
            case PropTheme::Forest: ledge = ledgeRoll < 0.25f ? PropKind::Stump : PropKind::Count; break;
            case PropTheme::River:
                if (ledgeZ > state.stageLength - 25.0f) { ledge = ledgeRoll < 0.5f ? PropKind::Flowers : PropKind::GrassTuft; }
                else { ledge = ledgeRoll < 0.4f ? PropKind::GrassTuft : PropKind::Count; }
                break;
            case PropTheme::Training: ledge = ledgeRoll < 0.3f ? PropKind::HayBale : PropKind::Count; break;
            }
            // 카메라 쪽(+X) 턱 위는 길 끝을 달리는 원숭이로 가는 시선이 지나는 높이다. 키 작은 풀·꽃만 둔다.
            // 턱이 3m보다 높으면 풀끝도 시선에 닿으므로 비운다(--proptest의 시선 가림 검사).
            if (sideIndex == 1 && ((ledge != PropKind::GrassTuft && ledge != PropKind::Flowers) || shape.height > 3.0f))
            {
                ledge = PropKind::Count;
            }
            if (sideIndex == 0 && (NearLandmark(ledgeZ) || featureWall || blockKind == WallBlockKind::Collapsed))
            {
                ledge = PropKind::Count; // 랜드마크·기둥·굴·폭포·무너짐 위는 비운다.
            }
            float ledgeScale = 0.9f + 0.3f * PropHash(seed + 34);
            float ledgeHalfZ = KindRadius(ledge) * ledgeScale + 0.15f;
            if (ledge != PropKind::Count && !NearForkRange(state, ledgeZ - ledgeHalfZ, ledgeZ + ledgeHalfZ, JUNCTION_CORNER))
            {
                AddLedgeProp(ledge, side, shape, ledgeZ, seed + 33, ledgeScale);
            }

            // 건너편 큰 구조물: 협곡은 위층 꼭대기의 바위 선반, 숲은 둔덕 위 수레 잔해(랜드마크·특수 덩어리·갈림길은 빼고).
            float bigZ = shape.z + 2.5f;
            bool landmarkBlock = sideIndex == 0 && (NearLandmark(bigZ) || featureWall || blockKind == WallBlockKind::Collapsed);
            if (sideIndex == 0 && !landmarkBlock && theme == PropTheme::Canyon && index % 4 == 1 &&
                !NearForkRange(state, bigZ - 1.55f, bigZ + 1.55f, JUNCTION_CORNER))
            {
                Prop &shelf = AddProp(PropKind::RockShelf, {-(shape.inner + 0.1f), shape.height + shape.upper - 0.35f, bigZ}, seed + 40);
                shelf.color = rockColor;
                shelf.size = glm::vec3(1.0f, 1.0f, 3.0f);
            }
            if (sideIndex == 0 && !landmarkBlock && theme == PropTheme::Forest && PropHash(seed + 41) < 0.16f &&
                !NearForkRange(state, bigZ - 1.7f, bigZ + 1.7f, JUNCTION_CORNER))
            {
                Prop &cart = AddProp(PropKind::CartWreck, {-(shape.inner + 2.8f), shape.height + shape.upper, bigZ}, seed + 42);
                cart.yaw = PropHash(seed + 43) * 360.0f;
                cart.size = glm::vec3(1.0f, 1.0f, 3.0f);
            }
        }
    }
}

// 랜드마크(스테이지마다 3곳, 구간 가운데의 건너편 턱)와 강마다의 나무다리 잔해.
static void PlaceLandmarks(const GameState &state)
{
    PropKind kind = theme == PropTheme::Canyon ? PropKind::RockTower
                    : theme == PropTheme::Forest ? PropKind::BurningGiant
                    : theme == PropTheme::River ? PropKind::LeaningTree : PropKind::Count;
    for (int i = 0; i < landmarkCount && kind != PropKind::Count; ++i)
    {
        // 길이 7m라 덩어리 두세 개에 걸친다. 걸친 덩어리 가운데 가장 높은 턱과 가장 길 쪽 안쪽 면에 맞춘다.
        float z = landmarkZ[i], ledgeY = 0.0f, inner = 0.0f;
        for (float dz : {-3.5f, 0.0f, 3.5f})
        {
            WallShape shape = ShapeAt(z + dz, 0);
            ledgeY = std::max(ledgeY, shape.height);
            inner = std::max(inner, shape.inner);
        }
        Prop &landmark = AddProp(kind, {-(inner + 0.9f), ledgeY, z}, 70 + i);
        landmark.color = rockColor * 1.02f;
        landmark.size = glm::vec3(1.0f, 1.0f, 8.0f);
        landmark.farReach = true;
    }
    if (theme == PropTheme::River)
    {
        for (const Obstacle &obstacle : state.obstacles)
        {
            if (obstacle.type != ObstacleType::River) { continue; }
            for (int sideIndex = 0; sideIndex < 2; ++sideIndex)
            {
                float side = sideIndex == 0 ? -1.0f : 1.0f;
                float z = obstacle.position.z + (sideIndex == 0 ? -0.6f : 0.8f);
                if (NearForkRange(state, z - 1.35f, z + 1.35f, JUNCTION_CORNER)) { continue; }
                WallShape shape = ShapeAt(z, sideIndex);
                Prop &bridge = AddProp(PropKind::BridgeWreck, {side * (shape.inner + 0.25f), 0.0f, z}, static_cast<int>(z * 10.0f));
                bridge.side = side;
                bridge.ledge = shape.height;
                bridge.size = glm::vec3(1.0f, 1.0f, 2.4f);
            }
        }
    }
}

// 구간의 강약(3.5): 장애물 직전 12m는 벽 나무가 촘촘히 타고, 장애물 직후 8m(복귀 지점과 푯말)와 갈림길 전후 10m는 차분하게.
// 숲은 그 밖 구간을 성기게(0.22) 낮춰 화면이 시끄럽지 않게 하고, 강기슭은 마지막 장애물을 지나면 불이 없다(새벽빛).
static void SetupWallFire(const GameState &state)
{
    WallFireZone zones[64];
    int count = 0;
    auto add = [&zones, &count](float zStart, float zEnd, float keep) {
        if (count < 64) { zones[count++] = {zStart, zEnd, keep}; }
    };
    // 갈림길 직전·직후 10m: 불을 꺼 시야와 쉬는 구간을 확보한다.
    for (int i = 0; i + 1 < state.legCount; ++i)
    {
        float forkZ = state.legs[i].zEnd;
        add(forkZ - FORK_SAFE_LENGTH, forkZ + FORK_SAFE_LENGTH, 0.0f);
    }
    if (theme == PropTheme::River && !state.obstacles.empty())
    {
        const Obstacle &last = state.obstacles.back();
        add(last.position.z + last.halfSize.z, 1e6f, 0.0f);
    }
    float calmKeep = theme == PropTheme::Forest ? 0.05f : 0.12f;
    float dangerKeep = theme == PropTheme::Forest ? 0.85f : 1.0f;
    for (const Obstacle &obstacle : state.obstacles)
    {
        add(obstacle.position.z + obstacle.halfSize.z, obstacle.position.z + obstacle.halfSize.z + 8.0f, calmKeep);
    }
    for (const Obstacle &obstacle : state.obstacles)
    {
        add(obstacle.position.z - obstacle.halfSize.z - 12.0f, obstacle.position.z + obstacle.halfSize.z, dangerKeep);
    }
    add(state.stageLength - 12.0f, 1e6f, theme == PropTheme::Forest ? 0.10f : 0.25f);
    float defaultKeep = theme == PropTheme::Training ? 0.35f : (theme == PropTheme::Forest ? 0.22f : 0.62f);
    SetWallFireZones(zones, count, defaultKeep);
}

// 구역별 절벽 주제와 장애물·갈림길 강약(plan_v3.md 4장):
// 구간이 여러 개면 state.legs[]의 실제 경계로 구역을 잡고(훈련장은 단일 구역), 갈림길 직전·직후 10m는 양쪽 모두
// 6m 이하의 낮고 트인 무너짐 벽으로 두어 카메라가 90° 돌 때 절벽에 가려지지 않게 한다.
static void SetupWallThemes(const GameState &state)
{
    auto makeTheme = [](float z0, float z1, float hScale, float uScale, float shade, float basic, float stepped, float pillar,
                        float alcove, float collapsed, float cave, float waterfall, float narrow) {
        WallTheme t{};
        t.zStart = z0;
        t.zEnd = z1;
        t.heightScale = hScale;
        t.upperScale = uScale;
        t.shadeBias = shade;
        t.weights[static_cast<int>(WallBlockKind::Basic)] = basic;
        t.weights[static_cast<int>(WallBlockKind::Stepped)] = stepped;
        t.weights[static_cast<int>(WallBlockKind::Pillar)] = pillar;
        t.weights[static_cast<int>(WallBlockKind::Alcove)] = alcove;
        t.weights[static_cast<int>(WallBlockKind::Collapsed)] = collapsed;
        t.weights[static_cast<int>(WallBlockKind::Cave)] = cave;
        t.weights[static_cast<int>(WallBlockKind::Waterfall)] = waterfall;
        t.weights[static_cast<int>(WallBlockKind::Narrow)] = narrow;
        return t;
    };

    float len = state.stageLength;
    float bounds[5]{-1e5f, len * 0.25f, len * 0.50f, len * 0.75f, 1e5f};
    if (state.legCount >= 2)
    {
        bounds[0] = -1e5f;
        for (int i = 0; i < state.legCount && i < MAX_LEGS; ++i)
        {
            bounds[i + 1] = i + 1 == state.legCount ? 1e5f : state.legs[i].zEnd;
        }
    }
    WallTheme themes[4];
    int themeCount = 0;
    switch (theme)
    {
    case PropTheme::Canyon: // 스테이지 1: 넓은 계단 협곡 → 기둥이 많은 좁은 협곡 → 무너진 협곡 → 높은 절벽.
        themes[0] = makeTheme(bounds[0], bounds[1], 0.95f, 1.00f, 1.04f, 0.20f, 0.50f, 0.00f, 0.30f, 0.00f, 0.00f, 0.00f, 0.00f);
        themes[1] = makeTheme(bounds[1], bounds[2], 1.08f, 1.15f, 0.96f, 0.05f, 0.15f, 0.65f, 0.05f, 0.00f, 0.00f, 0.00f, 0.10f);
        themes[2] = makeTheme(bounds[2], bounds[3], 0.88f, 0.85f, 1.00f, 0.10f, 0.10f, 0.00f, 0.40f, 0.40f, 0.00f, 0.00f, 0.00f);
        themes[3] = makeTheme(bounds[3], bounds[4], 1.15f, 1.30f, 0.92f, 0.10f, 0.30f, 0.45f, 0.00f, 0.00f, 0.00f, 0.00f, 0.15f);
        themeCount = 4;
        break;
    case PropTheme::Forest: // 스테이지 2: 낮은 둔덕 숲 → 굴과 언덕 숲 → 무너진 숯 언덕 → 좁아드는 숲 골짜기.
        themes[0] = makeTheme(bounds[0], bounds[1], 0.92f, 0.90f, 1.05f, 0.35f, 0.10f, 0.00f, 0.30f, 0.25f, 0.00f, 0.00f, 0.00f);
        themes[1] = makeTheme(bounds[1], bounds[2], 1.05f, 1.05f, 0.96f, 0.10f, 0.10f, 0.00f, 0.20f, 0.00f, 0.60f, 0.00f, 0.00f);
        themes[2] = makeTheme(bounds[2], bounds[3], 0.92f, 0.85f, 1.00f, 0.10f, 0.00f, 0.00f, 0.20f, 0.30f, 0.40f, 0.00f, 0.00f);
        themes[3] = makeTheme(bounds[3], bounds[4], 1.12f, 1.20f, 0.94f, 0.10f, 0.20f, 0.00f, 0.00f, 0.00f, 0.45f, 0.00f, 0.25f);
        themeCount = 4;
        break;
    case PropTheme::River: // 스테이지 3: 폭포 계곡 → 굴과 바위 기둥 협곡 → 폭포와 무너진 강둑 → 트인 새벽 계단 언덕.
        themes[0] = makeTheme(bounds[0], bounds[1], 1.00f, 1.05f, 1.02f, 0.05f, 0.20f, 0.00f, 0.15f, 0.00f, 0.00f, 0.60f, 0.00f);
        themes[1] = makeTheme(bounds[1], bounds[2], 1.08f, 1.15f, 0.96f, 0.05f, 0.05f, 0.35f, 0.05f, 0.00f, 0.50f, 0.00f, 0.00f);
        themes[2] = makeTheme(bounds[2], bounds[3], 0.95f, 0.95f, 1.02f, 0.05f, 0.00f, 0.00f, 0.05f, 0.05f, 0.45f, 0.40f, 0.00f);
        themes[3] = makeTheme(bounds[3], bounds[4], 0.85f, 0.80f, 1.10f, 0.10f, 0.35f, 0.00f, 0.00f, 0.20f, 0.00f, 0.35f, 0.00f);
        themeCount = 4;
        break;
    case PropTheme::Training: // 훈련장: 낮고 단순하게.
        themes[0] = makeTheme(-1e5f, 1e5f, 0.72f, 0.65f, 1.06f, 0.65f, 0.20f, 0.00f, 0.00f, 0.15f, 0.00f, 0.00f, 0.00f);
        themeCount = 1;
        break;
    }
    SetWallThemes(themes, themeCount);

    WallReliefZone relief[96];
    int reliefCount = 0;
    auto addRelief = [&relief, &reliefCount](float z0, float z1, WallBlockKind kind, bool avoid, float maxH = 0.0f) {
        if (reliefCount < 96) { relief[reliefCount++] = {z0, z1, kind, avoid, maxH}; }
    };
    // 0) 갈림길 직전·직후 10m: 양쪽 모두 6m 이하의 낮고 트인 무너짐 벽(카메라가 90° 돌 때 가려지지 않게).
    for (int i = 0; i + 1 < state.legCount; ++i)
    {
        float forkZ = state.legs[i].zEnd;
        addRelief(forkZ - FORK_SAFE_LENGTH, forkZ + FORK_SAFE_LENGTH, WallBlockKind::Collapsed, true, 6.0f);
    }
    // 1) 장애물 자리 ±2m와 체크포인트 표지판 자리에는 눈에 띄는 큰 모양(기둥·굴·폭포) 금지(표지판이 파묻히지 않게).
    for (const Obstacle &obstacle : state.obstacles)
    {
        float front = obstacle.position.z - obstacle.halfSize.z;
        float back = obstacle.position.z + obstacle.halfSize.z;
        addRelief(front - PROP_OBSTACLE_CLEARANCE, back + PROP_OBSTACLE_CLEARANCE, WallBlockKind::Basic, true);
    }
    if (theme != PropTheme::Training)
    {
        int signCount = std::min(static_cast<int>(state.obstacles.size()) + 1, MAX_SIGNS);
        for (int k = 0; k < signCount; ++k)
        {
            float signZ = 0.0f, poleZ = 0.0f;
            if (ResolveCheckpointSignZ(state, k, signZ, poleZ))
            {
                addRelief(signZ - 1.5f, poleZ + 0.6f, k == 0 ? WallBlockKind::Basic : WallBlockKind::Collapsed, true);
            }
        }
    }
    // 2) 본 스테이지는 장애물 직후(복귀 지점 주변 5m)를 무너짐, 직전(5m)을 좁은 목으로 둔다.
    if (theme != PropTheme::Training)
    {
        for (const Obstacle &obstacle : state.obstacles)
        {
            float front = obstacle.position.z - obstacle.halfSize.z;
            float back = obstacle.position.z + obstacle.halfSize.z;
            addRelief(back + PROP_OBSTACLE_CLEARANCE, back + PROP_OBSTACLE_CLEARANCE + WALL_BLOCK_LENGTH, WallBlockKind::Collapsed, true);
            addRelief(front - PROP_OBSTACLE_CLEARANCE - WALL_BLOCK_LENGTH, front - PROP_OBSTACLE_CLEARANCE, WallBlockKind::Narrow, true);
        }
    }
    SetWallReliefZones(relief, reliefCount);
}

// 건너편(-X) 절벽 턱(높이 2.5m 이상) 위에 우는 아기 장식 5~8마리 배치.
// 길가에서 구하는 아기와 헷갈리지 않게 높이 2.5m 이상에만 두고, 장애물·갈림길(13.5m)·표지판·랜드마크·절벽 빈 자리를 피한다.
static void PlaceCliffBabies(const GameState &state)
{
    if (theme == PropTheme::Training) { return; }
    static constexpr float MIN_CLIFF_BABY_Y = 2.5f;
    static constexpr float MIN_CLIFF_BABY_SPACING = 12.0f;
    static constexpr int TARGET_CLIFF_BABIES = 7;

    int placed = 0;
    float placedZ[8]{};
    const int blockCount = CanyonWallBlockCount();
    auto tryPlace = [&](bool allowPedestal)
    {
        for (int index = 0; index < blockCount && placed < TARGET_CLIFF_BABIES; ++index)
        {
            WallShape shape = CanyonWallBlockShape(index, 0); // 0 = 건너편(-X) 절벽.
            if (shape.z < 5.0f || shape.z > state.stageLength - 10.0f) { continue; }
            if (WallGapAt(-1.0f, shape.z)) { continue; }
            WallBlockKind kind = CanyonWallBlockKind(index, 0);
            if (kind == WallBlockKind::Pillar || kind == WallBlockKind::Waterfall) { continue; }
            if (!allowPedestal && (kind == WallBlockKind::Cave || kind == WallBlockKind::Collapsed)) { continue; }

            float z = shape.z + 1.5f + 2.0f * PropHash(index * 19 + 411);
            if (std::abs(shape.treeZ - z) < 1.1f) { z = shape.treeZ + (z < shape.treeZ ? -1.2f : 1.2f); }
            z = std::clamp(z, shape.z + 0.8f, shape.z + WALL_BLOCK_LENGTH - 0.8f);

            // 장애물(±2.6m)·갈림길(13.5m)·갈림길 표지판·랜드마크·체크포인트 표지판·이미 놓은 아기와의 간격 검사.
            if (NearObstacle(state, z - 0.6f, z + 0.6f)) { continue; }
            if (NearForkRange(state, z - 0.9f, z + 0.9f, JUNCTION_CORNER)) { continue; }
            if (NearForkSignRange(state, z - 0.8f, z + 0.8f, 1.8f)) { continue; }
            if (NearLandmark(z)) { continue; }

            bool nearSign = false;
            int signCount = std::min(static_cast<int>(state.obstacles.size()) + 1, MAX_SIGNS);
            for (int k = 0; k < signCount; ++k)
            {
                float sZ = 0.0f, pZ = 0.0f;
                if (ResolveCheckpointSignZ(state, k, sZ, pZ) && std::abs(sZ - z) < 2.2f) { nearSign = true; }
            }
            if (nearSign) { continue; }

            bool tooClose = false;
            for (int p = 0; p < placed; ++p)
            {
                if (std::abs(placedZ[p] - z) < MIN_CLIFF_BABY_SPACING) { tooClose = true; }
            }
            if (tooClose) { continue; }

            float x = -(shape.inner + 0.62f);
            float y = shape.height;
            float pedestal = 0.0f;
            if (y < MIN_CLIFF_BABY_Y)
            {
                if (shape.height + shape.upper >= MIN_CLIFF_BABY_Y && shape.upper >= 0.4f)
                {
                    x = -(shape.inner + 1.75f);
                    y = shape.height + shape.upper;
                }
                else if (allowPedestal)
                {
                    // 숲 스테이지처럼 둔덕이 낮은 곳은 바위 받침으로 2.6m 턱을 만들어 올린다.
                    x = -(shape.inner + 0.85f);
                    y = 2.6f;
                    pedestal = std::max(0.0f, y - shape.height);
                }
                else
                {
                    continue;
                }
            }

            // 타이틀 카메라(첫 구간만 보임)에서 해(달)를 가리지 않도록 확인한다.
            if (z < 45.0f && HidesSunFromTitle(state, {x - 0.6f, y, z - 0.6f}, {x + 0.6f, y + 0.9f, z + 0.6f})) { continue; }

            Prop &baby = AddProp(PropKind::CliffBaby, {x, y, z}, 500 + index * 13 + placed);
            baby.yaw = 115.0f + 30.0f * PropHash(index * 23 + 77); // 길(+X)과 다가오는 플레이어(-Z)를 향한다.
            baby.scale = 0.85f;
            baby.side = -1.0f;
            baby.ledge = pedestal;
            baby.color = rockColor * 0.92f;
            baby.index = (static_cast<int>(theme) + placed) % BABY_KIND_COUNT; // 아홉 종을 돌려 쓴다(난수를 쓰지 않는다).
            baby.size = glm::vec3(1.2f, 1.0f, 1.2f);
            placedZ[placed++] = z;
        }
    };

    tryPlace(false);
    if (placed < 6) { tryPlace(true); }
}

void BuildProps(const GameState &state)
{
    propCount = 0;
    propOverflow = 0;
    lastDrawTime = -1.0f;
    for (float &raise : flagRaise) { raise = 0.0f; }
    theme = static_cast<PropTheme>(std::clamp(state.stageIndex, 0, 3));
    const StageDef &stage = CurrentStage(state);
    rockColor = stage.wallColor;
    groundSky = stage.skyColor;

    SetupWallThemes(state);
    SetupWallFire(state);
    if (state.stageIndex != TUTORIAL_STAGE) { PlaceCheckpointSigns(state); } // 훈련장은 토끼와 안내 패널이 대신한다.
    Prop &exit = AddProp(PropKind::ExitFlags, {0.0f, 0.0f, state.stageLength}, 7);
    exit.size = glm::vec3(1.0f, 1.0f, 2.0f);
    PlaceBackdrop(state);
    FindLandmarkSpots(state);
    PlaceWallProps(state);
    PlaceLandmarks(state);
    PlaceCliffBabies(state);
}

void DrawProps(const GameState &state, float time)
{
    SetWallTime(time); // 폭포 물줄기의 sin 흐름 시각을 맞춘다.
    // 체크포인트 깃발: 그 지점을 지났으면(player.checkpoint ≥ 번호) 꼭대기로, 아니면 아래로. 지수 보간으로 다가간다.
    float dt = lastDrawTime < 0.0f ? 0.0f : std::clamp(time - lastDrawTime, 0.0f, 0.1f);
    lastDrawTime = time;
    float blend = 1.0f - std::exp(-3.0f * dt);
    for (int k = 0; k < MAX_SIGNS; ++k)
    {
        float target = state.player.checkpoint >= k ? 1.0f : 0.0f;
        flagRaise[k] += (target - flagRaise[k]) * blend;
    }

    // 보이는 구간만 그린다: 추적점 뒤 12m(카메라가 9m 뒤에 있다) ~ 앞 50m(작은 구조물) / 90m(랜드마크·원경).
    float focusZ = state.player.position.z;
    for (int i = 0; i < propCount; ++i)
    {
        const Prop &prop = props[i];
        float halfLength = prop.size.z * 0.5f;
        float ahead = prop.farReach ? FAR_AHEAD : NEAR_AHEAD;
        if (prop.position.z + halfLength < focusZ - NEAR_BEHIND || prop.position.z - halfLength > focusZ + ahead) { continue; }
        DrawProp(prop, time, flagRaise[std::clamp(prop.index, 0, MAX_SIGNS - 1)]);
    }
}

void AppendPropFireSpots(const GameState &state, WallStyle style, std::vector<FireSpot> &spots)
{
    // BuildProps에서 스테이지별 절벽 주제·강약을 설정했으므로 벽 나무 불 자리를 최신 절벽 모양으로 다시 맞춘 뒤
    // 구간의 강약 표(WallFireKept)로 거른다.
    spots.erase(std::remove_if(spots.begin(), spots.end(),
                               [](const FireSpot &spot) { return std::abs(spot.position.x) > CANYON_HALF_WIDTH; }),
                spots.end());
    std::vector<FireSpot> freshWallSpots =
        CanyonFireSpots(CANYON_HALF_WIDTH, WALL_Z_START_FOR_TEST, state.stageLength + 40.0f, style);
    for (const FireSpot &spot : freshWallSpots)
    {
        if (WallFireKept(spot.position)) { spots.push_back(spot); }
    }
    for (int i = 0; i < propCount; ++i)
    {
        const Prop &prop = props[i];
        if (prop.kind == PropKind::BurningGiant) // 타는 고목: 꼭대기에서 크게 탄다(멀리서도 보이는 불빛 자리).
        {
            FireSpot spot;
            spot.position = prop.position + glm::vec3(0.2f, 2.6f, -2.2f); // 고목 줄기 틈의 큰 불.
            spot.scale = 1.6f;
            if (!NearFork(state, spot.position.z, JUNCTION_CORNER)) { spots.push_back(spot); }
            continue;
        }
        if (prop.kind != PropKind::BurningBush) { continue; }
        FireSpot spot;
        spot.position = prop.position + glm::vec3(0.0f, 0.35f * prop.scale, 0.0f);
        spot.scale = 0.55f * prop.scale;
        if (!NearFork(state, spot.position.z, JUNCTION_CORNER)) { spots.push_back(spot); }
    }
}

// ── 검증(--proptest) ──
// 선분 a → b가 상자(AABB)를 지나는가(축마다 들어가고 나오는 t를 구해 겹치는지 보는 방법).
static bool SegmentHitsBox(const glm::vec3 &a, const glm::vec3 &b, const PropBox &box)
{
    float tEnter = 0.0f, tExit = 1.0f;
    for (int axis = 0; axis < 3; ++axis)
    {
        float d = b[axis] - a[axis];
        if (std::abs(d) < 1e-6f)
        {
            if (a[axis] < box.min[axis] || a[axis] > box.max[axis]) { return false; }
            continue;
        }
        float t0 = (box.min[axis] - a[axis]) / d, t1 = (box.max[axis] - a[axis]) / d;
        tEnter = std::max(tEnter, std::min(t0, t1));
        tExit = std::min(tExit, std::max(t0, t1));
        if (tEnter > tExit) { return false; }
    }
    return true;
}

// 카메라 경로 검사(camera-systems): 플레이어가 길 위 어디(가운데, 양쪽 길 끝)를 달리든 카메라 눈(추적점 + (4, 8, -9))이
// 상자 안에 들어가지 않고(0.3m 여유), 눈 → 원숭이(높이 1.3~2.0m) 시선을 상자가 가리지 않는지 0.5m마다 본다.
// 구조물과 절벽의 나무는 위반으로 세고, 절벽 덩어리(바위)는 참고로 rockBlocks에만 센다.
static int CountCameraProblems(const GameState &state, int &clipCount, int &rockBlocks)
{
    std::vector<PropBox> boxes;
    std::vector<int> owners; // 상자마다 구조물 번호(-1 = 절벽 나무, -2 = 절벽 덩어리).
    for (int i = 0; i < propCount; ++i)
    {
        if (props[i].kind == PropKind::ExitFlags) { continue; } // 출구를 지나면 판이 끝난다.
        recordedBoxes.clear();
        for (float raise : {0.0f, 1.0f}) { DrawProp(props[i], 0.0f, raise); }
        boxes.insert(boxes.end(), recordedBoxes.begin(), recordedBoxes.end());
        owners.insert(owners.end(), recordedBoxes.size(), i);
    }
    std::vector<glm::mat4> rocks, trees;
    CanyonWallBoxes(rocks, trees);
    for (int pass = 0; pass < 2; ++pass)
    {
        recordedBoxes.clear();
        for (const glm::mat4 &model : pass == 0 ? trees : rocks) { RecordModel(model); }
        boxes.insert(boxes.end(), recordedBoxes.begin(), recordedBoxes.end());
        owners.insert(owners.end(), recordedBoxes.size(), pass == 0 ? -1 : -2);
    }
    int blocked = 0, printed = 0;
    clipCount = 0;
    rockBlocks = 0;
    for (float z = 0.0f; z <= state.stageLength; z += 0.5f)
    {
        for (float x : {-PROP_LANE_HALF_WIDTH, 0.0f, PROP_LANE_HALF_WIDTH})
        {
            for (float seat : {1.3f, 2.0f})
            {
                glm::vec3 player(x, seat, z), focus(x, 1.3f, z);
                glm::vec3 eye = focus + glm::vec3(4.0f, 8.0f, -9.0f);
                for (size_t b = 0; b < boxes.size(); ++b)
                {
                    const PropBox &box = boxes[b];
                    if (box.max.z < eye.z - 0.5f || box.min.z > z + 0.5f) { continue; } // 눈과 원숭이 사이의 z만.
                    bool clip = glm::all(glm::greaterThan(eye, box.min - glm::vec3(0.3f))) &&
                                glm::all(glm::lessThan(eye, box.max + glm::vec3(0.3f)));
                    bool hit = SegmentHitsBox(eye, player, box);
                    if (owners[b] == -2)
                    {
                        if (clip) { ++clipCount; }
                        if (hit) { ++rockBlocks; }
                        if ((clip || hit) && printed++ < 3)
                        {
                            std::printf("    %s: 절벽 덩어리 (플레이어 x %.1f z %.1f, 상자 x %.2f~%.2f y %.2f~%.2f z %.2f~%.2f)\n",
                                        clip ? "카메라가 상자 속" : "시선 가림", x, z, box.min.x, box.max.x, box.min.y, box.max.y,
                                        box.min.z, box.max.z);
                        }
                        continue;
                    }
                    if (clip) { ++clipCount; }
                    if (hit) { ++blocked; }
                    if ((clip || hit) && printed++ < 3)
                    {
                        const char *name = owners[b] == -1 ? "절벽 나무" : PROP_KIND_NAMES[static_cast<int>(props[owners[b]].kind)];
                        std::printf("    %s: %s (플레이어 x %.1f z %.1f, 상자 x %.2f~%.2f y %.2f~%.2f z %.2f~%.2f)\n",
                                    clip ? "카메라가 상자 속" : "시선 가림", name, x, z, box.min.x, box.max.x, box.min.y, box.max.y,
                                    box.min.z, box.max.z);
                    }
                }
            }
        }
    }
    return blocked;
}

int RunPropTest()
{
    int totalViolations = 0;
    for (int stageIndex = 0; stageIndex < STAGE_COUNT; ++stageIndex)
    {
        GameState state;
        BuildStage(state, stageIndex);
        WallStyle style = STAGES[stageIndex].floorTexture == 1 ? WallStyle::Forest : WallStyle::Canyon;
        // BuildStageWorld와 같은 순서: 벽 불 위치(덩어리 모양 기억) → 구조물 배치(벽 주제 설정) → 불 위치 동기화·거르기.
        std::vector<FireSpot> spots = CanyonFireSpots(CANYON_HALF_WIDTH, WALL_Z_START_FOR_TEST, state.stageLength + 40.0f, style);
        BuildProps(state);
        size_t wallCandidates = CanyonFireSpots(CANYON_HALF_WIDTH, WALL_Z_START_FOR_TEST, state.stageLength + 40.0f, style).size();
        AppendPropFireSpots(state, style, spots);

        // 구간의 강약을 숫자로(level-design의 "강약을 데이터로 확인"): 장애물 직전 12m, 직후 8m, 나머지 구간의
        // 10m당 불 개수. 직전 > 나머지 > 직후여야 톱니 모양이 된다.
        // z의 구간 종류: 0 = 직후(먼저 맞음), 1 = 직전, 2 = 그 밖. SetupWallFire의 표와 같은 순서로 가른다.
        auto zoneOf = [&state](float z) {
            int zone = 2;
            for (const Obstacle &obstacle : state.obstacles)
            {
                float front = obstacle.position.z - obstacle.halfSize.z, back = obstacle.position.z + obstacle.halfSize.z;
                if (z >= back && z < back + 8.0f) { return 0; }
                if (z >= front - 12.0f && z < front) { zone = 1; }
            }
            return zone;
        };
        float lengths[3]{};
        int fires[3]{};
        for (float z = 0.25f; z < state.stageLength; z += 0.5f) { lengths[zoneOf(z)] += 0.5f; }
        for (const FireSpot &spot : spots)
        {
            if (spot.position.z >= 0.0f && spot.position.z <= state.stageLength) { ++fires[zoneOf(spot.position.z)]; }
        }
        int calmFires = fires[0], dangerFires = fires[1], otherFires = fires[2];
        float calmLength = lengths[0], dangerLength = lengths[1], otherLength = std::max(lengths[2], 1.0f);

        int kindCount[PROP_KIND_COUNT]{};
        int laneViolations = 0, cameraViolations = 0, obstacleViolations = 0, forkPropViolations = 0, exempt = 0;
        size_t boxCount = 0;
        recordBoxes = true;
        for (int i = 0; i < propCount; ++i)
        {
            const Prop &prop = props[i];
            ++kindCount[static_cast<int>(prop.kind)];
            recordedBoxes.clear();
            // 흔들림이 다른 몇 시각과 깃발이 내려간·올라간 상태를 모두 기록한다.
            for (float time : {0.0f, 0.37f, 0.81f, 1.33f, 2.9f})
            {
                for (float raise : {0.0f, 0.5f, 1.0f}) { DrawProp(prop, time, raise); }
            }
            boxCount += recordedBoxes.size() / 15;
            bool laneExempt = prop.kind == PropKind::ExitFlags; // 출구: 판이 끝나는 자리라 카메라가 그 아래를 지나지 않는다.
            bool forkExempt = prop.kind == PropKind::Plateau || prop.kind == PropKind::Backdrop || prop.kind == PropKind::ExitFlags;
            for (const PropBox &box : recordedBoxes)
            {
                bool lowEnough = box.min.y < PROP_OVERHEAD_MIN_HEIGHT;
                bool inLane = box.min.x < PROP_LANE_HALF_WIDTH && box.max.x > -PROP_LANE_HALF_WIDTH && lowEnough;
                if (inLane && laneExempt) { ++exempt; }
                else if (inLane)
                {
                    if (laneViolations++ < 3)
                    {
                        std::printf("    길 안: %s z %.1f (x %.2f~%.2f, y %.2f~%.2f)\n", PROP_KIND_NAMES[static_cast<int>(prop.kind)],
                                    prop.position.z, box.min.x, box.max.x, box.min.y, box.max.y);
                    }
                }
                if (box.max.x > PROP_LANE_HALF_WIDTH && box.min.x < PROP_CAMERA_SIDE_FAR_X && lowEnough &&
                    box.max.y > PROP_CAMERA_SIDE_MAX_HEIGHT)
                {
                    if (cameraViolations++ < 3)
                    {
                        std::printf("    카메라 쪽 높이: %s z %.1f (x %.2f~%.2f, 높이 %.2f)\n", PROP_KIND_NAMES[static_cast<int>(prop.kind)],
                                    prop.position.z, box.min.x, box.max.x, box.max.y);
                    }
                }
                bool roadside = box.min.x < CANYON_HALF_WIDTH && box.max.x > -CANYON_HALF_WIDTH && lowEnough;
                if (roadside && NearObstacle(state, box.min.z, box.max.z))
                {
                    if (obstacleViolations++ < 3)
                    {
                        std::printf("    장애물 주변: %s z %.1f (z %.2f~%.2f)\n", PROP_KIND_NAMES[static_cast<int>(prop.kind)],
                                    prop.position.z, box.min.z, box.max.z);
                    }
                }
                if (!forkExempt && NearForkRange(state, box.min.z, box.max.z, JUNCTION_CORNER))
                {
                    if (forkPropViolations++ < 3)
                    {
                        std::printf("    갈림길 구조물: %s z %.1f (z %.2f~%.2f)\n", PROP_KIND_NAMES[static_cast<int>(prop.kind)],
                                    prop.position.z, box.min.z, box.max.z);
                    }
                }
                if (prop.kind == PropKind::CheckpointSign && NearForkSignRange(state, box.min.z, box.max.z, FORK_SIGN_AVOID_MARGIN))
                {
                    if (forkPropViolations++ < 3)
                    {
                        std::printf("    갈림길 표지판 겹침: %s z %.1f (z %.2f~%.2f)\n", PROP_KIND_NAMES[static_cast<int>(prop.kind)],
                                    prop.position.z, box.min.z, box.max.z);
                    }
                }
            }
            if ((prop.kind == PropKind::BurningBush || prop.kind == PropKind::BurningGiant) &&
                NearFork(state, prop.position.z, JUNCTION_CORNER))
            {
                if (forkPropViolations++ < 3)
                {
                    std::printf("    갈림길 구조물 불: %s z %.1f\n", PROP_KIND_NAMES[static_cast<int>(prop.kind)], prop.position.z);
                }
            }
        }

        // 한 화면 최대 상자 수: 추적점을 1m씩 옮기며 DrawProps가 그릴 상자를 센다(그리기 호출 예산 확인용).
        size_t worstBoxes = 0;
        float worstZ = 0.0f;
        for (float focusZ = 0.0f; focusZ <= state.stageLength; focusZ += 1.0f)
        {
            recordedBoxes.clear();
            for (int i = 0; i < propCount; ++i)
            {
                const Prop &prop = props[i];
                float halfLength = prop.size.z * 0.5f, ahead = prop.farReach ? FAR_AHEAD : NEAR_AHEAD;
                if (prop.position.z + halfLength < focusZ - NEAR_BEHIND || prop.position.z - halfLength > focusZ + ahead) { continue; }
                DrawProp(prop, 0.0f, 1.0f);
            }
            if (recordedBoxes.size() > worstBoxes)
            {
                worstBoxes = recordedBoxes.size();
                worstZ = focusZ;
            }
        }
        int cameraClips = 0, rockBlocks = 0;
        int sightBlocks = CountCameraProblems(state, cameraClips, rockBlocks);
        // 절벽 덩어리(기둥·굴 받침목·폭포 판·움푹 소품 등)도 길 안(|x| < PROP_LANE_HALF_WIDTH)과 갈림길 전후 10m 높이(6m)를 검사한다.
        std::vector<glm::mat4> wallRocks, wallTrees;
        SetWallTime(0.45f);
        CanyonWallBoxes(wallRocks, wallTrees);
        int forkHeightViolations = 0;
        recordedBoxes.clear();
        for (const glm::mat4 &model : wallRocks) { RecordModel(model); }
        for (const PropBox &box : recordedBoxes)
        {
            if (box.min.y < PROP_OVERHEAD_MIN_HEIGHT && box.min.x < PROP_LANE_HALF_WIDTH && box.max.x > -PROP_LANE_HALF_WIDTH)
            {
                if (laneViolations++ < 3)
                {
                    std::printf("    길 안: 절벽 덩어리 (x %.2f~%.2f, y %.2f~%.2f, z %.2f~%.2f)\n",
                                box.min.x, box.max.x, box.min.y, box.max.y, box.min.z, box.max.z);
                }
            }
            float midZ = 0.5f * (box.min.z + box.max.z);
            if (NearFork(state, midZ, FORK_SAFE_LENGTH - 0.1f) && box.max.y > 6.0f)
            {
                if (forkHeightViolations++ < 3)
                {
                    std::printf("    갈림길 높이: 절벽 덩어리 (x %.2f~%.2f, 높이 %.2f, z %.2f~%.2f)\n",
                                box.min.x, box.max.x, box.max.y, box.min.z, box.max.z);
                }
            }
        }
        recordedBoxes.clear();
        for (const glm::mat4 &model : wallTrees) { RecordModel(model); }
        for (const PropBox &box : recordedBoxes)
        {
            float midZ = 0.5f * (box.min.z + box.max.z);
            if (NearFork(state, midZ, FORK_SAFE_LENGTH - 0.1f) && box.max.y > 6.0f)
            {
                if (forkHeightViolations++ < 3)
                {
                    std::printf("    갈림길 높이: 절벽 나무 (x %.2f~%.2f, 높이 %.2f, z %.2f~%.2f)\n",
                                box.min.x, box.max.x, box.max.y, box.min.z, box.max.z);
                }
            }
        }
        int wallKinds[WALL_BLOCK_KIND_COUNT]{};
        CanyonWallKindCounts(wallKinds);
        recordBoxes = false;
        recordedBoxes.clear();

        int violations = laneViolations + cameraViolations + obstacleViolations + forkPropViolations + propOverflow + sightBlocks +
                         cameraClips + rockBlocks + forkHeightViolations;
        totalViolations += violations;
        std::printf("스테이지 %d %s: 구조물 %d개, 상자 %zu개, 한 화면 최대 %zu개(z %.0f), 벽 상자 %zu개(나무 %zu개), 벽 불 %zu → %zu곳(구조물 불 포함)\n",
                    stageIndex, STAGES[stageIndex].name, propCount, boxCount, worstBoxes, worstZ, wallRocks.size(), wallTrees.size(),
                    wallCandidates, spots.size());
        std::printf("  불 10m당: 장애물 직전 %.1f, 그 밖 %.1f, 장애물 직후(복귀 지점) %.1f\n", dangerFires * 10.0f / std::max(dangerLength, 1.0f),
                    otherFires * 10.0f / otherLength, calmFires * 10.0f / std::max(calmLength, 1.0f));
        std::printf("  절벽 종류: ");
        for (int k = 0; k < WALL_BLOCK_KIND_COUNT; ++k)
        {
            if (wallKinds[k] > 0)
            {
                std::printf("%s %d  ", WallBlockKindName(static_cast<WallBlockKind>(k)), wallKinds[k]);
            }
        }
        std::printf("\n  ");
        for (int k = 0; k < PROP_KIND_COUNT; ++k)
        {
            if (kindCount[k] > 0) { std::printf("%s %d  ", PROP_KIND_NAMES[k], kindCount[k]); }
        }
        std::printf("\n  위반: 길 안 %d, 카메라 쪽 높이 %d, 장애물 주변 %d, 갈림길 구조물 %d, 갈림길 높이 %d, 배열 넘침 %d, 카메라가 상자 속 %d, 시선 가림 %d(절벽 나무 포함)"
                    " (출구 예외 상자 %d, 참고: 절벽 덩어리가 시선을 가린 횟수 %d)\n",
                    laneViolations, cameraViolations, obstacleViolations, forkPropViolations, forkHeightViolations, propOverflow, cameraClips,
                    sightBlocks, exempt, rockBlocks);
    }
    std::printf(totalViolations == 0 ? "PROPTEST OK (0 violations)\n" : "PROPTEST FAILED (%d violations)\n", totalViolations);
    return totalViolations;
}
