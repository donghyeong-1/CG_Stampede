#include "logic/Stage.h"
#include "logic/Simulation.h"

// 스테이지 목록: 본 스테이지 1~3, 마지막은 훈련장(튜토리얼).
// 공통 배치 규칙:
//  - 구간 k의 동물은 장애물 k 앞에서 맞는 동물(CounterAnimal)로 갈아탈 수 있게, 구간 시작(장애물 k-1 뒤 3m)에서 사거리 안에 둔다.
//  - 다음 구간의 동물은 장애물 너머로 점프해 건너뛸 수 없도록 장애물 앞에서는 사거리(JUMP_RANGE) 밖에 둔다.
//  - 통나무는 기다리는 동물 자리와 복귀 지점(x=0, 장애물 뒤 3m)을 피해 놓는다.
//  - 코끼리를 타고 불길을 지난 뒤 만나는 동물은 코끼리(2.6m/s)가 따라잡을 수 있게 느리게(2.6) 둔다.
const StageDef STAGES[]{
    {
        "불타는 협곡",
        100.0f,
        AnimalType::Bison,
        2.0f,
        // 균열과 바위가 번갈아 나온다.
        {
            {ObstacleType::Crack, 25.0f},
            {ObstacleType::Rock, 45.0f},
            {ObstacleType::Crack, 65.0f},
            {ObstacleType::Rock, 85.0f},
        },
        // 배치 규칙:
        //  - 구간 0(균열 앞): 시작은 들소. 균열 전에 가젤로 갈아타야 한다.
        //  - 구간 1(균열~바위): 균열 건너편에서 기다리다가 플레이어가 건너오면 달린다. 들소로 갈아타야 한다.
        //  - 구간 2·3: 같은 패턴을 한 번 더(균열 → 바위). 구간 4는 출구까지 함께 달리는 동물.
        //  - 다음 구간의 동물은 장애물 너머로 점프해 건너뛸 수 없도록 사거리(JUMP_RANGE) 밖에 둔다.
        {
            {AnimalType::Gazelle, -2.2f, 6.0f, 2.9f, 0},
            {AnimalType::Bison, 2.2f, 8.0f, 2.8f, 0},
            {AnimalType::Gazelle, 1.0f, 12.0f, 2.9f, 0},
            {AnimalType::Bison, -1.5f, 15.0f, 2.8f, 0},
            {AnimalType::Gazelle, -2.8f, 18.0f, 3.0f, 0},

            {AnimalType::Bison, -2.0f, 34.0f, 2.8f, 1},
            {AnimalType::Gazelle, 2.5f, 35.5f, 2.9f, 1},
            {AnimalType::Bison, 1.2f, 37.5f, 2.8f, 1},

            {AnimalType::Gazelle, -1.5f, 52.0f, 2.9f, 2},
            {AnimalType::Bison, 2.0f, 54.0f, 2.8f, 2},
            {AnimalType::Gazelle, 2.6f, 56.5f, 2.9f, 2},

            {AnimalType::Bison, 1.8f, 73.0f, 2.8f, 3},
            {AnimalType::Gazelle, -2.4f, 75.0f, 2.9f, 3},
            {AnimalType::Bison, -0.8f, 77.5f, 2.8f, 3},

            {AnimalType::Gazelle, -1.5f, 92.0f, 3.0f, 4},
            {AnimalType::Bison, 2.0f, 94.0f, 2.9f, 4},
        },
        // 불붙은 통나무: 기다리는 동물 자리와 복귀 지점(x=0, 장애물 뒤 3m)을 피해 놓는다.
        {{0.3f, 14.0f}, {-2.3f, 20.0f}, {2.4f, 31.5f}, {-2.4f, 50.5f}, {-2.4f, 71.0f}, {0.0f, 96.0f}},
        {1.0f, 0.95f, 0.80f}, // 시작: 따뜻한 낮빛.
        {1.0f, 0.55f, 0.35f}, // 끝: 산불의 붉은빛(수업 조명 식으로 바꾼 뒤 화면 밝기에 맞춘 값).
        {0.62f, 0.38f, 0.26f}, // 산불 연기가 낀 하늘색.
        0,                     // 흙 바닥.
        {0.56f, 0.32f, 0.21f}, // 붉은 흙빛 절벽.
        35.0f,
        // 화면: 연기 낀 낮 → 노을. 해가 출구 쪽 하늘에서 낮아지며 붉어진다.
        {0.45f, 0.48f, 0.58f}, {0.36f, 0.22f, 0.30f}, // 하늘 위쪽: 연기 낀 푸른 회색 → 노을의 보랏빛.
        {0.74f, 0.38f, 0.22f},                        // 노을 지평선.
        {0.34f, 0.27f, 0.25f}, 0.7f,                  // 산불 연기 띠.
        25.0f, 40.0f, 40.0f, 14.0f,                   // 해: 높이 40° → 14°.
        false,
        0.38f, 0.45f,                                 // 해가 낮아지는 만큼 주변광을 올린다.
        25.0f, 70.0f, 0.6f,                           // 안개(기존 값).
        1.0f,
        {1.0f, 0.9f, 0.6f},                           // 출구: 따뜻한 햇빛.
    },
    {
        "잿빛 숲",
        130.0f,
        AnimalType::Bison,
        2.0f,
        // 불길 → 균열 → 불길 → 바위 → 균열 → 불길.
        {
            {ObstacleType::FireWall, 22.0f},
            {ObstacleType::Crack, 42.0f},
            {ObstacleType::FireWall, 61.0f},
            {ObstacleType::Rock, 80.0f},
            {ObstacleType::Crack, 99.0f},
            {ObstacleType::FireWall, 117.0f},
        },
        {
            {AnimalType::Elephant, -2.2f, 6.0f, 2.6f, 0}, // 구간 0: 불길 앞, 코끼리로.
            {AnimalType::Gazelle, 2.2f, 9.0f, 2.9f, 0},
            {AnimalType::Elephant, 1.6f, 13.0f, 2.6f, 0},

            {AnimalType::Gazelle, -1.8f, 28.5f, 2.6f, 1}, // 구간 1: 균열 앞, 가젤로.
            {AnimalType::Bison, 2.2f, 31.0f, 2.6f, 1},
            {AnimalType::Gazelle, 1.6f, 33.5f, 2.6f, 1},

            {AnimalType::Elephant, -1.6f, 49.5f, 2.6f, 2}, // 구간 2: 불길 앞, 코끼리로.
            {AnimalType::Gazelle, 2.4f, 52.0f, 2.9f, 2},

            {AnimalType::Bison, 1.2f, 67.5f, 2.6f, 3}, // 구간 3: 바위 앞, 들소로.
            {AnimalType::Elephant, -2.2f, 70.5f, 2.6f, 3},

            {AnimalType::Gazelle, -1.4f, 87.0f, 2.8f, 4}, // 구간 4: 균열 앞, 가젤로.
            {AnimalType::Bison, 2.2f, 89.5f, 2.8f, 4},

            {AnimalType::Elephant, 1.4f, 106.5f, 2.6f, 5}, // 구간 5: 불길 앞, 코끼리로.
            {AnimalType::Gazelle, -2.2f, 109.0f, 2.9f, 5},

            {AnimalType::Bison, -1.5f, 124.0f, 2.8f, 6}, // 구간 6: 출구까지.
        },
        {{-0.3f, 11.0f}, {2.4f, 18.5f}, {-2.4f, 37.0f}, {2.4f, 56.0f}, {0.4f, 74.0f}, {-2.4f, 94.0f}, {2.4f, 113.0f}, {0.0f, 127.5f}},
        {0.50f, 0.58f, 0.85f}, // 밤: 약하고 푸른 달빛.
        {0.46f, 0.52f, 0.80f},
        {0.22f, 0.13f, 0.13f}, // 숲불이 비치는 붉은 밤 지평선.
        1,                     // 재 덮인 땅.
        {0.30f, 0.24f, 0.22f}, // 불탄 나무가 늘어선 어두운 벽.
        50.0f,
        // 화면: 밤. 달빛은 약하고 불빛이 주인공이다. 주변광을 높여 길·동물·통나무는 항상 보이게 한다.
        {0.04f, 0.05f, 0.13f}, {0.05f, 0.05f, 0.12f}, // 짙은 밤하늘.
        {0.28f, 0.13f, 0.10f},
        {0.20f, 0.13f, 0.12f}, 0.75f,                 // 불빛을 받은 연기 띠.
        25.0f, 35.0f, 42.0f, 32.0f,                   // 달: 출구 쪽 하늘.
        true,
        0.55f, 0.55f,
        16.0f, 50.0f, 0.65f,                          // 숲: 가깝고 짙은 안개.
        1.6f,
        {0.75f, 0.88f, 1.0f},                         // 출구: 숲을 벗어나는 푸르고 밝은 빛.
    },
    {
        "새벽 강기슭",
        160.0f,
        AnimalType::Bison,
        2.0f,
        // 강 → 바위 → 불길 → 균열 → 강 → 바위 → 불길.
        {
            {ObstacleType::River, 22.0f},
            {ObstacleType::Rock, 44.0f},
            {ObstacleType::FireWall, 64.0f},
            {ObstacleType::Crack, 84.0f},
            {ObstacleType::River, 105.0f},
            {ObstacleType::Rock, 126.0f},
            {ObstacleType::FireWall, 146.0f},
        },
        {
            {AnimalType::Hippo, -2.2f, 6.0f, 2.7f, 0}, // 구간 0: 강 앞, 하마로.
            {AnimalType::Gazelle, 2.2f, 9.0f, 2.9f, 0},
            {AnimalType::Hippo, 1.8f, 11.0f, 2.7f, 0},

            {AnimalType::Bison, -1.6f, 30.5f, 2.6f, 1}, // 구간 1: 바위 앞, 들소로.
            {AnimalType::Gazelle, 2.2f, 33.0f, 2.9f, 1},

            {AnimalType::Elephant, -1.4f, 51.0f, 2.6f, 2}, // 구간 2: 불길 앞, 코끼리로.
            {AnimalType::Hippo, 2.2f, 53.5f, 2.7f, 2},

            {AnimalType::Gazelle, 1.6f, 70.5f, 2.6f, 3}, // 구간 3: 균열 앞, 가젤로.
            {AnimalType::Bison, -2.2f, 73.0f, 2.6f, 3},

            {AnimalType::Hippo, -1.6f, 91.0f, 2.7f, 4}, // 구간 4: 강 앞, 하마로.
            {AnimalType::Elephant, 2.2f, 93.5f, 2.6f, 4},

            {AnimalType::Bison, 1.4f, 113.5f, 2.6f, 5}, // 구간 5: 바위 앞, 들소로.
            {AnimalType::Gazelle, -2.2f, 116.0f, 2.9f, 5},

            {AnimalType::Elephant, -1.4f, 133.0f, 2.6f, 6}, // 구간 6: 불길 앞, 코끼리로.

            {AnimalType::Gazelle, 1.5f, 153.0f, 2.9f, 7}, // 구간 7: 출구까지.
        },
        {{-0.3f, 15.5f}, {-2.4f, 40.5f}, {2.4f, 58.0f}, {-0.4f, 77.5f}, {2.4f, 81.0f}, {0.3f, 97.5f},
         {-2.4f, 121.0f}, {2.4f, 139.0f}, {-0.3f, 157.0f}},
        {1.0f, 0.50f, 0.30f},  // 시작: 산불의 붉은빛.
        {0.85f, 0.92f, 1.0f},  // 끝: 산불에서 벗어난 새벽의 푸르고 밝은 빛.
        {0.66f, 0.50f, 0.44f}, // 해 뜨기 전 붉은 새벽 지평선.
        2,                     // 젖은 풀밭.
        {0.45f, 0.38f, 0.30f}, // 젖은 흙빛 절벽.
        65.0f,
        // 화면: 새벽. 해가 출구 쪽 지평선에서 떠오르며 밝아진다.
        {0.30f, 0.34f, 0.52f}, {0.45f, 0.62f, 0.85f}, // 하늘 위쪽: 어스름 → 맑은 아침.
        {0.88f, 0.80f, 0.66f},                        // 금빛 아침 지평선.
        {0.95f, 0.76f, 0.72f}, 0.6f,                  // 분홍빛 구름.
        5.0f, 15.0f, 2.0f, 30.0f,                     // 해: 지평선 2° → 30°.
        false,
        0.45f, 0.36f,
        32.0f, 90.0f, 0.45f,                          // 강기슭: 멀고 옅은 안개.
        1.0f,
        {1.0f, 0.95f, 0.8f},
    },
    {
        "훈련장",
        60.0f,
        AnimalType::Bison,
        2.0f,
        // 통나무 → 균열 → 바위. 단계마다 필요한 동물이 플레이어 옆에서 같은 빠르기(3.0)로 함께 달린다.
        {
            {ObstacleType::Crack, 30.0f},
            {ObstacleType::Rock, 46.0f},
        },
        {
            {AnimalType::Gazelle, -2.6f, 3.0f, 3.0f, 0}, // 갈아타기·도약 단계용 가젤.
            {AnimalType::Gazelle, 2.6f, 5.0f, 3.0f, 0},

            {AnimalType::Bison, -2.4f, 35.5f, 3.0f, 1}, // 돌진 단계용 들소.
            {AnimalType::Bison, 2.4f, 37.0f, 3.0f, 1},

            {AnimalType::Gazelle, -2.0f, 52.0f, 3.0f, 2},
        },
        {{0.0f, 14.0f}}, // 피하기 단계의 통나무(조향 단계를 마친 뒤 만난다).
        {1.0f, 0.97f, 0.90f}, // 밝은 낮빛 고정.
        {1.0f, 0.97f, 0.90f},
        {0.60f, 0.72f, 0.85f}, // 맑은 하늘.
        0,                     // 흙.
        {0.60f, 0.42f, 0.30f},
        60.0f,
        // 화면: 밝은 낮 고정.
        {0.32f, 0.52f, 0.85f}, {0.32f, 0.52f, 0.85f},
        {0.60f, 0.72f, 0.85f},
        {1.0f, 1.0f, 1.0f}, 0.7f,                     // 흰 구름.
        30.0f, 30.0f, 60.0f, 60.0f,
        false,
        0.33f, 0.33f,
        30.0f, 80.0f, 0.5f,
        1.0f,
        {1.0f, 0.95f, 0.75f},
    },
};
const int STAGE_COUNT = static_cast<int>(std::size(STAGES));

