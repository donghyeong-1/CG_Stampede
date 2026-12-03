#include "logic/Stage.h"

// 스테이지 목록. 지금은 1개(불타는 협곡)만 있다.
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
        {1.0f, 0.45f, 0.25f}, // 끝: 산불의 붉은빛.
        {0.62f, 0.38f, 0.26f}, // 산불 연기가 낀 하늘색.
        0,                     // 흙 바닥.
        {0.56f, 0.32f, 0.21f}, // 붉은 흙빛 절벽.
    },
};
const int STAGE_COUNT = static_cast<int>(std::size(STAGES));

const StageDef &CurrentStage(const GameState &state)
{
    return STAGES[std::clamp(state.stageIndex, 0, STAGE_COUNT - 1)];
}

glm::vec3 ObstacleHalfSize(ObstacleType type)
{
    return type == ObstacleType::Crack ? glm::vec3(CANYON_HALF_WIDTH, 0.1f, 1.0f) : glm::vec3(CANYON_HALF_WIDTH, 1.2f, 0.8f);
}

// 동물 하나를 만든다. 충돌·피킹 상자 크기는 종류마다 정해져 있다.
static Animal MakeAnimal(int id, AnimalType type, float x, float z, float speed, int segment)
{
    Animal animal;
    animal.id = id;
    animal.type = type;
    animal.position = {x, 0.0f, z};
    animal.speed = speed;
    animal.segment = segment;
    animal.halfSize = type == AnimalType::Gazelle ? glm::vec3(0.4f, 0.7f, 0.8f) : glm::vec3(0.55f, 0.85f, 1.1f);
    return animal;
}

void SpawnHerd(GameState &state, int checkpoint)
{
    const StageDef &stage = CurrentStage(state);
    state.animals.clear();
    state.hoveredAnimalId = -1;

    // 복귀 시 타고 있을 동물: 시작은 스테이지의 시작 동물, 균열 뒤는 가젤(균열을 넘은 동물), 바위 뒤는 들소.
    AnimalType mountType = stage.startAnimal;
    float mountZ = stage.startZ;
    if (checkpoint > 0 && static_cast<size_t>(checkpoint) <= state.obstacles.size())
    {
        const Obstacle &passed = state.obstacles[static_cast<size_t>(checkpoint) - 1];
        mountType = passed.type == ObstacleType::Crack ? AnimalType::Gazelle : AnimalType::Bison;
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
}
