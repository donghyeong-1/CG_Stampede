#include "logic/RecordTests.h"
#include "logic/AutoPlay.h"
#include "logic/LegLayout.h"
#include "logic/Record.h"
#include "logic/Simulation.h"
#include <iomanip>
#include <set>
#include <sstream>

static constexpr float TEST_DT = 1.0f / 120.0f;

static void Check(bool condition, const char *name, int &failures)
{
    std::cout << (condition ? "[PASS] " : "[FAIL] ") << name << '\n';
    if (!condition) { ++failures; }
}

static SaveData ClearedStory()
{
    SaveData save;
    save.unlockedStages = PLAY_STAGE_COUNT;
    for (float &best : save.bestTime) { best = 90.0f; }
    for (int &mask : save.rescued) { mask = 0b111; }
    save.rabbitUnlocked = true;
    return save;
}

static GameState NewRecord(unsigned int seed)
{
    GameState state;
    state.save = ClearedStory();
    StartRecordRun(state, seed);
    state.mode = GameMode::Playing;
    return state;
}

// 좌표와 종류를 모두 이어 붙여 정의가 같은지 비교한다.
static std::string LegSignature(const TrackLegDef &leg)
{
    std::ostringstream text;
    text << std::setprecision(9) << leg.length << ' ' << leg.sameBothWays << '\n';
    for (const ObstacleSpawn &obstacle : leg.obstacles) { text << static_cast<int>(obstacle.type) << ' ' << obstacle.z << '\n'; }
    for (const AnimalSpawn &animal : leg.animals)
    {
        text << static_cast<int>(animal.type) << ' ' << animal.segment << ' ' << animal.x << ' ' << animal.z << ' ' << animal.speed << '\n';
    }
    for (const LogSpawn &log : leg.logs) { text << log.x << ' ' << log.z << '\n'; }
    return text.str();
}

static bool CanUseTypes(const TrackLegDef &leg, int count)
{
    for (const ObstacleSpawn &obstacle : leg.obstacles)
    {
        if (static_cast<int>(obstacle.type) >= count) { return false; }
    }
    return true;
}

