#include "logic/Stage.h"
#include "logic/Record.h"
#include "logic/Simulation.h"

// 각 장애물 앞에 맞는 동물 두 마리를 둔다. 다음 동물 떼는 바로 앞 장애물의 뒷면을 기준으로 놓는다.
static TrackLegDef MakeLeg(float length, ObstacleType first, float firstZ, ObstacleType second, float secondZ,
                           float herdZ, const std::vector<LogSpawn> &logs)
{
    float secondHerdZ = firstZ + ObstacleHalfSize(first).z + CHECKPOINT_MARGIN + 3.5f;
    return {
        length,
        {{first, firstZ}, {second, secondZ}},
        {
            {CounterAnimal(first), -2.2f, herdZ, 2.6f, 0},
            {CounterAnimal(first), 1.6f, herdZ + 2.0f, 2.6f, 0},
            {CounterAnimal(second), -1.6f, secondHerdZ, 2.6f, 1},
            {CounterAnimal(second), 2.0f, secondHerdZ + 2.0f, 2.6f, 1},
        },
        logs,
    };
}

// 양쪽 길의 장애물·동물을 같게 둔다(맞바꾸지 않는다).
static TrackLegDef SameBothWays(TrackLegDef leg)
{
    leg.sameBothWays = true;
    return leg;
}

TrackLegDef WithHardSide(TrackLegDef leg, int hardTurn, const BabySpawn &baby, const std::vector<LogSpawn> &hardLogs,
                         const std::vector<OncomerSpawn> &oncomers)
{
    leg.hardTurn = hardTurn;
    leg.hasBaby = true;
    leg.baby = baby;
    leg.hardLogs = hardLogs;
    leg.oncomers = oncomers;
    return leg;
}

// 스테이지 선택 카드는 어느 길에서든 만날 수 있는 동물을 보여 준다.
static StageDef WithStageAnimals(StageDef stage)
{
    bool present[ANIMAL_TYPE_COUNT]{};
    for (int leg = 0; leg < static_cast<int>(stage.legs.size()); ++leg)
    {
        for (int turn : {-1, 1})
        {
            for (const AnimalSpawn &spawn : StageLegForTurn(stage, leg, turn).animals)
            {
                int type = static_cast<int>(spawn.type);
                if (present[type]) { continue; }
                present[type] = true;
                stage.animals.push_back(spawn);
            }
        }
    }
    return stage;
}

