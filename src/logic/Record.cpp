#include "logic/Record.h"
#include "logic/LegLayout.h"
#include "logic/Simulation.h"

int RecordRandomInt(std::mt19937 &random, int lower, int upper)
{
    return lower + static_cast<int>(random() % static_cast<unsigned int>(upper - lower + 1));
}

float RecordSpeedScale(int lap)
{
    return std::min(1.0f + RECORD_SPEED_STEP * static_cast<float>(lap), RECORD_SPEED_MAX);
}

// 부호 없는 정수 곱셈과 비트 이동으로 가까운 시드도 널리 섞는다.
static unsigned int MixSeed(unsigned int seed)
{
    seed ^= seed >> 16;
    seed *= 0x7feb352du;
    seed ^= seed >> 15;
    seed *= 0x846ca68bu;
    return seed ^ (seed >> 16);
}

static unsigned int RecordLegSeed(unsigned int seed, int lap, int leg, int attempt)
{
    return MixSeed(seed ^ MixSeed(static_cast<unsigned int>(lap) + 0x9e3779b9u) ^
                   MixSeed(static_cast<unsigned int>(leg) + 0x85ebca6bu) ^
                   MixSeed(static_cast<unsigned int>(attempt) + 0xc2b2ae35u));
}

static int RecordTypeCount(int lap, const SaveData &save)
{
    bool clearedForest = save.unlockedStages >= 3 || save.bestTime[1] > 0.0f || save.bestTime[2] > 0.0f;
    if (lap >= 2 && save.bestTime[2] > 0.0f) { return 4; }
    if (lap >= 1 && clearedForest) { return 3; }
    return 2;
}

// 기다리는 첫 떼와 앞 장애물 뒷면에서 갈아탈 동물 떼를 놓는다.
static void PlaceRecordAnimals(TrackLegDef &leg, int lap, bool spare)
{
    float speed = 2.6f * RecordSpeedScale(lap);
    for (int i = 0; i < static_cast<int>(leg.obstacles.size()); ++i)
    {
        float z = 7.5f;
        if (i > 0)
        {
            const ObstacleSpawn &previous = leg.obstacles[i - 1];
            z = previous.z + ObstacleHalfSize(previous.type).z + CHECKPOINT_MARGIN + 3.0f;
        }
        AnimalType type = CounterAnimal(leg.obstacles[i].type);
        leg.animals.push_back({type, -1.2f, z, speed, i});
        if (spare) { leg.animals.push_back({type, 1.3f, z + 1.5f, speed, i}); }
    }
}

static TrackLegDef BasicRecordLeg(int lap)
{
    TrackLegDef leg{65.0f, {{ObstacleType::Crack, 18.0f}, {ObstacleType::Rock, 38.0f}}, {}, {{2.6f, 53.0f}}};
    PlaceRecordAnimals(leg, lap, lap < RECORD_SPARE_UNTIL_LAP);
    return leg;
}

// 갈림길 뒤 구간의 험한 쪽: 방향, 아기(마지막 고비 뒤, 자리가 없으면 첫 두 고비 사이), 고비 사이의 통나무 하나,
// 2바퀴째부터는 마주 달려오는 동물(마지막 고비 뒤에 켜지는 자리가 있을 때만).
static void AddRecordHardSide(std::mt19937 &random, TrackLegDef &leg, int lap)
{
    int hardTurn = RecordRandomInt(random, 0, 1) == 0 ? -1 : 1;
    const ObstacleSpawn &first = leg.obstacles.front(), &last = leg.obstacles.back();
    float firstBack = first.z + ObstacleHalfSize(first.type).z;
    float lastBack = last.z + ObstacleHalfSize(last.type).z;
    float babyZ = lastBack + 2.5f;
    if (babyZ > leg.length - FORK_LOOKAHEAD)
    {
        const ObstacleSpawn &second = leg.obstacles[1];
        babyZ = (firstBack + second.z - ObstacleHalfSize(second.type).z) * 0.5f;
    }
    float babyX = RecordRandomInt(random, 0, 1) == 0 ? -BABY_SIDE_X : BABY_SIDE_X;
    const ObstacleSpawn &second = leg.obstacles[1];
    int logLow = static_cast<int>(firstBack) + 4, logHigh = static_cast<int>(second.z - ObstacleHalfSize(second.type).z) - 3;
    std::vector<LogSpawn> hardLogs;
    if (logHigh >= logLow)
    {
        float logX = RecordRandomInt(random, 0, 1) == 0 ? -2.6f : 2.6f;
        hardLogs.push_back({logX, static_cast<float>(RecordRandomInt(random, logLow, logHigh))});
    }
    auto babyType = static_cast<AnimalType>(RecordRandomInt(random, 0, ANIMAL_TYPE_COUNT - 1));
    std::vector<OncomerSpawn> oncomers;
    float oncomerZ = std::ceil(lastBack + ONCOMER_TRIGGER);
    bool laneClear = true; // 아기 쪽 줄(비켜 설 자리)에 아기와 마주 오는 동물 사이의 통나무가 없다.
    for (const LogSpawn &log : leg.logs)
    {
        if (log.x * babyX > 0.0f && log.z > babyZ && log.z < oncomerZ) { laneClear = false; }
    }
    if (lap >= ONCOMER_RECORD_LAP && laneClear && oncomerZ <= leg.length - 1.5f && oncomerZ >= babyZ + 8.0f)
    {
        oncomers.push_back({AnimalType::Bison, babyX > 0.0f ? -ONCOMER_LINE_X : ONCOMER_LINE_X, oncomerZ});
    }
    leg = WithHardSide(leg, hardTurn, {babyType, babyX, babyZ}, hardLogs, oncomers);
}

