// 기본 도형(상자) 조합 모델: 원숭이·가젤·들소·코끼리·하마·장애물 4종·협곡과 달리기 모션.
// 실습19의 TankModel() → MiddleModel() → …처럼 부모 행렬을 돌려주는 함수를 이어 붙이고,
// 실습23 DrawRobot처럼 다리는 T(pivot) * R(angle) 뒤에 DrawCube로 그린다.
#pragma once
#include "core/GameState.h"
#include "render/Renderer.h"

// hovered: 마우스 조준 강조. boosted: 능력(도약·돌진·물 뿌리기·가속) 사용 중.
// 코끼리는 animal.abilityPose(0~1)만큼 코를 들고, 하마는 그만큼 입을 벌린다.
void DrawAnimal(const Animal &animal, bool hovered, bool boosted);
// 코끼리 코끝의 월드 위치. direction에는 코끝이 가리키는 방향(정규화)을 돌려준다. 물 조각을 여기서 뿜는다.
glm::vec3 ElephantTrunkTip(const Animal &animal, glm::vec3 &direction);
// 원숭이 표정: 보통(눈 + 웃는 입, 가끔 깜빡임), 피해 연출 중(눈을 질끈), 묘기 중(활짝 웃음),
// 걱정(처진 눈썹 + 꼭 다문 입. 타이틀에서 우는 아기를 달랠 때).
enum class MonkeyFace { Normal, Hurt, Joy, Worried };
// position은 앉은 자리(동물 등 위). jumping이면 두 팔을 들고 다리를 벌리며 꼬리를 뒤로 뻗는다.
// 탑승 중에는 두 손으로 동물 등을 붙잡고 달리는 박자에 맞춰 들썩인다.
void DrawMonkey(const glm::vec3 &position, float time, bool jumping, MonkeyFace face = MonkeyFace::Normal);
// 타이틀 장면의 원숭이(V6). comfort면 달래는 모습(앞으로 기울여 내려다보며 왼팔로 아기 머리를 천천히 쓰다듬고 걱정 표정),
// 아니면 아기를 모두 구한 행복한 모습(활짝 웃으며 두 팔을 번쩍 들고 통통 뛴다). 앞(+Z)이 달랠 아기 쪽이다.
void DrawMonkeyTitle(const glm::vec3 &position, float time, bool comfort);
// 훈련장 안내자 원숭이(V6, 토끼로 플레이할 때): 탄 자세에서 앞으로 더 기울이고, pointing(0~1)만큼 오른팔을 들어 앞을 가리킨다.
// hopping이면 옮겨 타며 뛰는 중(두 팔을 들고 다리를 벌린다).
void DrawMonkeyGuide(const glm::vec3 &position, float time, float pointing, bool hopping);
// 바위 장벽. 부서진 뒤에는 time 기준으로 파편이 튀고 사라진다.
void DrawRockWall(const Obstacle &obstacle, float time);
// 균열: 바닥이 끊긴 자리의 절벽 면과 아래쪽 불빛.
void DrawCrackPit(const Obstacle &obstacle, float halfWidth);
// 불붙은 통나무(조향으로 피하는 장애물). time으로 숯불이 일렁인다.
void DrawBurningLog(const Hazard &hazard, float time);
// 불길 장벽: 숯·통나무 더미(불투명) + 스스로 빛나는 반투명 불길 판 여러 겹(DrawTransparentCube로 목록에 넣는다).
// time(실행 시간)으로 일렁이고, 꺼지면(consumed) stateTime - breakTime이 FIRE_FADE_TIME에 이를 때까지 옅어지며 낮아진다.
void DrawFireWall(const Obstacle &obstacle, float time, float stateTime);
// 강: 바닥보다 RIVER_BED_DEPTH 낮은 강바닥, 양쪽 기슭 턱, 흐르는 반투명 물 평면(DrawTransparentQuad). z 반길이는 RIVER_HALF_LENGTH.
void DrawRiver(const Obstacle &obstacle, float halfWidth, float time);
// 출구 문: 길을 가로질러 선 통나무 기둥 두 개 + 가로대 + 매달린 나무 표지판(깃발 그림) + 결승선.
// 기둥은 x = ±(halfWidth + 0.3), 가로대 윗면 6.3m, 표지판은 4.1~5.1m. 펄럭이는 깃발·삼각기는 Props.cpp(DrawProps)가 그린다.
void DrawExitMarker(float z, float halfWidth);

