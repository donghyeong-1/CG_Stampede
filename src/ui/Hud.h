// 플레이 중 HUD(체력·탑승 동물·능력·진행 막대·다음 장애물·알림·조작 안내·조준)와 튜토리얼 안내 패널.
// 배치와 글자 크기는 UiUnit(창 높이 기준) 비율이며, 동물·장애물 이름은 UiCommon의 표 하나에서 가져온다.
#pragma once
#include "ui/UiCommon.h"

void DrawPlayingHud(const GameState &state);

// state.tutorial.panelOpen일 때 화면 가운데에 안내 패널(제목, 안내 2~3줄, "Enter / 클릭: 계속")을 그린다.
void DrawTutorialPanel(const GameState &state);