static TrackLegDef MakeRecordLeg(std::mt19937 &random, int lap, int index, int typeCount)
{
    TrackLegDef leg{};
    int count = lap >= RECORD_EXTRA_OBSTACLE_LAP && index == MAX_LEGS - 1 ? 3 : 2;
    int minLength = count == 3 ? 66 : RECORD_LEG_MIN;
    leg.length = static_cast<float>(RecordRandomInt(random, minLength, RECORD_LEG_MAX));

    // 고비 사이는 뒤 바퀴에서 조금씩 짧아진다. 구간 끝 쪽에는 복귀 공간을 확보한다.
    int spacing = RECORD_SPACING_START - std::min(lap, RECORD_SPACING_SHRINK) + RecordRandomInt(random, -1, 1);
    float lastZ = leg.length - (index == MAX_LEGS - 1 ? 17.0f : FORK_LOOKAHEAD + 6.0f);
    float firstZ = std::min(static_cast<float>(RecordRandomInt(random, 17, 23)), lastZ - static_cast<float>(spacing * (count - 1)));
    for (int i = 0; i < count; ++i)
    {
        auto type = static_cast<ObstacleType>(RecordRandomInt(random, 0, typeCount - 1));
        leg.obstacles.push_back({type, firstZ + static_cast<float>(spacing * i)});
        if (typeCount == 3 && type == ObstacleType::FireWall) { leg.sameBothWays = true; }
    }
    PlaceRecordAnimals(leg, lap, lap < RECORD_SPARE_UNTIL_LAP);

    // 마지막 고비를 넘은 뒤 통나무를 만난다. 갈림길 가까이에서는 다시 조향할 공간을 둔다.
    int logs = std::min(1 + lap / RECORD_LOG_STEP_LAPS, RECORD_LOG_MAX);
    for (int i = 0; i < logs; ++i)
    {
        float x = RecordRandomInt(random, 0, 1) == 0 ? -2.6f : 2.6f;
        float z = leg.length - 8.0f - static_cast<float>(i) * 3.5f;
        leg.logs.push_back({x, z});
    }
    std::reverse(leg.logs.begin(), leg.logs.end());
    if (index > 0) { AddRecordHardSide(random, leg, lap); }
    return leg;
}

static bool RecordLegValid(const TrackLegDef &leg, int index)
{
    // 시작 동물이 코끼리여도 갈아탈 동물까지 닿아야 한다.
    // 쉬운 쪽과 험한 쪽(험한 쪽은 통나무·아기가 더 있다) 모두 검사한다. 첫 구간은 갈림길이 없어 왼쪽 정의 그대로다.
    bool outgoingFork = index + 1 < MAX_LEGS;
    for (int turn : {-1, 1})
    {
        if (index == 0 && turn > 0) { break; }
        TrackLegDef side = index == 0 ? leg : ResolveLeg(leg, turn > 0 && !leg.sameBothWays, turn);
        LegLayoutCheck check = CheckLegLayout(side, FORK_ENTRY_MARGIN, AnimalType::Elephant, true, outgoingFork);
        if (!check.positions || !check.gaps) { return false; }
    }
    return true;
}

static TrackLegDef GenerateLeg(unsigned int seed, int lap, int index, int typeCount, RecordGenerationStats *stats)
{
    if (stats) { ++stats->legs; }
    for (int attempt = 0; attempt < RECORD_ATTEMPTS; ++attempt)
    {
        if (stats) { ++stats->attempts; }
        std::mt19937 random(RecordLegSeed(seed, lap, index, attempt));
        TrackLegDef leg = MakeRecordLeg(random, lap, index, typeCount);
        if (RecordLegValid(leg, index))
        {
            if (stats && attempt > 0) { ++stats->retried; }
            return leg;
        }
    }
    if (stats) { ++stats->retried; ++stats->fallbacks; }
    return BasicRecordLeg(lap);
}

StageDef GenerateRecordStage(unsigned int seed, int lap, const SaveData &save, RecordGenerationStats *stats)
{
    StageDef stage = STAGES[lap % PLAY_STAGE_COUNT];
    stage.legs.clear();
    stage.animals.clear();
    stage.sameFirstFork = false;
    stage.length = 0.0f;
    stage.startZ = FORK_ENTRY_MARGIN;
    stage.startAnimal = AnimalType::Bison;
    int typeCount = RecordTypeCount(lap, save);
    for (int i = 0; i < MAX_LEGS; ++i)
    {
        stage.legs.push_back(GenerateLeg(seed, lap, i, typeCount, stats));
        stage.length += stage.legs.back().length;
    }
    return stage;
}
