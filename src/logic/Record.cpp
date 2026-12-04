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

static TrackLegDef BasicRecordLeg(int lap, int index)
{
    // 첫 구간은 예전 그대로, 갈림길 뒤 구간은 험한 쪽 물결 자리가 있게 길고 고비 사이가 넓다(통나무는 험한 쪽에 놓는다).
    TrackLegDef leg = index == 0 ? TrackLegDef{65.0f, {{ObstacleType::Crack, 18.0f}, {ObstacleType::Rock, 38.0f}}, {}, {{2.6f, 53.0f}}}
                                 : TrackLegDef{76.0f, {{ObstacleType::Crack, 16.0f}, {ObstacleType::Rock, 50.0f}}, {}, {}};
    PlaceRecordAnimals(leg, lap, lap < RECORD_SPARE_UNTIL_LAP);
    return leg;
}

// 기록 모드 배치 검사에 쓰는 가장 빠른 탄 동물 빠르기(바퀴 배율 × 시간 배율의 상한 1.5).
static const float RECORD_RIDER_SPEED_MAX = RIDER_SPEED * RECORD_TOTAL_SPEED_MAX;

static bool RecordLegValid(const TrackLegDef &leg, int index)
{
    // 시작 동물이 코끼리여도 갈아탈 동물까지 닿아야 한다.
    // 쉬운 쪽과 험한 쪽(험한 쪽은 통나무·마주 오는 동물·아기가 더 있다) 모두 검사한다. 첫 구간은 갈림길이 없어 왼쪽 정의 그대로다.
    bool outgoingFork = index + 1 < MAX_LEGS;
    for (int turn : {-1, 1})
    {
        if (index == 0 && turn > 0) { break; }
        TrackLegDef side = index == 0 ? leg : ResolveLeg(leg, turn > 0 && !leg.sameBothWays, turn);
        LegLayoutCheck check = CheckLegLayout(side, FORK_ENTRY_MARGIN, AnimalType::Elephant, true, outgoingFork, RECORD_RIDER_SPEED_MAX);
        if (!check.positions || !check.gaps || !check.hazards) { return false; }
    }
    return true;
}

static float RecordRandomFloat(std::mt19937 &random, float lower, float upper)
{
    return lower + (upper - lower) * static_cast<float>(random() % 10001u) / 10000.0f;
}

// 바퀴의 분위기(이야기 스테이지 테마)에 맞는 마주 오는 동물: 숲은 가끔 코끼리, 강기슭은 가끔 하마, 나머지는 들소.
static AnimalType RecordOncomerType(std::mt19937 &random, int lap)
{
    int theme = lap % PLAY_STAGE_COUNT;
    if (theme == 1 && RecordRandomInt(random, 0, 2) == 0) { return AnimalType::Elephant; }
    if (theme == 2 && RecordRandomInt(random, 0, 2) == 0) { return AnimalType::Hippo; }
    return AnimalType::Bison;
}

// 물결 하나를 z에 놓는다. kind 0 = 한 마리, 1 = 두 마리 벽(한쪽 벽에 붙은 한 마리 + 좁은 틈 너머 한 마리),
// 2 = 통나무 + 마주 오는 동물 벽(벽 쪽 통나무, 좁은 틈 너머 마주 오는 동물). 벽은 길 가운데를 막고 한쪽에만 틈을 남긴다.
static void AddRecordWave(std::mt19937 &random, TrackLegDef &leg, int kind, float z, AnimalType type)
{
    float side = RecordRandomInt(random, 0, 1) == 0 ? -1.0f : 1.0f;
    float halfX = MakeAnimal(0, type, 0.0f, 0.0f, 0.0f, 0).halfSize.x;
    const float logHalfX = Hazard{}.halfSize.x;
    if (kind == 1)
    {
        float x1 = side * (CANYON_HALF_WIDTH - halfX - RecordRandomFloat(random, 0.05f, 0.9f));
        float x2 = x1 - side * (2.0f * halfX + RecordRandomFloat(random, 0.1f, 0.95f));
        leg.oncomers.push_back({type, std::round(x1 * 20.0f) / 20.0f, z});
        leg.oncomers.push_back({type, std::round(x2 * 20.0f) / 20.0f, z});
    }
    else if (kind == 2)
    {
        float logX = side * (CANYON_HALF_WIDTH - logHalfX - RecordRandomFloat(random, 0.05f, 0.9f));
        float x = logX - side * (logHalfX + halfX + RecordRandomFloat(random, 0.1f, 0.95f));
        leg.oncomers.push_back({type, std::round(x * 20.0f) / 20.0f, z});
        float meet = OncomerMeetZ(leg.oncomers.back());
        leg.hardLogs.push_back({std::round(logX * 10.0f) / 10.0f, std::round((meet + RecordRandomFloat(random, -1.0f, 2.0f)) * 4.0f) / 4.0f});
    }
    else
    {
        leg.oncomers.push_back({type, std::round(RecordRandomFloat(random, -3.4f, 3.4f) * 10.0f) / 10.0f, z});
    }
}

