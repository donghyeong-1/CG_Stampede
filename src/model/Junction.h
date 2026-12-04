// 갈림길(T자)의 모양: 구간 끝에서 정면을 막는 높은 절벽, 가운데 쐐기 바위, 양옆으로 열린 길, 모퉁이를 메우는 낮은 바위,
// 갈림길 앞 표지판 두 장, 고르지 않은 쪽 길 끝의 낙석 더미와 안개(plan_v3.md 3.3).
// 모두 앞 구간(갈림길로 들어오는 구간)의 규칙 좌표로 만들고, 그릴 때는 그 구간의 구간 행렬을 부모로 쓴다(호출하는 쪽이 SetWorldBase).
// 갈림길 지점 zJ = legs[leg].zStart를 가운데로, 가운데 네모 |x|, |z - zJ| ≤ JUNCTION_HALF가 두 길이 만나는 바닥이다.
#pragma once
#include "core/GameState.h"
#include "model/Models.h"

constexpr float JUNCTION_HALF = CANYON_HALF_WIDTH + 0.7f; // 갈림길 가운데 네모의 반폭(= 바닥 반폭).
constexpr float JUNCTION_CORNER = 13.5f; // 안쪽 모퉁이 바위가 덮는 거리(갈림길 가운데에서). 두 구간의 절벽이 겹쳐 지워지는 자리를 메운다.
constexpr float JUNCTION_LOW_HEIGHT = 4.0f; // 카메라가 꺾으며 지나가는 정면 앞턱의 최대 높이(카메라 눈높이 약 9.3m 아래). 모퉁이는 1.9~3.2m.
// 옛 길가 표지판 자리(갈림길 이만큼 앞). 표지판은 이제 갈림길 정면 앞턱에 걸지만(V5), 구조물(Props.cpp)은 이 자리를 계속 비워 둔다.
constexpr float FORK_SIGN_DISTANCE = 20.0f;
// 갈림길 양쪽 길(아직 고르지 않았거나 고르지 않은 쪽)을 실제 구간과 같은 모습(바닥·절벽)으로 미리 그리는 길이(m).
// 넘는 순간 고른 쪽이 그대로 이어지도록 낙석 더미로 막지 않고, 끝만 흙먼지 안개로 가린다(Config.h의 BRANCH_PREVIEW_LENGTH 대신).
constexpr float BRANCH_VIEW_LENGTH = 35.0f;

// 갈림길 leg(1 이상, legs[leg].zStart 지점)의 바위들: 정면 절벽, 쐐기 바위, 안쪽 모퉁이 두 곳.
void DrawJunction(const GameState &state, int leg);
// 갈림길 정면 앞턱(다가오는 쪽을 보는 벽)에 건 표지판 두 장: 쐐기 바위의 왼쪽(+X) = 왼쪽 길, 오른쪽(-X) = 오른쪽 길.
// 험한 쪽은 위험 판(들소) + 아기 얼굴 판, 쉬운 쪽은 안전 판. 험한 쪽이 없는 갈림길은 첫 장애물에 맞는 동물 그림과 화살표.
// sink: 꺾은 뒤 지나온 구간과 함께 가라앉히는 깊이(m, 0이면 제자리).
void DrawForkSigns(const GameState &state, int leg, float sink);
// 검증(--tracktest)용: 갈림길 leg 표지판 두 장의 가운데(앞 구간의 규칙 좌표). [0] = 왼쪽 길(+X) 판, [1] = 오른쪽 길(-X) 판.
void ForkSignCenters(const GameState &state, int leg, glm::vec3 centers[2]);
// 고르지 않은 쪽(또는 아직 고르지 않은) 길의 미리 보기 끝(갈림길에서 BRANCH_VIEW_LENGTH)을 가리는 흙먼지 안개.
// 부모는 그 미리 보기 길의 행렬(BranchMatrix)이고 좌표는 그 구간의 규칙 좌표다.
void DrawBranchBlock(const GameState &state, int leg);

// 갈림길 leg에서 왼쪽 길·오른쪽 길의 첫 장애물 종류(규칙 쪽 NextForkObstacle). 다음 갈림길이 아니거나 없으면 false.
bool ForkFirstObstacles(const GameState &state, int leg, ObstacleType &left, ObstacleType &right);

// 갈림길마다 양쪽 절벽을 비울 자리(zJ ± JUNCTION_HALF). 스테이지를 만들 때 SetWallGaps에 넘긴다. 채운 개수를 돌려준다.
int JunctionWallGaps(const GameState &state, WallGap *gaps, int maxCount);

// 검증(--tracktest)용: 갈림길 leg의 바위 상자(정면 절벽·쐐기·모퉁이)를 그리지 않고 모델 행렬(앞 구간의 규칙 좌표, 단위 육면체
// 기준)로 돌려준다.
void JunctionBoxes(const GameState &state, int leg, std::vector<glm::mat4> &boxes);