const StageDef &CurrentStage(const GameState &state)
{
    return STAGES[std::clamp(state.stageIndex, 0, STAGE_COUNT - 1)];
}

glm::vec3 ObstacleHalfSize(ObstacleType type)
{
    switch (type)
    {
    case ObstacleType::Crack: return {CANYON_HALF_WIDTH, 0.1f, 1.0f};            // 폭 2m의 틈.
    case ObstacleType::Rock: return {CANYON_HALF_WIDTH, 1.2f, 0.8f};             // 협곡을 막는 바위 장벽.
    case ObstacleType::FireWall: return {CANYON_HALF_WIDTH, 1.5f, 0.6f};         // 불길 장벽.
    case ObstacleType::River: return {CANYON_HALF_WIDTH, 0.1f, RIVER_HALF_LENGTH}; // 길이 6m의 강(점프 사거리보다 길다).
    }
    return {CANYON_HALF_WIDTH, 1.0f, 1.0f};
}

// 동물 종류별 충돌·피킹 상자 반크기.
static glm::vec3 AnimalHalfSize(AnimalType type)
{
    switch (type)
    {
    case AnimalType::Gazelle: return {0.4f, 0.7f, 0.8f};
    case AnimalType::Bison: return {0.55f, 0.85f, 1.1f};
    case AnimalType::Elephant: return {0.7f, 1.0f, 1.3f};
    case AnimalType::Hippo: return {0.65f, 0.6f, 1.2f};
    }
    return {0.5f, 0.8f, 1.0f};
}

