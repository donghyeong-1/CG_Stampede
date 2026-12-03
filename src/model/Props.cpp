#include "model/Props.h"
#include "logic/Simulation.h"
#include "logic/Stage.h"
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
    CheckpointSign, ExitFlags, Plateau, Backdrop, EdgeStone, RockShelf, Arch, DryBush, Cactus, Bones, RockPile,
    FallenTree, Stump, BurningBush, BrokenFence, CartWreck, CharcoalPile, Reeds, Cattails, RiverRock, BridgeWreck,
    GrassTuft, Flowers, Fence, HayBale, Count
};
static constexpr int PROP_KIND_COUNT = static_cast<int>(PropKind::Count);
static const char *const PROP_KIND_NAMES[PROP_KIND_COUNT]{
    "체크포인트 푯말", "출구 깃발", "절벽 뒤 땅", "원경", "가장자리 돌", "바위 선반", "바위 아치", "마른 덤불", "선인장",
    "동물 뼈", "낙석 더미", "쓰러진 나무", "그루터기", "타는 덤불", "부서진 울타리", "수레 잔해", "숯 더미", "갈대", "부들",
    "강가 바위", "나무다리 잔해", "풀", "꽃", "울타리", "건초 더미"};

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
static constexpr float SIGN_YAW = -19.0f;        // 표지판이 카메라(+X 뒤쪽)를 향하도록 돌리는 각도.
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
    DrawTransparentQuad(corners, uvs, texture, glm::vec3(1.2f), 1.0f); // 판의 그늘진 면에서도 그림이 읽히게 조금 밝게.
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
    // 깃발은 건너편 절벽 쪽(-X)과 뒤쪽(-Z, 카메라 쪽) 사이로 날린다: 흔들려도 길 안(+X)으로 넘어오지 않고,
    // 앞쪽의 표지판 그림을 가리지 않는다.
    DrawFlag(pole * glm::translate(glm::mat4(1.0f), glm::vec3(0, flagY, 0)), 135.0f, raise, time, prop.index * 1.3f, cloth);

    // 표지판: 턱 위에 두 기둥으로 세우고 카메라 쪽으로 돌린다. 오른쪽부터 적용 — Y축 회전(R) → 턱 위 자리(T).
    glm::mat4 sign = glm::translate(glm::mat4(1.0f), prop.anchor) * glm::rotate(glm::mat4(1.0f), glm::radians(SIGN_YAW), AXIS_Y);
    for (float x : {-0.75f, 0.75f})
    {
        PropCube(sign, {x, 1.05f, 0.07f}, {0.12f, 2.1f, 0.12f}, woodDark);
    }
    // 판: UI의 나무판처럼 색이 조금씩 다른 널빤지 세 장. 그림은 판 앞(-Z)에 텍스처 사각형으로 붙인다.
    // 그림끼리는 겹치지 않게 둔다(반투명 목록은 가운데 거리로 정렬하므로 겹치면 순서가 바뀔 수 있다).
    const float boardY = 1.45f;
    const glm::vec3 planks[3]{{0.74f, 0.58f, 0.40f}, {0.69f, 0.53f, 0.36f}, {0.76f, 0.60f, 0.42f}};
    for (int i = 0; i < 3; ++i)
    {
        PropCube(sign, {0, boardY + 0.46f * static_cast<float>(i - 1), 0}, {2.0f, 0.44f, 0.08f}, planks[i]);
    }
    if (prop.picture >= 0)
    {
        PropPicture(sign, prop.icon >= 0 ? -0.3f : 0.0f, boardY - 0.05f, 1.22f, 1.22f, -0.05f, uiTextures[prop.picture]);
    }
    if (prop.icon >= 0)
    {
        PropPicture(sign, 0.66f, boardY + 0.32f, 0.56f, 0.56f, -0.05f, uiTextures[prop.icon]);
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

// 바위 아치: 건너편(-X) 절벽 턱에 선 바위 탑 → 길 위 12.3m 이상의 다리 세 덩어리 → 카메라 쪽 먼 곳(x ≥ 12.6) 기둥.
// 다리는 카메라 시야 위쪽 밖이라 플레이 중에는 거의 안 보이고, 절벽 앞으로 나온 바위 탑이 멀리서부터 보이는 랜드마크가 된다.
static void DrawArch(const Prop &prop)
{
    const glm::mat4 model = glm::translate(glm::mat4(1.0f), prop.position);
    const glm::vec3 &c = prop.color;
    PropCube(model, {-6.8f, 1.0f, 0}, {3.2f, 12.0f, 3.4f}, c);          // -X 탑(x -8.4 ~ -5.2, y -5 ~ 7).
    PropCube(model, {-6.8f, 2.6f, 0}, {3.3f, 0.35f, 3.5f}, c * 0.72f);  // 탑의 지층 줄 두 개.
    PropCube(model, {-6.8f, 5.3f, 0}, {3.3f, 0.3f, 3.5f}, c * 0.8f);
    PropCube(model, {-6.9f, 9.5f, 0}, {2.8f, 5.0f, 3.0f}, c * 0.95f);    // y 7 ~ 12.
    PropCube(model, {-7.0f, 13.6f, 0}, {2.5f, 3.2f, 2.7f}, c);
    PropCube(model, {-5.35f, 13.5f, 0}, {5.3f, 2.4f, 2.6f}, c * 1.03f);  // 다리: x -8 ~ -2.7, 아랫면 12.3.
    PropCube(model, {1.3f, 13.75f, 0}, {8.6f, 2.2f, 2.4f}, c * 0.97f);   // x -3 ~ 5.6, 아랫면 12.65.
    PropCube(model, {8.9f, 13.5f, 0}, {7.4f, 2.4f, 2.6f}, c);            // x 5.2 ~ 12.6, 아랫면 12.3.
    PropCube(model, {14.0f, 3.5f, 0}, {2.8f, 19.0f, 3.0f}, c * 0.92f);   // +X 기둥(x 12.6 ~ 15.4, 카메라가 갈 수 없는 곳).
}

// 쓰러진 나무: 건너편의 키 큰 죽은 나무와 카메라 쪽 먼 곳의 나무 사이에 걸친 통나무(아랫면 11.5m 이상).
static void DrawFallenTree(const Prop &prop)
{
    const glm::mat4 model = glm::translate(glm::mat4(1.0f), prop.position);
    const glm::vec3 charred(0.14f, 0.10f, 0.08f), bark(0.22f, 0.16f, 0.12f);
    PropCube(model, {-7.6f, 7.5f, 0}, {1.1f, 15.0f, 1.1f}, charred);                        // 건너편 나무 줄기.
    PropCube(PivotModel(model, {-7.6f, 9.0f, 0}, 35.0f, AXIS_Z), {0, 1.2f, 0}, {0.3f, 2.4f, 0.3f}, charred);
    PropCube(PivotModel(model, {-7.6f, 5.5f, 0.2f}, 50.0f, AXIS_X), {0, 1.0f, 0}, {0.26f, 2.0f, 0.26f}, charred);
    PropCube(model, {13.2f, 4.5f, 0}, {1.0f, 19.0f, 1.0f}, charred);                         // 카메라 쪽 먼 나무.
    // 걸친 통나무: 오른쪽부터 적용 — Z축으로 2.2도 기울이고(R) → 두 나무 사이 가운데로 옮긴다(T).
    glm::mat4 log = PivotModel(model, {2.7f, 12.4f, 0}, -2.2f, AXIS_Z);
    PropCube(log, {0, 0, 0}, {21.6f, 0.85f, 0.85f}, bark);
    PropCube(log, {-10.6f, 0.2f, 0}, {0.4f, 2.2f, 2.2f}, charred);  // 뿌리 쪽 둥치.
    PropCube(log, {-3.0f, 0.9f, 0}, {0.25f, 1.0f, 0.25f}, charred); // 위로 남은 가지 둘.
    PropCube(log, {4.0f, 0.8f, 0.1f}, {0.22f, 0.8f, 0.22f}, charred);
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
    case PropKind::Arch: DrawArch(prop); break;
    case PropKind::DryBush: DrawDryBush(prop, false); break;
    case PropKind::BurningBush: DrawDryBush(prop, true); break;
    case PropKind::Cactus: DrawCactus(prop); break;
    case PropKind::Bones: DrawBones(prop); break;
    case PropKind::RockPile: DrawRockPile(prop); break;
    case PropKind::FallenTree: DrawFallenTree(prop); break;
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
    default: return 1.0f;
    }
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

static void PlaceCheckpointSigns(const GameState &state)
{
    int count = std::min(static_cast<int>(state.obstacles.size()) + 1, MAX_SIGNS);
    for (int k = 0; k < count; ++k)
    {
        float z = CheckpointZ(state, k);
        Prop &prop = AddProp(PropKind::CheckpointSign, {SIGN_POLE_X, 0.0f, z + 0.6f}, k * 13 + 1);
        prop.index = k;
        prop.size = glm::vec3(1.0f, 1.0f, 4.0f);
        // 표지판 판은 깃대 1.7m 앞, 건너편 절벽 턱 위. 턱 위 나무와 겹치면 나무 앞쪽으로 비킨다.
        float signZ = z + 2.3f;
        WallShape shape = ShapeAt(signZ, 0);
        if (std::abs(shape.treeZ - signZ) < 0.8f) { signZ = shape.treeZ + 0.9f; }
        signZ = std::clamp(signZ, shape.z + 0.7f, shape.z + WALL_BLOCK_LENGTH - 0.7f); // 한 덩어리 위에만 서게.
        prop.anchor = glm::vec3(-(shape.inner + 0.65f), shape.height, signZ);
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
        flagRaise[k] = k == 0 ? 1.0f : 0.0f; // 시작 지점의 깃발은 처음부터 올라가 있다.
    }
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
        prop.color = nearColor * (0.92f + 0.16f * PropHash(seed + 110));
        prop.farReach = true;
    }
    for (float z = zFrom; z < zTo; z += 20.0f, ++seed) // 먼 겹: 사이사이로 하늘이 보이게 띄엄띄엄.
    {
        float h = PropHash(seed);
        Prop &prop = AddProp(PropKind::Backdrop, {-(34.0f + 6.0f * h), groundTop, z + 6.0f * PropHash(seed + 50)}, seed);
        prop.size = glm::vec3(6.0f + 4.0f * PropHash(seed + 70), farHeight * (0.6f + 0.8f * PropHash(seed + 90)), 9.0f + 5.0f * h);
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
            float side = sideIndex == 0 ? -1.0f : 1.0f;
            int seed = index * 40 + sideIndex * 17 + 1000;

            // S6 가장자리: 절벽과 바닥이 만나는 직선을 돌·흙더미로 가린다. 장애물 근처는 비운다.
            int stoneCount = theme == PropTheme::Training ? 1 : 2;
            for (int i = 0; i < stoneCount; ++i)
            {
                float z = shape.z + 1.25f + 2.5f * static_cast<float>(i) + (PropHash(seed + i) - 0.5f) * 1.2f;
                float scale = 0.35f + 0.35f * PropHash(seed + i + 5);
                if (NearObstacle(state, z - 1.5f, z + 1.5f)) { continue; }
                glm::vec3 color = theme == PropTheme::Forest ? glm::vec3(0.24f, 0.2f, 0.17f) : rockColor * (0.8f + 0.2f * PropHash(seed + i + 9));
                AddFootProp(PropKind::EdgeStone, side, shape, z, seed + i, scale, color);
            }

            // 길가 자리 하나.
            float footZ = shape.z + 2.5f + (PropHash(seed + 20) - 0.5f) * 1.6f;
            float roll = PropHash(seed + 21);
            PropKind foot = PropKind::Count;
            bool danger = BeforeObstacle(state, footZ, 14.0f);
            bool meadow = theme == PropTheme::River && footZ > state.stageLength - 25.0f;
            switch (theme)
            {
            case PropTheme::Canyon:
                if (danger && roll < 0.35f) { foot = PropKind::BurningBush; }
                else if (roll < 0.25f) { foot = PropKind::DryBush; }
                else if (roll < 0.4f) { foot = PropKind::Bones; }
                else if (roll < 0.6f) { foot = PropKind::RockPile; }
                break;
            case PropTheme::Forest:
                if (danger && roll < 0.5f) { foot = PropKind::BurningBush; }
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
            if (foot != PropKind::Count && !NearObstacle(state, footZ - 1.8f, footZ + 1.8f))
            {
                // 체크포인트 깃대(건너편 길가) 바로 옆은 비운다.
                bool nearSign = false;
                for (int k = 0; k <= static_cast<int>(state.obstacles.size()) && sideIndex == 0; ++k)
                {
                    if (std::abs(CheckpointZ(state, k) + 0.6f - footZ) < 2.0f) { nearSign = true; }
                }
                float scale = foot == PropKind::Fence || foot == PropKind::BrokenFence ? 1.0f : 0.85f + 0.35f * PropHash(seed + 22);
                if (!nearSign) { AddFootProp(foot, side, shape, footZ, seed + 23, scale, rockColor * (0.85f + 0.15f * PropHash(seed + 24))); }
                if (meadow || (theme == PropTheme::River && foot == PropKind::Reeds)) // 물가·초원은 한 포기 더.
                {
                    float z2 = footZ + 1.4f;
                    if (!NearObstacle(state, z2 - 1.0f, z2 + 1.0f))
                    {
                        AddFootProp(meadow ? PropKind::GrassTuft : PropKind::Cattails, side, shape, z2, seed + 25, 0.9f, rockColor);
                    }
                }
            }

            // 턱 위 자리 하나(협곡 나무와 겹치지 않게).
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
            if (ledge != PropKind::Count) { AddLedgeProp(ledge, side, shape, ledgeZ, seed + 33, 0.9f + 0.3f * PropHash(seed + 34)); }

            // 건너편 큰 구조물: 협곡은 위층 꼭대기의 바위 선반, 숲은 둔덕 위 수레 잔해.
            if (sideIndex == 0 && theme == PropTheme::Canyon && index % 4 == 1)
            {
                Prop &shelf = AddProp(PropKind::RockShelf, {-(shape.inner + 0.1f), shape.height + shape.upper - 0.35f, shape.z + 2.5f}, seed + 40);
                shelf.color = rockColor;
                shelf.size = glm::vec3(1.0f, 1.0f, 3.0f);
            }
            if (sideIndex == 0 && theme == PropTheme::Forest && PropHash(seed + 41) < 0.16f)
            {
                Prop &cart = AddProp(PropKind::CartWreck, {-(shape.inner + 2.8f), shape.height + shape.upper, shape.z + 2.5f}, seed + 42);
                cart.yaw = PropHash(seed + 43) * 360.0f;
                cart.size = glm::vec3(1.0f, 1.0f, 3.0f);
            }
        }
    }
}