static void TestGeneration(int &failures)
{
    RecordGenerationStats stats;
    const SaveData cleared = ClearedStory();
    std::set<std::string> different;
    bool reproducible = true, types = true;
    int valid = 0, variants = 0, babies = 0;
    int waveSum[3]{}, hardSides[3]{}, noWave = 0, easyOver = 0, marginLow = 0, logsLow = 0;
    for (unsigned int seed = 0; seed < 200; ++seed)
    {
        std::string path;
        for (int lap = 0; lap < 3; ++lap)
        {
            StageDef first = GenerateRecordStage(seed, lap, cleared, &stats);
            StageDef second = GenerateRecordStage(seed, lap, cleared);
            for (int i = 0; i < MAX_LEGS; ++i)
            {
                for (int turn : {-1, 1})
                {
                    TrackLegDef leg = StageLegForTurn(first, i, turn);
                    std::string signature = LegSignature(leg);
                    reproducible = reproducible && signature == LegSignature(StageLegForTurn(second, i, turn));
                    path += signature;
                    LegLayoutCheck check = CheckLegLayout(leg, FORK_ENTRY_MARGIN, AnimalType::Elephant, true, i + 1 < MAX_LEGS,
                                                          RIDER_SPEED * RECORD_TOTAL_SPEED_MAX);
                    ++variants;
                    if (check.positions && check.gaps && check.hazards && leg.length >= RECORD_LEG_MIN && leg.length <= RECORD_LEG_MAX) { ++valid; }
                    types = types && CanUseTypes(leg, lap + 2);
                    babies += leg.hasBaby ? 1 : 0;
                    if (i > 0 && turn == first.legs[static_cast<size_t>(i)].hardTurn)
                    {
                        // 험한 쪽: 이야기와 같은 원칙(물결·통나무·아기). 쉬운 쪽과 위험 점수를 견준다.
                        TrackLegDef easy = StageLegForTurn(first, i, -turn);
                        int fewest = static_cast<int>(std::min(leg.obstacles.size(), easy.obstacles.size()));
                        int waves = OncomerWaves(leg, RIDER_SPEED * RECORD_TOTAL_SPEED_MAX);
                        waveSum[lap] += waves;
                        ++hardSides[lap];
                        noWave += waves == 0 ? 1 : 0;
                        easyOver += DangerScore(easy, fewest) > EASY_DANGER_MAX || !easy.oncomers.empty() ? 1 : 0;
                        marginLow += DangerScore(leg, fewest) < DangerScore(easy, fewest) + HARD_DANGER_MARGIN ? 1 : 0;
                        logsLow += static_cast<int>(leg.logs.size()) - static_cast<int>(easy.logs.size()) < 2 ? 1 : 0;
                    }
                }
            }
        }
        different.insert(path);
    }
    SaveData justOpened;
    justOpened.unlockedStages = 2;
    StageDef earlyUnlock = GenerateRecordStage(2026u, 8, justOpened);
    for (int i = 0; i < MAX_LEGS; ++i)
    {
        for (int turn : {-1, 1}) { types = types && CanUseTypes(StageLegForTurn(earlyUnlock, i, turn), 2); }
    }
    float acceptRate = 100.0f * static_cast<float>(stats.legs - stats.fallbacks) / static_cast<float>(stats.attempts);
    float retryRate = 100.0f * static_cast<float>(stats.retried) / static_cast<float>(stats.legs);
    std::cout << "  시드 200개 × 3바퀴: 배치 " << valid << '/' << variants
              << ", 추첨 " << stats.attempts << "회, 후보 통과율 " << acceptRate << "%, 다시 뽑기 "
              << stats.retried << '/' << stats.legs << " (" << retryRate << "%), 기본 구간 "
              << stats.fallbacks << ", 서로 다른 3바퀴 길 " << different.size() << "개, 아기 " << babies << "\n";
    float average[3]{};
    for (int lap = 0; lap < 3; ++lap) { average[lap] = static_cast<float>(waveSum[lap]) / static_cast<float>(std::max(1, hardSides[lap])); }
    std::cout << "  험한 쪽 평균 물결 수 1·2·3바퀴: " << average[0] << " / " << average[1] << " / " << average[2]
              << ", 물결 없음 " << noWave << ", 쉬운 쪽 위험 1 초과 " << easyOver << ", 위험 점수 차 부족 " << marginLow
              << ", 통나무 2개 미만 추가 " << logsLow << "\n";
    Check(babies == 200 * 3 * (MAX_LEGS - 1) && noWave == 0 && average[0] < average[1] && average[1] < average[2],
          "기록 생성: 바퀴마다 험한 쪽 구간 3곳에 아기, 마주 오는 동물은 1바퀴째부터 험한 쪽에만, 바퀴가 늘수록 물결이 늘어남", failures);
    Check(easyOver == 0 && marginLow == 0 && logsLow == 0,
          "기록 생성: 쉬운 쪽 위험 1 이하, 험한 쪽은 위험 점수 + 5 이상·통나무 2개 이상 더", failures);
    Check(reproducible && different.size() == 200, "기록 생성: 같은 시드는 같은 정의, 시드 200개에 서로 다른 길 200개", failures);
    Check(valid == variants && stats.fallbacks == 0, "기록 생성: 좌우 배치 검사 통과, 기본 구간 사용 0개", failures);
    Check(types, "기록 생성: 바퀴와 이야기 진행으로 아직 열리지 않은 장애물은 양쪽 길에 없음", failures);

    std::mt19937 random(5489u);
    const int expected[]{63, 55, 63, 63, 71};
    bool matching = true;
    for (int value : expected) { matching = (RecordRandomInt(random, 55, 75) == value) && matching; }
    Check(matching, "기록 생성: mt19937의 첫 범위 변환 값이 고정값과 일치", failures);
}

static std::string FollowFirstFork(unsigned int seed, const char *path, int turn)
{
    GameState state = NewRecord(seed);
    SetAutoPlayPath(path);
    for (int frame = 0; frame < 120 * 60 && state.mode == GameMode::Playing && state.legIndex == 0; ++frame)
    {
        AutoPlayStep(state);
        StepSimulation(state, TEST_DT);
    }
    SetAutoPlayPath(nullptr);
    if (state.legIndex != 1 || state.legs[1].turn != turn) { return {}; }
    return LegSignature(StageLegForTurn(CurrentStage(state), 2, -1));
}

static void TestBots(int &failures)
{
    bool noDamage = true;
    for (unsigned int seed = 0; seed < 30; ++seed)
    {
        GameState state = NewRecord(seed);
        for (int frame = 0; frame < 120 * 350 && state.mode == GameMode::Playing && state.lap < 2; ++frame)
        {
            AutoPlayStep(state);
            StepSimulation(state, TEST_DT);
        }
        std::cout << "  기록 봇 시드 " << seed << ": 거리 " << RecordDistance(state) << "m, 완료 " << state.lap
                  << "바퀴, 체력 " << state.player.hp << ", z " << state.player.position.z
                  << ", 피해 원인 " << static_cast<int>(state.player.hurtCause) << '\n';
        noDamage = noDamage && state.lap == 2 && state.player.hp == StartHp(state);
    }
    Check(noDamage, "기록 봇: 시드 30개에서 2바퀴를 무피해로 완료", failures);

    for (unsigned int seed : {3u, 17u, 29u})
    {
        GameState state = NewRecord(seed);
        for (int frame = 0; frame < 120 * 750 && state.mode == GameMode::Playing && state.lap < 5; ++frame)
        {
            AutoPlayStep(state);
            StepSimulation(state, TEST_DT);
        }
        std::cout << "  기록 봇 상한 시드 " << seed << ": 거리 " << RecordDistance(state) << "m, 완료 " << state.lap
                  << "바퀴, 체력 " << state.player.hp << ", z " << state.player.position.z
                  << ", 피해 원인 " << static_cast<int>(state.player.hurtCause) << '\n';
    }
}

