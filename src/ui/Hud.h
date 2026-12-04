// 플레이 중 HUD(체력·탑승 동물·능력·진행 막대·다음 장애물·알림·조작 안내·조준)와 튜토리얼 안내 패널.
// 배치와 글자 크기는 UiUnit(창 높이 기준) 비율이며, 동물·장애물 이름은 UiCommon의 표 하나에서 가져온다.
#pragma once
#include "ui/UiCommon.h"

void DrawPlayingHud(const GameState &state);

// 기록 모드에서 묘기를 해내거나 아기를 구해 점수가 오른 순간(Game.cpp의 사건 감지가 부른다). time = state.time.
// 점수 판 옆에서 "+25" 같은 숫자가 잠깐 떠올랐다 사라진다.
void AddScorePopup(int amount, float time);

// state.tutorial.panelOpen일 때 화면 가운데에 안내 패널(제목, 안내 2~3줄, "Enter / 클릭: 계속")을 그린다.
void DrawTutorialPanel(const GameState &state);

// 소리 크기를 바꾼 뒤 left초 동안(VOLUME_BADGE_TIME부터 줄어든다) 화면 위쪽 가운데에 작은 나무 판:
// 스피커 그림 + 크기 막대 세 칸(글자 없음). 판이 튀어나왔다가 마지막 0.25초에 작아지며 사라진다. 모든 화면에서 그린다.
void DrawVolumeBadge(const GameState &state, float left);
