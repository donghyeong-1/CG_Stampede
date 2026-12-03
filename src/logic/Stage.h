// 스테이지 정의(StageDef 배열)와 상태 초기화.
// 각 장애물 앞에 필요한 동물(균열=가젤, 바위=들소)이 점프 범위에 들어오도록 배치한다.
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
    int floorTexture;                     // 바닥 텍스처 번호.
    glm::vec3 wallColor;                  // 절벽 바위 색.
};

extern const StageDef STAGES[];
extern const int STAGE_COUNT;

// 지금 스테이지의 정의(state.stageIndex가 범위 밖이면 가까운 끝 번호).
const StageDef &CurrentStage(const GameState &state);

// 장애물 종류별 반크기: 균열은 폭 2m의 틈, 바위는 협곡 폭 전체를 막는 장벽.
glm::vec3 ObstacleHalfSize(ObstacleType type);

// stageIndex 스테이지로 동물·장애물·플레이어 상태를 모두 초기 값으로 되돌린다(재시작에서도 호출). mode는 건드리지 않는다.
void BuildStage(GameState &state, int stageIndex);

// 체크포인트(지나온 장애물 수) 위치에 탑승 상태로 동물 떼를 다시 배치한다. 체력·장애물 상태는 유지한다.
void SpawnHerd(GameState &state, int checkpoint);
