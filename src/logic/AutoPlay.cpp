#include "logic/AutoPlay.h"
#include "logic/Camera.h"
#include "logic/Picking.h"
#include "logic/Simulation.h"
#include "logic/Stage.h"
#include "logic/Tutorial.h"

static std::string autoPlayPath;

void SetAutoPlayPath(const char *path)
{
    autoPlayPath = path ? path : "";
}

static int AutoPlayForkTurn(const GameState &state, AnimalType mountType)
{
    size_t leg = static_cast<size_t>(CurrentLegIndex(state));
    if (leg < autoPlayPath.size())
    {
        if (autoPlayPath[leg] == 'L') { return -1; }
        if (autoPlayPath[leg] == 'R') { return 1; }
    }
    ObstacleType left, right;
    bool leftMatches = NextForkObstacle(state, -1, left) && CounterAnimal(left) == mountType;
    bool rightMatches = NextForkObstacle(state, 1, right) && CounterAnimal(right) == mountType;
    return rightMatches && !leftMatches ? 1 : -1;
}

// 맞는 동물을 타고 있을 때 능력을 쓸 때인가(통과 방식별 시점). 강(헤엄)은 능력이 필요 없다.
static bool AbilityTime(const Animal &mount, const Obstacle &next)
{
    float front = next.position.z - next.halfSize.z;
    float nose = mount.position.z + mount.halfSize.z; // 동물 앞쪽 끝.
    switch (next.type)
    {
    case ObstacleType::Crack: return front - mount.position.z < 1.2f; // 도약: 중심이 균열 1.2m 앞일 때.
    case ObstacleType::Rock: return !next.consumed && front - nose < 2.0f; // 돌진: 닿기 2m 전.
    case ObstacleType::FireWall: return !next.consumed && front - nose < SPRAY_RANGE - 2.0f; // 물 뿌리기: 사거리 안쪽 여유.
    case ObstacleType::River: return false; // 헤엄: 타고 있으면 된다.
    }
    return false;
}

void AutoPlayStep(GameState &state)
{
    PlayerState &player = state.player;
    if (state.mode != GameMode::Playing || state.paused) { return; }
    if (state.tutorial.panelOpen) // 안내 패널은 사람처럼 Enter로 닫는다.
    {
        CloseTutorialPanel(state);
        return;
    }
    player.steerInput = 0.0f;
    if (player.isJumping || player.respawnTimer > 0.0f) { return; }
    const Animal *mount = FindAnimal(state, player.mountedAnimalId);
    if (!mount) { return; }

    // 조향: 앞쪽 통나무를 피한다. x 이동 = steerInput × STEER_RIGHT_SIGN 이므로 부호를 맞춘다.
    player.steerInput = DodgeDirection(state, *mount, 8.0f) * STEER_RIGHT_SIGN;
    // 튜토리얼 조향 단계: 왼쪽(steerInput -1 → +X)으로, 다음에 오른쪽으로 조금씩 움직인다.
    if (state.tutorial.active && state.tutorial.step == TutorialStep::Steer && player.steerInput == 0.0f)
    {
        player.steerInput = state.tutorial.movedLeft < 1.1f ? -1.0f : (state.tutorial.movedRight < 1.1f ? 1.0f : 0.0f);
    }

    const Obstacle *next = NextObstacle(state);
    float forkDistance = NextForkDistance(state);
    if (forkDistance >= 0.0f && (!next || next->position.z >= state.legs[state.legIndex].zEnd))
    {
        if (forkDistance <= FORK_ANIMAL_GAP)
        {
            int turn = AutoPlayForkTurn(state, mount->type);
            float side = mount->position.x * STEER_RIGHT_SIGN * static_cast<float>(turn);
            if (side < FORK_CENTER_HALF + 0.7f) { player.steerInput = static_cast<float>(turn); }
        }
        return;
    }
    if (!next) { return; }
    AnimalType needed = CounterAnimal(next->type); // 규칙표의 맞는 동물.
    if (mount->type != needed)
    {
        // 맞는 종류 중 사거리 안에서 가장 가까운 동물로 갈아탄다.
        int best = -1;
        float bestDistance = JUMP_RANGE;
        for (const Animal &animal : state.animals)
        {
            if (animal.type != needed || animal.id == mount->id || animal.yOffset < -(SWIM_DEPTH + 0.05f)) { continue; }
            if (animal.position.z > next->position.z) { continue; } // 장애물 너머의 동물은 고르지 않는다.
            float distance = glm::distance(animal.position, player.position);
            if (distance < bestDistance)
            {
                bestDistance = distance;
                best = animal.id;
            }
        }
        if (best >= 0) { StartJump(state, best); }
        return;
    }
    if (player.abilityActive || player.abilityCooldownLeft > 0.0f) { return; }
    if (AbilityTime(*mount, *next)) { UseAbility(state); }
}

// ── 자체 검증 ──
static const float DT = 1.0f / 120.0f;
static int failures = 0;

// 항목 하나의 결과를 출력하고 실패 수를 센다.
static void Check(bool condition, const std::string &name)
{
    std::cout << (condition ? "[PASS] " : "[FAIL] ") << name << '\n';
    if (!condition) { ++failures; }
}

// 스테이지 0을 Playing 상태로 새로 시작한다.
static GameState NewGame()
{
    GameState state;
    BuildStage(state, 0);
    state.mode = GameMode::Playing;
    return state;
}

// until이 참이 되거나 시간이 다 될 때까지 진행한다. bot이면 자동 플레이.
template <typename Predicate> static bool Run(GameState &state, float seconds, bool bot, Predicate until)
{
    for (float t = 0.0f; t < seconds; t += DT)
    {
        if (until(state)) { return true; }
        if (state.mode != GameMode::Playing) { return false; }
        if (bot) { AutoPlayStep(state); }
        StepSimulation(state, DT);
    }
    return until(state);
}

// 사거리 안에서 처음 찾은 type 동물의 id. 없으면 -1.
static int FirstOfType(const GameState &state, AnimalType type, int exceptId)
{
    for (const Animal &animal : state.animals)
    {
        if (animal.type == type && animal.id != exceptId &&
            glm::distance(animal.position, state.player.position) <= JUMP_RANGE)
        {
            return animal.id;
        }
    }
    return -1;
}

static void TestClear()
{
    GameState state = NewGame();
    bool finished = Run(state, 120.0f, true, [](const GameState &s) { return s.mode == GameMode::Result; });
    Check(finished && state.resultSuccess, "자동 플레이: 모든 장애물을 넘어 출구 도달");
    Check(state.player.hp == START_HP, "자동 플레이: 정상 능력 사용 시 피해 없음");
    int rocks = 0;
    bool allBroken = true;
    for (const Obstacle &obstacle : state.obstacles)
    {
        if (obstacle.type != ObstacleType::Rock) { continue; }
        ++rocks;
        allBroken = allBroken && obstacle.consumed;
    }
    Check(rocks == 4 && allBroken, "들소 돌진: 새 협곡 경로의 바위 4개가 모두 부서짐");
}

static void TestNoInputFails()
{
    GameState state = NewGame();
    int drops = 0, lastHp = state.player.hp;
    bool singleStep = true;
    for (float t = 0.0f; t < 120.0f && state.mode == GameMode::Playing; t += DT)
    {
        StepSimulation(state, DT);
        if (state.player.hp != lastHp)
        {
            if (lastHp - state.player.hp != 1) { singleStep = false; }
            ++drops;
            lastHp = state.player.hp;
        }
    }
    Check(state.mode == GameMode::Result && !state.resultSuccess, "입력 없음: 체력 0에서 실패 결과로 전환");
    Check(drops == START_HP && singleStep, "입력 없음: 피해가 한 번에 정확히 1씩, 모두 체력만큼 적용");
}