static void TestLapTransition(int &failures)
{
    GameState state = NewRecord(7u);
    float previousLength = state.stageLength;
    state.legIndex = state.legCount - 1;
    state.player.checkpoint = static_cast<int>(state.obstacles.size());
    state.time = 31.0f;
    state.player.hp = 2;
    state.player.abilityCooldownLeft = 1.2f;
    state.hintsShown = 1u << FORK_HINT;
    Animal &mount = state.animals.front();
    mount.type = AnimalType::Elephant;
    mount.position.z = previousLength - 0.01f;
    state.player.position = RiderPosition(mount);
    StepSimulation(state, TEST_DT);

    const Animal *next = FindAnimal(state, state.player.mountedAnimalId);
    bool safe = true;
    for (const Obstacle &obstacle : state.obstacles)
    {
        safe = safe && obstacle.position.z - obstacle.halfSize.z >= FORK_SAFE_LENGTH;
    }
    for (const Hazard &log : state.hazards) { safe = safe && log.position.z - log.halfSize.z >= FORK_SAFE_LENGTH; }
    Check(state.playMode == PlayMode::Record && state.mode == GameMode::Playing && state.lap == 1 &&
              RecordLap(state) == 2 && state.legIndex == 0 && state.legCount == 4 && state.player.hp == 2 &&
              std::abs(state.player.abilityCooldownLeft - (1.2f - TEST_DT)) < 0.001f &&
              next && next->type == AnimalType::Elephant && next->position.z == FORK_ENTRY_MARGIN &&
              state.completedLapDistance == previousLength && RecordDistance(state) == previousLength + FORK_ENTRY_MARGIN &&
              state.time > 31.0f && state.hintsShown == (1u << FORK_HINT) && CurrentStage(state).moon && safe,
          "기록 바퀴: 체력·쿨다운·동물·시간·거리 유지, 2바퀴째 테마와 시작 10m 안전", failures);

    state.distance += 30.0f;
    float best = state.distance;
    ApplyHurt(state, HurtCause::Log);
    for (int i = 0; i < 120; ++i) { StepSimulation(state, TEST_DT); }
    Check(state.distance == best && state.player.hp == 1 && state.player.position.z < FORK_SAFE_LENGTH,
          "기록 거리: 복귀 지점에서 이전에 가장 멀리 간 거리까지는 기록 유지", failures);
}

static void TestRecordResult(int &failures)
{
    GameState state = NewRecord(11u);
    int drops = 0, lastHp = state.player.hp;
    bool single = true;
    for (int frame = 0; frame < 120 * 100 && state.mode == GameMode::Playing; ++frame)
    {
        StepSimulation(state, TEST_DT);
        if (state.player.hp == lastHp) { continue; }
        single = single && state.player.hp == lastHp - 1;
        lastHp = state.player.hp;
        ++drops;
    }
    Check(state.mode == GameMode::Result && state.playMode == PlayMode::Record && !state.resultSuccess &&
              state.player.hp == 0 && single && drops == StartHp(state),
          "기록 입력 없음: 피해가 1씩 들어가고 체력 0에서 기록 모드 결과", failures);
    state.save.recordDistance[1] = 999.0f;
    state.save.recordLap[1] = 5;
    float distance = RecordDistance(state);
    ApplyRecordToSave(state);
    bool saved = IsNewRecord(state) && state.save.recordDistance[0] == distance && state.save.recordLap[0] == RecordLap(state);
    state.distance = distance - 1.0f;
    ApplyRecordToSave(state);
    Check(saved && !IsNewRecord(state) && state.save.recordDistance[0] == distance &&
              state.save.recordDistance[1] == 999.0f && state.save.recordLap[1] == 5,
          "기록 저장: 좋은 거리와 바퀴만 해당 캐릭터에 반영", failures);

    SaveData locked;
    bool before = !RecordModeUnlocked(locked);
    locked.unlockedStages = 2;
    bool byStage = RecordModeUnlocked(locked);
    locked.unlockedStages = 1;
    locked.bestTime[0] = 70.0f;
    Check(before && byStage && RecordModeUnlocked(locked), "기록 해금: 스테이지 1 클리어 뒤 열림", failures);
}