Animal MakeAnimal(int id, AnimalType type, float x, float z, float speed, int segment)
{
    Animal animal;
    animal.id = id;
    animal.type = type;
    animal.position = {x, 0.0f, z};
    animal.speed = speed;
    animal.segment = segment;
    animal.halfSize = AnimalHalfSize(type);
    return animal;
}

void SpawnHerd(GameState &state, int checkpoint)
{
    const StageDef &stage = CurrentStage(state);
    state.animals.clear();
    state.hoveredAnimalId = -1;

    // 복귀 시 타고 있을 동물: 시작은 스테이지의 시작 동물, 장애물 뒤는 그 장애물에 맞는 동물(그 동물로 지나왔다).
    AnimalType mountType = stage.startAnimal;
    float mountZ = stage.startZ;
    if (checkpoint > 0 && static_cast<size_t>(checkpoint) <= state.obstacles.size())
    {
        const Obstacle &passed = state.obstacles[static_cast<size_t>(checkpoint) - 1];
        mountType = CounterAnimal(passed.type);
        mountZ = passed.position.z + passed.halfSize.z + CHECKPOINT_MARGIN;
    }
    int nextId = 0;
    state.animals.push_back(MakeAnimal(nextId++, mountType, 0.0f, mountZ, 3.0f, 0));
    for (const AnimalSpawn &spawn : stage.animals)
    {
        if (spawn.segment < checkpoint) { continue; } // 이미 지나온 구간의 동물은 다시 만들지 않는다.
        state.animals.push_back(MakeAnimal(nextId++, spawn.type, spawn.x, spawn.z, spawn.speed, spawn.segment));
    }

    PlayerState &player = state.player;
    player.mountedAnimalId = state.animals[0].id;
    player.isJumping = false;
    player.jumpTargetId = -1;
    player.jumpTime = 0.0f;
    player.abilityActive = false;
    player.abilityTimeLeft = 0.0f;
    player.abilityCooldownLeft = 0.0f;
    player.respawnTimer = 0.0f;
    player.hurtCause = HurtCause::None;
    player.checkpoint = checkpoint;
    player.position = RiderPosition(state.animals[0]);
}