static void TestJump()
{
    GameState state = NewGame();
    int target = FirstOfType(state, AnimalType::Gazelle, state.player.mountedAnimalId);
    Check(target >= 0 && StartJump(state, target), "점프: 사거리 안의 동물로 점프 시작");
    Check(!StartJump(state, target), "점프: 점프 중에는 다시 점프할 수 없음");
    Run(state, 2.0f, false, [](const GameState &s) { return !s.player.isJumping; });
    Check(state.player.mountedAnimalId == target && state.player.hp == START_HP, "점프: 착지 시 대상 동물에 탑승");

    GameState miss = NewGame();
    target = FirstOfType(miss, AnimalType::Gazelle, miss.player.mountedAnimalId);
    StartJump(miss, target);
    Run(miss, JUMP_TIME * 0.5f, false, [](const GameState &) { return false; });
    miss.animals.erase(std::remove_if(miss.animals.begin(), miss.animals.end(),
                                      [target](const Animal &a) { return a.id == target; }),
                       miss.animals.end()); // 착지 지점에 동물이 없는 상황.
    Run(miss, 1.0f, false, [](const GameState &s) { return !s.player.isJumping; });
    Check(miss.player.hp == START_HP - 1, "점프: 착지 시 동물이 없으면 체력 -1");
    Run(miss, 3.0f, false, [](const GameState &s) { return s.player.respawnTimer <= 0.0f; });
    Check(FindAnimal(miss, miss.player.mountedAnimalId) != nullptr && miss.player.invincibleLeft > 0.0f,
          "점프 실패 후: 체크포인트에서 탑승 상태로 복귀(무적 시간 적용)");

    // 뒤에 멈춰 있는 동물: 뛰는 동안 원숭이는 앞으로 실려 가므로 닿지 못한다.
    GameState behind = NewGame();
    Animal stopped = behind.animals[1];
    stopped.id = 99;
    stopped.segment = 99; // 계속 멈춰 있게 한다.
    stopped.position = behind.animals[0].position + glm::vec3(1.0f, 0.0f, -5.0f);
    behind.animals.push_back(stopped);
    Check(StartJump(behind, 99), "점프: 뒤쪽 동물도 사거리 안이면 점프는 시작됨");
    Run(behind, 1.0f, false, [](const GameState &s) { return !s.player.isJumping; });
    Check(behind.player.hp == START_HP - 1 && behind.player.hurtCause == HurtCause::MissedJump,
          "점프: 뒤에 멈춘 먼 동물에는 닿지 못해 착지 실패");

    GameState distant = NewGame();
    int farthest = distant.animals.back().id;
    Check(!StartJump(distant, farthest), "점프: 사거리 밖 동물로는 점프할 수 없음");
}

static void TestAbilityMisuse()
{
    // 들소로 균열에 돌진(오사용): 피해 1회. 통나무는 이 시험과 무관하므로 치운다.
    GameState state = NewGame();
    state.hazards.clear();
    Run(state, 30.0f, false, [](const GameState &s) { return s.player.position.z > s.obstacles[0].position.z - 4.0f; });
    Check(UseAbility(state), "능력: 준비 상태에서 발동");
    Check(!UseAbility(state), "능력: 쿨다운 중에는 발동하지 않음");
    Run(state, 5.0f, false, [](const GameState &s) { return s.player.hp < START_HP; });
    Check(state.player.hp == START_HP - 1 && state.player.hurtCause == HurtCause::Crack,
          "오사용: 들소 돌진으로는 균열을 넘지 못하고 체력 -1");
    Run(state, RESPAWN_DELAY * 0.9f, false, [](const GameState &) { return false; });
    Check(state.player.hp == START_HP - 1, "오사용: 피해 연출 중 중복 피해 없음");

    // 가젤로 바위에 도약(오사용): 피해 1회, 바위는 그대로.
    GameState rock = NewGame();
    Run(rock, 60.0f, true, [](const GameState &s) { return s.player.checkpoint >= 1 && !s.player.isJumping; });
    Check(rock.player.checkpoint == 1 && rock.player.hp == START_HP, "가젤 도약: 균열을 넘어 체크포인트 1 도달");
    const Animal *mount = FindAnimal(rock, rock.player.mountedAnimalId);
    Check(mount && mount->type == AnimalType::Gazelle, "균열 통과 후 가젤에 탑승 중");
    rock.hazards.clear();
    Run(rock, 30.0f, false, [](const GameState &s) { return s.player.position.z > s.obstacles[1].position.z - 4.0f; });
    rock.player.abilityCooldownLeft = 0.0f;
    UseAbility(rock);
    Run(rock, 5.0f, false, [](const GameState &s) { return s.player.hp < START_HP; });
    Check(rock.player.hp == START_HP - 1 && rock.player.hurtCause == HurtCause::Rock && !rock.obstacles[1].consumed,
          "오사용: 가젤 도약으로는 바위를 넘지 못하고 체력 -1");
    Run(rock, 3.0f, false, [](const GameState &s) { return s.player.respawnTimer <= 0.0f; });
    float respawnZ = rock.obstacles[0].position.z + rock.obstacles[0].halfSize.z + CHECKPOINT_MARGIN;
    Check(rock.player.checkpoint == 1 && std::abs(rock.player.position.z - respawnZ) < 0.01f,
          "바위 충돌 후: 균열 뒤 체크포인트에서 복귀");
}

static void TestHazards()
{
    // 조향하지 않으면 시작 차선의 통나무에 부딪힌다.
    GameState hit = NewGame();
    Run(hit, 20.0f, false, [](const GameState &s) { return s.player.hp < START_HP; });
    Check(hit.player.hp == START_HP - 1 && hit.player.hurtCause == HurtCause::Log, "통나무: 피하지 않으면 체력 -1");

    // 조향으로 피하면 무사하다(자동 플레이의 조향만 쓰고 점프·능력은 쓰지 않는다).
    GameState dodge = NewGame();
    const Hazard &log = dodge.hazards[0];
    float clearZ = log.position.z + log.halfSize.z + dodge.animals[0].halfSize.z + 0.5f;
    for (float t = 0.0f; t < 6.0f && dodge.player.position.z <= clearZ; t += DT)
    {
        const Animal *mount = FindAnimal(dodge, dodge.player.mountedAnimalId);
        dodge.player.steerInput = mount ? DodgeDirection(dodge, *mount, 8.0f) * STEER_RIGHT_SIGN : 0.0f;
        StepSimulation(dodge, DT);
    }
    Check(dodge.player.hp == START_HP && dodge.player.position.z > clearZ, "통나무: A/D 조향으로 피하면 피해 없음");

    // 들소 돌진은 통나무를 부순다.
    GameState charge = NewGame();
    Run(charge, 20.0f, false, [](const GameState &s) { return s.player.position.z > 11.0f; });
    UseAbility(charge);
    Run(charge, 2.0f, false, [](const GameState &s) { return s.player.position.z > 16.0f; });
    Check(charge.hazards[0].broken && charge.player.hp == START_HP, "통나무: 들소 돌진으로 부숨");

    // 가젤 도약은 통나무를 뛰어넘는다.
    GameState leap = NewGame();
    leap.animals[0].type = AnimalType::Gazelle;
    Run(leap, 20.0f, false, [](const GameState &s) { return s.player.position.z > 11.5f; });
    UseAbility(leap);
    Run(leap, 2.0f, false, [](const GameState &s) { return s.player.position.z > 16.0f; });
    Check(!leap.hazards[0].broken && leap.player.hp == START_HP, "통나무: 가젤 도약으로 뛰어넘음");
}

static void TestRestart()
{
    GameState state = NewGame();
    Run(state, 12.0f, false, [](const GameState &) { return false; });
    BuildStage(state, 0);
    const PlayerState &p = state.player;
    Check(p.hp == START_HP && p.checkpoint == 0 && p.abilityCooldownLeft == 0.0f && !p.isJumping &&
              state.time == 0.0f && !state.obstacles[1].consumed && FindAnimal(state, p.mountedAnimalId) != nullptr,
          "재시작: 체력·체크포인트·쿨다운·장애물·시간이 모두 초기화");
}