// 본 스테이지의 구간 순서: 가르치기 → 익히기 → 꼬기 → 시험. 훈련장은 한 구간 그대로다.
const StageDef STAGES[]{
    WithStageAnimals({
        "불타는 협곡",
        240.0f,
        AnimalType::Bison,
        2.0f,
        {
            MakeLeg(60.0f, ObstacleType::Crack, 21.0f, ObstacleType::Rock, 36.0f, 6.0f, {{0.3f, 13.5f}, {-2.4f, 48.0f}}),
            // 험한 길(WithHardSide): 방향, 아기(종류, x, z), 더 놓는 통나무(x, z), 마주 오는 동물(종류, 줄 x, 서 있는 z).
            // 쉬운 길은 통나무 0~1개, 마주 오는 동물 없음. 험한 길은 물결(함께 지나가는 마주 오는 동물, 또는 마주 오는 동물 + 통나무 벽)과
            // 좌우를 번갈아 놓은 통나무를 더하고, 아기는 마지막 위험을 피해 가 있게 되는 쪽의 반대편 길가에 둔다.
            // 규칙은 LegLayout.cpp의 CheckHazards가 검사한다(위치는 그 검사를 통과하는 자리 가운데 좌우로 가장 많이 움직이게 하는 것을 골랐다).
            // 위험 점수(통나무 + 마주 오는 동물 × 2) 험한/쉬운: 5/1, 6/0, 8/0. 첫 갈림길은 연습 자리라 물결 1번에 1마리다.
            WithHardSide(MakeLeg(60.0f, ObstacleType::Crack, 18.0f, ObstacleType::Rock, 36.0f, 7.5f, {{-1.8f, 28.25f}}),
                         -1, {AnimalType::Gazelle, -BABY_SIDE_X, 39.0f}, {{-0.6f, 10.5f}, {2.5f, 19.75f}}, {{AnimalType::Bison, 0.1f, 30.5f}}),
            // 갈림길 2는 양쪽 장애물이 같다(바위가 먼저라 갈림길 1에서 타고 온 들소로 바로 넘는다. 균열이 먼저면 입구에서 가젤로 갈아타야 해
            // 빠른 무리를 놓친다). 쉬운 쪽과 험한 쪽의 차이는 통나무·마주 오는 동물·아기뿐이다.
            WithHardSide(SameBothWays(MakeLeg(60.0f, ObstacleType::Rock, 14.0f, ObstacleType::Crack, 36.0f, 7.5f, {})),
                         1, {AnimalType::Bison, -BABY_SIDE_X, 39.0f}, {{1.9f, 15.25f}, {-2.2f, 24.5f}},
                         {{AnimalType::Bison, -0.4f, 25.5f}, {AnimalType::Bison, 0.5f, 33.5f}}),
            WithHardSide(MakeLeg(60.0f, ObstacleType::Crack, 21.0f, ObstacleType::Rock, 43.0f, 7.5f, {}),
                         -1, {AnimalType::Gazelle, -BABY_SIDE_X, 40.0f}, {{0.0f, 12.5f}, {-2.0f, 31.0f}},
                         {{AnimalType::Bison, 2.85f, 32.75f}, {AnimalType::Bison, 0.9f, 32.75f}, {AnimalType::Bison, 0.7f, 40.75f}}),
        },
        {1.0f, 0.95f, 0.80f}, // 시작: 따뜻한 낮빛.
        {1.0f, 0.55f, 0.35f}, // 끝: 산불의 붉은빛(수업 조명 식으로 바꾼 뒤 화면 밝기에 맞춘 값).
        {0.62f, 0.38f, 0.26f}, // 산불 연기가 낀 하늘색.
        0,                     // 흙 바닥.
        {0.56f, 0.32f, 0.21f}, // 붉은 흙빛 절벽.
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
        true,
    }),
    WithStageAnimals({
        "잿빛 숲",
        260.0f,
        AnimalType::Bison,
        2.0f,
        {
            MakeLeg(65.0f, ObstacleType::FireWall, 22.0f, ObstacleType::Crack, 41.0f, 6.0f, {{-0.3f, 14.0f}, {2.4f, 50.0f}}),
            // 위험 점수 험한/쉬운: 6/0, 8/0, 10/0. 마지막 갈림길의 가운데 물결은 숲의 코끼리 두 마리다.
            WithHardSide(MakeLeg(65.0f, ObstacleType::FireWall, 17.0f, ObstacleType::Rock, 41.0f, 7.5f, {}),
                         1, {AnimalType::Elephant, -BABY_SIDE_X, 45.0f}, {{0.0f, 12.0f}, {-2.0f, 30.0f}},
                         {{AnimalType::Bison, 1.9f, 30.5f}, {AnimalType::Bison, 0.5f, 38.25f}}),
            WithHardSide(MakeLeg(65.0f, ObstacleType::Rock, 21.0f, ObstacleType::FireWall, 36.0f, 7.5f, {}),
                         -1, {AnimalType::Bison, -BABY_SIDE_X, 44.75f}, {{-1.2f, 12.0f}, {2.0f, 22.25f}},
                         {{AnimalType::Bison, -0.6f, 33.25f}, {AnimalType::Bison, -2.55f, 47.0f}, {AnimalType::Bison, -0.55f, 47.0f}}),
            WithHardSide(MakeLeg(65.0f, ObstacleType::Crack, 24.0f, ObstacleType::FireWall, 49.0f, 7.5f, {}),
                         1, {AnimalType::Hippo, -BABY_SIDE_X, 43.0f}, {{0.0f, 11.0f}, {-2.4f, 34.0f}},
                         {{AnimalType::Bison, -2.5f, 21.5f}, {AnimalType::Elephant, 2.45f, 36.0f}, {AnimalType::Elephant, 0.2f, 36.0f},
                          {AnimalType::Bison, 0.25f, 43.75f}}),
        },
        {0.50f, 0.58f, 0.85f}, // 밤: 약하고 푸른 달빛.
        {0.46f, 0.52f, 0.80f},
        {0.22f, 0.13f, 0.13f}, // 숲불이 비치는 붉은 밤 지평선.
        1,                     // 재 덮인 땅.
        {0.30f, 0.24f, 0.22f}, // 불탄 나무가 늘어선 어두운 벽.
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
    }),
    WithStageAnimals({
        "새벽 강기슭",
        280.0f,
        AnimalType::Bison,
        2.0f,
        {
            MakeLeg(70.0f, ObstacleType::River, 22.0f, ObstacleType::Rock, 44.0f, 6.0f, {{-0.3f, 14.0f}, {2.4f, 58.0f}}),
            // 위험 점수 험한/쉬운: 8/0, 9/0, 12/0. 강기슭이라 뒤쪽 물결 일부는 하마 두 마리다.
            WithHardSide(MakeLeg(70.0f, ObstacleType::FireWall, 26.0f, ObstacleType::Crack, 45.0f, 7.5f, {}),
                         1, {AnimalType::Hippo, -BABY_SIDE_X, 50.0f}, {{2.0f, 12.25f}, {-2.4f, 20.75f}},
                         {{AnimalType::Bison, -0.5f, 21.5f}, {AnimalType::Bison, -2.6f, 41.75f}, {AnimalType::Bison, -0.55f, 41.75f}}),
            WithHardSide(MakeLeg(70.0f, ObstacleType::Rock, 22.0f, ObstacleType::River, 41.0f, 7.5f, {}),
                         1, {AnimalType::Elephant, BABY_SIDE_X, 50.0f}, {{-0.6f, 11.5f}, {2.6f, 24.75f}, {-1.8f, 33.25f}},
                         {{AnimalType::Bison, 0.05f, 33.5f}, {AnimalType::Hippo, 2.5f, 52.25f}, {AnimalType::Hippo, 0.45f, 52.25f}}),
            WithHardSide(MakeLeg(70.0f, ObstacleType::Rock, 23.0f, ObstacleType::Crack, 52.0f, 7.5f, {}),
                         -1, {AnimalType::Gazelle, -BABY_SIDE_X, 48.75f}, {{0.0f, 15.25f}, {-2.0f, 39.75f}},
                         {{AnimalType::Bison, -2.55f, 34.5f}, {AnimalType::Bison, -0.95f, 34.5f}, {AnimalType::Hippo, 2.5f, 41.75f},
                          {AnimalType::Hippo, 0.45f, 41.75f}, {AnimalType::Bison, 0.65f, 49.25f}}),
        },
        {1.0f, 0.50f, 0.30f},  // 시작: 산불의 붉은빛.
        {0.85f, 0.92f, 1.0f},  // 끝: 산불에서 벗어난 새벽의 푸르고 밝은 빛.
        {0.66f, 0.50f, 0.44f}, // 해 뜨기 전 붉은 새벽 지평선.
        2,                     // 젖은 풀밭.
        {0.45f, 0.38f, 0.30f}, // 젖은 흙빛 절벽.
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
    }),
    WithStageAnimals({
        "훈련장",
        60.0f,
        AnimalType::Bison,
        2.0f,
        {{
            60.0f,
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
        }},
        {1.0f, 0.97f, 0.90f}, // 밝은 낮빛 고정.
        {1.0f, 0.97f, 0.90f},
        {0.60f, 0.72f, 0.85f}, // 맑은 하늘.
        0,                     // 흙.
        {0.60f, 0.42f, 0.30f},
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
    }),
};
const int STAGE_COUNT = static_cast<int>(std::size(STAGES));
static StageDef recordStage{};