static void TestRabbit(int &failures)
{
    GameState monkey;
    GameState rabbit;
    rabbit.character = Character::Rabbit;
    BuildStage(monkey, 0);
    BuildStage(rabbit, 0);
    monkey.mode = rabbit.mode = GameMode::Playing;
    for (GameState *state : {&monkey, &rabbit})
    {
        state->animals[1].position = {0.0f, 0.0f, state->player.position.z + 5.9f};
    }
    bool stats = JumpRange(monkey) == 5.5f && JumpRange(rabbit) == 6.5f &&
                 monkey.player.hp == 3 && rabbit.player.hp == 2 &&
                 !StartJump(monkey, monkey.animals[1].id) && StartJump(rabbit, rabbit.animals[1].id);
    StartRecordRun(rabbit, 13u);
    Check(stats && rabbit.player.hp == 2, "토끼: 원숭이보다 점프 사거리 1m 증가, 이야기·기록 시작 체력 2", failures);

    BuildStage(rabbit, 2);
    const Obstacle &river = rabbit.obstacles.front();
    rabbit.animals[0].position.z = river.position.z - river.halfSize.z - 0.2f;
    rabbit.player.position = RiderPosition(rabbit.animals[0]);
    rabbit.animals[1].position = {0.0f, 0.0f, river.position.z + river.halfSize.z + 0.1f};
    Check(glm::distance(rabbit.animals[1].position, rabbit.player.position) < JumpRange(rabbit) &&
              !StartJump(rabbit, rabbit.animals[1].id) && rabbit.notice == "강 너머로는 못 뛴다",
          "토끼: 사거리 안이라도 강의 양쪽 물가를 바로 건너뛸 수 없음", failures);

    GameState clear;
    BuildStage(clear, 2);
    clear.mode = GameMode::Result;
    clear.resultSuccess = true;
    clear.save.rescued[0] = clear.save.rescued[1] = 0b111;
    clear.babies[0].rescued = clear.babies[1].rescued = true; // 이번에 2마리를 구해 합계 8마리.
    ApplyClearToSave(clear);
    bool eight = !clear.save.rabbitUnlocked && !clear.newRabbitUnlock && SavedRescueTotal(clear.save) == 8;
    clear.babies[2].rescued = true;
    ApplyClearToSave(clear);
    bool nine = clear.save.rabbitUnlocked && clear.newRabbitUnlock && SavedRescueTotal(clear.save) == 9;
    for (Baby &baby : clear.babies) { baby.rescued = false; }
    ApplyClearToSave(clear);
    Check(eight && nine && clear.save.rabbitUnlocked && !clear.newRabbitUnlock && SavedRescueTotal(clear.save) == 9,
          "토끼 해금: 아기 8마리는 잠김, 9마리에서 처음 열리고 이후 구하지 못한 판이어도 유지", failures);
}

// 기록 모드 속도 상한: 바퀴 배율 × 시간 배율을 상한(1.5)으로 고정해도 봇이 3바퀴를 무피해로 달린다.
static void TestRecordSpeedCap(int &failures)
{
    bool clean = true;
    for (unsigned int seed = 0; seed < 10; ++seed)
    {
        GameState state = NewRecord(seed);
        for (int frame = 0; frame < 120 * 400 && state.mode == GameMode::Playing && state.lap < 3; ++frame)
        {
            state.speedScale = SpeedScaleMax(state);
            AutoPlayStep(state);
            StepSimulation(state, TEST_DT);
        }
        if (state.lap < 3 || state.player.hp != StartHp(state))
        {
            clean = false;
            std::cout << "  기록 속도 상한 시드 " << seed << ": 완료 " << state.lap << "바퀴, 체력 " << state.player.hp
                      << ", 피해 원인 " << static_cast<int>(state.player.hurtCause) << std::endl;
        }
    }
    Check(clean, "기록 속도: 바퀴 배율 × 시간 배율 1.5배로 고정해도 시드 10개에서 3바퀴(마주 오는 동물 포함) 무피해", failures);
}

int RunRecordTests()
{
    int failures = 0;
    TestGeneration(failures);
    std::string left = FollowFirstFork(42u, "L", -1);
    std::string right = FollowFirstFork(42u, "R", 1);
    Check(!left.empty() && left == right, "기록 생성: 첫 갈림길에서 왼쪽·오른쪽을 골라도 세 번째 구간 정의는 같음", failures);
    TestLapTransition(failures);
    TestRecordResult(failures);
    TestRabbit(failures);
    TestBots(failures);
    TestRecordSpeedCap(failures);
    return failures;
}