static void TestPicking()
{
    // 동물 중심을 화면에 투영한 점으로 레이를 쏘면 그 동물이 선택되어야 한다(창 크기·화면비가 달라도).
    const int sizes[][2]{{1280, 720}, {800, 600}, {1920, 1080}, {500, 900}};
    bool allMatch = true;
    for (const auto &size : sizes)
    {
        GameState state = NewGame();
        ResetCamera(state.player.position);
        glm::mat4 view = ViewMatrix(), projection = ProjectionMatrix(size[0], size[1]);
        for (const Animal &animal : state.animals)
        {
            if (animal.id == state.player.mountedAnimalId) { continue; }
            if (glm::distance(animal.position, state.player.position) > JUMP_RANGE) { continue; }
            glm::vec3 center = animal.position + glm::vec3(0.0f, animal.halfSize.y, 0.0f);
            glm::vec3 screen = glm::project(center, view, projection, glm::vec4(0, 0, size[0], size[1]));
            Ray ray = ScreenRay(screen.x, static_cast<float>(size[1]) - screen.y, size[0], size[1]);
            if (PickAnimal(state, ray) != animal.id) { allMatch = false; }
        }
        Ray corner = ScreenRay(1.0f, 1.0f, size[0], size[1]);
        if (PickAnimal(state, corner) != -1) { allMatch = false; }
    }
    Check(allMatch, "피킹: 창 크기 4종에서 조준한 동물과 선택된 동물이 일치");
}

// 한 판을 고정 dt로 끝까지 돌린 결과: 성공 여부, 남은 체력, 피해 원인 순서.
struct RunOutcome
{
    bool finished = false;
    bool success = false;
    int hp = 0;
    std::vector<HurtCause> hurts;
};

static RunOutcome PlayWithStep(float dt, bool bot)
{
    GameState state = NewGame();
    RunOutcome outcome;
    int lastHp = state.player.hp;
    for (float t = 0.0f; t < 120.0f && state.mode == GameMode::Playing; t += dt)
    {
        if (bot) { AutoPlayStep(state); }
        StepSimulation(state, dt);
        if (state.player.hp != lastHp)
        {
            outcome.hurts.push_back(state.player.hurtCause);
            lastHp = state.player.hp;
        }
    }
    outcome.finished = state.mode == GameMode::Result;
    outcome.success = state.resultSuccess;
    outcome.hp = state.player.hp;
    return outcome;
}

static void TestSubstep()
{
    // 프레임이 느려 dt가 커져도(1/20초) 서브스텝으로 나눠 진행하므로 결과가 1/120초로 돌린 것과 같아야 한다.
    RunOutcome fineBot = PlayWithStep(1.0f / 120.0f, true), coarseBot = PlayWithStep(1.0f / 20.0f, true);
    Check(fineBot.finished && coarseBot.finished && fineBot.success == coarseBot.success && fineBot.hp == coarseBot.hp &&
              fineBot.hurts == coarseBot.hurts,
          "서브스텝: 자동 플레이를 dt 1/120과 1/20으로 돌려도 클리어·피해 결과가 같음");
    RunOutcome fineIdle = PlayWithStep(1.0f / 120.0f, false), coarseIdle = PlayWithStep(1.0f / 20.0f, false);
    Check(fineIdle.finished && coarseIdle.finished && fineIdle.success == coarseIdle.success &&
              fineIdle.hp == coarseIdle.hp && fineIdle.hurts == coarseIdle.hurts,
          "서브스텝: 입력 없이 dt 1/120과 1/20으로 돌려도 피해 원인·순서가 같음");
}

static void TestScreenRay()
{
    // 역행렬로 직접 만든 레이가 glm::unProject(검증에서만 사용)로 만든 레이와 같아야 한다.
    const int sizes[][2]{{1280, 720}, {800, 600}, {1920, 1080}, {500, 900}};
    GameState state = NewGame();
    ResetCamera(state.player.position);
    bool allMatch = true;
    for (const auto &size : sizes)
    {
        float w = static_cast<float>(size[0]), h = static_cast<float>(size[1]);
        const float points[][2]{{w * 0.5f, h * 0.5f}, {0.0f, 0.0f}, {w, 0.0f}, {0.0f, h}, {w, h}, {w * 0.5f, 0.0f}, {0.0f, h * 0.5f}};
        glm::mat4 view = ViewMatrix(), projection = ProjectionMatrix(size[0], size[1]);
        glm::vec4 viewport(0.0f, 0.0f, w, h);
        for (const auto &point : points)
        {
            // unProject의 창 좌표는 좌하단 원점이므로 y를 뒤집어 넣는다. z=0 근평면, z=1 원평면.
            glm::vec3 nearPoint = glm::unProject(glm::vec3(point[0], h - point[1], 0.0f), view, projection, viewport);
            glm::vec3 farPoint = glm::unProject(glm::vec3(point[0], h - point[1], 1.0f), view, projection, viewport);
            glm::vec3 expected = glm::normalize(farPoint - nearPoint);
            Ray ray = ScreenRay(point[0], point[1], size[0], size[1]);
            if (glm::distance(ray.origin, nearPoint) > 1.0e-3f || glm::distance(ray.direction, expected) > 1.0e-4f)
            {
                allMatch = false;
            }
        }
    }
    Check(allMatch, "피킹 레이: 창 크기 4종의 중앙·가장자리에서 역행렬 계산이 glm::unProject와 일치");
}

static bool StageMatchesDefinition(const GameState &state, const StageDef &stage)
{
    size_t obstacleIndex = 0, hazardIndex = 0;
    float z = 0.0f;
    for (const TrackLegDef &leg : stage.legs)
    {
        for (const ObstacleSpawn &spawn : leg.obstacles)
        {
            if (obstacleIndex >= state.obstacles.size()) { return false; }
            const Obstacle &obstacle = state.obstacles[obstacleIndex++];
            if (obstacle.type != spawn.type || obstacle.position.z != z + spawn.z) { return false; }
        }
        for (const LogSpawn &spawn : leg.logs)
        {
            if (hazardIndex >= state.hazards.size()) { return false; }
            const Hazard &hazard = state.hazards[hazardIndex++];
            if (hazard.position.x != spawn.x || hazard.position.z != z + spawn.z) { return false; }
        }
        z += leg.length;
    }
    return state.stageLength == stage.length && obstacleIndex == state.obstacles.size() && hazardIndex == state.hazards.size() &&
           state.animals.size() == stage.legs.front().animals.size() + 1;
}

static void TestStageDef()
{
    GameState state = NewGame();
    Check(state.stageIndex == 0 && &CurrentStage(state) == &STAGES[0] && StageMatchesDefinition(state, STAGES[0]),
          "스테이지 정의: 길이·장애물·통나무와 첫 구간의 동물이 STAGES[0]과 일치");
}

// ── 스테이지 2·3·훈련장, 장애물 규칙표, 튜토리얼, 별·저장 ──

// stageIndex 스테이지를 Playing 상태로 새로 시작한다. allHints면 첫 만남 안내를 이미 본 것으로 둔다(패널 없이 진행).
static GameState NewStage(int stageIndex, bool allHints = false)
{
    GameState state;
    if (allHints) { state.hintsShown = ~0u; }
    BuildStage(state, stageIndex);
    state.mode = GameMode::Playing;
    return state;
}

// 봇으로 한 판을 끝까지 진행한 결과.
struct BotRun
{
    bool success = false;
    int hp = 0;
    float time = 0.0f;
    std::vector<HurtCause> hurts; // 피해 원인 순서(디버그 출력용).
    std::string path;             // 실제로 고른 갈림길 순서.
};

