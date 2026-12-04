// UI 공용 도구: 나무판·종이·밧줄·작은 그림·글자 부품, 색, 동물·장애물 이름표, 동물 그림(색 블록).
// 모든 UI는 BeginUi(w, h) 뒤에 직교 투영 + 알파 블렌딩으로 그린다. 판은 텍스처 사각형이고(tools/make_ui_textures.py),
// 기울인 판 위의 못·글자·그림은 판의 부모 행렬(UiPivot = T · R · S) 기준 좌표로 붙인다(실습19의 부모 행렬 방식).
// 크기는 UiUnit()(창 높이, 단 가로가 좁으면 가로 비율)에 비례해서 창 크기를 바꿔도 잘리지 않는다.
#pragma once
#include "core/GameState.h"
#include "render/Renderer.h"

struct UiRect
{
    float x, y, w, h;
    bool Contains(float px, float py) const { return px >= x && px <= x + w && py >= y && py <= y + h; }
    float CenterX() const { return x + w * 0.5f; }
    float CenterY() const { return y + h * 0.5f; }
};

// 월드에서 가져온 색만 쓴다. 순수한 검정·흰색, 채도 높은 원색은 쓰지 않는다.
extern const glm::vec4 UI_INK;    // 짙은 갈색 먹(밝은 나무·종이 위 글자)
extern const glm::vec4 UI_CREAM;  // 크림색(짙은 나무 위 글자)
extern const glm::vec4 UI_EMBER;  // 불씨 주황(강조 하나)
extern const glm::vec4 UI_LEAF;   // 바랜 잎 초록(긍정)
extern const glm::vec4 UI_SCORCH; // 그을린 빨강(위험)
// 글자 대비(WCAG 4.5:1, 큰 글자 3:1)를 맞춘 짝: 짙은 판 위 불씨색 글자, 밝은 판·종이 위 빨강·초록 표시.
extern const glm::vec4 UI_EMBER_LIGHT; // 짙은 판 위 불씨색(제목·큰 숫자)
extern const glm::vec4 UI_SCORCH_INK;  // 밝은 판·종이 위 그을린 빨강
extern const glm::vec4 UI_LEAF_INK;    // 밝은 판 위 잎 초록(맞는 동물 도장)

enum class WoodTone { Light, Dark };

// 기록 모드와 캐릭터 선택에서 쓰는 문구.
struct ExtensionCopy
{
    const char *record;
    const char *recordResult;
    const char *sameRoute;
    const char *newLap;
    const char *newRecord;
    const char *rabbitUnlock;
    const char *forkFail;
    const char *monkey;
    const char *rabbit;
};
extern const ExtensionCopy EXTENSION_COPY;
std::string DistanceText(float distance);
std::string LapText(int lap);
std::string BestDistanceText(float distance);
std::string RouteText(unsigned int seed);
// 토끼 잠금 판의 구한 수 "n / 9"(저장에 남은 구한 아기, 전 스테이지 합).
std::string RabbitRescueText(const SaveData &save);
int CharacterImage(Character character, bool oops = false);
// 아기 동물 얼굴 그림(UiImage 번호): 구했으면 웃는 얼굴, 아니면 우는 얼굴.

// 동물 4종의 이름·능력·그림 색. HUD·메뉴·안내가 모두 이 표를 쓴다.
struct AnimalInfo
{
    const char *name;    // 가젤
    const char *ability; // 도약
    glm::vec3 color;     // 그림 몸통 색
};

const AnimalInfo &GetAnimalInfo(AnimalType type);
// 장애물 그림(UiImage 번호): 균열·바위·불길 장벽·강.
int ObstacleImage(ObstacleType type);

// 배치 기준 길이: 창 높이. 가로가 높이의 4/3보다 좁으면 가로 × 0.75.
float UiUnit(int framebufferWidth, int framebufferHeight);

// UI 시간(초). 판이 튀어나오는 이징·아기 얼굴 찍기 같은 작은 움직임에 쓴다. Game.cpp가 그리기 전에 넣는다.
void SetUiTime(float seconds);
float UiTime();
// 번호 n에서 0~1의 고정 값(매 프레임 같은 값). 판마다 다른 기울기·결 위치를 정한다.
float UiHash(int n);
// 판 번호 seed의 고정 기울기(-maxDegrees ~ +maxDegrees).
float PlankTilt(int seed, float maxDegrees = 3.5f);

// 판에 새긴 글자(그림자·테두리 없음): 같은 색을 짙게 한 글자를 바로 아래 1픽셀(큰 글자는 크기의 3%)에 먼저 깔아
// 나무에 파인 자국처럼 보이게 한다. frame 좌표계의 (x, y)가 정렬 기준점의 윗변. 그린 폭을 반환한다.
float Ink(const glm::mat4 &frame, const std::string &text, float x, float y, float size, const glm::vec4 &color,
          TextAlign align = TextAlign::Left);