// 길 위를 가로지르는 구조물(바위 아치·쓰러진 나무)과 강마다의 나무다리 잔해.
static void PlaceLandmarks(const GameState &state)
{
    // 두 장애물 사이 가운데(구간의 한가운데)에 놓는다. 장애물 i-1과 i 사이.
    auto midSegment = [&state](size_t i) {
        return (state.obstacles[i - 1].position.z + state.obstacles[i].position.z) * 0.5f;
    };
    if (theme == PropTheme::Canyon && state.obstacles.size() >= 4)
    {
        for (size_t i : {size_t(1), size_t(3)})
        {
            Prop &arch = AddProp(PropKind::Arch, {0.0f, 0.0f, midSegment(i)}, static_cast<int>(i));
            arch.color = rockColor * 1.02f;
            arch.size = glm::vec3(1.0f, 1.0f, 3.5f);
            arch.farReach = true;
        }
    }
    if (theme == PropTheme::Forest && state.obstacles.size() >= 6)
    {
        for (size_t i : {size_t(2), size_t(5)})
        {
            Prop &tree = AddProp(PropKind::FallenTree, {0.0f, 0.0f, midSegment(i)}, static_cast<int>(i));
            tree.size = glm::vec3(1.0f, 1.0f, 3.0f);
            tree.farReach = true;
        }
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
                WallShape shape = ShapeAt(z, sideIndex);
                Prop &bridge = AddProp(PropKind::BridgeWreck, {side * (shape.inner + 0.25f), 0.0f, z}, static_cast<int>(z * 10.0f));
                bridge.side = side;
                bridge.ledge = shape.height;
                bridge.size = glm::vec3(1.0f, 1.0f, 2.4f);
            }
        }
    }
}

