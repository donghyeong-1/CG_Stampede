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

// 험한 길의 아기 동물 하나(구간 안의 z, 길가의 x).
struct BabySpawn
{
    AnimalType type;
    float x, z;
};

// 험한 길의 마주 달려오는 동물 하나. 플레이어가 가까워지면 x 줄을 따라 -Z 쪽으로 달려온다.
struct OncomerSpawn
{
    AnimalType type;
    float x, z;
};

// 구간의 왼쪽 길 정의. z와 segment는 이 구간 안에서 0부터 센다.
// 이 구간으로 들어오는 갈림길의 험한 쪽(hardTurn)에는 hardLogs·oncomers·baby를 더한다(StageLegForTurn이 합친다).
struct TrackLegDef
{
    float length;
    std::vector<ObstacleSpawn> obstacles;
    std::vector<AnimalSpawn> animals;
    std::vector<LogSpawn> logs;
    bool sameBothWays = false; // 맞바꾸면 아직 허용되지 않은 장애물이 나오는 구간.
    int hardTurn = 0;          // 험한 길의 방향(-1 왼쪽, +1 오른쪽). 0이면 양쪽 차이 없음(첫 구간·훈련장).
    std::vector<LogSpawn> hardLogs;        // 험한 쪽에만 더 놓는 통나무.
    std::vector<OncomerSpawn> oncomers;    // 험한 쪽에만 나오는 마주 달려오는 동물.
    bool hasBaby = false;                  // 험한 쪽 길가에 아기가 있다.
    BabySpawn baby{AnimalType::Gazelle, 0.0f, 0.0f};
};

// 스테이지 한 판의 배치와 분위기. 규칙(src/logic)은 길이·장애물·동물·통나무를, 화면은 색·텍스처를 읽는다.
struct StageDef
{
    const char *name;                     // 화면에 띄울 이름(UTF-8).
    float length;                         // 이 z에 도달하면 출구 도착.
    AnimalType startAnimal;               // 시작할 때 타고 있는 동물.
    float startZ;                         // 시작 위치 z.
    std::vector<TrackLegDef> legs;         // 첫 구간과 나머지 구간의 왼쪽 길.
    glm::vec3 lightStart;                 // 진행도 0의 조명 색.
    glm::vec3 lightEnd;                   // 진행도 1의 조명 색.
    glm::vec3 skyColor;                   // 하늘(배경)·안개 색.
    int floorTexture;                     // 바닥 텍스처 번호(0 = 흙, 1 = 재 덮인 땅, 2 = 젖은 풀밭).
    glm::vec3 wallColor;                  // 절벽 바위 색.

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
    bool sameFirstFork = false;               // 첫 갈림길에서 양쪽에 같은 장애물과 동물을 놓는다.
    std::vector<AnimalSpawn> animals{};       // 스테이지 선택 카드가 쓰는 양쪽 길의 동물 목록.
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

// 현재 캐릭터로 기록 한 판을 시드부터 초기화한다. 화면 모드(mode)는 호출자가 정한다.
void StartRecordRun(GameState &state, unsigned int seed);

// 출구를 지난 기록 모드의 다음 바퀴를 만든다. 탑승 동물과 체력, 쿨다운, 시간은 이어 간다.
void AdvanceRecordLap(GameState &state);

// 현재 바퀴 번호(화면용, 1부터), 가장 멀리 간 거리, 이번 판의 신기록 여부.
int RecordLap(const GameState &state);
float RecordDistance(const GameState &state);
bool IsNewRecord(const GameState &state);

// 스테이지 1을 클리어했으면 기록 모드가 열린다.
bool RecordModeUnlocked(const SaveData &save);

// 끝난 기록 모드의 기록을 캐릭터별로 저장 상태에 반영한다. 새 기록(state.newRecord)은 점수로 판정하고,
// 가장 먼 거리·바퀴는 따로 더 좋을 때만 남긴다. 저장 파일을 다시 써야 하면(점수나 거리가 바뀜) true.
bool ApplyRecordToSave(GameState &state);

// 오른쪽 길을 만든다. 맞바꾼 장애물의 폭에 맞춰 그 뒤에 기다리는 동물 자리도 옮긴다.
TrackLegDef MirrorLeg(const TrackLegDef &leg);

// 지정한 구간의 왼쪽(-1) 또는 오른쪽(+1) 길 정의. 스테이지 1의 첫 갈림길은 장애물·동물이 같다.
// 험한 쪽이면 hardLogs를 logs에 합치고 oncomers·baby를 남긴다. 쉬운 쪽이면 둘 다 비운다(hasBaby = false).
TrackLegDef StageLegForTurn(const StageDef &stage, int leg, int turn);
// 구간 정의 하나를 turn 쪽 길로 푼다(mirrored면 장애물을 짝으로 맞바꾼다). StageLegForTurn과 기록 모드 검사가 쓴다.
TrackLegDef ResolveLeg(const TrackLegDef &definition, bool mirrored, int turn);

// 험한 쪽으로 정해 둔 구간 정의(이야기 스테이지 표를 쓰기 쉽게 하는 도움 함수. 기록 모드 생성도 쓴다).
TrackLegDef WithHardSide(TrackLegDef leg, int hardTurn, const BabySpawn &baby, const std::vector<LogSpawn> &hardLogs,
                         const std::vector<OncomerSpawn> &oncomers = {});

// 다음 갈림길까지 남은 거리(m). 마지막 구간이면 -1.
float NextForkDistance(const GameState &state);

// 다음 왼쪽(-1) 또는 오른쪽(+1) 길의 첫 장애물을 type에 쓴다. 출구이면 false.
bool NextForkObstacle(const GameState &state, int turn, ObstacleType &type);

// 지금 달리는 구간 번호(0부터).
int CurrentLegIndex(const GameState &state);

// 갈림길을 통과하면 선택한 구간을 열고 이전 동물 떼를 정리한다.
void EnterNextLeg(GameState &state, int turn);

// 체크포인트(지나온 장애물 수) 위치에 탑승 상태로 동물 떼를 다시 배치한다. 체력·장애물 상태는 유지한다.
void SpawnHerd(GameState &state, int checkpoint);

// 가운데 바위에 부딪힌 구간의 갈림길 20m 앞으로 돌아간다.
void RespawnBeforeFork(GameState &state);

// 비트 마스크에서 켜진 비트 수(구한 아기 수).
int CountBits(int mask);
// 저장에 남은 구한 아기 수(전 스테이지 합, 0~9). 9이면 토끼가 열린다.
int SavedRescueTotal(const SaveData &save);
// 이번 판(기록 모드는 지금 바퀴)에서 구한 아기의 비트 마스크(비트 i = 갈림길 i의 아기).
int RescuedMask(const GameState &state);
// 본 스테이지 stageIndex의 갈림길 fork(0부터)를 지난 험한 길에 있는 아기의 종류를 type에 쓴다. 아기가 없으면 false.
// 판을 만들기 전의 화면(스테이지 선택 카드)이 스테이지 정의에서 읽는다. 규칙은 쓰지 않는다.
bool StageBabyType(int stageIndex, int fork, AnimalType &type);

// 클리어 결과를 state.save에 반영한다: 다음 스테이지 열기, 최고 기록은 더 빠를 때만 갱신, 구한 아기는 비트를 켜기만 한다
// (9마리가 모이면 토끼가 열린다). 훈련장 클리어면 tutorialDone. 실패한 판은 아무것도 남기지 않는다.
// newRecord·bestTime도 함께 정한다. 파일 읽기·쓰기는 하지 않는다.
void ApplyClearToSave(GameState &state);