// 험한 쪽 위험을 놓는다: 물결 waves번, 통나무(쉬운 쪽보다 2개 이상 더), 마지막 위험 직후의 아기.
// 하나씩 놓을 때마다 배치 검사(RecordLegValid)를 통과하는 자리만 남긴다. 물결을 다 놓지 못했거나 아기 자리가 없으면 false.
static bool PlaceRecordHazards(std::mt19937 &random, TrackLegDef &leg, int lap, int index, int waves)
{
    float previousZ = 0.0f;
    for (int w = 0; w < waves; ++w)
    {
        bool placed = false;
        for (int tries = 0; tries < RECORD_HAZARD_TRIES && !placed; ++tries)
        {
            float low = w == 0 ? 21.0f : previousZ + 4.0f;
            if (low > leg.length - 1.0f) { break; }
            float z = std::round(RecordRandomFloat(random, low, std::min(leg.length - 1.0f, low + 18.0f)) * 4.0f) / 4.0f;
            TrackLegDef trial = leg;
            // 물결이 한 번뿐이면 벽(두 마리, 또는 통나무 + 한 마리)으로 놓아 위험 점수 차를 채운다.
            AddRecordWave(random, trial, waves == 1 ? RecordRandomInt(random, 1, 2) : RecordRandomInt(random, 0, 2), z, RecordOncomerType(random, lap));
            if (RecordLegValid(trial, index))
            {
                leg = trial;
                previousZ = z;
                placed = true;
            }
        }
        if (!placed) { return false; }
    }
    // 통나무를 더해 쉬운 길보다 2~4개 많게 하고, 위험 점수가 쉬운 쪽 + HARD_DANGER_MARGIN 이상이 될 때까지 더한다(벽의 통나무 포함).
    static const float LOG_X[]{-2.4f, -1.8f, -1.2f, -0.6f, 0.0f, 0.6f, 1.2f, 1.8f, 2.4f};
    auto enough = [&leg]() {
        int logs = static_cast<int>(leg.hardLogs.size());
        int extra = logs + static_cast<int>(leg.oncomers.size()) * 2; // 험한 쪽 점수 - 쉬운 쪽 점수(장애물 수는 양쪽이 같다).
        return logs >= 2 && extra >= HARD_DANGER_MARGIN;
    };
    for (int tries = 0; tries < RECORD_HAZARD_TRIES * 3 && !enough() && leg.hardLogs.size() < 4; ++tries)
    {
        TrackLegDef trial = leg;
        float z = std::round(RecordRandomFloat(random, 10.5f, leg.length - FORK_LOOKAHEAD) * 4.0f) / 4.0f;
        trial.hardLogs.push_back({LOG_X[RecordRandomInt(random, 0, 8)], z});
        std::sort(trial.hardLogs.begin(), trial.hardLogs.end(), [](const LogSpawn &a, const LogSpawn &b) { return a.z < b.z; });
        if (RecordLegValid(trial, index)) { leg = trial; }
    }
    if (!enough()) { return false; }
    // 아기: 마지막 위험 직후의 가장 이른 자리(규칙을 통과하는 첫 자리). 마지막 위험보다 앞은 볼 필요가 없다.
    // 바퀴마다 아홉 종에서 시드로 고른다(난수 하나를 쓰는 것은 예전과 같아 길 배치는 바뀌지 않는다).
    auto babyKind = static_cast<BabyKind>(RecordRandomInt(random, 0, BABY_KIND_COUNT - 1));
    float lastZ = FORK_SAFE_LENGTH;
    for (const LogSpawn &log : leg.hardLogs) { lastZ = std::max(lastZ, log.z); }
    for (const OncomerSpawn &oncomer : leg.oncomers) { lastZ = std::max(lastZ, OncomerMeetZ(oncomer)); }
    for (float z = std::round(lastZ * 2.0f) / 2.0f; z <= leg.length - FORK_LOOKAHEAD; z += 0.5f)
    {
        for (float x : {-BABY_SIDE_X, BABY_SIDE_X})
        {
            TrackLegDef trial = leg;
            trial.hasBaby = true;
            trial.baby = {babyKind, x, z};
            if (RecordLegValid(trial, index))
            {
                leg = trial;
                return true;
            }
        }
    }
    return false;
}