const StageDef &CurrentStage(const GameState &state)
{
    if (state.playMode == PlayMode::Record && !recordStage.legs.empty()) { return recordStage; }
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

static ObstacleType MirrorObstacle(ObstacleType type)
{
    switch (type)
    {
    case ObstacleType::Crack: return ObstacleType::Rock;
    case ObstacleType::Rock: return ObstacleType::Crack;
    case ObstacleType::FireWall: return ObstacleType::River;
    case ObstacleType::River: return ObstacleType::FireWall;
    }
    return type;
}

static AnimalType MirrorAnimal(AnimalType type)
{
    switch (type)
    {
    case AnimalType::Gazelle: return CounterAnimal(ObstacleType::Rock);
    case AnimalType::Bison: return CounterAnimal(ObstacleType::Crack);
    case AnimalType::Elephant: return CounterAnimal(ObstacleType::River);
    case AnimalType::Hippo: return CounterAnimal(ObstacleType::FireWall);
    }
    return type;
}

TrackLegDef MirrorLeg(const TrackLegDef &leg)
{
    TrackLegDef mirrored = leg;
    for (ObstacleSpawn &obstacle : mirrored.obstacles) { obstacle.type = MirrorObstacle(obstacle.type); }
    for (AnimalSpawn &animal : mirrored.animals)
    {
        animal.type = MirrorAnimal(animal.type);
        if (animal.segment > 0)
        {
            // 다음 떼는 강을 포함한 앞 장애물의 뒷면과 같은 간격을 유지한다.
            size_t previous = static_cast<size_t>(animal.segment - 1);
            animal.z += ObstacleHalfSize(mirrored.obstacles[previous].type).z - ObstacleHalfSize(leg.obstacles[previous].type).z;
        }
    }
    return mirrored;
}

static bool IsMirrored(const StageDef &stage, int leg, int turn)
{
    return turn > 0 && leg > 0 && !(leg == 1 && stage.sameFirstFork) && !stage.legs[leg].sameBothWays;
}

TrackLegDef StageLegForTurn(const StageDef &stage, int leg, int turn)
{
    return ResolveLeg(stage.legs[static_cast<size_t>(leg)], IsMirrored(stage, leg, turn), turn);
}

TrackLegDef ResolveLeg(const TrackLegDef &definition, bool mirrored, int turn)
{
    TrackLegDef result = mirrored ? MirrorLeg(definition) : definition;
    // 험한 쪽이면 더 놓는 통나무를 합치고(z 순서 유지), 쉬운 쪽이면 마주 오는 동물과 아기를 뺀다.
    bool hard = definition.hardTurn != 0 && turn == definition.hardTurn;
    if (hard)
    {
        result.logs.insert(result.logs.end(), definition.hardLogs.begin(), definition.hardLogs.end());
        std::sort(result.logs.begin(), result.logs.end(), [](const LogSpawn &a, const LogSpawn &b) { return a.z < b.z; });
    }
    else
    {
        result.oncomers.clear();
        result.hasBaby = false;
    }
    result.hardLogs.clear();
    return result;
}

float NextForkDistance(const GameState &state)
{
    if (state.legIndex + 1 >= state.legCount) { return -1.0f; }
    return std::max(0.0f, state.legs[state.legIndex].zEnd - state.player.position.z);
}

bool NextForkObstacle(const GameState &state, int turn, ObstacleType &type)
{
    int next = state.legIndex + 1;
    if (next >= state.legCount) { return false; }
    const StageDef &stage = CurrentStage(state);
    const TrackLegDef &leg = stage.legs[static_cast<size_t>(next)];
    if (leg.obstacles.empty()) { return false; }
    ObstacleType first = leg.obstacles.front().type;
    type = IsMirrored(stage, next, turn) ? MirrorObstacle(first) : first;
    return true;
}

int CurrentLegIndex(const GameState &state)
{
    return state.legIndex;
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

// 구간 첫 장애물 번호. segment와 checkpoint는 스테이지 전체에서 지나온 장애물 수다.
static int FirstObstacleInLeg(const StageDef &stage, int leg)
{
    int index = 0;
    for (int i = 0; i < leg; ++i) { index += static_cast<int>(stage.legs[i].obstacles.size()); }
    return index;
}

static Obstacle MakeObstacle(const ObstacleSpawn &spawn, float legStart)
{
    Obstacle obstacle;
    obstacle.type = spawn.type;
    obstacle.position = {0.0f, 0.0f, legStart + spawn.z};
    obstacle.halfSize = ObstacleHalfSize(spawn.type);
    return obstacle;
}

// 고른 구간의 마주 달려오는 동물을 놓는다(쉬운 쪽은 비어 있다). 이전 구간의 것은 지운다.
static void PlaceLegOncomers(GameState &state, const TrackLegDef &leg, const TrackLeg &track)
{
    state.oncomers.clear();
    for (const OncomerSpawn &spawn : leg.oncomers)
    {
        Oncomer oncomer;
        oncomer.type = spawn.type;
        oncomer.position = {spawn.x, 0.0f, track.zStart + spawn.z};
        oncomer.halfSize = AnimalHalfSize(spawn.type);
        oncomer.speed = ONCOMER_SPEED;
        oncomer.startZ = oncomer.position.z;
        state.oncomers.push_back(oncomer);
    }
}

// 구간 하나의 통나무를 놓는다. 그 구간에 있던 통나무는 지우고, 전체를 z 순서로 다시 맞춘다(DodgeDirection이 앞에서부터 본다).
static void PlaceLegLogs(GameState &state, const TrackLegDef &leg, const TrackLeg &track)
{
    state.hazards.erase(std::remove_if(state.hazards.begin(), state.hazards.end(),
                                       [&track](const Hazard &h) { return h.position.z >= track.zStart && h.position.z < track.zEnd; }),
                        state.hazards.end());
    for (const LogSpawn &log : leg.logs)
    {
        Hazard hazard;
        hazard.position = {log.x, 0.0f, track.zStart + log.z};
        state.hazards.push_back(hazard);
    }
    std::sort(state.hazards.begin(), state.hazards.end(), [](const Hazard &a, const Hazard &b) { return a.position.z < b.position.z; });
}

static void AddLegAnimals(GameState &state, const TrackLegDef &leg, int checkpoint)
{
    float legStart = state.legs[state.legIndex].zStart;
    for (const AnimalSpawn &spawn : leg.animals)
    {
        int segment = state.legEntryCheckpoint + spawn.segment;
        if (segment < checkpoint) { continue; }
        Animal animal = MakeAnimal(state.nextAnimalId++, spawn.type, spawn.x, legStart + spawn.z, spawn.speed, segment);
        animal.waiting = segment > checkpoint || state.legIndex > 0;
        state.animals.push_back(animal);
    }
}

void EnterNextLeg(GameState &state, int turn)
{
    const Animal *mount = FindAnimal(state, state.player.mountedAnimalId);
    if (!mount || turn == 0 || state.legIndex + 1 >= state.legCount) { return; }

    Animal riderMount = *mount;
    ++state.legIndex;
    TrackLeg &track = state.legs[state.legIndex];
    track.turn = turn;
    const StageDef &stage = CurrentStage(state);
    const TrackLegDef leg = StageLegForTurn(stage, state.legIndex, turn);
    state.legEntryCheckpoint = FirstObstacleInLeg(stage, state.legIndex);
    state.legEntryAnimal = riderMount.type;

    // 구조물과 미니맵에 쓰던 왼쪽 길 예고를 선택한 길로 확정한다. 통나무는 험한 쪽에 더 있으므로 이 구간 것을 새로 놓는다.
    for (size_t i = 0; i < leg.obstacles.size(); ++i)
    {
        state.obstacles[state.legEntryCheckpoint + i] = MakeObstacle(leg.obstacles[i], track.zStart);
    }
    PlaceLegLogs(state, leg, track);
    PlaceLegOncomers(state, leg, track);

    // 탑승 동물만 경계를 지난다. x는 새 길의 가운데에서 다시 센다.
    riderMount.segment = state.legEntryCheckpoint;
    riderMount.position.x = 0.0f;
    state.player.position = RiderPosition(riderMount);
    state.player.checkpoint = state.legEntryCheckpoint;
    state.animals.clear();
    state.animals.push_back(riderMount);
    state.hoveredAnimalId = -1;
    AddLegAnimals(state, leg, state.legEntryCheckpoint);
}

static void SpawnHerdAt(GameState &state, int checkpoint, AnimalType mountType, float mountZ)
{
    const StageDef &stage = CurrentStage(state);
    const TrackLegDef leg = StageLegForTurn(stage, state.legIndex, state.legs[state.legIndex].turn);
    state.animals.clear();
    state.hoveredAnimalId = -1;
    float speed = 3.0f;
    if (state.playMode == PlayMode::Record) { speed *= RecordSpeedScale(state.lap); }
    state.animals.push_back(MakeAnimal(state.nextAnimalId++, mountType, 0.0f, mountZ, speed, state.legEntryCheckpoint));
    AddLegAnimals(state, leg, checkpoint);

    // 마주 오는 동물: 복귀 지점보다 앞에 있던 것은 처음 자리로 되돌려 다시 경고하며 달려오게 한다.
    // 복귀하자마자 켜질 만큼 가까우면(OncomerWakeDistance 안) 피할 틈이 없으므로 지나간 것으로 둔다.
    const Animal &ride = state.animals[0];
    for (Oncomer &oncomer : state.oncomers)
    {
        if (oncomer.startZ <= mountZ) { continue; }
        oncomer.active = false;
        oncomer.activeTime = -1.0f;
        oncomer.position.z = oncomer.startZ;
        float wake = OncomerWakeDistance(oncomer, ride.speed * state.speedScale, ride.halfSize.z);
        oncomer.passed = oncomer.startZ - mountZ <= wake;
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
    player.trick = Trick::None;
    player.trickLeft = 0.0f;
    player.checkpoint = checkpoint;
    player.position = RiderPosition(state.animals[0]);
    ClearInputBuffer(state);
}

void SpawnHerd(GameState &state, int checkpoint)
{
    const StageDef &stage = CurrentStage(state);
    AnimalType mountType = state.legEntryAnimal;
    float mountZ = state.legIndex == 0 ? stage.startZ : state.legs[state.legIndex].zStart + FORK_ENTRY_MARGIN;
    if (checkpoint > state.legEntryCheckpoint && static_cast<size_t>(checkpoint) <= state.obstacles.size())
    {
        const Obstacle &passed = state.obstacles[static_cast<size_t>(checkpoint) - 1];
        mountType = CounterAnimal(passed.type);
        mountZ = passed.position.z + passed.halfSize.z + CHECKPOINT_MARGIN;
    }
    SpawnHerdAt(state, checkpoint, mountType, mountZ);
}

void RespawnBeforeFork(GameState &state)
{
    int checkpoint = state.player.checkpoint;
    AnimalType mountType = state.legEntryAnimal;
    if (checkpoint > state.legEntryCheckpoint) { mountType = CounterAnimal(state.obstacles[checkpoint - 1].type); }
    SpawnHerdAt(state, checkpoint, mountType, state.legs[state.legIndex].zEnd - FORK_LOOKAHEAD);
}

static void BuildStageLayout(GameState &state)
{
    const StageDef &stage = CurrentStage(state);
    state.stageLength = stage.length;
    state.legCount = static_cast<int>(stage.legs.size());
    state.legIndex = 0;
    state.legEntryCheckpoint = 0;
    state.legEntryAnimal = stage.startAnimal;
    state.resultSuccess = false;
    state.notice.clear();
    state.noticeLeft = 0.0f;

    // 지도에는 왼쪽 길 기준으로 전 구간을 놓고, 동물은 선택해서 들어온 구간에만 둔다.
    // 아기는 험한 쪽 길가에 미리 놓는다(고르기 전에도 화면이 험한 쪽 예고에 그릴 수 있게).
    state.obstacles.clear();
    state.hazards.clear();
    state.oncomers.clear();
    state.babyCount = 0;
    float legStart = 0.0f;
    for (int i = 0; i < MAX_LEGS; ++i)
    {
        state.legs[i] = TrackLeg{};
        state.hardTurn[i] = 0;
        if (i >= state.legCount) { continue; }
        const TrackLegDef &definition = stage.legs[i];
        const TrackLegDef leg = i == 0 ? definition : StageLegForTurn(stage, i, -1);
        state.legs[i] = TrackLeg{legStart, legStart + leg.length, 0};
        for (const ObstacleSpawn &spawn : leg.obstacles)
        {
            state.obstacles.push_back(MakeObstacle(spawn, legStart));
        }
        for (const LogSpawn &log : leg.logs)
        {
            Hazard hazard;
            hazard.position = {log.x, 0.0f, legStart + log.z};
            state.hazards.push_back(hazard);
        }
        if (i > 0 && definition.hardTurn != 0)
        {
            state.hardTurn[i] = definition.hardTurn;
            if (definition.hasBaby && state.babyCount < BABIES_PER_STAGE)
            {
                Baby &baby = state.babies[state.babyCount++];
                baby = Baby{};
                baby.type = definition.baby.type;
                baby.leg = i;
                baby.turn = definition.hardTurn;
                baby.position = {definition.baby.x, 0.0f, legStart + definition.baby.z};
            }
        }
        legStart = state.legs[i].zEnd;
    }
    for (int i = state.babyCount; i < BABIES_PER_STAGE; ++i) { state.babies[i] = Baby{}; }

    state.player = PlayerState{};
    state.player.hp = StartHp(state);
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
    state.newRecord = false;
    state.newRabbitUnlock = false;
}

// 한 판을 새로 시작할 때 지우는 점수·구조 기록(기록 모드의 바퀴 전환에서는 이어 간다).
static void ResetRunScore(GameState &state)
{
    state.rescueCount = 0;
    state.trickCount = 0;
    state.trickScore = 0;
    state.score = 0;
    state.speedScale = 1.0f;
}

void BuildStage(GameState &state, int stageIndex)
{
    state.playMode = PlayMode::Story;
    state.stageIndex = std::clamp(stageIndex, 0, STAGE_COUNT - 1);
    state.lap = 0;
    state.distance = 0.0f;
    state.completedLapDistance = 0.0f;
    state.runSeed = 0;
    state.time = 0.0f;
    state.nextAnimalId = 0;
    ResetRunScore(state);
    BuildStageLayout(state);
}

static void BuildRecordLap(GameState &state, AnimalType mountType)
{
    state.stageIndex = state.lap % PLAY_STAGE_COUNT; // 이번 바퀴의 화면 테마.
    recordStage = WithStageAnimals(GenerateRecordStage(state.runSeed, state.lap, state.save));
    recordStage.startAnimal = mountType;
    BuildStageLayout(state);
    state.distance = std::max(state.distance, state.completedLapDistance + state.player.position.z);
}

void StartRecordRun(GameState &state, unsigned int seed)
{
    state.playMode = PlayMode::Record;
    state.runSeed = seed;
    state.lap = 0;
    state.distance = 0.0f;
    state.completedLapDistance = 0.0f;
    state.time = 0.0f;
    state.nextAnimalId = 0;
    state.paused = false;
    ResetRunScore(state);
    BuildRecordLap(state, AnimalType::Bison);
}

void AdvanceRecordLap(GameState &state)
{
    const Animal *mount = FindAnimal(state, state.player.mountedAnimalId);
    if (!mount) { return; }
    AnimalType nextMount = mount->type;
    PlayerState previous = state.player;
    state.completedLapDistance += state.stageLength;
    ++state.lap;
    BuildRecordLap(state, nextMount);
    state.player.hp = previous.hp;
    state.player.abilityCooldownLeft = previous.abilityCooldownLeft;
    state.player.invincibleLeft = previous.invincibleLeft;
    state.player.steerInput = previous.steerInput;
}

int RecordLap(const GameState &state)
{
    return state.lap + 1;
}

float RecordDistance(const GameState &state)
{
    return state.distance;
}

bool IsNewRecord(const GameState &state)
{
    if (state.playMode == PlayMode::Record)
    {
        return state.newRecord || ComputeScore(state) > state.save.recordScore[static_cast<int>(state.character)];
    }
    return state.newRecord;
}

bool RecordModeUnlocked(const SaveData &save)
{
    return save.unlockedStages >= 2 || save.bestTime[0] > 0.0f;
}

bool ApplyRecordToSave(GameState &state)
{
    if (state.playMode != PlayMode::Record || state.mode != GameMode::Result) { return false; }
    // 순위는 점수로 매긴다(새 기록 = 점수). 가장 먼 거리와 그때의 바퀴는 따로 더 좋을 때만 남긴다(2판 저장의 거리 기록을 지키기 위해).
    int index = static_cast<int>(state.character);
    state.score = ComputeScore(state);
    state.newRecord = state.score > state.save.recordScore[index];
    if (state.newRecord) { state.save.recordScore[index] = state.score; }
    bool farther = state.distance > state.save.recordDistance[index];
    if (farther)
    {
        state.save.recordDistance[index] = state.distance;
        state.save.recordLap[index] = RecordLap(state);
    }
    return state.newRecord || farther;
}

int CountBits(int mask)
{
    int count = 0;
    for (int bit = 0; bit < BABIES_PER_STAGE; ++bit) { count += (mask >> bit) & 1; }
    return count;
}

int SavedRescueTotal(const SaveData &save)
{
    int total = 0;
    for (int mask : save.rescued) { total += CountBits(mask); }
    return total;
}

int RescuedMask(const GameState &state)
{
    int mask = 0;
    for (int i = 0; i < state.babyCount; ++i)
    {
        const Baby &baby = state.babies[i];
        if (baby.rescued) { mask |= 1 << (baby.leg - 1); } // 갈림길 i(0부터)를 지나 구간 i + 1에 있는 아기 = 비트 i.
    }
    return mask;
}

bool StageBabyType(int stageIndex, int fork, AnimalType &type)
{
    if (stageIndex < 0 || stageIndex >= PLAY_STAGE_COUNT || stageIndex >= STAGE_COUNT) { return false; }
    const StageDef &stage = STAGES[stageIndex];
    size_t leg = static_cast<size_t>(fork) + 1; // 갈림길 fork를 지나 들어가는 구간.
    if (fork < 0 || leg >= stage.legs.size() || !stage.legs[leg].hasBaby) { return false; }
    type = stage.legs[leg].baby.type;
    return true;
}

void ApplyClearToSave(GameState &state)
{
    state.newRabbitUnlock = false;
    if (!state.resultSuccess || state.playMode != PlayMode::Story) { return; } // 실패한 판은 구한 아기도 남기지 않는다.
    SaveData &save = state.save;
    int mask = RescuedMask(state);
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
    save.rescued[index] |= mask;                                 // 한 번 구한 아기는 지워지지 않는다.
    if (!save.rabbitUnlocked && SavedRescueTotal(save) == PLAY_STAGE_COUNT * BABIES_PER_STAGE)
    {
        save.rabbitUnlocked = true;
        state.newRabbitUnlock = true;
    }
    state.bestTime = save.bestTime[index];
}
