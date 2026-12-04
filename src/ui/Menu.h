// 메뉴 화면: 타이틀, 스테이지 선택, 인트로, 일시정지, 결과. 모두 나무 표지판 모양(말뚝에 매단 널빤지, 밧줄에 건 판).
// 메뉴 항목은 구조체 배열(Menu)로 만들고, 그리기와 클릭 판정이 같은 MenuItemRect를 쓴다(판을 기울이기 전 사각형).
// 선택된 항목은 state.menuCursor 하나로 정한다: 방향키·W/S가 옮기고, 마우스가 가리켜도 옮긴다(Game.cpp 콜백).
#pragma once
#include "ui/UiCommon.h"

enum class MenuAction { None, Start, OpenSelect, Quit, PlayStage, Back, Resume, Restart, SkipTutorial, StartRecord, SameRoute, SelectCharacter,
                        Volume /* 일시정지 메뉴의 소리 크기(고를 때마다 한 단계씩 돌아간다) */ };

struct MenuItem
{
    MenuAction action = MenuAction::None;
    int stage = 0;        // PlayStage: 들어갈 스테이지 번호(STAGES 인덱스).
    std::string text;
    WoodTone tone = WoodTone::Light; // 판 색: 밝은 판(보통) / 짙은 판(나가기·뒤로처럼 물러나는 항목).
    bool locked = false;  // 잠김: 어둡게 그리고 골라도 들어가지 않는다.
    bool card = false;    // 스테이지 카드(크게 그린다).
    Character character = Character::Monkey; // SelectCharacter에서 고를 캐릭터.
};

constexpr int MAX_MENU_ITEMS = 7;

struct Menu
{
    MenuItem items[MAX_MENU_ITEMS];
    int count = 0;
};

// 그 스테이지에 들어갈 수 있는가: 정의가 있고(STAGE_COUNT), 본 스테이지는 열려 있어야 한다.
bool StagePlayable(const GameState &state, int stageIndex);

// 지금 화면의 메뉴. 메뉴가 없는 화면(인트로, 플레이 중)이면 count = 0.
Menu CurrentMenu(const GameState &state);
// 항목 index의 사각형(프레임버퍼 픽셀, 좌상단 원점). 그리기와 클릭 판정이 함께 쓴다.
UiRect MenuItemRect(const GameState &state, const Menu &menu, int index);
// (x, y)가 가리키는 항목 번호. 없으면 -1.
int HitMenuItem(const GameState &state, const Menu &menu, float x, float y);

void DrawTitleScreen(const GameState &state);
void DrawStageSelect(const GameState &state);
void DrawIntro(const GameState &state);
void DrawPauseMenu(const GameState &state);
// screenTime: 결과 화면이 뜬 뒤 지난 시간(초). 구한 아기의 웃는 얼굴이 하나씩 찍힌다.
void DrawResult(const GameState &state, float screenTime);