// 스테이지별 봇 클리어: 안내 패널은 봇이 닫아 가며 진행한다(최대 300초).
static BotRun BotClear(int stageIndex)
{
    GameState state = NewStage(stageIndex);
    BotRun run;
    float lastRespawn = 0.0f;
    for (float t = 0.0f; t < 300.0f && state.mode == GameMode::Playing; t += DT)
    {
        AutoPlayStep(state);
        StepSimulation(state, DT);
        // 튜토리얼은 체력이 줄지 않으므로 피해 연출이 시작될 때를 센다.
        if (state.player.respawnTimer > 0.0f && lastRespawn <= 0.0f)
        {
            run.hurts.push_back(state.player.hurtCause);
            std::cout << "    (스테이지 " << stageIndex << " 피해: 원인 " << static_cast<int>(state.player.hurtCause)
                      << ", z " << state.player.position.z << ", 체크포인트 " << state.player.checkpoint << ")\n";
        }
        lastRespawn = state.player.respawnTimer;
    }
    run.success = state.mode == GameMode::Result && state.resultSuccess;
    run.hp = state.player.hp;
    run.time = state.time;
    for (int leg = 1; leg <= state.legIndex; ++leg) { run.path += state.legs[leg].turn < 0 ? 'L' : 'R'; }
    return run;
}

static void TestStageClears()
{
    for (int stage = 0; stage < STAGE_COUNT; ++stage)
    {
        BotRun run = BotClear(stage);
        std::cout << "  스테이지 " << stage << " " << STAGES[stage].name << ": 봇 클리어 " << run.time << "초, 체력 " << run.hp
                  << ", 별 기준 " << STAGES[stage].starTime << "초\n";
        Check(run.success && run.hurts.empty() && run.hp == START_HP && run.time < STAGES[stage].starTime,
              std::string("자동 플레이: ") + STAGES[stage].name + "을(를) 무피해로 별 기준 시간 안에 클리어");
    }
}

// 시작 동물을 type으로 바꾼다(규칙 단위 시험용).
static void SetMount(GameState &state, AnimalType type)
{
    Animal &mount = state.animals[0];
    mount = MakeAnimal(mount.id, type, mount.position.x, mount.position.z, mount.speed, 0);
    state.player.position = RiderPosition(mount);
}

// 탄 동물의 앞쪽 끝에서 obstacle 앞면까지 거리.
static float GapTo(const GameState &state, const Obstacle &obstacle)
{
    const Animal *mount = FindAnimal(state, state.player.mountedAnimalId);
    if (!mount) { return 1.0e9f; }
    return obstacle.position.z - obstacle.halfSize.z - (mount->position.z + mount->halfSize.z);
}

static void TestFireWall()
{
    // 코끼리 물 뿌리기: 사거리 안에서 누르면 꺼지고 무사히 지난다.
    GameState spray = NewStage(1, true);
    spray.hazards.clear();
    SetMount(spray, AnimalType::Elephant);
    Run(spray, 30.0f, false, [](const GameState &s) { return GapTo(s, s.obstacles[0]) < 4.0f; });
    Check(UseAbility(spray) && spray.obstacles[0].consumed, "불길: 코끼리 물 뿌리기(사거리 안)로 꺼짐");
    Run(spray, 0.3f, false, [](const GameState &) { return false; });
    float raised = spray.animals[0].abilityPose;
    Run(spray, ABILITY_DURATION + 0.3f, false, [](const GameState &) { return false; });
    Check(raised > 0.99f && spray.animals[0].abilityPose == 0.0f, "능력 동작: 물 뿌리는 동안 abilityPose가 1로 오르고 끝나면 0으로 내려감");
    Run(spray, 10.0f, false, [](const GameState &s) { return s.player.checkpoint >= 1; });
    Check(spray.player.checkpoint >= 1 && spray.player.hp == START_HP, "불길: 꺼진 뒤에는 피해 없이 지남");

    // 사거리 밖에서 누르면 꺼지지 않고 쿨다운만 돈다. 그대로 닿으면 체력 -1 한 번.
    GameState early = NewStage(1, true);
    early.hazards.clear();
    SetMount(early, AnimalType::Elephant);
    Run(early, 30.0f, false, [](const GameState &s) { return GapTo(s, s.obstacles[0]) < SPRAY_RANGE + 3.0f; });
    bool used = UseAbility(early);
    Check(used && !early.obstacles[0].consumed && early.player.abilityCooldownLeft > 0.0f,
          "불길: 사거리 밖에서 누르면 꺼지지 않고 쿨다운만 돎");
    Run(early, 10.0f, false, [](const GameState &s) { return s.player.hp < START_HP; });
    Run(early, RESPAWN_DELAY * 0.9f, false, [](const GameState &) { return false; });
    Check(early.player.hp == START_HP - 1 && early.player.hurtCause == HurtCause::Fire, "불길: 꺼지지 않은 불길에 닿으면 체력 -1(한 번만)");

    // 다른 동물(들소)로 닿으면 체력 -1 한 번.
    GameState bison = NewStage(1, true);
    bison.hazards.clear();
    Run(bison, 30.0f, false, [](const GameState &s) { return s.player.hp < START_HP; });
    Run(bison, RESPAWN_DELAY * 0.9f, false, [](const GameState &) { return false; });
    Check(bison.player.hp == START_HP - 1 && bison.player.hurtCause == HurtCause::Fire && !bison.obstacles[0].consumed,
          "불길: 들소로 닿으면 체력 -1(한 번만), 불길은 그대로");
}

static void TestRiver()
{
    // 하마로 통과: 물에서는 잠기고 느려진다.
    GameState hippo = NewStage(2, true);
    hippo.hazards.clear();
    SetMount(hippo, AnimalType::Hippo);
    bool sank = false, slowed = false;
    const Obstacle river = hippo.obstacles[0];
    for (float t = 0.0f; t < 30.0f && hippo.player.checkpoint < 1 && hippo.mode == GameMode::Playing; t += DT)
    {
        const Animal *mount = FindAnimal(hippo, hippo.player.mountedAnimalId);
        float before = mount->position.z;
        StepSimulation(hippo, DT);
        mount = FindAnimal(hippo, hippo.player.mountedAnimalId);
        if (mount && std::abs(mount->position.z - river.position.z) < river.halfSize.z - 0.5f)
        {
            sank = sank || mount->yOffset == -SWIM_DEPTH;
            slowed = slowed || (mount->position.z - before) < mount->speed * DT * 0.8f;
        }
    }
    Check(hippo.player.checkpoint >= 1 && hippo.player.hp == START_HP && sank && slowed,
          "강: 하마로 헤엄쳐 통과(물에서 잠기고 느려짐), 피해 없음");

    // 다른 동물(들소)로 들어가면 체력 -1 한 번.
    GameState bison = NewStage(2, true);
    bison.hazards.clear();
    Run(bison, 30.0f, false, [](const GameState &s) { return s.player.hp < START_HP; });
    Run(bison, RESPAWN_DELAY * 0.9f, false, [](const GameState &) { return false; });
    Check(bison.player.hp == START_HP - 1 && bison.player.hurtCause == HurtCause::Water, "강: 들소로 들어가면 체력 -1(한 번만)");

    // 강 건너편 동물로는 점프가 시작되지 않는다.
    GameState across = NewStage(2, true);
    Animal &mount = across.animals[0];
    mount.position.z = river.position.z - river.halfSize.z - mount.halfSize.z - 0.1f; // 강 바로 앞.
    across.player.position = RiderPosition(mount);
    Animal other = MakeAnimal(99, AnimalType::Gazelle, 0.5f, river.position.z + river.halfSize.z + 0.5f, 2.9f, 99);
    across.animals.push_back(other);
    Check(!StartJump(across, 99) && !across.player.isJumping, "강: 강 건너편 동물로는 점프가 시작되지 않음");
}

