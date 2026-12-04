// 튜토리얼(훈련장) 단계 진행과 본 스테이지의 "첫 만남 안내".
// enum class TutorialStep 상태 머신(실습24 방식): 조향 → 피하기 → 갈아타기 → 도약 → 돌진 → 완료.
// 각 단계에 들어가면 안내 패널(state.tutorial.panelOpen)이 뜨고, 패널이 떠 있는 동안 규칙(StepSimulation)이 멈춘다.
// GameState만 읽고 쓰며 OpenGL을 호출하지 않는다(--selftest로 검증). 패널은 HUD가 아래 조회 함수로 그린다.
#pragma once
#include "core/GameState.h"

// HUD가 강조할 대상. 없으면 -1.
struct TutorialFocus
{
    int animalId = -1;      // 갈아탈 동물(갈아타기·돌진 단계).
    int obstacleIndex = -1; // state.obstacles 번호(도약·돌진 단계).
    int hazardIndex = -1;   // state.hazards 번호(피하기 단계).
};

// 매 서브스텝 호출(StepSimulation이 부른다): 지금 단계의 통과 조건을 채웠으면 다음 단계로 넘기고 패널을 연다.
void UpdateTutorial(GameState &state);

// 안내 패널을 닫는다(Enter·클릭 때 호출). 튜토리얼 단계 안내와 첫 만남 안내 모두.
void CloseTutorialPanel(GameState &state);

// 튜토리얼에서 피해를 받은 뒤 복귀: 이 단계의 시작 지점(stepStartZ 근처)에 단계에 맞는 동물을 태워 두고 패널을 다시 연다.
// 체력은 줄지 않는다(ApplyHurt가 튜토리얼에서는 체력을 건드리지 않는다).
void RestartTutorialStep(GameState &state);

// 첫 갈림길, 처음 보는 장애물(불길 장벽·강), 처음 구할 수 있는 아기, 처음 마주 오는 동물, 기록 모드의 묘기를 만나면
// state.hintsShown에 종류 비트를 켜고 패널을 한 번 띄운다(종류마다 한 번). 튜토리얼에서는 하지 않는다(StepSimulation이 부른다).
void CheckFirstMeeting(GameState &state);

// 단계별 패널 제목·안내 문구(UTF-8).
const char *TutorialTitle(TutorialStep step);
const char *TutorialText(TutorialStep step);

// 지금 떠 있는 패널의 제목·문구: 첫 만남 안내(state.tutorial.hint ≥ 0) 또는 튜토리얼 단계 안내.
const char *PanelTitle(const GameState &state);
const char *PanelText(const GameState &state);

// 지금 단계에서 HUD가 강조할 동물·장애물·통나무.
TutorialFocus TutorialHighlight(const GameState &state);