// 갈림길 뒤 구간의 험한 쪽(이야기와 같은 원칙): 마주 오는 동물 물결(바퀴가 늘수록 1 → 2 → 3번), 좌우를 번갈아 놓는 통나무,
// 마지막 위험을 피한 쪽의 반대편 길가의 아기. 물결 수만큼 놓지 못하면 하나 적게 다시 놓는다(1번도 못 놓으면 false).
static bool AddRecordHardSide(std::mt19937 &random, TrackLegDef &leg, int lap, int index)
{
    leg.hardTurn = RecordRandomInt(random, 0, 1) == 0 ? -1 : 1;
    leg.hasBaby = false;
    for (int waves = std::min(1 + lap - ONCOMER_RECORD_LAP, RECORD_WAVE_MAX); waves >= 1; --waves)
    {
        TrackLegDef trial = leg;
        if (PlaceRecordHazards(random, trial, lap, index, waves))
        {
            leg = trial;
            return true;
        }
    }
    return false;
}

static TrackLegDef MakeRecordLeg(std::mt19937 &random, int lap, int index, int typeCount)
{
    TrackLegDef leg{};
    int count = lap >= RECORD_EXTRA_OBSTACLE_LAP && index == MAX_LEGS - 1 ? 3 : 2;
    // 갈림길 뒤 구간은 험한 쪽 위험을 놓을 자리가 있게 더 길게 뽑는다.
    int minLength = count == 3 || index > 0 ? std::min(RECORD_HARD_LEG_MIN + 4 * lap, RECORD_LEG_MAX - 4) : RECORD_LEG_MIN; // 물결이 느는 바퀴일수록 조금 더 길게.
    leg.length = static_cast<float>(RecordRandomInt(random, minLength, RECORD_LEG_MAX));

    // 고비 사이는 뒤 바퀴에서 조금씩 짧아진다. 구간 끝 쪽에는 복귀 공간을 확보한다.
    int spacing = RECORD_SPACING_START - std::min(lap, RECORD_SPACING_SHRINK) + RecordRandomInt(random, -1, 1);
    float lastZ = leg.length - (index == MAX_LEGS - 1 ? 17.0f : FORK_LOOKAHEAD + 6.0f);
    float firstZ = std::min(static_cast<float>(RecordRandomInt(random, 17, 23)), lastZ - static_cast<float>(spacing * (count - 1)));
    if (index > 0 && count == 2)
    {
        // 갈림길 뒤 구간: 이야기처럼 첫 고비는 앞쪽, 마지막 고비는 복귀 자리 한계까지 뒤로 두어 그 사이를 험한 쪽 물결 자리로 쓴다
        // (쉬운 쪽은 고비 사이가 넓어져 편하다). 뒤 바퀴의 어려움은 물결 수로 오른다.
        firstZ = static_cast<float>(RecordRandomInt(random, 15, 18));
        spacing = static_cast<int>(lastZ - firstZ) - RecordRandomInt(random, 0, 2);
    }
    for (int i = 0; i < count; ++i)
    {
        auto type = static_cast<ObstacleType>(RecordRandomInt(random, 0, typeCount - 1));
        leg.obstacles.push_back({type, firstZ + static_cast<float>(spacing * i)});
        if (typeCount == 3 && type == ObstacleType::FireWall) { leg.sameBothWays = true; }
    }
    PlaceRecordAnimals(leg, lap, lap < RECORD_SPARE_UNTIL_LAP);

    // 첫 구간(갈림길 없음): 마지막 고비를 넘은 뒤 통나무를 만난다(좌우 번갈아). 갈림길 가까이에서는 다시 조향할 공간을 둔다.
    // 갈림길 뒤 구간: 쉬운 쪽은 통나무 0~1개(첫 고비 앞에 자리가 있을 때만)이고, 험한 쪽에 위험을 더한다.
    if (index == 0)
    {
        int logs = std::min(1 + lap / RECORD_LOG_STEP_LAPS, RECORD_LOG_MAX);
        float x = RecordRandomInt(random, 0, 1) == 0 ? -2.6f : 2.6f;
        for (int i = 0; i < logs; ++i)
        {
            float z = leg.length - 8.0f - static_cast<float>(i) * 8.0f;
            leg.logs.push_back({x, z});
            x = -x;
        }
        std::reverse(leg.logs.begin(), leg.logs.end());
        return leg;
    }
    if (RecordRandomInt(random, 0, 1) == 0)
    {
        float front = leg.obstacles.front().z - ObstacleHalfSize(leg.obstacles.front().type).z;
        float z = front - ABILITY_CLEAR_LENGTH - 1.0f;
        if (z >= FORK_SAFE_LENGTH + 0.5f) { leg.logs.push_back({RecordRandomInt(random, 0, 1) == 0 ? -2.4f : 2.4f, z}); }
    }
    if (!AddRecordHardSide(random, leg, lap, index)) { leg.obstacles.clear(); } // 험한 쪽을 못 만들면 이 추첨은 버린다.
    return leg;
}