// 협곡 양옆의 모양. Canyon: 바위 절벽 + 턱 위의 그을린 나무(스테이지 1). Forest: 낮은 둔덕 위에 불탄 나무가 촘촘히 줄지어 선 숲.
enum class WallStyle { Canyon, Forest };

// 절벽 덩어리 종류(plan_v3.md 4장). 덩어리 번호(index)와 구역 주제(WallTheme), 구간의 강약(WallReliefZone)으로 정한다.
enum class WallBlockKind
{
    Basic,     // 기본: 두 층 절벽.
    Stepped,   // 계단: 세 층으로 물러나는 단.
    Pillar,    // 기둥: 절벽에서 조금 떨어져 선 바위 기둥(건너편에만).
    Alcove,    // 움푹: 안으로 파인 자리와 그 안의 작은 것(덤불·그루터기·뼈).
    Collapsed, // 무너짐: 비탈진 돌무더기로 된 낮은 벽.
    Cave,      // 굴: 어두운 입구와 그 앞의 받침목(숲, 강기슭. 건너편에만).
    Waterfall, // 폭포·물길: 벽을 타고 내리는 반투명 물(강기슭. 건너편에만).
    Narrow,    // 좁은 목: 양쪽 벽이 길 가장자리까지 다가오고 높아짐(길 폭은 그대로).
    Count
};
constexpr int WALL_BLOCK_KIND_COUNT = static_cast<int>(WallBlockKind::Count);

// 구간별 절벽 주제: zStart ~ zEnd 구역의 덩어리 종류 가중치, 높이 배율, 색 밝기 치우침을 정한다.
// weights[k]는 WallBlockKind k의 상대 가중치(합이 0이면 기본만). 구역 경계는 스테이지 4등분이나 실제 구간(legs)으로 넘긴다.
struct WallTheme
{
    float zStart = 0.0f;
    float zEnd = 0.0f;
    float heightScale = 1.0f; // 아래층 높이 배율.
    float upperScale = 1.0f;  // 위층 높이 배율.
    float shadeBias = 1.0f;   // 벽 색 밝기 배율(wallColor에서 크게 벗어나지 않게 0.88~1.12 범위).
    float weights[WALL_BLOCK_KIND_COUNT]{};
};

// 장애물 앞뒤의 절벽 강약 구역: 직전은 좁은 목(Narrow), 직후 복귀 지점은 무너짐(Collapsed).
// avoidFeature가 true면 장애물 자리 ±2m 안에서 기둥·굴·폭포 같은 눈에 띄는 큰 모양을 피해 단순한 벽만 둔다.
// maxHeight > 0이면 갈림길 전후처럼 양쪽 절벽과 나무 모두 그 높이(m) 이하로 낮춘다.
struct WallReliefZone
{
    float zStart = 0.0f;
    float zEnd = 0.0f;
    WallBlockKind forcedKind = WallBlockKind::Basic; // Basic이면 강제하지 않고 avoidFeature·maxHeight만 적용.
    bool avoidFeature = false;
    float maxHeight = 0.0f;
};

// zStart~zEnd가 스테이지 전체 범위(덩어리 모양의 기준)이고, 그중 visibleStart~visibleEnd에 걸친 덩어리만 그린다.
void DrawCanyonWalls(float halfWidth, float zStart, float zEnd, const glm::vec3 &wallColor, WallStyle style, float visibleStart,
                     float visibleEnd);
// 그을린 나무 한 그루(밑동 위치·높이·불붙음 여부·가지 무늬 번호). 절벽과 숲 갈림길 정면 절벽이 같은 모델을 쓴다.
void DrawBurntTree(const glm::vec3 &base, float height, bool burning, int seed);

// 구역별 절벽 주제를 정한다(SetWallFireZones와 같은 방식). count == 0이면 스테이지 길이를 4등분한 기본 주제를 쓴다.
void SetWallThemes(const WallTheme *themes, int count);
// 장애물 앞뒤 강약(좁은 목·무너짐)과 장애물 주변 큰 모양 회피 구역을 정한다.
void SetWallReliefZones(const WallReliefZone *zones, int count);
// 폭포 물줄기처럼 시간에 따라 움직이는 절벽 요소의 시각(초)을 넘긴다.
void SetWallTime(float time);

