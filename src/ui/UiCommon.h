// UI 공용 도구: 사각형 판정, 그림자 글자, 색, 동물·장애물 이름표, 동물 아이콘(색 블록).
// 모든 UI는 BeginUi(w, h) 뒤에 DrawRect·DrawLabel로 그린다(직교 투영 + 알파 블렌딩, 좌상단 원점 픽셀 좌표).
// 크기는 UiUnit()(창 높이, 단 가로가 좁으면 가로 비율)에 비례해서 창 크기를 바꿔도 잘리지 않는다.
#pragma once
#include "core/GameState.h"
#include "render/Renderer.h"

struct UiRect
{
    float x, y, w, h;
    bool Contains(float px, float py) const { return px >= x && px <= x + w && py >= y && py <= y + h; }
};

extern const glm::vec4 UI_WHITE;
extern const glm::vec4 UI_YELLOW;
extern const glm::vec4 UI_GREEN;
extern const glm::vec4 UI_RED;
extern const glm::vec4 UI_GRAY;

// 동물 4종의 이름·능력·아이콘 색. HUD·메뉴·안내가 모두 이 표를 쓴다.
struct AnimalInfo
{
    const char *name;    // 가젤
    const char *ability; // 도약
    glm::vec3 color;     // 아이콘 몸통 색
};

// 장애물 4종의 이름·통과 방법·표시 색.
struct ObstacleInfo
{
    const char *name;        // 균열
    const char *prepareHint; // 맞는 동물을 타고 다가가는 중의 안내
    const char *nowHint;     // 능력을 쓸 거리 안에 들어왔을 때의 안내(강은 Space가 필요 없다)
    glm::vec3 color;         // 진행 막대 표시·종류 칩 색
};

const AnimalInfo &GetAnimalInfo(AnimalType type);
const ObstacleInfo &GetObstacleInfo(ObstacleType type);

// 배치 기준 길이: 창 높이. 가로가 높이의 4/3보다 좁으면 가로 × 0.75.
float UiUnit(int framebufferWidth, int framebufferHeight);

// 그림자를 깔아 밝은 배경에서도 읽히게 한 글자. 그린 폭을 반환한다.
float Label(const std::string &text, float x, float y, float size, const glm::vec4 &color,
            TextAlign align = TextAlign::Left);
// 글자를 그렸을 때의 폭(픽셀). 그리기 전에 배치를 계산할 때 쓴다.
float TextWidth(const std::string &text, float size);
// 사각형 r의 세로 가운데에 글자를 놓을 때의 y(글자 텍스처 높이 ≈ 글자 크기 × 1.3).
float CenterTextY(const UiRect &r, float size);
// 테두리만 있는 사각형(두께 t).
void DrawFrame(const UiRect &r, float t, const glm::vec4 &color);
std::string OneDecimal(float value);

// 동물 옆모습 아이콘: 사각형 몇 개로 종류마다 색과 모양(뿔·혹·코·넓은 주둥이)을 다르게 그린다. (x, y)는 왼쪽 위, size는 한 변.
void DrawAnimalIcon(AnimalType type, float x, float y, float size, float alpha = 1.0f);
// 별 count개 중 filled개를 노랗게(나머지는 어둡게) 가운데 정렬로 그린다.
void DrawStarRow(int count, int filled, float centerX, float y, float size);

// 스테이지 번호 이름: 훈련장은 "튜토리얼", 본 스테이지는 "STAGE n".
std::string StageLabel(int stageIndex);
// 화면 부제: 본 스테이지는 "STAGE n · 이름", 훈련장은 "튜토리얼 · 훈련장".
std::string StageTitle(int stageIndex);
// StageDef::name. 아직 정의가 없는 번호(STAGE_COUNT 이상)는 "준비 중".
std::string StageName(int stageIndex);
// 스테이지에 정의가 있는가(STAGE_COUNT로 막는다).
bool StageDefined(int stageIndex);
