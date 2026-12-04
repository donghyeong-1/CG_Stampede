// 꺾이는 길: 규칙(src/logic)은 "달린 거리 z, 좌우 x"의 곧은 길만 다루고, 화면이 구간마다 구간 행렬을 부모로 곱해 길을 꺾는다.
// 구간 k의 행렬은 앞 구간의 행렬에 "갈림길 지점을 중심으로 y축 ±90° 회전"을 곱한 것이다(실습14 Around의 T(p)·R·T(-p),
// 실습19 탱크의 몸체 → 포탑 → 포신처럼 부모 행렬을 이어 붙이는 계층 변환). 구간 안의 물체는 규칙 좌표 그대로 그리면 된다.
#pragma once
#include "core/GameState.h"

// 달린 거리 z가 속한 구간 번호(0 ~ legCount - 1). 범위 밖이면 가까운 끝 구간.
int LegOf(const GameState &state, float z);

// 구간 leg의 구간 행렬: 규칙 좌표(x, y, z) → 월드 좌표. 첫 구간은 단위행렬.
glm::mat4 LegMatrix(const GameState &state, int leg);

// 규칙 좌표의 점을 월드 좌표로 옮긴다(그 점의 z가 속한 구간의 행렬을 쓴다).
glm::vec3 TrackToWorld(const GameState &state, const glm::vec3 &trackPosition);

// 구간 leg의 진행 방향(월드 좌표의 단위 벡터). 첫 구간은 (0, 0, 1).
glm::vec3 LegForward(const GameState &state, int leg);
