// 검증용 자동 플레이. 다음 장애물에 맞는 동물(CounterAnimal)로 갈아타고 통과 방식별로 알맞은 때에 능력을 쓴다.
// 안내 패널이 뜨면 사람처럼 닫고, 튜토리얼 조향 단계에서는 좌우로 움직인다.
// `--selftest`(스테이지가 클리어 가능한지 확인)와 `--autoplay`(화면 확인)에서만 쓴다.
#pragma once
#include "core/GameState.h"

void AutoPlayStep(GameState &state);

// 갈림길마다 고를 방향을 복사해 둔다(예: "LRL"). nullptr 또는 빈 문자열이면 동물에 맞는 길을 고른다.
void SetAutoPlayPath(const char *path);

// 봇이 묘기를 쓸지(기본 false). true면 앞쪽이 안전할 때(장애물·통나무·마주 오는 동물·갈림길·아기가 멀 때) 춤이나 덤블링을 한다.
void SetAutoPlayTricks(bool enabled);

// 창 없이 규칙을 검증한다(plan.md 8장 시나리오). 실패한 항목 수를 반환한다.
int RunSelfTest();