// 절벽 턱 위의 불타는 나무 위치. DrawCanyonWalls가 그리는 그을린 나무와 같은 자리이며, 불꽃 조각을 여기서 낸다.
struct FireSpot
{
    glm::vec3 position{0}; // 불꽃이 시작되는 높이(나무 중간).
    float scale = 1.0f;
};
// 돌려주는 자리는 덩어리 모양으로 정해진 "불붙을 수 있는" 나무 전부다. 구간의 강약(WallFireKept)은 Props.cpp의
// AppendPropFireSpots가 이어서 걸러 낸다. 이 함수는 받은 인자를 기억해 두고 CanyonWallBlockShape가 같은 모양을 돌려준다.
std::vector<FireSpot> CanyonFireSpots(float halfWidth, float zStart, float zEnd, WallStyle style);

// 절벽 덩어리 한 개의 모양(구조물을 절벽 앞·턱 위에 얹을 때 쓴다). 마지막 CanyonFireSpots 호출의 인자 기준.
struct WallShape
{
    float inner;  // 안쪽 면의 |x|.
    float height; // 아래층(턱) 높이.
    float upper;  // 위층 높이(턱 위로 더 솟은 부분. 위층 안쪽 면은 |x| = inner + 1.2).
    float z;      // 덩어리가 시작하는 z(길이 WALL_BLOCK_LENGTH).
    float treeZ;  // 협곡 턱 위 나무의 z(없으면 -1000).
};
constexpr float WALL_BLOCK_LENGTH = 5.0f;
int CanyonWallBlockCount();                                   // 스테이지 전체 덩어리 수(한쪽).
WallShape CanyonWallBlockShape(int index, int sideIndex);     // sideIndex 0 = -X(건너편), 1 = +X(카메라 쪽).
WallBlockKind CanyonWallBlockKind(int index, int sideIndex);  // 덩어리 (index, sideIndex)의 종류.
// 검증(--proptest)용: 마지막 CanyonFireSpots 호출 기준, 스테이지 전체 덩어리(빈 자리 제외)의 종류별 개수를 센다.
void CanyonWallKindCounts(int counts[WALL_BLOCK_KIND_COUNT]);
const char *WallBlockKindName(WallBlockKind kind);
// 검증(--proptest)용: 스테이지 전체의 절벽 덩어리(rocks)와 나무(trees) 상자를 그리지 않고 모델 행렬(단위 육면체 기준)로
// 돌려준다. OpenGL을 부르지 않는다. 마지막 CanyonFireSpots 호출의 인자 기준.
void CanyonWallBoxes(std::vector<glm::mat4> &rocks, std::vector<glm::mat4> &trees);

// 구간의 강약(plan_visual.md 3.5): z 구간마다 벽 나무의 불을 남길 비율(keep, 0~1)을 정한다. 앞의 구간이 먼저 맞는다.
// 어느 구간에도 들지 않으면 defaultKeep. Props.cpp의 BuildProps가 스테이지마다 채운다(장애물 직전 촘촘, 직후 드묾).
struct WallFireZone
{
    float zStart, zEnd, keep;
};
void SetWallFireZones(const WallFireZone *zones, int count, float defaultKeep);

// 절벽을 세우지 않는 자리(갈림길에서 옆으로 길이 열리는 곳). side: -1 = -X 쪽, +1 = +X 쪽.
// 여기 걸친 덩어리는 그리지 않고, 나무·불도 세우지 않는다. 스테이지를 만들 때 한 번 정한다.
struct WallGap
{
    int side;
    float zStart, zEnd;
};
void SetWallGaps(const WallGap *gaps, int count);
bool WallGapAt(float side, float blockZ); // blockZ에서 시작하는 덩어리(길이 WALL_BLOCK_LENGTH)가 빈 자리에 걸치는가.
// 밑동 위치(base)의 나무가 구간의 강약 표에 따라 불을 유지하는가. 나무마다 고정된 난수(x 쪽, z)로 정하므로 매번 같다.
bool WallFireKept(const glm::vec3 &base);

constexpr float FIRE_FADE_TIME = 0.6f;  // 불길이 꺼질 때 다 사라지기까지(초).
constexpr float RIVER_BED_DEPTH = 0.8f; // 강바닥이 바닥보다 낮은 정도(m).
constexpr float WATER_LEVEL = 0.1f;     // 물 평면 높이(m). 헤엄치는 하마(yOffset = -SWIM_DEPTH)의 몸이 반쯤 잠긴다.
