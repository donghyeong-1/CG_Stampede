// 스테이지 정의(StageDef 배열)와 상태 초기화, 별·저장 갱신.
// 각 장애물 앞에 맞는 동물(균열=가젤, 바위=들소, 불길=코끼리, 강=하마)이 점프 범위에 들어오도록 배치한다.
// 구간(segment) k의 동물은 플레이어가 장애물 k개를 지난 뒤에 달리기 시작한다.
#pragma once
#include "core/GameState.h"

// 장애물 하나: 종류와 중심 z. 크기는 종류마다 정해져 있다(ObstacleHalfSize).
struct ObstacleSpawn
{
    ObstacleType type;
    float z;
};

// 처음부터 놓여 있는 동물 하나. segment 구간에 플레이어가 들어오기 전에는 제자리에서 기다린다.
struct AnimalSpawn
{
    AnimalType type;
    float x, z, speed;
    int segment;
};

// 불붙은 통나무 하나(바닥 위 중심 x, z).
struct LogSpawn
{
    float x, z;
};

// 스테이지 한 판의 배치와 분위기. 규칙(src/logic)은 길이·장애물·동물·통나무를, 화면은 색·텍스처를 읽는다.
struct StageDef
{
    const char *name;                     // 화면에 띄울 이름(UTF-8).
    float length;                         // 이 z에 도달하면 출구 도착.
    AnimalType startAnimal;               // 시작할 때 타고 있는 동물.
    float startZ;                         // 시작 위치 z.
    std::vector<ObstacleSpawn> obstacles; // z 오름차순(체크포인트 번호 = 지나온 장애물 수).
    std::vector<AnimalSpawn> animals;     // 시작 동물을 뺀 동물 떼.
    std::vector<LogSpawn> logs;           // 불붙은 통나무.
    glm::vec3 lightStart;                 // 진행도 0의 조명 색.
    glm::vec3 lightEnd;                   // 진행도 1의 조명 색.
    glm::vec3 skyColor;                   // 하늘(배경)·안개 색.
    int floorTexture;                     // 바닥 텍스처 번호(0 = 흙, 1 = 재 덮인 땅, 2 = 젖은 풀밭).
    glm::vec3 wallColor;                  // 절벽 바위 색.
    float starTime;                       // 이 시간(초) 안에 클리어하면 별 하나.

    // ── 화면 전용(규칙은 읽지 않는다. src/model/Sky.cpp가 하늘·해·안개·불빛을 정할 때 읽는다) ──
    glm::vec3 skyTopStart, skyTopEnd;         // 하늘 위쪽 색(진행도 0 → 1). 아래쪽(지평선)은 skyColor → horizonEnd.
    glm::vec3 horizonEnd;                     // 진행도 1의 지평선·안개 색(진행도 0은 skyColor).
    glm::vec3 cloudColor;                     // 하늘의 연기·구름 띠 색.
    float cloudAlpha;                         // 띠의 불투명도.
    float sunAzimuthStart, sunAzimuthEnd;     // 해(달)의 방위각(도). 0 = 출구 쪽(+Z), 90 = -X, 180 = 출발 쪽(-Z).
    float sunElevationStart, sunElevationEnd; // 해(달)의 고도(도). 진행도에 따라 호를 그리며 옮겨 간다.
    bool moon;                                // true면 밤: 하늘에 달을 그리고 lightColor는 약한 달빛.
    float ambientStart, ambientEnd;           // 주변광 세기(ambientStrength). 밤은 높여 길·동물이 항상 보이게 한다.
    float fogStart, fogRange, fogMax;         // 안개: 시작 거리(m), 짙어지는 거리(m), 최대 비율.
    float fireLightScale;                     // 불빛(보조 광원) 세기 배율. 밤은 크게.
    glm::vec3 exitGlowColor;                  // 출구의 빛기둥 색. 출구에 가까워지면 안개색도 이 색 쪽으로 밝아진다.
};

// STAGES[0~2] = 본 스테이지 1~3, STAGES[TUTORIAL_STAGE] = 훈련장(튜토리얼).
extern const StageDef STAGES[];
extern const int STAGE_COUNT;

// 지금 스테이지의 정의(state.stageIndex가 범위 밖이면 가까운 끝 번호).
const StageDef &CurrentStage(const GameState &state);

// 장애물 종류별 반크기. 모두 협곡 폭 전체를 막는다. 균열은 길이 2m, 바위 1.6m, 불길 1.2m, 강 6m.
glm::vec3 ObstacleHalfSize(ObstacleType type);

// 동물 하나를 만든다. 충돌·피킹 상자 크기(halfSize)는 종류마다 정해져 있다.
Animal MakeAnimal(int id, AnimalType type, float x, float z, float speed, int segment);

// stageIndex 스테이지로 동물·장애물·플레이어 상태를 모두 초기 값으로 되돌린다(재시작에서도 호출). mode는 건드리지 않는다.
void BuildStage(GameState &state, int stageIndex);

// 체크포인트(지나온 장애물 수) 위치에 탑승 상태로 동물 떼를 다시 배치한다. 체력·장애물 상태는 유지한다.
void SpawnHerd(GameState &state, int checkpoint);

// 이번 판의 별 수: 클리어 1개 + 남은 체력 ≥ STAR_HP_REQUIRED이면 1개 + 기록 ≤ starTime이면 1개. 실패면 0.
int ComputeStars(const GameState &state);

// 클리어 결과를 state.save에 반영한다: 다음 스테이지 열기, 최고 기록·별은 더 좋은 값으로만 갱신,
// 훈련장 클리어면 tutorialDone. state.stars·newRecord·bestTime도 함께 정한다. 파일 읽기·쓰기는 하지 않는다.
void ApplyClearToSave(GameState &state);
