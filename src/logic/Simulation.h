// 게임 규칙: 동물 이동, 점프·탑승 판정, 능력, 장애물 충돌(규칙표 4종), 피해·체크포인트 복귀, 성공/실패 판정.
// GameState만 읽고 쓰며 OpenGL을 호출하지 않는다(창 없이 --selftest로 검증할 수 있다).
#pragma once
#include "core/GameState.h"

// Playing 상태에서 매 프레임 호출한다. dt를 ceil(dt * 120)개의 서브스텝으로 나눠 진행한다(실습21·23).
// 성공/실패가 결정되면 state.mode를 Result로 바꾼다. 안내 패널(state.tutorial.panelOpen)이 떠 있으면 멈춘다.
void StepSimulation(GameState &state, float dt);

// 장애물에 맞는 동물: 균열=가젤(도약), 바위=들소(돌진), 불길 장벽=코끼리(물 뿌리기), 강=하마(헤엄).
// 복귀할 때 탈 동물, 자동 플레이, HUD의 "맞는 동물" 표시가 함께 쓴다.
AnimalType CounterAnimal(ObstacleType type);

// 조준한 동물로 점프를 시작한다. 시작하지 못하면 false(대상 없음, 이미 점프 중, 패널이 열림 등).
// 사거리 밖이면 "너무 멀다!", 강 건너편이면 "강 건너편으로는 뛸 수 없다"를 알림으로 띄운다(체력은 그대로).
bool StartJump(GameState &state, int targetAnimalId);

// 탑승 동물의 능력(가젤 도약 / 들소 돌진 / 코끼리 물 뿌리기 / 하마 가속)을 발동한다. 쿨다운 중이면 false.
// 코끼리는 누른 순간 앞쪽 SPRAY_RANGE 안의 불길 장벽을 끈다. 불길이 없어도 능력은 나가고 쿨다운이 돈다.
bool UseAbility(GameState &state);

// 앞쪽 통나무를 피하려면 어느 쪽(x)으로 움직여야 하는가: +1, -1, 피할 필요가 없으면 0.
// 타지 않은 동물의 회피와 자동 플레이 조향이 함께 쓴다.
float DodgeDirection(const GameState &state, const Animal &animal, float lookAhead);

// 피해 1회 적용. 무적·피해 연출 중에는 무시한다(같은 원인으로 중복 피해가 들어가지 않는다).
// 튜토리얼에서는 체력을 줄이지 않고, 연출 뒤 단계 시작 지점으로 돌아간다(RestartTutorialStep).
void ApplyHurt(GameState &state, HurtCause cause);
