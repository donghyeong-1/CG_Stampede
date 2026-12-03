#include "logic/AutoPlay.h"
#include "logic/Camera.h"
#include "logic/Picking.h"
#include "logic/Simulation.h"
#include "logic/Stage.h"

void AutoPlayStep(GameState &state)
{
    PlayerState &player = state.player;
    if (state.mode != GameMode::Playing) { return; }
    player.steerInput = 0.0f;
    if (player.isJumping || player.respawnTimer > 0.0f) { return; }
    const Animal *mount = FindAnimal(state, player.mountedAnimalId);
    if (!mount) { return; }

    // 조향: 앞쪽 통나무를 피한다. x 이동 = steerInput × STEER_RIGHT_SIGN 이므로 부호를 맞춘다.
    player.steerInput = DodgeDirection(state, *mount, 8.0f) * STEER_RIGHT_SIGN;

    const Obstacle *next = NextObstacle(state);
    if (!next) { return; }
    AnimalType needed = next->type == ObstacleType::Crack ? AnimalType::Gazelle : AnimalType::Bison;
    if (mount->type != needed)
    {
        // 필요한 종류 중 사거리 안에서 가장 가까운 동물로 갈아탄다.
        int best = -1;
        float bestDistance = JUMP_RANGE;
        for (const Animal &animal : state.animals)
        {
            if (animal.type != needed || animal.id == mount->id || animal.yOffset < 0.0f) { continue; }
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
    float front = next->position.z - next->halfSize.z;
    float gap = next->type == ObstacleType::Crack ? front - mount->position.z
                                                  : front - (mount->position.z + mount->halfSize.z);
    float trigger = next->type == ObstacleType::Crack ? 1.2f : 2.0f;
    if (gap < trigger) { UseAbility(state); }
}

// ── 자체 검증 ──
static const float DT = 1.0f / 120.0f;
static int failures = 0;

// 항목 하나의 결과를 출력하고 실패 수를 센다.
static void Check(bool condition, const char *name)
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
    Check(state.obstacles[1].consumed && state.obstacles[3].consumed, "들소 돌진: 바위가 부서짐");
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
    Run(state, 30.0f, false, [](const GameState &s) { return s.player.position.z > 21.0f; });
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
    Run(rock, 30.0f, false, [](const GameState &s) { return s.player.position.z > 41.0f; });
    rock.player.abilityCooldownLeft = 0.0f;
    UseAbility(rock);
    Run(rock, 5.0f, false, [](const GameState &s) { return s.player.hp < START_HP; });
    Check(rock.player.hp == START_HP - 1 && rock.player.hurtCause == HurtCause::Rock && !rock.obstacles[1].consumed,
          "오사용: 가젤 도약으로는 바위를 넘지 못하고 체력 -1");
    Run(rock, 3.0f, false, [](const GameState &s) { return s.player.respawnTimer <= 0.0f; });
    Check(rock.player.checkpoint == 1 && rock.player.position.z > 26.0f && rock.player.position.z < 40.0f,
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
    for (float t = 0.0f; t < 6.0f; t += DT)
    {
        const Animal *mount = FindAnimal(dodge, dodge.player.mountedAnimalId);
        dodge.player.steerInput = mount ? DodgeDirection(dodge, *mount, 8.0f) * STEER_RIGHT_SIGN : 0.0f;
        StepSimulation(dodge, DT);
    }
    Check(dodge.player.hp == START_HP && dodge.player.position.z > 16.0f, "통나무: A/D 조향으로 피하면 피해 없음");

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

static void TestStageDef()
{
    // 스테이지 정의를 그대로 상태로 옮겼는가.
    GameState state;
    BuildStage(state, 0);
    const StageDef &stage = STAGES[0];
    bool sameObstacles = state.obstacles.size() == stage.obstacles.size();
    for (size_t i = 0; sameObstacles && i < state.obstacles.size(); ++i)
    {
        sameObstacles = state.obstacles[i].type == stage.obstacles[i].type && state.obstacles[i].position.z == stage.obstacles[i].z;
    }
    Check(state.stageIndex == 0 && &CurrentStage(state) == &STAGES[0] && state.stageLength == stage.length && sameObstacles &&
              state.animals.size() == stage.animals.size() + 1 && state.hazards.size() == stage.logs.size(),
          "스테이지 정의: BuildStage(state, 0) 뒤 길이·장애물·동물(시작 동물 포함)·통나무 수가 STAGES[0]과 일치");
}

int RunSelfTest()
{
    failures = 0;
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
    std::cout << (failures == 0 ? "SELFTEST OK" : "SELFTEST FAILED") << " (" << failures << " failed)\n";
    return failures;
}
