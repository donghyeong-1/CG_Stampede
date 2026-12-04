// 훈련장에서 플레이어 뒤에 함께 타는 안내자(안내 종이의 그 토끼, 토끼로 플레이하면 원숭이). 화면 연출만 하고 규칙·조준 대상
// (state.animals)에는 들어가지 않는다.
// 계층: 몸통 → 머리 → 귀 두 개(실습19의 부모 행렬 체인). 뜀은 |sin| 곡선, 귀는 뛸 때마다 뒤로 젖혀진다.
#pragma once
#include "core/GameState.h"

// position: 발바닥 가운데(y = 0이 바닥). time: 실행 후 지난 시간(초).
void DrawRabbitBuddy(const glm::vec3 &position, float time);

// 탑승할 때 귀를 뒤로 눕히고 점프할 때 세운다.
void DrawRabbitRider(const glm::vec3 &position, float time, bool jumping);
void DrawPlayerCharacter(const GameState &state, float time);
// 훈련장 안내자(V6) 한 명을 지금 구간 행렬의 원점(앉은 자리, +Z가 앞)에 그린다. 크기·자리는 호출하는 쪽의 부모 행렬이 정한다.
// player가 원숭이면 토끼가, 토끼면 원숭이가 안내한다. 앞(플레이어 쪽)으로 몸을 기울이고, pointing(0~1)만큼 한 팔(앞발)을 들어
// 앞을 가리킨다. hopping이면 다른 동물로 옮겨 타며 뛰는 중이다.
void DrawTutorialGuide(Character player, float time, float pointing, bool hopping);