// 구간의 강약(3.5): 장애물 직전 12m는 벽 나무가 거의 다 타고, 장애물 직후 8m(복귀 지점과 푯말)는 드물게 탄다.
// 출구 앞 12m는 풀리고, 강기슭은 마지막 장애물을 지나면 불이 없다(새벽빛).
static void SetupWallFire(const GameState &state)
{
    WallFireZone zones[32];
    int count = 0;
    auto add = [&zones, &count](float zStart, float zEnd, float keep) {
        if (count < 32) { zones[count++] = {zStart, zEnd, keep}; }
    };
    if (theme == PropTheme::River && !state.obstacles.empty())
    {
        const Obstacle &last = state.obstacles.back();
        add(last.position.z + last.halfSize.z, 1e6f, 0.0f);
    }
    for (const Obstacle &obstacle : state.obstacles)
    {
        add(obstacle.position.z + obstacle.halfSize.z, obstacle.position.z + obstacle.halfSize.z + 8.0f, 0.12f);
    }
    for (const Obstacle &obstacle : state.obstacles)
    {
        add(obstacle.position.z - obstacle.halfSize.z - 12.0f, obstacle.position.z + obstacle.halfSize.z, 1.0f);
    }
    add(state.stageLength - 12.0f, 1e6f, 0.25f);
    SetWallFireZones(zones, count, theme == PropTheme::Training ? 0.35f : 0.62f);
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

    SetupWallFire(state);
    if (state.stageIndex != TUTORIAL_STAGE) { PlaceCheckpointSigns(state); } // 훈련장은 토끼와 안내 패널이 대신한다.
    Prop &exit = AddProp(PropKind::ExitFlags, {0.0f, 0.0f, state.stageLength}, 7);
    exit.size = glm::vec3(1.0f, 1.0f, 2.0f);
    PlaceBackdrop(state);
    PlaceWallProps(state);
    PlaceLandmarks(state);
}