static TrackLegDef GenerateLeg(unsigned int seed, int lap, int index, int typeCount, RecordGenerationStats *stats)
{
    if (stats) { ++stats->legs; }
    int attempts = index > 0 ? RECORD_ATTEMPTS * 8 : RECORD_ATTEMPTS; // 험한 쪽까지 만드는 구간은 더 여러 번 뽑아 본다.
    for (int attempt = 0; attempt < attempts; ++attempt)
    {
        if (stats) { ++stats->attempts; }
        std::mt19937 random(RecordLegSeed(seed, lap, index, attempt));
        // 뒤쪽 절반의 추첨은 고비 종류를 균열·바위로 줄인다(강처럼 긴 고비가 겹쳐 험한 쪽 자리가 없을 때).
        TrackLegDef leg = MakeRecordLeg(random, lap, index, attempt >= attempts / 2 ? 2 : typeCount);
        if (!leg.obstacles.empty() && RecordLegValid(leg, index))
        {
            if (stats && attempt > 0) { ++stats->retried; }
            return leg;
        }
    }
    if (stats) { ++stats->retried; ++stats->fallbacks; }
    TrackLegDef basic = BasicRecordLeg(lap, index);
    if (index > 0)
    {
        // 기본 구간에도 험한 쪽을 만들어 본다(못 만들면 양쪽이 같은 기본 구간 그대로).
        for (int attempt = 0; attempt < RECORD_ATTEMPTS; ++attempt)
        {
            std::mt19937 random(RecordLegSeed(seed ^ 0x5bd1e995u, lap, index, attempt));
            TrackLegDef trial = basic;
            if (AddRecordHardSide(random, trial, lap, index)) { return trial; }
        }
    }
    return basic;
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