static void TestRespawnAfterNewObstacles()
{
    // 불길을 지난 뒤 피해: 코끼리를 타고 불길 뒤에서 복귀.
    GameState fire = NewStage(1, true);
    Run(fire, 60.0f, true, [](const GameState &s) { return s.player.checkpoint >= 1 && !s.player.isJumping; });
    fire.hazards.clear();
    Run(fire, 30.0f, false, [](const GameState &s) { return s.player.hp < START_HP; });
    Run(fire, 3.0f, false, [](const GameState &s) { return s.player.respawnTimer <= 0.0f; });
    const Animal *mount = FindAnimal(fire, fire.player.mountedAnimalId);
    const Obstacle &passedFire = fire.obstacles[0];
    Check(fire.player.hp == START_HP - 1 && mount && mount->type == AnimalType::Elephant &&
              mount->position.z > passedFire.position.z + passedFire.halfSize.z && fire.player.checkpoint == 1,
          "복귀: 불길을 지난 뒤 피해를 받으면 코끼리를 타고 불길 뒤에서 복귀");

    // 강을 지난 뒤 피해: 하마를 타고 강 뒤에서 복귀.
    GameState river = NewStage(2, true);
    Run(river, 60.0f, true, [](const GameState &s) { return s.player.checkpoint >= 1 && !s.player.isJumping; });
    river.hazards.clear();
    Run(river, 30.0f, false, [](const GameState &s) { return s.player.hp < START_HP; });
    Run(river, 3.0f, false, [](const GameState &s) { return s.player.respawnTimer <= 0.0f; });
    mount = FindAnimal(river, river.player.mountedAnimalId);
    const Obstacle &passedRiver = river.obstacles[0];
    Check(river.player.hp == START_HP - 1 && mount && mount->type == AnimalType::Hippo &&
              mount->position.z > passedRiver.position.z + passedRiver.halfSize.z && river.player.checkpoint == 1,
          "복귀: 강을 지난 뒤 피해를 받으면 하마를 타고 강 뒤에서 복귀");
}

static void TestStageSwitch()
{
    // 한 판을 조금 진행해 상태를 어지럽힌 뒤 다른 스테이지로 바꾼다.
    bool allMatch = true;
    for (int stage = 0; stage < STAGE_COUNT; ++stage)
    {
        GameState state = NewStage(0);
        Run(state, 40.0f, false, [](const GameState &s) { return s.player.hp < START_HP; });
        state.player.abilityCooldownLeft = 2.0f;
        state.player.checkpoint = 2;
        BuildStage(state, stage);
        const StageDef &def = STAGES[stage];
        bool ok = state.stageIndex == stage && state.player.hp == START_HP && state.player.abilityCooldownLeft == 0.0f &&
                  state.player.checkpoint == 0 && StageMatchesDefinition(state, def) &&
                  state.tutorial.active == (stage == TUTORIAL_STAGE);
        if (!ok) { allMatch = false; }
    }
    Check(allMatch, "스테이지 전환: 4개 스테이지 모두 체력·쿨다운·체크포인트 초기화, 길이·장애물·동물 수가 정의와 일치");
}

static void TestNoInputEachStage()
{
    // 입력이 없으면 피해가 1씩 들어가 실패로 끝난다(첫 만남 안내는 본 것으로 둔다).
    bool allFail = true;
    for (int stage = 0; stage < PLAY_STAGE_COUNT; ++stage)
    {
        GameState state = NewStage(stage, true);
        int drops = 0, lastHp = state.player.hp;
        bool single = true;
        for (float t = 0.0f; t < 120.0f && state.mode == GameMode::Playing; t += DT)
        {
            StepSimulation(state, DT);
            if (state.player.hp != lastHp)
            {
                if (lastHp - state.player.hp != 1) { single = false; }
                ++drops;
                lastHp = state.player.hp;
            }
        }
        if (!(state.mode == GameMode::Result && !state.resultSuccess && drops == START_HP && single)) { allFail = false; }
    }
    Check(allFail, "입력 없음: 스테이지 1·2·3 모두 피해가 1씩 들어가 실패로 끝남(멈춤 없음)");
}

static void TestTutorial()
{
    // 패널이 열려 있으면 진행이 멈춘다.
    GameState state = NewStage(TUTORIAL_STAGE);
    float z0 = state.player.position.z;
    Run(state, 2.0f, false, [](const GameState &) { return false; });
    Check(state.tutorial.panelOpen && state.player.position.z == z0 && state.time == 0.0f && state.tutorial.step == TutorialStep::Steer,
          "튜토리얼: 안내 패널이 열려 있으면 진행이 멈춤");

    // 조건을 채우기 전에는 다음 단계로 넘어가지 않는다: 왼쪽만 움직이면 조향 단계에 머문다.
    CloseTutorialPanel(state);
    for (float t = 0.0f; t < 0.8f; t += DT)
    {
        state.player.steerInput = -1.0f; // 왼쪽(+X).
        StepSimulation(state, DT);
    }
    bool stayed = state.tutorial.step == TutorialStep::Steer && !state.tutorial.panelOpen;
    for (float t = 0.0f; t < 1.2f && !state.tutorial.panelOpen; t += DT)
    {
        state.player.steerInput = 1.0f; // 오른쪽(-X).
        StepSimulation(state, DT);
    }
    state.player.steerInput = 0.0f;
    Check(stayed && state.tutorial.step == TutorialStep::Dodge && state.tutorial.panelOpen,
          "튜토리얼: 좌우 조향을 모두 채우기 전에는 다음 단계로 넘어가지 않음");

    // 실패해도 체력 유지, 단계 시작 지점으로 복귀하고 패널을 다시 연다(피하기 단계에서 통나무에 부딪힘).
    float stepStart = state.tutorial.stepStartZ;
    CloseTutorialPanel(state);
    state.animals[0].position.x = state.hazards[0].position.x; // 통나무 정면으로.
    Run(state, 10.0f, false, [](const GameState &s) { return s.player.respawnTimer > 0.0f; });
    HurtCause cause = state.player.hurtCause;
    Run(state, 3.0f, false, [](const GameState &s) { return s.player.respawnTimer <= 0.0f; });
    const Animal *mount = FindAnimal(state, state.player.mountedAnimalId);
    Check(cause == HurtCause::Log && state.player.hp == START_HP && state.tutorial.step == TutorialStep::Dodge &&
              state.tutorial.panelOpen && mount && std::abs(mount->position.z - stepStart) < 0.5f,
          "튜토리얼: 통나무에 부딪혀도 체력 유지, 피하기 단계 시작 지점으로 복귀하고 안내를 다시 띄움");

    // 도약 단계에서 균열에 빠지면 가젤을 탄 채 단계 시작 근처로 돌아온다.
    GameState leap = NewStage(TUTORIAL_STAGE);
    Run(leap, 60.0f, true, [](const GameState &s) { return s.tutorial.step == TutorialStep::Leap; });
    CloseTutorialPanel(leap);
    Run(leap, 20.0f, false, [](const GameState &s) { return s.player.respawnTimer > 0.0f; });
    cause = leap.player.hurtCause;
    Run(leap, 3.0f, false, [](const GameState &s) { return s.player.respawnTimer <= 0.0f; });
    mount = FindAnimal(leap, leap.player.mountedAnimalId);
    Check(cause == HurtCause::Crack && leap.player.hp == START_HP && leap.tutorial.step == TutorialStep::Leap &&
              leap.tutorial.panelOpen && mount && mount->type == AnimalType::Gazelle &&
              mount->position.z < leap.obstacles[0].position.z - TUTORIAL_RESPAWN_GAP,
          "튜토리얼: 균열에 빠져도 체력 유지, 가젤을 탄 채 도약 단계 시작 지점으로 복귀");

    // 단계 순서: 봇으로 끝까지 가며 지나간 단계를 기록한다.
    GameState order = NewStage(TUTORIAL_STAGE);
    std::vector<TutorialStep> steps{order.tutorial.step};
    for (float t = 0.0f; t < 120.0f && order.mode == GameMode::Playing; t += DT)
    {
        AutoPlayStep(order);
        StepSimulation(order, DT);
        if (order.tutorial.step != steps.back()) { steps.push_back(order.tutorial.step); }
    }
    std::vector<TutorialStep> expected{TutorialStep::Steer, TutorialStep::Dodge, TutorialStep::Mount,
                                       TutorialStep::Leap, TutorialStep::Charge, TutorialStep::Done};
    Check(steps == expected && order.resultSuccess, "튜토리얼: 조향 → 피하기 → 갈아타기 → 도약 → 돌진 → 완료 순서로 진행해 출구 도착");
}

