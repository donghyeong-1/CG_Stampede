// 월드 안의 안내 표시와 미니맵.
//  - 사거리 원: 플레이어 발밑 바닥에 점프 사거리(JumpRange: 원숭이 5.5m, 토끼 6.5m) 반지름의 반투명 고리(작은 반투명 상자를 원 위에 늘어놓는다).
//  - 맞는 동물 표시: 다음 장애물에 맞는 종류이고 사거리 안인 동물 머리 위의 초록 화살표(스스로 빛남, sin으로 흔들림).
//  - 튜토리얼 강조(TutorialHighlight): 갈아탈 동물 위 노란 큰 화살표, 통나무 위 주황 화살표, 균열·바위 앞 "여기서 Space" 띠.
//  - 미니맵: 실습22의 뷰포트 분할. 오른쪽 아래 영역만 glViewport + glScissor로 잡아 지우고,
//    위에서 내려다보는 직교 투영으로 같은 월드를 한 번 더 그린다.
#pragma once
#include "render/Light.h"
#include "ui/UiCommon.h"

// DrawScene()에서 DrawWorld 뒤, DrawTransparentObjects 앞에 부른다(반투명 고리는 목록에 넣기만 한다).
void DrawWorldGuides(const GameState &state, float time);

// 튜토리얼 강조의 글자("클릭!", "비켜!", "여기서" + Space 키 그림). 월드 좌표를 화면 픽셀로 바꿔 UI로 그린다.
// BeginUi 뒤, HUD보다 먼저 부른다. 안내 패널이 떠 있으면 그리지 않는다.
void DrawWorldGuideLabels(const GameState &state);

// 미니맵 영역(프레임버퍼 픽셀, 좌상단 원점). 창 크기에 비례한다.
UiRect MinimapRect(int framebufferWidth, int framebufferHeight);
// 미니맵 영역에 월드를 다시 그린다(본 장면과 반투명 물체를 다 그린 뒤, UI 전에 부른다). 끝나면 뷰포트·시저를 전체로 되돌린다.
void DrawMinimapWorld(const GameState &state, float time, const Light &light);
// 미니맵 테두리·플레이어 위치·이름표(UI). BeginUi 뒤에 부른다.
void DrawMinimapFrame(const GameState &state);
