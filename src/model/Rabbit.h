// 훈련장에서 원숭이 옆을 함께 뛰는 토끼(안내 종이의 그 토끼). 화면 연출만 하고 규칙·조준 대상(state.animals)에는 들어가지 않는다.
// 계층: 몸통 → 머리 → 귀 두 개(실습19의 부모 행렬 체인). 뜀은 |sin| 곡선, 귀는 뛸 때마다 뒤로 젖혀진다.
#pragma once
#include "core/GameState.h"

// position: 발바닥 가운데(y = 0이 바닥). time: 실행 후 지난 시간(초).
void DrawRabbitBuddy(const glm::vec3 &position, float time);

// 탑승할 때 귀를 뒤로 눕히고 점프할 때 세운다.
void DrawRabbitRider(const glm::vec3 &position, float time, bool jumping);
void DrawPlayerCharacter(const GameState &state, float time);
void DrawTutorialGuide(Character player, const glm::vec3 &position, float time);