static void TestFirstMeeting()
{
    // 스테이지 2: 불길이 다가오면 한 번 멈추고 안내, 두 번째 불길에서는 다시 띄우지 않는다.
    GameState state = NewStage(1);
    Run(state, 30.0f, false, [](const GameState &s) { return s.tutorial.panelOpen; });
    bool first = state.tutorial.panelOpen && state.tutorial.hint == static_cast<int>(ObstacleType::FireWall) &&
                 std::string(PanelTitle(state)).find("불길") != std::string::npos;
    int opened = 0;
    GameState bot = NewStage(1);
    for (float t = 0.0f; t < 120.0f && bot.mode == GameMode::Playing; t += DT)
    {
        if (bot.tutorial.panelOpen && bot.tutorial.hint == static_cast<int>(ObstacleType::FireWall)) { ++opened; }
        AutoPlayStep(bot);
        StepSimulation(bot, DT);
    }
    Check(first && opened == 1 && bot.resultSuccess, "첫 만남 안내: 스테이지 2의 불길은 처음 한 번만 멈추고 안내");
}

// 복귀와 대기 자리에 통나무의 충돌 상자가 걸리지 않는지 확인한다.
static bool ClearAt(const TrackLegDef &leg, float x, float z, float halfX, float behind, float ahead)
{
    const Hazard hazard;
    for (const LogSpawn &log : leg.logs)
    {
        float dz = log.z - z;
        if (dz > -behind && dz < ahead && std::abs(log.x - x) < hazard.halfSize.x + halfX) { return false; }
    }
    return true;
}

static bool CheckLegLayout(const TrackLegDef &leg, float startZ, AnimalType startAnimal)
{
    float respawnZ = startZ;
    AnimalType ride = startAnimal;
    for (size_t k = 0; k <= leg.obstacles.size(); ++k)
    {
        if (!ClearAt(leg, 0.0f, respawnZ, 0.7f, 2.0f, 6.0f)) { return false; }
        if (k == leg.obstacles.size()) { break; }

        const ObstacleSpawn &obstacle = leg.obstacles[k];
        float half = ObstacleHalfSize(obstacle.type).z;
        float front = obstacle.z - half;
        AnimalType needed = CounterAnimal(obstacle.type);
        glm::vec3 rider(0.0f, AnimalBackHeight(ride), respawnZ + 1.5f);
        bool reachable = ride == needed;
        for (const AnimalSpawn &spawn : leg.animals)
        {
            glm::vec3 feet(spawn.x, 0.0f, spawn.z);
            size_t segment = static_cast<size_t>(spawn.segment);
            if (segment == k && spawn.type == needed && glm::distance(rider, feet) <= JUMP_RANGE * 0.95f)
            {
                reachable = true;
            }
            if (segment > k)
            {
                float dz = spawn.z - (front - 0.8f);
                if (std::sqrt(dz * dz + 1.2f * 1.2f) <= JUMP_RANGE) { return false; }
            }
            if (segment <= k && !(obstacle.type == ObstacleType::Crack && spawn.type == AnimalType::Gazelle) &&
                !(obstacle.type == ObstacleType::River && spawn.type == AnimalType::Hippo))
            {
                const Animal animal = MakeAnimal(0, spawn.type, spawn.x, spawn.z, spawn.speed, spawn.segment);
                float waitZ = std::max(spawn.z, front - animal.halfSize.z - NPC_WAIT_GAP);
                float reach = animal.halfSize.z + Hazard{}.halfSize.z;
                if (!ClearAt(leg, spawn.x, waitZ, animal.halfSize.x, reach, reach)) { return false; }
            }
        }
        if (!reachable) { return false; }
        respawnZ = obstacle.z + half + CHECKPOINT_MARGIN;
        ride = needed;
    }
    for (const AnimalSpawn &spawn : leg.animals)
    {
        const Animal animal = MakeAnimal(0, spawn.type, spawn.x, spawn.z, spawn.speed, spawn.segment);
        float reach = animal.halfSize.z + Hazard{}.halfSize.z;
        if (!ClearAt(leg, spawn.x, spawn.z, animal.halfSize.x, reach, reach)) { return false; }
    }
    return true;
}

static void TestLayoutRules()
{
    bool positions = true, forkGaps = true, connected = true;
    for (int stage = 0; stage < STAGE_COUNT; ++stage)
    {
        GameState state = NewStage(stage, true);
        const StageDef &def = STAGES[stage];
        int expectedCount = stage == TUTORIAL_STAGE ? 1 : MAX_LEGS;
        connected = connected && state.legCount == expectedCount && state.legs[0].zStart == 0.0f &&
                    CurrentLegIndex(state) == 0 && state.legs[state.legCount - 1].zEnd == state.stageLength;
        for (int legIndex = 0; legIndex < state.legCount; ++legIndex)
        {
            const TrackLeg &track = state.legs[legIndex];
            if (legIndex > 0 && track.zStart != state.legs[legIndex - 1].zEnd) { connected = false; }
            connected = connected && track.turn == 0 && track.zEnd - track.zStart == def.legs[legIndex].length;
            bool incomingFork = legIndex > 0;
            bool outgoingFork = legIndex + 1 < state.legCount;
            for (int turn : {-1, 1})
            {
                TrackLegDef leg = StageLegForTurn(def, legIndex, turn);
                float startZ = incomingFork ? FORK_ENTRY_MARGIN : def.startZ;
                AnimalType startAnimal = incomingFork ? AnimalType::Elephant : def.startAnimal;
                bool layout = CheckLegLayout(leg, startZ, startAnimal);
                bool gap = true;
                for (const AnimalSpawn &animal : leg.animals)
                {
                    if (incomingFork && animal.z < FORK_ANIMAL_GAP) { gap = false; }
                    if (outgoingFork && animal.z > leg.length - FORK_ANIMAL_GAP) { gap = false; }
                }
                if (incomingFork)
                {
                    for (const ObstacleSpawn &obstacle : leg.obstacles)
                    {
                        if (obstacle.z - ObstacleHalfSize(obstacle.type).z < FORK_SAFE_LENGTH) { gap = false; }
                    }
                    for (const LogSpawn &log : leg.logs)
                    {
                        if (log.z - Hazard{}.halfSize.z < FORK_SAFE_LENGTH) { gap = false; }
                    }
                    const TrackLegDef &previous = def.legs[legIndex - 1];
                    for (const AnimalSpawn &animal : leg.animals)
                    {
                        if (animal.z + FORK_ANIMAL_GAP <= JUMP_RANGE) { gap = false; }
                        for (const ObstacleSpawn &obstacle : previous.obstacles)
                        {
                            float front = obstacle.z - ObstacleHalfSize(obstacle.type).z;
                            if (previous.length + animal.z - front <= JUMP_RANGE) { layout = false; }
                        }
                    }
                }
                if (outgoingFork)
                {
                    float returnZ = leg.length - FORK_LOOKAHEAD;
                    const ObstacleSpawn &last = leg.obstacles.back();
                    layout = layout && returnZ >= last.z + ObstacleHalfSize(last.type).z + CHECKPOINT_MARGIN &&
                             ClearAt(leg, 0.0f, returnZ, 0.7f, 2.0f, 6.0f);
                }
                if (!layout || !gap)
                {
                    std::cout << "    (스테이지 " << stage + 1 << ", 구간 " << legIndex + 1 << ", 방향 " << turn
                              << ": 배치 " << layout << ", 갈림길 여유 " << gap << ")\n";
                }
                positions = positions && layout;
                forkGaps = forkGaps && gap;
            }
        }
    }
    Check(positions, "배치 규칙: 양쪽 길에서 맞는 동물은 사거리 안, 장애물 너머 동물은 사거리 밖, 복귀·대기 자리는 안전");
    Check(forkGaps, "갈림길 배치: 양쪽 6m에 동물 없음, 직후 10m에 장애물·통나무 없음");
    Check(connected, "구간 정의: 본 스테이지 4구간·훈련장 1구간, 모든 경계가 이어지고 마지막이 출구");
}