void BuildStage(GameState &state, int stageIndex)
{
    state.stageIndex = std::clamp(stageIndex, 0, STAGE_COUNT - 1);
    const StageDef &stage = CurrentStage(state);
    state.stageLength = stage.length;
    // 구간: 아직 갈림길이 없으므로 스테이지 전체가 한 구간이다(plan_v3.md의 규칙 작업에서 여러 구간으로 나눈다).
    state.legCount = 1;
    state.legIndex = 0;
    state.legs[0] = TrackLeg{0.0f, stage.length, 0};
    state.resultSuccess = false;
    state.time = 0.0f;
    state.notice.clear();
    state.noticeLeft = 0.0f;

    // 장애물은 정의 순서(z 오름차순)대로 넣는다(체크포인트 번호 = 지나온 장애물 수).
    state.obstacles.clear();
    for (const ObstacleSpawn &spawn : stage.obstacles)
    {
        Obstacle obstacle;
        obstacle.type = spawn.type;
        obstacle.position = {0.0f, 0.0f, spawn.z};
        obstacle.halfSize = ObstacleHalfSize(spawn.type);
        state.obstacles.push_back(obstacle);
    }

    state.hazards.clear();
    for (const LogSpawn &log : stage.logs)
    {
        Hazard hazard;
        hazard.position = {log.x, 0.0f, log.z};
        state.hazards.push_back(hazard);
    }

    state.player = PlayerState{};
    SpawnHerd(state, 0);

    // 튜토리얼: 훈련장이면 조향 단계부터 시작하고 첫 안내 패널을 띄운다.
    TutorialState &tutorial = state.tutorial;
    tutorial = TutorialState{};
    if (state.stageIndex == TUTORIAL_STAGE)
    {
        tutorial.active = true;
        tutorial.step = TutorialStep::Steer;
        tutorial.panelOpen = true;
        tutorial.stepStartZ = state.player.position.z;
        tutorial.lastMountId = state.player.mountedAnimalId;
        tutorial.lastMountX = state.animals[0].position.x;
    }
    state.stars = 0;
    state.newRecord = false;
}

int ComputeStars(const GameState &state)
{
    if (!state.resultSuccess) { return 0; }
    int stars = 1; // 클리어.
    if (state.player.hp >= STAR_HP_REQUIRED) { ++stars; }
    if (state.time <= CurrentStage(state).starTime) { ++stars; }
    return stars;
}

void ApplyClearToSave(GameState &state)
{
    if (!state.resultSuccess) { return; }
    SaveData &save = state.save;
    state.stars = ComputeStars(state);
    if (state.stageIndex >= PLAY_STAGE_COUNT) // 훈련장.
    {
        save.tutorialDone = true;
        state.newRecord = false;
        return;
    }
    int index = state.stageIndex;
    save.unlockedStages = std::max(save.unlockedStages, std::min(index + 2, PLAY_STAGE_COUNT)); // 다음 스테이지를 연다.
    state.newRecord = save.bestTime[index] <= 0.0f || state.time < save.bestTime[index];
    if (state.newRecord) { save.bestTime[index] = state.time; } // 더 빠를 때만 갱신.
    save.bestStars[index] = std::max(save.bestStars[index], state.stars); // 더 많을 때만 갱신.
    state.bestTime = save.bestTime[index];
}
