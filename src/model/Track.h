// 꺾이는 길: 규칙(src/logic)은 "달린 거리 z, 좌우 x"의 곧은 길만 다루고, 화면이 구간마다 구간 행렬을 부모로 곱해 길을 꺾는다.
// 구간 k의 행렬은 앞 구간의 행렬에 "갈림길 지점을 중심으로 y축 ±90° 회전"을 곱한 것이다(실습14 Around의 T(p)·R·T(-p),
// 실습19 탱크의 몸체 → 포탑 → 포신처럼 부모 행렬을 이어 붙이는 계층 변환). 구간 안의 물체는 규칙 좌표 그대로 그리면 된다.
// OpenGL을 부르지 않는다(검증에서도 쓴다).
#pragma once
#include "core/GameState.h"

// 달린 거리 z가 속한 구간 번호(0 ~ legCount - 1). 범위 밖이면 가까운 끝 구간.
int LegOf(const GameState &state, float z);

// 구간 leg의 구간 행렬: 규칙 좌표(x, y, z) → 월드 좌표. 첫 구간은 단위행렬. 아직 정해지지 않은 갈림길(turn = 0)은 곧게 본다.
glm::mat4 LegMatrix(const GameState &state, int leg);

// 규칙 좌표의 점을 월드 좌표로 옮긴다(그 점의 z가 속한 구간의 행렬을 쓴다).
glm::vec3 TrackToWorld(const GameState &state, const glm::vec3 &trackPosition);

// 구간 leg의 진행 방향(월드 좌표의 단위 벡터). 첫 구간은 (0, 0, 1).
glm::vec3 LegForward(const GameState &state, int leg);

// 구간 leg까지의 갈림길이 모두 정해졌는가(첫 구간은 늘 true). 규칙이 갈림길에 닿는 순간 turn을 정한다.
bool LegDecided(const GameState &state, int leg);

// 갈림길 행렬: 구간 leg(1 이상)로 들어올 때 turn(-1 왼쪽, +1 오른쪽) 쪽으로 꺾었다고 친 구간 행렬.
// = LegMatrix(leg - 1) · T(p) · R_y(-90° × turn) · T(-p), p = (0, 0, legs[leg].zStart).
// 고르지 않은 쪽 길의 미리 보기와, 아직 정해지지 않은 갈림길의 양쪽 길을 그릴 때 쓴다.
glm::mat4 BranchMatrix(const GameState &state, int leg, int turn);

// 점 하나를 그릴 구간 행렬. 그 점의 구간이 정해졌으면 LegMatrix, 아직이면 점이 있는 쪽(x ≥ 0 왼쪽, x < 0 오른쪽)
// 길로 꺾는다고 친다(갈림길에 먼저 닿은 동물이 갈라진 길 한쪽으로 들어가 보이게).
glm::mat4 PointLegMatrix(const GameState &state, const glm::vec3 &trackPosition);

// 행렬이 +Z를 돌린 방향각(라디안, y축 회전. 0 = +Z, 오른쪽으로 꺾으면 -π/2).
float MatrixYaw(const glm::mat4 &matrix);

// ── 꺾는 연출(그리기 전용, 규칙 좌표는 그대로) ──
// 동물의 구간이 바뀐 순간 그 자리의 구간 행렬이 바뀌어 동물이 90° 돌고 옆으로 옮겨 보인다. 바뀐 순간의 옛 월드 자리·방향을
// 기억했다가 TURN_BLEND_TIME 동안 새 자리·방향으로 부드럽게 옮겨 간다(호를 그리며 도는 것처럼 보인다).
// 매 프레임 그리기 전에 한 번 부른다. 순간 이동(복귀·재시작, 한 프레임에 z가 2m 넘게 바뀜)은 옮겨 가지 않는다.
void UpdateTurnBlend(const GameState &state, float dt);
void ResetTurnBlend();
// 동물을 그리는 부모 행렬(구간 행렬 + 꺾는 연출). 피킹도 이 행렬의 역행렬로 레이를 옮긴다.
glm::mat4 AnimalDrawBase(const GameState &state, const Animal &animal);
// 원숭이를 그리는 부모 행렬: 타고 있으면 그 동물의 것, 점프 중이면 원숭이 자리의 구간 행렬.
glm::mat4 PlayerDrawBase(const GameState &state);
// 카메라가 따라갈 방향각: 플레이어가 있는 구간의 방향(꺾는 연출 없이 바로 새 방향. 카메라가 따로 보간한다).
float PlayerLegYaw(const GameState &state);