static void TestForcedPaths()
{
    for (int stage = 0; stage < PLAY_STAGE_COUNT; ++stage)
    {
        for (const char *path : {"LLL", "RRR", "LRL", "RLR"})
        {
            SetAutoPlayPath(path);
            BotRun run = BotClear(stage);
            std::cout << "  스테이지 " << stage + 1 << " " << path << ": " << run.time << "초, 체력 " << run.hp
                      << ", 실제 경로 " << run.path << ", 별 기준 " << STAGES[stage].starTime << "초\n";
            Check(run.path == path && run.success && run.hurts.empty() && run.hp == START_HP && run.time < STAGES[stage].starTime,
                  "자동 플레이: 스테이지 " + std::to_string(stage + 1) + " 경로 " + path + " 무피해 클리어");
        }
    }
    SetAutoPlayPath(nullptr);
}

static void PlaceAtFork(GameState &state, float x, AnimalType type)
{
    Animal *mount = FindAnimal(state, state.player.mountedAnimalId);
    mount->type = type;
    mount->position.x = x;
    mount->position.z = state.legs[state.legIndex].zEnd - 0.01f;
    state.player.position = RiderPosition(*mount);
}

static void TestFork()
{
    GameState left = NewStage(1, true), right = left;
    ObstacleType leftType{}, rightType{};
    bool previews = NextForkDistance(left) == left.legs[0].zEnd - left.player.position.z &&
                    NextForkObstacle(left, -1, leftType) && NextForkObstacle(left, 1, rightType) &&
                    leftType == ObstacleType::FireWall && rightType == ObstacleType::River;
    PlaceAtFork(left, 1.0f, AnimalType::Gazelle);
    PlaceAtFork(right, -1.0f, AnimalType::Bison);
    int priorAnimal = right.animals[1].id;
    StepSimulation(left, DT);
    StepSimulation(right, DT);
    Check(previews && CurrentLegIndex(left) == 1 && left.legs[1].turn == -1 && NextObstacle(left)->type == leftType &&
              CurrentLegIndex(right) == 1 && right.legs[1].turn == 1 && NextObstacle(right)->type == rightType &&
              NextObstacle(right)->halfSize.z == RIVER_HALF_LENGTH && !FindAnimal(right, priorAnimal),
          "갈림길: +X는 왼쪽 불길, -X는 오른쪽 강을 고르고 이전 동물 떼는 사라짐");

    GameState center = NewStage(1, true);
    PlaceAtFork(center, 0.0f, AnimalType::Gazelle);
    StepSimulation(center, DT);
    bool hit = center.player.hp == START_HP - 1 && center.player.hurtCause == HurtCause::Fork;
    ApplyHurt(center, HurtCause::Fork);
    Run(center, 3.0f, false, [](const GameState &s) { return s.player.respawnTimer <= 0.0f; });
    Check(hit && center.player.hp == START_HP - 1 && CurrentLegIndex(center) == 0 &&
              center.player.position.z == center.legs[0].zEnd - FORK_LOOKAHEAD,
          "갈림길: 가운데 바위 피해는 한 번, 갈림길 20m 앞으로 복귀");

    GameState practice = NewStage(0);
    practice.animals[0].position.z = practice.legs[0].zEnd - FORK_LOOKAHEAD;
    practice.player.position = RiderPosition(practice.animals[0]);
    StepSimulation(practice, DT);
    bool hint = practice.tutorial.panelOpen && practice.tutorial.hint == FORK_HINT && std::string(PanelTitle(practice)) == "갈림길";
    CloseTutorialPanel(practice);
    PlaceAtFork(practice, FORK_CENTER_HALF, AnimalType::Bison);
    StepSimulation(practice, DT);
    bool practiceHit = practice.player.hurtCause == HurtCause::Fork;
    Run(practice, 3.0f, false, [](const GameState &s) { return s.player.respawnTimer <= 0.0f; });
    StepSimulation(practice, DT);
    Check(hint && practiceHit && practice.player.hp == START_HP && CurrentLegIndex(practice) == 0 &&
              !practice.tutorial.panelOpen && NextForkDistance(practice) <= FORK_LOOKAHEAD,
          "첫 갈림길: 걸쳐도 체력 유지, 갈림길 안내는 한 번만 열림");

    ApplyHurt(left, HurtCause::Log);
    Run(left, 3.0f, false, [](const GameState &s) { return s.player.respawnTimer <= 0.0f; });
    const Animal *mount = FindAnimal(left, left.player.mountedAnimalId);
    bool entry = mount && mount->type == AnimalType::Gazelle && mount->position.z == left.legs[1].zStart + FORK_ENTRY_MARGIN;
    left.player.invincibleLeft = 0.0f;
    ++left.player.checkpoint;
    ApplyHurt(left, HurtCause::Log);
    Run(left, 3.0f, false, [](const GameState &s) { return s.player.respawnTimer <= 0.0f; });
    mount = FindAnimal(left, left.player.mountedAnimalId);
    const Obstacle &passed = left.obstacles[left.player.checkpoint - 1];
    Check(entry && mount && mount->type == AnimalType::Elephant &&
              mount->position.z == passed.position.z + passed.halfSize.z + CHECKPOINT_MARGIN && left.legs[1].turn == -1,
          "갈림길 뒤 복귀: 구간 첫머리는 진입 동물, 장애물 뒤는 앞 장애물에 맞는 동물");

    GameState stop = NewStage(1, true);
    float boundary = stop.legs[0].zEnd;
    Animal &npc = stop.animals[1];
    npc.position.z = boundary - FORK_ANIMAL_GAP - 0.01f;
    int npcId = npc.id;
    StepSimulation(stop, DT);
    StepSimulation(stop, DT);
    const Animal *waiting = FindAnimal(stop, npcId);
    PlaceAtFork(stop, 1.0f, AnimalType::Bison);
    Check(waiting && waiting->position.z == boundary - FORK_ANIMAL_GAP && waiting->waiting &&
              !StartJump(stop, npcId) && !stop.player.isJumping,
          "갈림길: 다른 동물은 경계 6m 앞에 멈추고, 경계로 들어가는 중에는 점프를 시작하지 않음");
}

static void TestMirroredLegs()
{
    const ObstacleType pairs[]{ObstacleType::Rock, ObstacleType::Crack, ObstacleType::River, ObstacleType::FireWall};
    bool swapped = true;
    for (int stage = 0; stage < PLAY_STAGE_COUNT; ++stage)
    {
        const StageDef &def = STAGES[stage];
        for (int i = 1; i < MAX_LEGS; ++i)
        {
            TrackLegDef left = StageLegForTurn(def, i, -1), right = StageLegForTurn(def, i, 1);
            bool same = stage == 0 && i == 1;
            for (size_t k = 0; k < left.obstacles.size(); ++k)
            {
                const ObstacleSpawn &a = left.obstacles[k], &b = right.obstacles[k];
                ObstacleType expected = same ? a.type : pairs[static_cast<int>(a.type)];
                swapped = swapped && b.type == expected && b.z == a.z;
            }
            for (size_t k = 0; k < left.animals.size(); ++k)
            {
                const AnimalSpawn &a = left.animals[k], &b = right.animals[k];
                const ObstacleSpawn &beforeRight = right.obstacles[b.segment];
                swapped = swapped && a.segment == b.segment && b.type == CounterAnimal(beforeRight.type);
                if (same) { swapped = swapped && a.type == b.type && a.x == b.x && a.z == b.z; }
            }
        }
    }
    Check(swapped, "좌우 맞바꾸기: 오른쪽은 짝 장애물과 맞는 동물, 협곡 첫 갈림길은 양쪽이 같음");
}