void DrawProps(const GameState &state, float time)
{
    // 체크포인트 깃발: 그 지점을 지났으면(player.checkpoint ≥ 번호) 꼭대기로, 아니면 아래로. 지수 보간으로 다가간다.
    float dt = lastDrawTime < 0.0f ? 0.0f : std::clamp(time - lastDrawTime, 0.0f, 0.1f);
    lastDrawTime = time;
    float blend = 1.0f - std::exp(-3.0f * dt);
    for (int k = 0; k < MAX_SIGNS; ++k)
    {
        float target = state.player.checkpoint >= k ? 1.0f : 0.0f;
        flagRaise[k] += (target - flagRaise[k]) * blend;
    }

    // 보이는 구간만 그린다: 추적점 뒤 12m(카메라가 9m 뒤에 있다) ~ 앞 50m(작은 구조물) / 90m(아치·원경).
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

void AppendPropFireSpots(const GameState &state, std::vector<FireSpot> &spots)
{
    (void)state;
    // 벽 나무의 불(절벽 쪽, |x| > 협곡 반폭) 가운데 구간의 강약 표가 끈 것을 뺀다. 그리기(DrawCanyonWalls)도 같은 표를 쓴다.
    spots.erase(std::remove_if(spots.begin(), spots.end(),
                               [](const FireSpot &spot) {
                                   return std::abs(spot.position.x) > CANYON_HALF_WIDTH && !WallFireKept(spot.position);
                               }),
                spots.end());
    for (int i = 0; i < propCount; ++i)
    {
        const Prop &prop = props[i];
        if (prop.kind != PropKind::BurningBush) { continue; }
        FireSpot spot;
        spot.position = prop.position + glm::vec3(0.0f, 0.35f * prop.scale, 0.0f);
        spot.scale = 0.55f * prop.scale;
        spots.push_back(spot);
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
static int CountCameraProblems(const GameState &state, int &clipCount)
{
    std::vector<PropBox> boxes;
    std::vector<int> owners; // 상자마다 그 구조물 번호(위반을 출력할 때).
    for (int i = 0; i < propCount; ++i)
    {
        if (props[i].kind == PropKind::ExitFlags) { continue; } // 출구를 지나면 판이 끝난다.
        recordedBoxes.clear();
        for (float raise : {0.0f, 1.0f}) { DrawProp(props[i], 0.0f, raise); }
        boxes.insert(boxes.end(), recordedBoxes.begin(), recordedBoxes.end());
        owners.insert(owners.end(), recordedBoxes.size(), i);
    }
    int blocked = 0;
    clipCount = 0;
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
                    bool clip = glm::all(glm::greaterThan(eye, box.min - glm::vec3(0.3f))) &&
                                glm::all(glm::lessThan(eye, box.max + glm::vec3(0.3f)));
                    bool hit = SegmentHitsBox(eye, player, box);
                    if (clip) { ++clipCount; }
                    if (hit) { ++blocked; }
                    if ((clip || hit) && clipCount + blocked <= 3)
                    {
                        const Prop &prop = props[owners[b]];
                        std::printf("    %s: %s z %.1f (플레이어 x %.1f z %.1f, 상자 x %.2f~%.2f y %.2f~%.2f z %.2f~%.2f)\n",
                                    clip ? "카메라가 상자 속" : "시선 가림", PROP_KIND_NAMES[static_cast<int>(prop.kind)], prop.position.z, x, z,
                                    box.min.x, box.max.x, box.min.y, box.max.y, box.min.z, box.max.z);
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
        // BuildStageWorld와 같은 순서: 벽 불 위치(덩어리 모양 기억) → 구조물 배치 → 불 위치 더하기·거르기.
        std::vector<FireSpot> spots = CanyonFireSpots(CANYON_HALF_WIDTH, WALL_Z_START_FOR_TEST, state.stageLength + 40.0f, style);
        size_t wallCandidates = spots.size();
        BuildProps(state);
        AppendPropFireSpots(state, spots);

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
        std::printf("  불 10m당: 장애물 직전 %.1f, 그 밖 %.1f, 장애물 직후(복귀 지점) %.1f\n", dangerFires * 10.0f / std::max(dangerLength, 1.0f),
                    otherFires * 10.0f / otherLength, calmFires * 10.0f / std::max(calmLength, 1.0f));

        int kindCount[PROP_KIND_COUNT]{};
        int laneViolations = 0, cameraViolations = 0, obstacleViolations = 0, exempt = 0;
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
        int cameraClips = 0;
        int sightBlocks = CountCameraProblems(state, cameraClips);
        recordBoxes = false;
        recordedBoxes.clear();

        int violations = laneViolations + cameraViolations + obstacleViolations + propOverflow + sightBlocks + cameraClips;
        totalViolations += violations;
        std::printf("스테이지 %d %s: 구조물 %d개, 상자 %zu개, 한 화면 최대 %zu개(z %.0f), 벽 불 %zu → %zu곳(구조물 불 포함)\n",
                    stageIndex, STAGES[stageIndex].name, propCount, boxCount, worstBoxes, worstZ, wallCandidates, spots.size());
        std::printf("  ");
        for (int k = 0; k < PROP_KIND_COUNT; ++k)
        {
            if (kindCount[k] > 0) { std::printf("%s %d  ", PROP_KIND_NAMES[k], kindCount[k]); }
        }
        std::printf("\n  위반: 길 안 %d, 카메라 쪽 높이 %d, 장애물 주변 %d, 배열 넘침 %d, 카메라가 상자 속 %d, 시선 가림 %d (출구 예외 상자 %d)\n",
                    laneViolations, cameraViolations, obstacleViolations, propOverflow, cameraClips, sightBlocks, exempt);
    }
    std::printf(totalViolations == 0 ? "PROPTEST OK (0 violations)\n" : "PROPTEST FAILED (%d violations)\n", totalViolations);
    return totalViolations;
}
