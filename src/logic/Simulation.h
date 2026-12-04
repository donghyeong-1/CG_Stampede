// 게임 규칙: 동물 이동, 점프·탑승 판정, 능력, 장애물 충돌(규칙표 4종), 피해·체크포인트 복귀, 성공/실패 판정.
// GameState만 읽고 쓰며 OpenGL을 호출하지 않는다(창 없이 --selftest로 검증할 수 있다).
#pragma once
#include "core/GameState.h"

// Playing 상태에서 매 프레임 호출한다. dt를 ceil(dt * 120)개의 서브스텝으로 나눠 진행한다(실습21·23).
// 성공/실패가 결정되면 state.mode를 Result로 바꾼다. 안내 패널(state.tutorial.panelOpen)이 떠 있으면 멈춘다.
void StepSimulation(GameState &state, float dt);

// 시간 배율(state.speedScale)의 상한: 이야기 STORY_SPEED_MAX, 기록은 바퀴 배율과 곱해 RECORD_TOTAL_SPEED_MAX, 훈련장 1.
float SpeedScaleMax(const GameState &state);
// 자체 검증 전용: cap > 0이면 위 상한 대신 cap을 쓴다(0이면 원래대로). 봇을 배율 고정으로 돌리는 검사가 쓴다.
void SetSpeedCapForTest(float cap);

// 선택한 캐릭터의 점프 사거리(m)와 시작 체력.
float JumpRange(const GameState &state);
int StartHp(const GameState &state);

// 장애물에 맞는 동물: 균열=가젤(도약), 바위=들소(돌진), 불길 장벽=코끼리(물 뿌리기), 강=하마(헤엄).
// 복귀할 때 탈 동물, 자동 플레이, HUD의 "맞는 동물" 표시가 함께 쓴다.
AnimalType CounterAnimal(ObstacleType type);

// 조준한 동물로 점프를 시작한다. 즉시 시작하지 못하면 false이며, 착지 직전의 유효한 클릭은 기억한다.
// 사거리 밖이면 "너무 멀다!", 강 건너편이면 "강 건너편으로는 뛸 수 없다"를 알림으로 띄운다(체력은 그대로).
bool StartJump(GameState &state, int targetAnimalId);

// 탑승 동물의 능력을 발동한다. 즉시 발동하지 못하면 false이며, 준비 직전의 입력은 기억한다.
// 코끼리는 누른 순간 앞쪽 SPRAY_RANGE 안의 불길 장벽을 끈다. 불길이 없어도 능력은 나가고 쿨다운이 돈다.
bool UseAbility(GameState &state);

// 탄 채로 묘기를 시작한다(Q 덤블링 0.8초, E 춤 1.6초). 탔을 때만, 능력·다른 묘기 중이 아닐 때만, 훈련장·안내 종이가 없을 때만.
// 묘기 동안에는 조향·점프·능력이 먹지 않고(눌러 둔 입력도 버퍼에 남지 않는다), 피해를 받으면 무효다.
// 끝까지 해내면 trickCount가 늘고, 기록 모드에서는 점수(TUMBLE_SCORE·DANCE_SCORE)를 받는다. 시작했으면 true.
bool StartTrick(GameState &state, Trick trick);

// 묘기 하나의 길이(초)와 점수.
float TrickDuration(Trick trick);
int TrickScore(Trick trick);

// 기록 모드 점수 = 달린 거리(m, 버림) + 구한 아기 × BABY_SCORE + 묘기 점수. 이야기 모드는 0.
int ComputeScore(const GameState &state);

// 대기 중인 Space와 클릭을 지운다. 진행 쪽은 일시정지·화면 전환 때 호출한다.
void ClearInputBuffer(GameState &state);

// 앞쪽 통나무(와 마주 달려오는 동물)를 피하려면 어느 쪽(x)으로 움직여야 하는가: +1, -1, 피할 필요가 없으면 0.
// 타지 않은 동물의 회피와 자동 플레이 조향이 함께 쓴다.
float DodgeDirection(const GameState &state, const Animal &animal, float lookAhead);

// 마주 오는 동물이 켜지는 거리: 부딪히기까지 ONCOMER_REACT_TIME 남는 거리(ONCOMER_TRIGGER를 넘지 않는다).
// riderSpeed·riderHalfZ는 다가오는 탄 동물의 빠르기와 z 반길이. 복귀 처리(Stage.cpp)도 같은 거리로 판단한다.
float OncomerWakeDistance(const Oncomer &oncomer, float riderSpeed, float riderHalfZ);

// 피해 1회 적용. 무적·피해 연출 중에는 무시한다(같은 원인으로 중복 피해가 들어가지 않는다).
// 튜토리얼에서는 체력을 줄이지 않고, 연출 뒤 단계 시작 지점으로 돌아간다(RestartTutorialStep).
void ApplyHurt(GameState &state, HurtCause cause);