static void TestInputBuffer()
{
    GameState spray = NewStage(1, true);
    SetMount(spray, AnimalType::Elephant);
    spray.animals[0].position.z = spray.obstacles[0].position.z - 5.0f;
    spray.player.position = RiderPosition(spray.animals[0]);
    spray.player.abilityCooldownLeft = 0.1f;
    bool waited = !UseAbility(spray) && !spray.player.abilityActive && spray.player.bufferedAbilityLeft > 0.0f;
    Run(spray, 0.08f, false, [](const GameState &) { return false; });
    waited = waited && !spray.obstacles[0].consumed;
    bool activated = Run(spray, 0.03f, false, [](const GameState &s) { return s.player.abilityActive; });
    bool signaled = spray.obstacles[0].consumed && spray.notice == "불길을 껐다" && spray.player.bufferedAbilityLeft == 0.0f;
    spray.obstacles[0].consumed = false;
    spray.animals[0].speed = 0.0f;
    Run(spray, ABILITY_COOLDOWN + 0.5f, false, [](const GameState &) { return false; });
    Check(waited && activated && signaled && !spray.player.abilityActive && !spray.obstacles[0].consumed,
          "입력 버퍼: 쿨다운 0.1초 전 Space는 준비 즉시 한 번 발동하고 능력·불 끄기·알림이 함께 바뀜");

    GameState early = NewStage(0, true);
    early.player.abilityCooldownLeft = 0.3f;
    bool rejected = !UseAbility(early) && early.player.bufferedAbilityLeft == 0.0f;
    Run(early, 0.5f, false, [](const GameState &) { return false; });
    Check(rejected && !early.player.abilityActive && early.player.abilityCooldownLeft == 0.0f,
          "입력 버퍼: 쿨다운 0.3초 전 Space는 저장되지 않음");

    GameState jump = NewStage(0, true);
    int original = jump.player.mountedAnimalId;
    int target = jump.animals[1].id;
    jump.animals[1].position.z = jump.animals[0].position.z + 1.0f;
    bool started = StartJump(jump, target);
    bool rejectedClick = !StartJump(jump, original) && jump.player.bufferedJumpTargetId == -1;
    Run(jump, JUMP_TIME, false, [](const GameState &s) { return s.player.jumpTime >= JUMP_TIME - 0.1f; });
    bool storedClick = !StartJump(jump, original) && jump.player.bufferedJumpTargetId == original;
    Run(jump, 1.0f, false, [](const GameState &s) { return s.player.isJumping && s.player.jumpTargetId == s.animals[0].id; });
    bool chained = jump.player.isJumping && jump.player.jumpTargetId == original && jump.player.bufferedJumpTargetId == -1;
    Run(jump, 1.0f, false, [](const GameState &s) { return !s.player.isJumping; });
    Check(started && rejectedClick && storedClick && chained && jump.player.mountedAnimalId == original && jump.player.hp == START_HP,
          "입력 버퍼: 착지 0.1초 전 클릭은 착지 뒤 한 번 실행, 점프 시작 직후 클릭은 저장되지 않음");

    GameState hurt = NewStage(0, true);
    hurt.player.abilityCooldownLeft = 0.1f;
    UseAbility(hurt);
    hurt.player.bufferedJumpLeft = INPUT_BUFFER_TIME;
    hurt.player.bufferedJumpTargetId = hurt.animals[1].id;
    ApplyHurt(hurt, HurtCause::Log);
    bool cleared = hurt.player.bufferedAbilityLeft == 0.0f && hurt.player.bufferedJumpLeft == 0.0f &&
                   hurt.player.bufferedJumpTargetId == -1;
    Run(hurt, 2.0f, false, [](const GameState &s) { return s.player.respawnTimer <= 0.0f; });
    Check(cleared && !hurt.player.abilityActive && !hurt.player.isJumping, "입력 버퍼: 피해가 발생하면 두 입력 모두 비우고 복귀 뒤 실행하지 않음");

    GameState pause = NewStage(0, true);
    pause.player.abilityCooldownLeft = 0.1f;
    UseAbility(pause);
    pause.paused = true;
    StepSimulation(pause, DT);
    float time = pause.time;
    pause.paused = false;
    Run(pause, 0.2f, false, [](const GameState &) { return false; });
    Check(time == 0.0f && pause.player.bufferedAbilityLeft == 0.0f && !pause.player.abilityActive,
          "입력 버퍼: 정지 상태에서는 시간이 흐르지 않고, 재개 뒤 쌓아 둔 입력을 실행하지 않음");
}

static void TestStarsAndSave()
{
    GameState state = NewStage(0);
    state.mode = GameMode::Result;
    state.resultSuccess = true;
    float limit = STAGES[0].starTime;
    state.player.hp = START_HP;
    state.time = limit - 1.0f;
    int all = ComputeStars(state);
    state.player.hp = 1;
    int lowHp = ComputeStars(state);
    state.player.hp = START_HP;
    state.time = limit + 1.0f;
    int slow = ComputeStars(state);
    state.player.hp = 1;
    int clearOnly = ComputeStars(state);
    state.resultSuccess = false;
    int failed = ComputeStars(state);
    Check(all == 3 && lowHp == 2 && slow == 2 && clearOnly == 1 && failed == 0,
          "별: 클리어·체력·기준 시간 조합(3·2·2·1개, 실패 0개)");

    // 저장: 클리어하면 다음 스테이지가 열리고, 더 나쁜 기록·별로는 덮어쓰지 않는다.
    GameState save = NewStage(0);
    save.mode = GameMode::Result;
    save.resultSuccess = true;
    save.player.hp = START_HP;
    save.time = limit - 5.0f;
    ApplyClearToSave(save);
    bool unlocked = save.save.unlockedStages == 2 && save.save.bestTime[0] == limit - 5.0f && save.save.bestStars[0] == 3 && save.newRecord;
    save.player.hp = 1;
    save.time = limit + 5.0f;
    ApplyClearToSave(save);
    bool kept = save.save.bestTime[0] == limit - 5.0f && save.save.bestStars[0] == 3 && !save.newRecord && save.stars == 1 &&
                save.save.unlockedStages == 2;
    save.stageIndex = TUTORIAL_STAGE;
    ApplyClearToSave(save);
    Check(unlocked && kept && save.save.tutorialDone, "저장: 클리어 시 다음 스테이지 열림, 더 나쁜 기록·별로는 덮어쓰지 않음, 훈련장 완료 기록");
}

int RunSelfTest()
{
    failures = 0;
    SetAutoPlayPath(nullptr);
    TestClear();
    TestNoInputFails();
    TestJump();
    TestAbilityMisuse();
    TestHazards();
    TestRestart();
    TestPicking();
    TestSubstep();
    TestScreenRay();
    TestStageDef();
    TestStageClears();
    TestFireWall();
    TestRiver();
    TestRespawnAfterNewObstacles();
    TestStageSwitch();
    TestNoInputEachStage();
    TestTutorial();
    TestFirstMeeting();
    TestLayoutRules();
    TestForcedPaths();
    TestFork();
    TestMirroredLegs();
    TestInputBuffer();
    TestStarsAndSave();
    std::cout << (failures == 0 ? "SELFTEST OK" : "SELFTEST FAILED") << " (" << failures << " failed)\n";
    return failures;
}