// 화면 좌표 글자(그림자 없음).
float Label(const std::string &text, float x, float y, float size, const glm::vec4 &color, TextAlign align = TextAlign::Left);
// 월드 위에 바로 뜨는 글자: 짙은 갈색 외곽선(여덟 방향으로 살짝 밀어 그리기) + 글자.
float OutlinedLabel(const glm::mat4 &frame, const std::string &text, float x, float y, float size, const glm::vec4 &color,
                    TextAlign align = TextAlign::Center);
float TextWidth(const std::string &text, float size);
// 글자의 눈에 보이는 세로 가운데를 cy에 맞출 때의 윗변 y. 한글은 글자 상자 안의 위·아래 여백이 달라 상자 가운데에 두면
// 아래로 처져 보이므로, 판의 가운데 띠에 글자를 놓는 모든 곳이 이 식 하나를 쓴다.
float TextTopForCenter(float cy, float size);
// Ink와 같고, (x, cy)의 cy가 글자의 세로 가운데다.
float InkMid(const glm::mat4 &frame, const std::string &text, float x, float cy, float size, const glm::vec4 &color,
             TextAlign align = TextAlign::Left);
// 기록 모드 점수 글자("870점").
std::string ScoreText(int score);

// 판 가장자리에서 글자·그림을 시작할 수 있는 거리: 못 자리(못 가운데 + 반지름)에 못 하나만큼의 틈을 더한 값.
// 모든 판이 이 값 하나로 왼쪽·오른쪽 여백을 둔다(못과 글자의 간격이 판마다 같다). board는 DrawPlank와 같은 뜻.
float PlankTextInset(float width, float height, bool board = false);

// 나무판 한 장: frame의 원점이 판 가운데. 판 아래·오른쪽에 두께(짙은 모서리)를 먼저 깔고, 나무 그림을 입히고,
// seed에 따라 결·갈라진 틈을 덧그리고 양 끝에 못을 박는다. board = true면 여러 장을 이은 큰 판 그림.
void DrawPlank(const glm::mat4 &frame, float width, float height, WoodTone tone, int seed, bool board = false, int nails = 2);
// 찢긴 종이 한 장(가운데 원점), 위쪽 두 곳에 못.
void DrawPaper(const glm::mat4 &frame, float width, float height);
// 작은 그림 하나를 frame 좌표 (cx, cy)를 가운데로 size 크기, angle도 기울여 그린다.
void DrawIcon(const glm::mat4 &frame, int image, float cx, float cy, float size, const glm::vec4 &tint = glm::vec4(1.0f),
              float angle = 0.0f);
// 소리 크기 막대 세 칸(왼쪽 x, 세로 가운데 cy, 가장 높은 칸이 height). volume은 SaveData::volume 단계. 그린 폭을 반환한다.
float DrawVolumeBars(const glm::mat4 &frame, float x, float cy, float height, int volume, const glm::vec4 &ink);
// 화면 좌표 (x0, y0) → (x1, y1)로 밧줄 한 가닥.
void DrawRope(float x0, float y0, float x1, float y1, float thickness);
// 키 그림(바탕 + 글자). (x, y)는 왼쪽 위, 높이 height. lit이 거짓이면 바랜 색. 그린 폭을 반환한다.
float DrawKey(const glm::mat4 &frame, const std::string &key, float x, float y, float height, bool lit = true);
// 안내 얼굴과 못 박은 종이 말풍선을 그리고 종이의 부모 행렬을 돌려준다. 플레이어와 다른 캐릭터가 안내한다.
// oops = true면 실패 화면의 "아이고" 표정.
glm::mat4 DrawGuideBubble(Character player, float faceX, float faceY, float face, float bubbleW, float bubbleH, bool oops,
                          float tilt = 0.0f);
// 마우스 그림(왼쪽 버튼을 칠함). (x, y)는 왼쪽 위, 높이 height. 그린 폭을 반환한다.
float DrawMouseIcon(const glm::mat4 &frame, float x, float y, float height);
// 화면 가장자리를 따뜻한 갈색으로 옅게 어둡게(왼쪽 또는 위·아래 띠). 검은 전체 덮개 대신 쓴다.
void DrawWarmShade(float w, float h, bool left, bool topBottom, float strength);

// 동물 옆모습 그림(스크립트로 만든 텍스처: 가젤 긴 뿔, 들소 어깨 혹, 코끼리 코와 귀, 하마 큰 주둥이). (x, y)는 왼쪽 위.
void DrawAnimalIcon(const glm::mat4 &frame, AnimalType type, float x, float y, float size, float alpha = 1.0f);

// 스테이지 번호 글자: 본 스테이지는 "1"~"3", 훈련장은 빈 문자열(그림으로 대신한다).
std::string StageNumber(int stageIndex);
// 창 제목 등에 쓰는 짧은 이름: "스테이지 2", 훈련장은 "훈련장".
std::string StageLabel(int stageIndex);
// StageDef::name. 아직 정의가 없는 번호(STAGE_COUNT 이상)는 빈 문자열.
std::string StageName(int stageIndex);
// 스테이지에 정의가 있는가(STAGE_COUNT로 막는다).
bool StageDefined(int stageIndex);
