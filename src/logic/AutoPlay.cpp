#include "logic/AutoPlay.h"
#include "logic/Camera.h"
#include "logic/LegLayout.h"
#include "logic/Picking.h"
#include "logic/RecordTests.h"
#include "logic/Simulation.h"
#include "logic/Stage.h"
#include "logic/Tutorial.h"

static std::string autoPlayPath;
static bool autoPlayTricks = false;

void SetAutoPlayTricks(bool enabled)
{
    autoPlayTricks = enabled;
}

// 묘기를 해도 되는가: 묘기 동안 달려갈 거리(+ 여유) 안에 장애물·통나무·마주 오는 동물·갈림길·구할 아기가 없어야 한다.
// 다음 장애물은 그 뒤에 능력을 쓸 거리(SPRAY_RANGE)까지 비어 있어야 하고, 맞는 동물을 타고 있어야 한다.
static bool TrickSafe(const GameState &state, const Animal &mount, Trick trick)
{
    float reach = mount.speed * state.speedScale * TrickDuration(trick) + 6.0f;
    float z = mount.position.z, nose = z + mount.halfSize.z;
    if (const Obstacle *next = NextObstacle(state))
    {
        if (CounterAnimal(next->type) != mount.type) { return false; }
        if (next->position.z - next->halfSize.z - nose < reach + SPRAY_RANGE) { return false; }
    }
    for (const Hazard &hazard : state.hazards)
    {
        if (!hazard.broken && hazard.position.z > z - 2.0f && hazard.position.z < z + reach + 4.0f) { return false; }
    }
    for (const Oncomer &oncomer : state.oncomers)
    {
        if (!oncomer.passed && oncomer.position.z > z - 2.0f && oncomer.position.z < z + reach + ONCOMER_TRIGGER + 10.0f) { return false; }
    }
    float fork = NextForkDistance(state);
    if (fork >= 0.0f && fork < reach + FORK_ANIMAL_GAP + 2.0f) { return false; }
    if (state.stageLength - z < reach) { return false; }
    for (int i = 0; i < state.babyCount; ++i)
    {
        const Baby &baby = state.babies[i];
        if (baby.rescued || baby.missed || baby.leg != state.legIndex || state.legs[baby.leg].turn != baby.turn) { continue; }
        if (baby.position.z > z - BABY_RESCUE_RADIUS && baby.position.z < z + reach + 16.0f) { return false; }
    }
    return true;
}

void SetAutoPlayPath(const char *path)
{
    autoPlayPath = path ? path : "";
}

static int AutoPlayForkTurn(const GameState &state, AnimalType mountType)
{
    size_t leg = static_cast<size_t>(CurrentLegIndex(state));
    // easy / hard: 갈림길마다 쉬운 쪽 / 험한 쪽(state.hardTurn)을 고른다.
    int hard = leg + 1 < static_cast<size_t>(MAX_LEGS) ? state.hardTurn[leg + 1] : 0;
    if (hard != 0 && autoPlayPath == "easy") { return -hard; }
    if (hard != 0 && autoPlayPath == "hard") { return hard; }
    if (leg < autoPlayPath.size() && autoPlayPath != "easy" && autoPlayPath != "hard")
    {
        if (autoPlayPath[leg] == 'L') { return -1; }
        if (autoPlayPath[leg] == 'R') { return 1; }
        // C(영상용 V8): 아직 피해를 받지 않았으면 가운데로 가서 갈림길 바위에 부딪힌다(피해와 복귀를 보여 준다). 그 뒤에는 기본 쪽.
        if (autoPlayPath[leg] == 'C' && state.player.hp >= StartHp(state)) { return 0; }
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

// 험한 길에서 구할 아기가 앞 14m 안에 있으면 붙을 x(아기보다 1.2m 안쪽 줄, |x| ≈ 1.2)를 goal에 쓴다.
static bool BabyGoal(const GameState &state, const Animal &mount, float &goal)
{
    for (int i = 0; i < state.babyCount; ++i)
    {
        const Baby &baby = state.babies[i];
        if (baby.rescued || baby.missed || baby.leg != state.legIndex || state.legs[baby.leg].turn != baby.turn) { continue; }
        float ahead = baby.position.z - mount.position.z;
        if (ahead < -BABY_RESCUE_RADIUS || ahead > 14.0f) { continue; }
        goal = baby.position.x - (baby.position.x > 0.0f ? 1.2f : -1.2f); // 구조 반경 1.6m 안쪽으로 0.4m 여유.
        return true;
    }
    return false;
}

// 다음 장애물에 맞는 동물로 갈아타야 하는데 사거리 안에 없으면, 가장 가까운 그 동물의 x를 goal에 쓴다(옆으로 붙어 사거리에 넣는다).
static bool SwitchGoal(const GameState &state, const Animal &mount, float &goal)
{
    const Obstacle *next = NextObstacle(state);
    if (!next || CounterAnimal(next->type) == mount.type || next->position.z >= state.legs[state.legIndex].zEnd) { return false; }
    float nearest = 1.0e9f;
    bool inRange = false;
    for (const Animal &animal : state.animals)
    {
        if (animal.type != CounterAnimal(next->type) || animal.id == mount.id || animal.position.z > next->position.z) { continue; }
        float distance = glm::distance(animal.position, state.player.position);
        if (distance < JumpRange(state)) { inRange = true; }
        if (std::abs(animal.position.z - mount.position.z) < nearest)
        {
            nearest = std::abs(animal.position.z - mount.position.z);
            goal = animal.position.x;
        }
    }
    return !inRange && nearest < 1.0e8f;
}

// ── 봇의 조향 계획 ──
// 앞으로 닿을 통나무·마주 오는 동물(위협)을 닿는 시각 순으로 모은다. 탄 동물 중심 x가 [left, right] 안이면 부딪힌다.
struct Threat
{
    float time;        // 닿기 시작하는 시각(초 뒤).
    float end;         // 꼬리까지 다 지나가는 시각.
    float left, right;
};

// 탄 동물의 지금 빠르기(능력 2배 포함, 강 감속은 무시해 조금 이르게 본다).
static float BotMountSpeed(const GameState &state, const Animal &mount)
{
    float speed = mount.speed * state.speedScale;
    if (state.player.abilityActive && mount.type != AnimalType::Elephant) { speed *= ABILITY_SPEED_SCALE; }
    return std::max(speed, 0.5f);
}

static std::vector<Threat> CollectThreats(const GameState &state, const Animal &mount, float horizon)
{
    std::vector<Threat> threats;
    float speed = BotMountSpeed(state, mount);
    float nose = mount.position.z + mount.halfSize.z, tail = mount.position.z - mount.halfSize.z;
    const float margin = 0.15f;
    // 아직 고르지 않은 다음 구간(갈림길 너머)의 것은 보지 않는다(왼쪽 길 예고일 뿐이다).
    float legEnd = state.legs[state.legIndex].zEnd;
    for (const Hazard &hazard : state.hazards)
    {
        if (hazard.broken || hazard.position.z + hazard.halfSize.z < tail || hazard.position.z > legEnd) { continue; }
        float time = std::max(0.0f, hazard.position.z - hazard.halfSize.z - nose) / speed;
        float end = std::max(0.0f, hazard.position.z + hazard.halfSize.z - tail) / speed;
        float need = hazard.halfSize.x + mount.halfSize.x + margin;
        if (time <= horizon) { threats.push_back({time, end, hazard.position.x - need, hazard.position.x + need}); }
    }
    for (const Oncomer &oncomer : state.oncomers)
    {
        if (oncomer.passed || oncomer.position.z + oncomer.halfSize.z < tail) { continue; }
        float gap = std::max(0.0f, oncomer.position.z - oncomer.halfSize.z - nose);
        float time = gap / (speed + oncomer.speed);
        float pass = (2.0f * oncomer.halfSize.z + 2.0f * mount.halfSize.z) / (speed + oncomer.speed); // 나란히 지나는 시간.
        if (!oncomer.active)
        {
            // 아직 서 있으면: 켜지는 거리까지 달려간 뒤 남은 시간(ONCOMER_REACT_TIME 안팎)에 닿는다.
            float wake = OncomerWakeDistance(oncomer, speed, mount.halfSize.z);
            float until = std::max(0.0f, oncomer.position.z - mount.position.z - wake) / speed;
            time = until + std::min(time, ONCOMER_REACT_TIME);
        }
        float end = gap > 0.0f ? time + pass : std::max(0.0f, oncomer.position.z + oncomer.halfSize.z - tail) / (speed + oncomer.speed);
        float need = oncomer.halfSize.x + mount.halfSize.x + margin;
        if (time <= horizon) { threats.push_back({time, end, oncomer.position.x - need, oncomer.position.x + need}); }
    }
    std::sort(threats.begin(), threats.end(), [](const Threat &a, const Threat &b) { return a.time < b.time; });
    return threats;
}

static bool Blocked(const std::vector<Threat> &threats, size_t first, size_t last, float x)
{
    for (size_t i = first; i < last; ++i)
    {
        if (x > threats[i].left && x < threats[i].right) { return true; }
    }
    return false;
}

// 닿는 시각이 가까운 위협끼리 묶고(같은 물결), 묶음마다 비어 있는 x를 골라 움직일 거리의 합이 가장 작게 이어 간다.
// 묶음 사이에 조향 빠르기로 닿을 수 있는 x만 잇는다. 첫 묶음에서 고른 x를 목표로 돌려준다. 위협이 없으면 false.
// preferX가 있으면(아기 쪽) 마지막 자리가 그쪽에 가까운 길을 조금 더 좋게 본다.
static bool PlanLane(const GameState &state, const Animal &mount, bool hasPrefer, float preferX, float &targetX)
{
    std::vector<Threat> threats = CollectThreats(state, mount, 3.5f);
    if (threats.empty()) { return false; }
    // 지나는 동안이 겹치는(또는 0.15초 안에 이어지는) 위협끼리 한 묶음: 그동안은 모두를 함께 피해야 한다.
    std::vector<size_t> starts; // 묶음의 첫 위협 번호.
    std::vector<float> ends;    // 묶음이 다 지나가는 시각.
    for (size_t i = 0; i < threats.size(); ++i)
    {
        if (starts.empty() || threats[i].time > ends.back() + 0.15f)
        {
            starts.push_back(i);
            ends.push_back(threats[i].end);
        }
        else { ends.back() = std::max(ends.back(), threats[i].end); }
    }
    if (starts.size() > 4)
    {
        starts.resize(4);
        ends.resize(4);
    }
    const float step = 0.2f;
    const float limit = CANYON_HALF_WIDTH - mount.halfSize.x;
    const int count = static_cast<int>(2.0f * limit / step) + 1;
    const float x0 = mount.position.x;
    std::vector<float> cost(count, 1.0e9f), next(count, 1.0e9f);
    std::vector<std::vector<int>> from(starts.size(), std::vector<int>(count, -1));
    float previousTime = 0.0f;
    size_t used = 0;
    for (size_t g = 0; g < starts.size(); ++g)
    {
        size_t first = starts[g], last = g + 1 < starts.size() ? starts[g + 1] : threats.size();
        float time = threats[first].time;
        // 앞 묶음이 다 지나간 뒤부터 이 묶음이 닿기 전까지만 옆으로 움직일 수 있다.
        float reach = STEER_SPEED * std::max(0.0f, time - previousTime) * 0.9f;
        bool any = false;
        for (int i = 0; i < count; ++i)
        {
            float x = -limit + step * static_cast<float>(i);
            next[i] = 1.0e9f;
            if (Blocked(threats, first, last, x)) { continue; }
            if (g == 0)
            {
                // 첫 묶음: 격자 한 칸(step) 안의 자리는 지금 x에서 바로 닿는다고 본다(아주 가까워졌을 때 길을 잃지 않게).
                if (std::abs(x - x0) <= reach + step) { next[i] = std::abs(x - x0); }
            }
            else
            {
                for (int j = 0; j < count; ++j)
                {
                    float px = -limit + step * static_cast<float>(j);
                    if (cost[j] >= 1.0e8f || std::abs(x - px) > reach + 0.05f) { continue; }
                    // 뒤 묶음에서 움직일수록 비용을 크게 쳐서, 미리 움직일 수 있으면 미리 움직인다.
                    float c = cost[j] + std::abs(x - px) * (1.0f + 0.3f * static_cast<float>(g));
                    if (c < next[i])
                    {
                        next[i] = c;
                        from[g][i] = j;
                    }
                }
            }
            any = any || next[i] < 1.0e8f;
        }
        if (!any) { break; } // 이 묶음은 피할 길이 없다(먼 앞날은 나중에 다시 계획한다).
        cost = next;
        previousTime = ends[g];
        used = g + 1;
    }
    if (used == 0) { return false; }
    int best = -1;
    float bestCost = 1.0e9f;
    for (int i = 0; i < count; ++i)
    {
        float x = -limit + step * static_cast<float>(i);
        float c = cost[i] + (hasPrefer ? 1.5f * std::abs(x - preferX) : 0.0f);
        if (cost[i] < 1.0e8f && c < bestCost)
        {
            bestCost = c;
            best = i;
        }
    }
    for (size_t g = used - 1; g > 0; --g) { best = from[g][best]; }
    targetX = -limit + step * static_cast<float>(best);
    return true;
}

// 점프할 동물 기준으로 본 위협: 착지(JUMP_TIME) 뒤 남은 시간에 조향으로 비킬 수 없을 만큼 가까우면 기다린다.
static bool LandingSafe(const GameState &state, const Animal &target)
{
    for (const Threat &threat : CollectThreats(state, target, JUMP_TIME + 1.2f))
    {
        float x = target.position.x;
        if (x <= threat.left || x >= threat.right) { continue; }
        float need = std::min(x - threat.left, threat.right - x);
        float possible = STEER_SPEED * (threat.time - JUMP_TIME - 0.15f);
        if (need > possible) { return false; }
    }
    return true;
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

    // 조향: 앞으로 닿을 통나무·마주 오는 동물을 피할 x를 계획하고(PlanLane), 그쪽으로 움직인다.
    // x 이동 = steerInput × STEER_RIGHT_SIGN 이므로 부호를 맞춘다. 피할 것이 없으면 험한 길의 아기 쪽으로 붙는다.
    float goal = 0.0f, target = 0.0f;
    bool babyGoal = BabyGoal(state, *mount, goal);
    bool hasGoal = babyGoal || SwitchGoal(state, *mount, goal);
    // 아기가 다음 위협보다 먼저 닿으면 아기 쪽으로 곧장 붙는다.
    std::vector<Threat> ahead = CollectThreats(state, *mount, 3.5f);
    bool babyFirst = false;
    for (int i = 0; babyGoal && i < state.babyCount; ++i)
    {
        const Baby &baby = state.babies[i];
        if (baby.rescued || baby.missed || baby.leg != state.legIndex) { continue; }
        float toBaby = (baby.position.z - mount->position.z) / BotMountSpeed(state, *mount);
        babyFirst = ahead.empty() || ahead.front().time > toBaby + 0.2f;
    }
    float direction = 0.0f;
    if (babyFirst)
    {
        direction = std::abs(goal - mount->position.x) > 0.06f ? (goal > mount->position.x ? 1.0f : -1.0f) : 0.0f;
    }
    else if (PlanLane(state, *mount, hasGoal, goal, target))
    {
        direction = std::abs(target - mount->position.x) > 0.06f ? (target > mount->position.x ? 1.0f : -1.0f) : 0.0f;
    }
    else if (!CollectThreats(state, *mount, 3.5f).empty())
    {
        direction = DodgeDirection(state, *mount, 8.0f); // 계획이 안 서면 가까운 것부터 피한다.
    }
    else if (hasGoal && std::abs(goal - mount->position.x) > 0.06f)
    {
        direction = goal > mount->position.x ? 1.0f : -1.0f;
    }
    player.steerInput = direction * STEER_RIGHT_SIGN;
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
            if (turn == 0) // 가운데로(x = 0 쪽으로) 간다. x 이동 = steerInput × STEER_RIGHT_SIGN.
            {
                float toward = std::abs(mount->position.x) > 0.1f ? (mount->position.x > 0.0f ? -1.0f : 1.0f) : 0.0f;
                player.steerInput = toward * STEER_RIGHT_SIGN;
            }
            else if (side < FORK_CENTER_HALF + 0.7f) { player.steerInput = static_cast<float>(turn); }
        }
        return;
    }
    if (!next) { return; }
    AnimalType needed = CounterAnimal(next->type); // 규칙표의 맞는 동물.
    if (mount->type != needed)
    {
        // 맞는 종류 중 사거리 안에서 가장 가까운 동물로 갈아탄다. 구할 아기가 바로 앞이면 아기 쪽에 있는 동물을 먼저 고른다
        // (그 동물에 내려앉으면서 구한다).
        float rescueX = 0.0f;
        bool babyAhead = BabyGoal(state, *mount, rescueX);
        int best = -1;
        float bestScore = 1.0e9f;
        for (const Animal &animal : state.animals)
        {
            if (animal.type != needed || animal.id == mount->id || animal.yOffset < -(SWIM_DEPTH + 0.05f)) { continue; }
            if (animal.position.z > next->position.z) { continue; } // 장애물 너머의 동물은 고르지 않는다.
            float distance = glm::distance(animal.position, player.position);
            if (distance >= JumpRange(state)) { continue; }
            float score = distance + (babyAhead ? 3.0f * std::abs(animal.position.x - rescueX) : 0.0f);
            if (score < bestScore)
            {
                bestScore = score;
                best = animal.id;
            }
        }
        const Animal *landing = best >= 0 ? FindAnimal(state, best) : nullptr;
        // 바로 앞의 아기를 구하러 건너가는 중이면(다음 장애물이 아기보다 5m 넘게 뒤) 구한 뒤에 갈아탄다(점프 중에는 조향할 수 없다).
        // 고른 동물이 이미 아기 쪽에 있으면 기다리지 않는다.
        bool rescuing = babyAhead && std::abs(rescueX - mount->position.x) > 0.3f &&
                        !(landing && std::abs(landing->position.x - rescueX) < 0.8f);
        // 아기 쪽에도 맞는 동물이 서 있으면(아직 사거리 밖이어도) 반대쪽 동물로 먼저 뛰지 않고 그쪽으로 옮겨 가서 뛴다.
        float toObstacle = next->position.z - next->halfSize.z - mount->position.z;
        bool babySideWaiting = false;
        for (const Animal &animal : state.animals)
        {
            if (!babyAhead || animal.type != needed || animal.id == mount->id || animal.position.z > next->position.z) { continue; }
            if (std::abs(animal.position.x - rescueX) < 1.0f && !(landing && landing->id == animal.id) && toObstacle > 4.0f) { babySideWaiting = true; }
        }
        for (int i = 0; rescuing && i < state.babyCount; ++i)
        {
            const Baby &baby = state.babies[i];
            if (!baby.rescued && !baby.missed && baby.leg == state.legIndex && next->position.z - next->halfSize.z < baby.position.z + 5.0f) { rescuing = false; }
        }
        if (landing && !rescuing && !babySideWaiting && LandingSafe(state, *landing)) { StartJump(state, best); }
        return;
    }
    if (!player.abilityActive && player.abilityCooldownLeft <= 0.0f && AbilityTime(*mount, *next)) { UseAbility(state); }
    // 검증용(--tricks): 앞쪽이 넉넉하면 춤, 조금 넉넉하면 덤블링.
    if (autoPlayTricks && player.trick == Trick::None && !player.abilityActive)
    {
        if (TrickSafe(state, *mount, Trick::Dance)) { StartTrick(state, Trick::Dance); }
        else if (TrickSafe(state, *mount, Trick::Tumble)) { StartTrick(state, Trick::Tumble); }
    }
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
            glm::distance(animal.position, state.player.position) <= JumpRange(state))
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

    // 갈아타면 능력 초기화(V5): 들소 돌진을 쓴 직후(쿨다운이 남고 발동 중) 가젤로 갈아타면 착지 순간 쿨다운 0,
    // 발동 중이던 능력과 눌러 둔 능력 입력이 지워지고, 새 동물(가젤 도약)을 바로 쓸 수 있다.
    GameState swap = NewGame();
    int gazelle = FirstOfType(swap, AnimalType::Gazelle, swap.player.mountedAnimalId);
    bool charged = UseAbility(swap) && swap.player.abilityActive && swap.player.abilityCooldownLeft > 0.0f;
    bool jumped = gazelle >= 0 && StartJump(swap, gazelle);
    swap.player.abilityActive = true; // 점프 중에 능력이 남아 있던 경우까지 착지가 지우는지 본다.
    swap.player.abilityTimeLeft = ABILITY_DURATION;
    swap.player.bufferedAbilityLeft = INPUT_BUFFER_TIME * 0.5f;
    float cooldownBefore = swap.player.abilityCooldownLeft;
    for (float t = 0.0f; t < 2.0f && swap.player.isJumping; t += DT) { StepSimulation(swap, DT); }
    const PlayerState &sp = swap.player;
    Check(charged && jumped && cooldownBefore > 1.0f && sp.mountedAnimalId == gazelle && sp.abilityCooldownLeft == 0.0f &&
              !sp.abilityActive && sp.abilityTimeLeft == 0.0f && sp.bufferedAbilityLeft == 0.0f,
          "갈아타기: 다른 동물에 착지하면 능력 쿨다운 0, 발동 중이던 능력·눌러 둔 입력은 끝난다");
    Check(UseAbility(swap) && swap.player.abilityActive, "갈아타기: 착지 직후 새 동물의 능력을 바로 쓸 수 있다");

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
    GameState invincible = behind;
    Check(StartJump(behind, 99), "점프: 뒤쪽 동물도 사거리 안이면 점프는 시작됨");
    Run(behind, 1.0f, false, [](const GameState &s) { return !s.player.isJumping; });
    Check(behind.player.hp == START_HP - 1 && behind.player.hurtCause == HurtCause::MissedJump,
          "점프: 뒤에 멈춘 먼 동물에는 닿지 못해 착지 실패");

    invincible.player.invincibleLeft = INVINCIBLE_TIME;
    bool started = StartJump(invincible, 99);
    Run(invincible, 2.0f, false, [](const GameState &s) { return s.player.hurtCause == HurtCause::MissedJump; });
    bool recovering = invincible.player.respawnTimer > 0.0f;
    Run(invincible, 2.0f, false, [](const GameState &s) { return s.player.respawnTimer <= 0.0f; });
    Check(started && recovering && invincible.player.hp == START_HP && FindAnimal(invincible, invincible.player.mountedAnimalId),
          "무적 중 착지 실패: 체력을 보존하고 체크포인트에서 다시 탑승");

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
    Run(leap, 20.0f, false, [](const GameState &s) { return s.player.position.z > 11.0f; });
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
            if (glm::distance(animal.position, state.player.position) > JumpRange(state)) { continue; }
            glm::vec3 center = animal.position + glm::vec3(0.0f, animal.halfSize.y, 0.0f);
            glm::vec3 screen = glm::project(center, view, projection, glm::vec4(0, 0, size[0], size[1]));
            Ray ray = ScreenRay(screen.x, static_cast<float>(size[1]) - screen.y, size[0], size[1]);
            if (PickAnimal(state, ray) != animal.id) { allMatch = false; }
        }
        Ray corner = ScreenRay(1.0f, 1.0f, size[0], size[1]);
        if (PickAnimal(state, corner) != -1) { allMatch = false; }
    }
    Check(allMatch, "피킹: 창 크기 4종에서 조준한 동물과 선택된 동물이 일치");

    GameState overlap;
    overlap.player.position = {0.0f, 1.0f, 9.0f};
    Animal nearAnimal;
    nearAnimal.id = 1;
    nearAnimal.position.z = 2.0f; // 레이에는 더 가깝지만 플레이어의 사거리 밖이다.
    Animal farAnimal = nearAnimal;
    farAnimal.id = 2;
    farAnimal.position.z = 7.0f;
    overlap.animals = {farAnimal, nearAnimal};
    Ray ray{{0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
    bool closest = PickAnimal(overlap, ray, false) == nearAnimal.id && PickAnimal(overlap, ray) == -1;
    overlap.animals[1].yOffset = 1.5f; // 앞 동물이 뛰어 레이에서 벗어나면 뒤 동물이 드러난다.
    Check(closest && PickAnimal(overlap, ray) == farAnimal.id && PickAnimal(overlap, ray, false) == farAnimal.id,
          "피킹: 동물의 높이를 적용하고 클릭과 같은 앞 동물에만 사거리 강조 적용");
}

static void TestAimCircle()
{
    // 탄 동물 하나와 앞의 동물 하나만 둔다. 레이가 상자를 살짝 빗나간 클릭은 그 동물을, 원 밖은 아무것도 고르지 않는다.
    const int sizes[][2]{{1280, 720}, {800, 600}, {1920, 1080}};
    bool nearPicks = true, outsideMisses = true, sameAsHover = true, radiusScales = true;
    for (const auto &size : sizes)
    {
        GameState state = NewGame();
        state.framebufferWidth = size[0];
        state.framebufferHeight = size[1];
        Animal mount = *FindAnimal(state, state.player.mountedAnimalId);
        mount.position.x = 0.0f;
        Animal target = MakeAnimal(99, AnimalType::Gazelle, -2.0f, mount.position.z + 3.5f, 0.0f, 0);
        state.animals = {mount, target};
        state.player.position = RiderPosition(mount);
        ResetCamera(state.player.position);
        glm::vec2 nearMiss, outside;
        if (!FindAimTestPoints(state, state.animals[1], nearMiss, outside))
        {
            nearPicks = false;
            continue;
        }
        if (PickAnimalAt(state, nearMiss.x, nearMiss.y, false) != target.id) { nearPicks = false; }
        if (PickAnimalAt(state, nearMiss.x, nearMiss.y) != target.id) { sameAsHover = false; } // 사거리 안이라 강조도 같다.
        if (PickAnimalAt(state, outside.x, outside.y, false) != -1) { outsideMisses = false; }
        if (std::abs(AimRadiusPixels(state) - size[1] * AIM_RADIUS) > 1.0e-3f) { radiusScales = false; }
    }
    Check(nearPicks && sameAsHover, "조준 원: 상자를 살짝 빗나간 클릭이 원 안의 동물을 고르고 강조와 같음(창 3종)");
    Check(outsideMisses && radiusScales, "조준 원: 원 밖이면 고르지 않고 반지름은 창 높이에 비례");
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
    for (int legIndex = 0; legIndex < static_cast<int>(stage.legs.size()); ++legIndex)
    {
        // 고르기 전의 지도는 왼쪽 길(험한 쪽이면 더 놓는 통나무까지) 기준이다.
        const TrackLegDef leg = legIndex == 0 ? stage.legs[0] : StageLegForTurn(stage, legIndex, -1);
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
          "스테이지 정의: 길이·장애물·통나무(왼쪽 길)와 첫 구간의 동물이 STAGES[0]과 일치");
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
    std::string hardPath;         // 갈림길마다 험한 쪽(L/R).
    int rescued = 0;              // 구한 아기 수.
    int savedMask = 0;            // 클리어 뒤 저장에 남은 이 스테이지의 구한 아기 비트.
    float steer = 0.0f;           // 조향으로 옆으로 움직인 거리의 합(m). 같은 동물을 탄 채 x가 바뀐 만큼(점프는 빼고 센다).
    float minReact = 99.0f;       // 마주 오는 동물이 켜진 뒤 탄 동물 앞끝 z까지 오는 데 걸린 가장 짧은 시간(초).
};

// 스테이지별 봇 클리어: 안내 패널은 봇이 닫아 가며 진행한다(최대 300초).
// fixedSpeed > 0이면 시간 배율을 그 값으로 고정한다(속도 상한 검사).
static BotRun BotClear(int stageIndex, float fixedSpeed = 0.0f, bool quiet = false)
{
    GameState state = NewStage(stageIndex);
    BotRun run;
    float lastRespawn = 0.0f;
    int lastMountId = -1;
    float lastMountX = 0.0f;
    std::vector<float> reacted; // 이미 잰 마주 오는 동물의 켜진 시각(구간마다 새로 놓이므로 시각으로 구별한다).
    for (float t = 0.0f; t < 300.0f && state.mode == GameMode::Playing; t += DT)
    {
        if (fixedSpeed > 0.0f) { state.speedScale = fixedSpeed; }
        SetSpeedCapForTest(fixedSpeed); // 고정 배율이 상한(1.2)에 잘리지 않고 탄 동물·무리 모두에 걸리게 한다.
        AutoPlayStep(state);
        StepSimulation(state, DT);
        SetSpeedCapForTest(0.0f);
        // 조향 기록: 같은 동물을 탄 채 옆으로 움직인 거리(점프로 바뀐 x와 피해 복귀는 세지 않는다).
        const Animal *ride = state.player.isJumping ? nullptr : FindAnimal(state, state.player.mountedAnimalId);
        if (ride && ride->id == lastMountId && state.player.respawnTimer <= 0.0f) { run.steer += std::abs(ride->position.x - lastMountX); }
        lastMountId = ride ? ride->id : -1;
        lastMountX = ride ? ride->position.x : 0.0f;
        // 마주 오는 동물의 반응 시간: 켜진 시각부터 그 뒤끝이 탄 동물 앞끝 z에 닿을 때까지.
        float nose = ride ? ride->position.z + ride->halfSize.z : state.player.position.z + 1.1f;
        for (const Oncomer &oncomer : state.oncomers)
        {
            if (!oncomer.active || oncomer.activeTime < 0.0f || oncomer.position.z - oncomer.halfSize.z > nose) { continue; }
            if (std::find(reacted.begin(), reacted.end(), oncomer.activeTime) != reacted.end()) { continue; }
            reacted.push_back(oncomer.activeTime);
            run.minReact = std::min(run.minReact, state.time - oncomer.activeTime);
        }
        // 튜토리얼은 체력이 줄지 않으므로 피해 연출이 시작될 때를 센다.
        if (state.player.respawnTimer > 0.0f && lastRespawn <= 0.0f)
        {
            run.hurts.push_back(state.player.hurtCause);
            if (!quiet) std::cout << "    (스테이지 " << stageIndex << " 피해: 원인 " << static_cast<int>(state.player.hurtCause)
                      << ", z " << state.player.position.z << ", x " << state.player.position.x << ", 체크포인트 " << state.player.checkpoint << ")\n";
        }
        lastRespawn = state.player.respawnTimer;
    }
    run.success = state.mode == GameMode::Result && state.resultSuccess;
    run.hp = state.player.hp;
    run.time = state.time;
    for (int leg = 1; leg <= state.legIndex; ++leg) { run.path += state.legs[leg].turn < 0 ? 'L' : 'R'; }
    for (int leg = 1; leg < state.legCount; ++leg) { run.hardPath += state.hardTurn[leg] < 0 ? 'L' : 'R'; }
    run.rescued = state.rescueCount;
    if (state.mode == GameMode::Result)
    {
        ApplyClearToSave(state);
        if (stageIndex < PLAY_STAGE_COUNT) { run.savedMask = state.save.rescued[stageIndex]; }
    }
    return run;
}

static void TestStageClears()
{
    for (int stage = 0; stage < STAGE_COUNT; ++stage)
    {
        BotRun run = BotClear(stage);
        std::cout << "  스테이지 " << stage << " " << STAGES[stage].name << ": 봇 클리어 " << run.time << "초, 체력 " << run.hp
                  << ", 경로 " << run.path << ", 구한 아기 " << run.rescued << "\n";
        Check(run.success && run.hurts.empty() && run.hp == START_HP,
              std::string("자동 플레이: ") + STAGES[stage].name + "을(를) 무피해로 클리어");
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

    // 안내는 종류마다 한 번만: 스테이지 1 험한 길 → 이어서 스테이지 2 험한 길(같은 hintsShown), 그다음 기록 모드.
    int opens[HINT_KIND_COUNT]{};
    bool frozen = true, oncomerSafe = true;
    auto runCounting = [&](GameState &game, float limit) {
        bool wasOpen = false;
        for (float t = 0.0f; t < limit && game.mode == GameMode::Playing; t += DT)
        {
            bool open = game.tutorial.panelOpen;
            if (open && !wasOpen && game.tutorial.hint >= 0 && game.tutorial.hint < HINT_KIND_COUNT) { ++opens[game.tutorial.hint]; }
            if (open && game.tutorial.hint == ONCOMING_HINT)
            {
                // 종이가 떠 있는 동안 규칙이 멈춘다: 마주 오는 동물이 움직이지 않고, 켜진 동물이 부딪히기까지 ONCOMER_REACT_TIME 가까이 남았다.
                GameState copy = game;
                StepSimulation(copy, DT);
                for (size_t i = 0; i < game.oncomers.size(); ++i) { frozen = frozen && copy.oncomers[i].position.z == game.oncomers[i].position.z; }
                for (const Oncomer &oncomer : game.oncomers)
                {
                    if (!oncomer.active || oncomer.passed) { continue; }
                    float gap = oncomer.position.z - oncomer.halfSize.z - (game.player.position.z + 1.1f);
                    oncomerSafe = oncomerSafe && gap / (RIDER_SPEED * game.speedScale * 2.0f + oncomer.speed) > 1.0f;
                }
            }
            wasOpen = open;
            AutoPlayStep(game);
            StepSimulation(game, DT);
        }
    };
    SetAutoPlayPath("hard");
    GameState story = NewStage(0);
    runCounting(story, 300.0f);
    bool storyClear = story.resultSuccess && story.player.hp == START_HP && story.rescueCount == BABIES_PER_STAGE;
    unsigned int shown = story.hintsShown;
    story = GameState();
    story.hintsShown = shown;
    BuildStage(story, 1);
    story.mode = GameMode::Playing;
    runCounting(story, 300.0f);
    storyClear = storyClear && story.resultSuccess && story.player.hp == START_HP;
    SetAutoPlayPath(nullptr);
    GameState record;
    record.hintsShown = story.hintsShown;
    StartRecordRun(record, 7u);
    record.mode = GameMode::Playing;
    runCounting(record, 60.0f);
    bool once = true;
    for (int count : opens) { once = once && count <= 1; }
    std::cout << "  첫 만남 안내 횟수: 갈림길 " << opens[FORK_HINT] << ", 불길 " << opens[static_cast<int>(ObstacleType::FireWall)] << ", 아기 "
              << opens[RESCUE_HINT] << ", 마주 오는 애 " << opens[ONCOMING_HINT] << ", 묘기 " << opens[TRICK_HINT] << "\n";
    Check(once && storyClear && opens[FORK_HINT] == 1 && opens[RESCUE_HINT] == 1 && opens[ONCOMING_HINT] == 1 && opens[TRICK_HINT] == 1 &&
              opens[static_cast<int>(ObstacleType::FireWall)] == 1 && record.player.hp == START_HP,
          "첫 만남 안내: 종류마다 한 번만(갈림길·불길·아기·마주 오는 애·묘기), 봇이 닫고 무피해로 진행");
    Check(frozen && oncomerSafe, "마주 오는 애 안내: 종이가 떠 있는 동안 멈추고, 닫은 뒤에도 피할 시간이 남는다");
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
                LegLayoutCheck check = CheckLegLayout(leg, startZ, startAnimal, incomingFork, outgoingFork);
                bool layout = check.positions && check.hazards;
                bool gap = check.gaps;
                if (!layout || !gap)
                {
                    std::cout << "    (스테이지 " << stage + 1 << ", 구간 " << legIndex + 1 << ", 방향 " << turn
                              << ": 배치 " << layout << ", 갈림길 여유 " << gap << ", " << check.problem << ")\n";
                }
                positions = positions && layout;
                forkGaps = forkGaps && gap;
            }
        }
    }
    Check(positions, "배치 규칙: 양쪽 길에서 맞는 동물은 사거리 안, 장애물 너머 동물은 사거리 밖, 복귀·대기 자리는 안전, "
                     "위험 사이 옆으로 옮길 시간, 능력 장애물 앞 6m 비움, 두 마리 물결은 한쪽 틈, 아기는 마지막 위험의 반대편");
    Check(forkGaps, "갈림길 배치: 양쪽 6m에 동물 없음, 직후 10m에 장애물·통나무 없음");
    Check(connected, "구간 정의: 본 스테이지 4구간·훈련장 1구간, 모든 경계가 이어지고 마지막이 출구");
}

static void TestForcedPaths()
{
    float steerEasy = 0.0f, steerHard = 0.0f, minReact = 99.0f;
    bool steerEachStage = true;
    for (int stage = 0; stage < PLAY_STAGE_COUNT; ++stage)
    {
        float stageEasy = 0.0f, stageHard = 0.0f;
        for (const char *path : {"LLL", "RRR", "LRL", "RLR", "easy", "hard"})
        {
            SetAutoPlayPath(path);
            BotRun run = BotClear(stage);
            minReact = std::min(minReact, run.minReact);
            if (std::string(path) == "easy") { stageEasy = run.steer; }
            if (std::string(path) == "hard") { stageHard = run.steer; }
            std::string name = path;
            // 지나간 갈림길 가운데 험한 쪽을 고른 수만큼 아기를 구한다(봇은 험한 길에서 항상 아기 쪽으로 붙는다).
            int hardTaken = 0;
            for (size_t i = 0; i < run.path.size() && i < run.hardPath.size(); ++i) { hardTaken += run.path[i] == run.hardPath[i] ? 1 : 0; }
            std::string expectedPath = name;
            if (name == "hard") { expectedPath = run.hardPath; }
            if (name == "easy")
            {
                expectedPath = run.hardPath;
                for (char &c : expectedPath) { c = c == 'L' ? 'R' : 'L'; }
            }
            std::cout << "  스테이지 " << stage + 1 << " " << path << ": " << run.time << "초, 체력 " << run.hp
                      << ", 실제 경로 " << run.path << "(험한 쪽 " << run.hardPath << "), 구한 아기 " << run.rescued
                      << ", 조향 " << run.steer << "m\n";
            bool rescues = run.rescued == hardTaken && CountBits(run.savedMask) == run.rescued;
            if (name == "hard") { rescues = rescues && run.rescued == BABIES_PER_STAGE; }
            if (name == "easy") { rescues = rescues && run.rescued == 0 && run.savedMask == 0; }
            Check(run.path == expectedPath && run.success && run.hurts.empty() && run.hp == START_HP && rescues,
                  "자동 플레이: 스테이지 " + std::to_string(stage + 1) + " 경로 " + path + " 무피해 클리어, 험한 길에서만 아기 구조");
        }
        steerEasy += stageEasy;
        steerHard += stageHard;
        steerEachStage = steerEachStage && stageHard >= 1.5f * stageEasy;
    }
    SetAutoPlayPath(nullptr);
    std::cout << "  봇 조향 거리 합: 쉬운 길만 " << steerEasy << "m, 험한 길만 " << steerHard << "m (" << steerHard / std::max(steerEasy, 0.01f)
              << "배), 마주 오는 동물의 가장 짧은 반응 시간 " << minReact << "초\n";
    Check(steerEachStage && steerHard >= 1.5f * steerEasy, "험한 길: 봇이 좌우로 움직인 거리가 스테이지마다 쉬운 길의 1.5배 이상");
    Check(minReact >= 1.2f, "마주 오는 동물: 켜진 뒤 탄 동물에 닿기까지 1.2초 이상(모든 경로)");
}

// 갈림길마다 쉬운 쪽·험한 쪽의 통나무·마주 오는 동물·장애물 수와 위험 점수를 출력하고 규칙을 검사한다.
// 위험 점수 = 통나무 + 마주 오는 동물 × 2 + (장애물 − 적은 쪽 장애물) × 2. 쉬운 쪽 ≤ 1, 험한 쪽 ≥ 쉬운 쪽 + 5(첫 갈림길은 + 2).
// 험한 쪽은 통나무가 2~4개 더 있고, 마주 오는 동물이 물결 2~3번(첫 갈림길은 물결 1번에 1마리)으로 나온다.
// 험한 쪽 점수는 스테이지 안에서 갈림길 순서대로, 같은 갈림길은 스테이지 순서대로 오른다.
static void TestDanger()
{
    bool margins = true, waves = true, logs = true, rising = true;
    int previousStage[MAX_LEGS]{};
    std::cout << "  위험 점수(통나무/마주 오는 동물/장애물/점수, 쉬운 쪽 → 험한 쪽):\n";
    for (int stage = 0; stage < PLAY_STAGE_COUNT; ++stage)
    {
        const StageDef &def = STAGES[stage];
        int previousFork = -1;
        for (int leg = 1; leg < static_cast<int>(def.legs.size()); ++leg)
        {
            int hardTurn = def.legs[static_cast<size_t>(leg)].hardTurn;
            TrackLegDef hard = StageLegForTurn(def, leg, hardTurn), easy = StageLegForTurn(def, leg, -hardTurn);
            int fewest = static_cast<int>(std::min(hard.obstacles.size(), easy.obstacles.size()));
            int hardScore = DangerScore(hard, fewest), easyScore = DangerScore(easy, fewest);
            int waveCount = OncomerWaves(hard); // 지나는 동안이 겹치는 것은 한 물결로 센다(검사와 같은 기준).
            std::cout << "    스테이지 " << stage + 1 << " 갈림길 " << leg << ": 쉬운 " << easy.logs.size() << "/" << easy.oncomers.size()
                      << "/" << easy.obstacles.size() << "/" << easyScore << " → 험한 " << hard.logs.size() << "/" << hard.oncomers.size()
                      << "(물결 " << waveCount << ")/" << hard.obstacles.size() << "/" << hardScore << "\n";
            bool first = stage == 0 && leg == 1;
            margins = margins && easy.oncomers.empty() && easyScore <= EASY_DANGER_MAX &&
                      hardScore >= easyScore + (first ? FIRST_FORK_DANGER_MARGIN : HARD_DANGER_MARGIN);
            waves = waves && (first ? hard.oncomers.size() == 1 && waveCount == 1 : waveCount >= 2 && waveCount <= 3);
            int extraLogs = static_cast<int>(hard.logs.size()) - static_cast<int>(easy.logs.size());
            logs = logs && extraLogs >= 2 && extraLogs <= 4;
            rising = rising && hardScore > previousFork && hardScore > previousStage[leg];
            previousFork = hardScore;
            previousStage[leg] = hardScore;
        }
    }
    Check(margins, "위험 점수: 모든 갈림길에서 쉬운 쪽 ≤ 1, 험한 쪽 ≥ 쉬운 쪽 + 5(스테이지 1의 첫 갈림길은 + 2)");
    Check(waves && logs, "험한 길: 마주 오는 동물 물결 2~3번(첫 갈림길은 1번에 1마리), 통나무는 쉬운 길보다 2~4개 더");
    Check(rising, "험한 길: 위험 점수가 스테이지 안에서 갈림길 순서대로, 같은 갈림길은 스테이지 순서대로 오른다");
}

// 험한 길만 가는 봇이 속도 배율 상한(이야기 1.2)과 2.0 고정에서도 모든 스테이지를 무피해로 지나고 아기 3마리를 구한다.
static void TestHardPathSpeeds()
{
    for (float scale : {STORY_SPEED_MAX, 2.0f})
    {
        bool clean = true;
        float minReact = 99.0f;
        SetAutoPlayPath("hard");
        for (int stage = 0; stage < PLAY_STAGE_COUNT; ++stage)
        {
            BotRun run = BotClear(stage, scale);
            if (scale <= STORY_SPEED_MAX) { minReact = std::min(minReact, run.minReact); }
            if (!run.success || !run.hurts.empty() || run.rescued != BABIES_PER_STAGE)
            {
                clean = false;
                std::cout << "  (험한 길 " << scale << "배 스테이지 " << stage + 1 << ": 성공 " << run.success << ", 피해 " << run.hurts.size()
                          << ", 아기 " << run.rescued << ")\n";
            }
        }
        SetAutoPlayPath(nullptr);
        std::string label = scale <= STORY_SPEED_MAX ? "상한 1.2" : "2.0";
        if (scale <= STORY_SPEED_MAX) { std::cout << "  험한 길 1.2배 고정: 가장 짧은 반응 시간 " << minReact << "초\n"; }
        Check(clean && minReact >= 1.2f, "험한 길: 속도 배율 " + label + " 고정에서도 세 스테이지 무피해, 아기 3마리씩 구조");
    }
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
            bool same = (stage == 0 && i == 1) || def.legs[static_cast<size_t>(i)].sameBothWays;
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
    Check(swapped, "좌우 맞바꾸기: 오른쪽은 짝 장애물과 맞는 동물, 협곡 첫 갈림길과 sameBothWays 구간은 양쪽이 같음");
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
    bool signaled = spray.obstacles[0].consumed && spray.obstacles[0].breakTime >= 0.0f && spray.notice.empty() && spray.player.bufferedAbilityLeft == 0.0f;
    spray.obstacles[0].consumed = false;
    spray.animals[0].speed = 0.0f;
    Run(spray, ABILITY_COOLDOWN + 0.5f, false, [](const GameState &) { return false; });
    Check(waited && activated && signaled && !spray.player.abilityActive && !spray.obstacles[0].consumed,
          "입력 버퍼: 쿨다운 0.1초 전 Space는 준비 즉시 한 번 발동하고 능력·불 끄기가 함께 바뀜(성공 알림은 없음)");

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

// stageIndex 스테이지에서 험한 쪽으로 첫 갈림길을 지나 구간 1에 들어온 상태(통나무는 치운다).
static GameState EnterHardLeg(int stageIndex)
{
    GameState state = NewStage(stageIndex, true);
    int turn = state.hardTurn[1];
    PlaceAtFork(state, -static_cast<float>(turn), AnimalType::Bison); // x 쪽 = turn × STEER_RIGHT_SIGN.
    StepSimulation(state, DT);
    state.hazards.clear();
    return state;
}

// 지금 구간의 장애물을 모두 지난 것으로 둔다(체크포인트 = 구간의 마지막 장애물 뒤).
static void PassLegObstacles(GameState &state)
{
    const TrackLeg &track = state.legs[state.legIndex];
    for (Obstacle &obstacle : state.obstacles)
    {
        if (obstacle.position.z < track.zStart || obstacle.position.z >= track.zEnd) { continue; }
        obstacle.consumed = true;
        state.player.checkpoint = static_cast<int>(&obstacle - state.obstacles.data()) + 1;
    }
}

// 탄 동물을 아기 3m 앞, x 줄에 둔다.
static void PlaceBeforeBaby(GameState &state, const Baby &baby, float x)
{
    Animal *mount = FindAnimal(state, state.player.mountedAnimalId);
    mount->position = {x, 0.0f, baby.position.z - 3.0f};
    state.player.position = RiderPosition(*mount);
    PassLegObstacles(state);
}

static void TestBabies()
{
    // 배치: 스테이지마다 아기 3마리가 험한 쪽 구간 1·2·3에 하나씩, 험한 쪽은 왼쪽·오른쪽이 섞여 있다.
    bool placed = true;
    for (int stage = 0; stage < PLAY_STAGE_COUNT; ++stage)
    {
        GameState state = NewStage(stage, true);
        int lefts = 0;
        placed = placed && state.babyCount == BABIES_PER_STAGE;
        for (int i = 0; i < state.babyCount; ++i)
        {
            const Baby &baby = state.babies[i];
            placed = placed && baby.leg == i + 1 && baby.turn == state.hardTurn[i + 1] && !baby.rescued && !baby.missed &&
                     baby.position.z > state.legs[baby.leg].zStart && baby.position.z <= state.legs[baby.leg].zEnd - FORK_LOOKAHEAD;
            lefts += baby.turn < 0 ? 1 : 0;
        }
        placed = placed && lefts > 0 && lefts < BABIES_PER_STAGE;
    }
    Check(placed, "아기 배치: 스테이지마다 험한 쪽 구간에 3마리, 험한 방향은 왼쪽·오른쪽이 섞임");

    // 아홉 종(V6): 이야기의 아홉 자리가 모두 다른 종류이고, 조회 함수(StageBabyKind)와 BuildStage가 채운 babies[]가 같다.
    bool kindSeen[BABY_KIND_COUNT]{};
    bool distinct = true, matches = true;
    for (int stage = 0; stage < PLAY_STAGE_COUNT; ++stage)
    {
        GameState state = NewStage(stage, true);
        for (int fork = 0; fork < BABIES_PER_STAGE; ++fork)
        {
            BabyKind kind = BabyKind::Gazelle;
            bool found = StageBabyKind(stage, fork, kind);
            int k = static_cast<int>(kind);
            distinct = distinct && found && k >= 0 && k < BABY_KIND_COUNT && !kindSeen[k];
            if (found && k >= 0 && k < BABY_KIND_COUNT) { kindSeen[k] = true; }
            const Baby *placedBaby = nullptr;
            for (int i = 0; i < state.babyCount; ++i)
            {
                if (state.babies[i].leg == fork + 1) { placedBaby = &state.babies[i]; }
            }
            matches = matches && placedBaby && placedBaby->kind == kind;
        }
    }
    Check(distinct, "아기 종류: 이야기의 아홉 자리(3 스테이지 × 갈림길 3곳)가 모두 다른 종류다");
    Check(matches, "아기 종류: 조회 함수(StageBabyKind)와 BuildStage가 채운 아기의 종류가 같다");

    // 곁을 지나가면 구하고, 피해를 받아도 구한 아기는 그대로다.
    GameState nearRun = EnterHardLeg(1);
    nearRun.oncomers.clear(); // 마주 오는 동물은 TestOncomers에서 본다.
    const Baby &target = nearRun.babies[0];
    PlaceBeforeBaby(nearRun, target, target.position.x - (target.position.x > 0.0f ? 1.0f : -1.0f));
    Run(nearRun, 3.0f, false, [](const GameState &s) { return s.babies[0].rescued; });
    bool rescued = nearRun.babies[0].rescued && nearRun.babies[0].rescueTime > 0.0f && nearRun.rescueCount == 1;
    ApplyHurt(nearRun, HurtCause::Log);
    Run(nearRun, 3.0f, false, [](const GameState &s) { return s.player.respawnTimer <= 0.0f; });
    Check(rescued && nearRun.babies[0].rescued && nearRun.rescueCount == 1 && RescuedMask(nearRun) == 1,
          "아기 구조: 탄 동물이 1.6m 안으로 지나가면 구하고, 피해를 받아도 잃지 않음");

    // 반대쪽 줄로 지나치면 못 구하고, 그 뒤에 곁으로 돌아와도 그 판에서는 못 구한다.
    GameState farRun = EnterHardLeg(1);
    farRun.oncomers.clear();
    const Baby &passed = farRun.babies[0];
    PlaceBeforeBaby(farRun, passed, passed.position.x > 0.0f ? -2.5f : 2.5f);
    Run(farRun, 3.0f, false, [](const GameState &s) { return s.babies[0].missed; });
    bool missed = farRun.babies[0].missed && !farRun.babies[0].rescued;
    Animal *mount = FindAnimal(farRun, farRun.player.mountedAnimalId);
    mount->position = farRun.babies[0].position;
    farRun.player.position = RiderPosition(*mount);
    StepSimulation(farRun, DT);
    Check(missed && !farRun.babies[0].rescued && farRun.rescueCount == 0, "아기 구조: 지나치면 그 판에서는 다시 와도 못 구함");

    // 쉬운 쪽으로 들어가면 그 구간의 아기는 못 구한 것이 된다.
    GameState easy = NewStage(0, true);
    PlaceAtFork(easy, static_cast<float>(easy.hardTurn[1]), AnimalType::Bison);
    StepSimulation(easy, DT);
    StepSimulation(easy, DT);
    Check(easy.legs[1].turn == -easy.hardTurn[1] && easy.babies[0].missed && !easy.babies[0].rescued,
          "아기 구조: 쉬운 쪽 길로 가면 그 갈림길의 아기는 못 구함");
}

// 탄 동물을 x 줄, 마주 오는 동물 앞 distance에 둔다(장애물은 다 지난 것으로).
static void PlaceBeforeOncomer(GameState &state, float x, float distance)
{
    Animal *mount = FindAnimal(state, state.player.mountedAnimalId);
    mount->position = {x, 0.0f, state.oncomers[0].startZ - distance};
    state.player.position = RiderPosition(*mount);
    PassLegObstacles(state);
}

static void TestOncomers()
{
    // 배치: 험한 길에만 있고 쉬운 길에는 없다. 스테이지 2의 첫 험한 구간에는 물결 두 번.
    GameState hard = EnterHardLeg(1);
    GameState easy = NewStage(1, true);
    PlaceAtFork(easy, static_cast<float>(easy.hardTurn[1]), AnimalType::Bison);
    StepSimulation(easy, DT);
    bool standing = !hard.oncomers.empty();
    for (const Oncomer &oncomer : hard.oncomers) { standing = standing && !oncomer.active && !oncomer.passed; }
    Check(hard.oncomers.size() >= 2 && standing && easy.oncomers.empty(), "마주 오는 동물: 험한 길에만 있고 처음 자리에서 기다림");

    // 켜지는 거리: 부딪히기까지 ONCOMER_REACT_TIME이 남는 거리. 빠를수록 멀고, ONCOMER_TRIGGER를 넘지 않는다.
    // 상한 속도에서 켜진 직후 능력(2배)을 써도 1.2초 이상 남는다.
    const Oncomer &first = hard.oncomers[0];
    float cruise = RIDER_SPEED * STORY_SPEED_MAX, boost = cruise * ABILITY_SPEED_SCALE;
    float slow = OncomerWakeDistance(first, RIDER_SPEED, 1.1f);
    float fast = OncomerWakeDistance(first, boost, 1.1f);
    float contact = first.halfSize.z + 1.1f;
    float reactBoosted = (fast - contact) / (boost + ONCOMER_SPEED);
    float reactBoostAfter = (OncomerWakeDistance(first, cruise, 1.1f) - contact) / (boost + ONCOMER_SPEED);
    Check(std::abs(slow - (contact + ONCOMER_REACT_TIME * (RIDER_SPEED + ONCOMER_SPEED))) < 1.0e-3f && fast <= ONCOMER_TRIGGER &&
              reactBoosted >= 1.2f && reactBoostAfter >= 1.2f,
          "마주 오는 동물: 부딪히기 1.8초 전에 켜짐(22m 넘지 않음), 상한 속도에서 켜진 뒤 바로 능력을 써도 1.2초 이상");

    // 켜질 거리 안으로 오면 달리기 시작하고(시각 기록) -Z로 온다. 그 줄에 그대로 있으면 부딪혀 체력 -1, 통나무처럼 체크포인트에서 복귀.
    GameState hit = hard;
    PlaceBeforeOncomer(hit, hit.oncomers[0].position.x, ONCOMER_TRIGGER + 0.5f);
    StepSimulation(hit, DT);
    bool waiting = !hit.oncomers[0].active;
    Run(hit, 4.0f, false, [](const GameState &s) { return s.oncomers[0].active; });
    bool started = hit.oncomers[0].active && hit.oncomers[0].activeTime > 0.0f;
    float z0 = hit.oncomers[0].position.z;
    Run(hit, 5.0f, false, [](const GameState &s) { return s.player.respawnTimer > 0.0f; });
    bool hurt = hit.player.hurtCause == HurtCause::Oncoming && hit.player.hp == START_HP - 1 && hit.oncomers[0].position.z < z0 &&
                hit.notice == "마주 오는 애한테 부딪혔다";
    Run(hit, 3.0f, false, [](const GameState &s) { return s.player.respawnTimer <= 0.0f; });
    const Obstacle &lastPassed = hit.obstacles[hit.player.checkpoint - 1];
    Check(waiting && started && hurt && hit.player.position.z < lastPassed.position.z + lastPassed.halfSize.z + CHECKPOINT_MARGIN + 3.0f,
          "마주 오는 동물: 켜질 거리 안에서 달려오기 시작, 그 줄에 있으면 체력 -1(원인 Oncoming), 지난 장애물 뒤에서 복귀");

    // 복귀 지점에서 멀리 있던 것은 처음 자리로 돌아가 다시 기다리고, 가까우면 지나간 것으로 둔다.
    bool restored = true, cases[2]{};
    for (int passedObstacles : {0, 1}) // 구간 입구(멀다) / 첫 장애물 뒤(가깝다)에서 복귀.
    {
        GameState reset = hard;
        PlaceBeforeOncomer(reset, 0.0f, 30.0f);
        reset.player.checkpoint = reset.legEntryCheckpoint + passedObstacles;
        reset.oncomers[0].active = true;
        reset.oncomers[0].position.z -= 5.0f;
        SpawnHerd(reset, reset.player.checkpoint);
        const Animal *mount = FindAnimal(reset, reset.player.mountedAnimalId);
        const Oncomer &oncomer = reset.oncomers[0];
        bool distant = oncomer.startZ - mount->position.z > OncomerWakeDistance(oncomer, mount->speed * reset.speedScale, mount->halfSize.z);
        cases[distant ? 0 : 1] = true;
        restored = restored && (distant ? (!oncomer.active && !oncomer.passed && oncomer.position.z == oncomer.startZ) : oncomer.passed);
    }
    Check(restored && cases[0] && cases[1],
          "마주 오는 동물: 피해 뒤 복귀하면 멀리 있던 것은 처음 자리에서 다시 기다리고, 켜질 거리 안이면 지나간 것으로 둠");

    // 조향으로 피하면 무사하고, 지나간 것은 더는 부딪히지 않는다. 타지 않은 동물도 스스로 비킨다.
    GameState dodge = hard;
    PlaceBeforeOncomer(dodge, dodge.oncomers[0].position.x, ONCOMER_TRIGGER + 0.5f);
    Animal npc = *FindAnimal(dodge, dodge.player.mountedAnimalId);
    npc.id = 77;
    npc.position.z -= 4.0f;
    npc.segment = dodge.player.checkpoint;
    dodge.animals.push_back(npc);
    bool npcClear = true;
    for (float t = 0.0f; t < 8.0f && dodge.mode == GameMode::Playing; t += DT)
    {
        const Animal *ride = FindAnimal(dodge, dodge.player.mountedAnimalId);
        dodge.player.steerInput = ride ? DodgeDirection(dodge, *ride, 8.0f) * STEER_RIGHT_SIGN : 0.0f;
        StepSimulation(dodge, DT);
        const Animal *other = FindAnimal(dodge, 77);
        const Oncomer &oncomer = dodge.oncomers[0];
        if (other && oncomer.active && std::abs(other->position.x - oncomer.position.x) < other->halfSize.x + oncomer.halfSize.x &&
            std::abs(other->position.z - oncomer.position.z) < other->halfSize.z + oncomer.halfSize.z)
        {
            npcClear = false;
        }
    }
    Check(dodge.player.hp == START_HP && dodge.oncomers[0].passed && npcClear,
          "마주 오는 동물: 조향으로 피하면 피해 없음, 타지 않은 동물도 스스로 비켜 겹치지 않음");

    // 가젤 도약으로 떠 있으면 넘는다.
    GameState leap = hard;
    PlaceBeforeOncomer(leap, leap.oncomers[0].position.x, ONCOMER_TRIGGER + 0.5f);
    Animal *gazelle = FindAnimal(leap, leap.player.mountedAnimalId);
    *gazelle = MakeAnimal(gazelle->id, AnimalType::Gazelle, gazelle->position.x, gazelle->position.z, gazelle->speed, gazelle->segment);
    Run(leap, 5.0f, false, [](const GameState &s)
        {
            const Animal *ride = FindAnimal(s, s.player.mountedAnimalId);
            return ride && s.oncomers[0].position.z - ride->position.z < 5.0f; // 도약 중(빨라짐) 겹치는 구간이 떠 있는 동안에 든다.
        });
    leap.player.abilityCooldownLeft = 0.0f;
    UseAbility(leap);
    Run(leap, 2.0f, false, [](const GameState &s) { return s.oncomers[0].passed; });
    Check(leap.player.hp == START_HP && leap.oncomers[0].passed, "마주 오는 동물: 가젤 도약으로 뛰어넘으면 피해 없음");
}

// 속도 상한: 시간 배율을 고정해 모든 경로를 봇이 피해 없이 지나는지 본다. 상한을 찾으려고 몇 단계를 함께 출력한다.
static bool AllPathsClean(float scale, std::string &failed)
{
    bool clean = true;
    for (int stage = 0; stage < PLAY_STAGE_COUNT; ++stage)
    {
        for (const char *path : {"LLL", "RRR", "LRL", "RLR", "easy", "hard"})
        {
            SetAutoPlayPath(path);
            BotRun run = BotClear(stage, scale, true);
            if (!run.success || !run.hurts.empty())
            {
                clean = false;
                failed += " " + std::to_string(stage + 1) + path + "(원인 " +
                          (run.hurts.empty() ? std::string("-") : std::to_string(static_cast<int>(run.hurts.front()))) + ")";
            }
        }
    }
    SetAutoPlayPath(nullptr);
    return clean;
}

static void TestSpeedLimits()
{
    // 실제 판처럼 배율이 오르는 것을 확인한다: 스테이지 3을 끝까지 가면 상한(1.2)에 가깝고, 피해를 받으면 0.05 내려간다.
    GameState ramp = NewStage(2, true);
    Run(ramp, 60.0f, true, [](const GameState &) { return false; });
    float afterMinute = ramp.speedScale;
    ApplyHurt(ramp, HurtCause::Log);
    bool dropped = std::abs(ramp.speedScale - (afterMinute - HURT_SPEED_DROP)) < 1.0e-4f;
    GameState tutorial = NewStage(TUTORIAL_STAGE, true);
    Run(tutorial, 10.0f, true, [](const GameState &) { return false; });
    Check(afterMinute > 1.14f && afterMinute <= STORY_SPEED_MAX && dropped && tutorial.speedScale == 1.0f,
          "속도: 1분에 약 1.15배로 오르고 상한 1.2, 피해 뒤 0.05 내려감, 훈련장은 그대로");

    // 상한 찾기(출력만): 이야기 모든 경로를 배율을 고정해 돌린다.
    float limit = 0.0f;
    for (float scale : {1.2f, 1.4f, 1.6f, 1.8f, 2.0f})
    {
        std::string failed;
        bool clean = AllPathsClean(scale, failed);
        std::cout << "  속도 " << scale << "배 고정: " << (clean ? "모든 경로 무피해" : "피해 경로" + failed) << '\n';
        if (!clean) { break; }
        limit = scale;
    }
    Check(limit >= STORY_SPEED_MAX, "속도: 이야기 상한 배율로 고정해도 세 스테이지의 모든 경로(LLL·RRR·LRL·RLR·쉬운 길·험한 길)를 무피해 완주");
}

static void TestTricks()
{
    // 탄 채로 덤블링: 0.8초 동안 조향·점프·능력이 먹지 않고(버퍼에도 남지 않음), 끝나면 기록 모드에서 10점.
    GameState record;
    record.save.unlockedStages = PLAY_STAGE_COUNT;
    StartRecordRun(record, 5u);
    record.mode = GameMode::Playing;
    record.hazards.clear();
    float x0 = record.player.position.x;
    bool started = StartTrick(record, Trick::Tumble) && record.player.trick == Trick::Tumble &&
                   record.player.trickDuration == TUMBLE_TIME && !StartTrick(record, Trick::Dance);
    int target = record.animals.size() > 1 ? record.animals[1].id : -1;
    record.player.abilityCooldownLeft = 0.0f;
    bool blocked = !StartJump(record, target) && !UseAbility(record) && record.player.bufferedJumpLeft == 0.0f &&
                   record.player.bufferedAbilityLeft == 0.0f;
    record.player.steerInput = 1.0f;
    Run(record, TUMBLE_TIME * 0.5f, false, [](const GameState &) { return false; });
    bool held = record.player.position.x == x0 && record.player.trickLeft > 0.0f;
    Run(record, TUMBLE_TIME, false, [](const GameState &s) { return s.player.trick == Trick::None; });
    record.player.steerInput = 0.0f;
    bool scored = record.trickCount == 1 && record.trickScore == TUMBLE_SCORE &&
                  record.score == static_cast<int>(std::floor(record.distance)) + TUMBLE_SCORE;
    Check(started && blocked && held && scored,
          "묘기: 덤블링 0.8초 동안 조향·점프·능력이 먹지 않고 버퍼에도 없음, 끝나면 기록 모드 10점");

    // 춤 도중 피해를 받으면 무효(점수 없음). 이야기 모드는 끝까지 해도 점수가 없다. 훈련장·안내 종이에서는 시작하지 않는다.
    StartTrick(record, Trick::Dance);
    Run(record, DANCE_TIME * 0.5f, false, [](const GameState &) { return false; });
    ApplyHurt(record, HurtCause::Log);
    bool voided = record.player.trick == Trick::None && record.trickScore == TUMBLE_SCORE && record.trickCount == 1;
    GameState story = NewStage(0, true);
    story.hazards.clear();
    bool storyStarted = StartTrick(story, Trick::Dance);
    Run(story, DANCE_TIME + 0.1f, false, [](const GameState &) { return false; });
    GameState tutorial = NewStage(TUTORIAL_STAGE);
    bool tutorialRefused = !StartTrick(tutorial, Trick::Tumble);
    CloseTutorialPanel(tutorial);
    tutorialRefused = tutorialRefused && !StartTrick(tutorial, Trick::Tumble);
    GameState panel = NewStage(1);
    panel.tutorial.panelOpen = true;
    Check(voided && storyStarted && story.trickCount == 1 && story.trickScore == 0 && story.score == 0 && tutorialRefused &&
              !StartTrick(panel, Trick::Dance),
          "묘기: 피해를 받으면 무효, 이야기 모드는 점수 없음, 훈련장·안내 종이가 떠 있으면 시작하지 않음");

    // 점수 = 거리(버림) + 구한 아기 × BABY_SCORE + 묘기. 새 기록은 점수로 판정하고, 더 먼 거리는 따로 남긴다.
    GameState result;
    StartRecordRun(result, 9u);
    result.mode = GameMode::Result;
    result.distance = 400.7f;
    result.rescueCount = 2;
    result.trickScore = 35;
    const int previousBest = 400 + 2 * BABY_SCORE + 40; // 이번 판(묘기 35)보다 조금 높은 기록.
    result.save.recordScore[0] = previousBest;
    result.save.recordDistance[0] = 380.0f;
    bool changed = ApplyRecordToSave(result);
    bool lowerScore = changed && !result.newRecord && result.score == 400 + 2 * BABY_SCORE + 35 &&
                      result.save.recordScore[0] == previousBest && result.save.recordDistance[0] == 400.7f;
    result.trickScore = 60;
    ApplyRecordToSave(result);
    Check(lowerScore && result.newRecord && result.save.recordScore[0] == 400 + 2 * BABY_SCORE + 60 && IsNewRecord(result),
          "기록 점수: 거리 + 아기 × BABY_SCORE + 묘기, 새 기록은 점수로 판정하고 더 먼 거리는 따로 남김");

    // 봇이 묘기를 써도(--tricks) 피해 없이 달리고, 점수가 공식과 맞는다.
    SetAutoPlayTricks(true);
    bool clean = true;
    int tricks = 0;
    for (unsigned int seed : {2u, 8u, 21u})
    {
        GameState state;
        state.save.unlockedStages = PLAY_STAGE_COUNT;
        StartRecordRun(state, seed);
        state.mode = GameMode::Playing;
        Run(state, 400.0f, true, [](const GameState &s) { return s.lap >= 2; });
        tricks += state.trickCount;
        std::cout << "  묘기 봇 시드 " << seed << ": " << state.lap << "바퀴, 체력 " << state.player.hp << ", 점수 " << state.score
                  << ", 거리 " << state.distance << ", 아기 " << state.rescueCount << ", 묘기 " << state.trickScore << ", 피해 원인 "
                  << static_cast<int>(state.player.hurtCause) << std::endl;
        clean = clean && state.lap >= 2 && state.player.hp == StartHp(state) &&
                state.score == static_cast<int>(std::floor(state.distance)) + state.rescueCount * BABY_SCORE + state.trickScore;
    }
    for (int stage = 0; stage < PLAY_STAGE_COUNT; ++stage)
    {
        BotRun run = BotClear(stage);
        std::cout << "  묘기 봇 스테이지 " << stage + 1 << ": 성공 " << run.success << ", 피해 " << run.hurts.size() << std::endl;
        clean = clean && run.success && run.hurts.empty();
    }
    SetAutoPlayTricks(false);
    std::cout << "  묘기 봇: 기록 3판 2바퀴 동안 묘기 " << tricks << "번\n";
    Check(clean && tricks > 6, "묘기 봇(--tricks): 안전할 때만 묘기를 해 기록 2바퀴·이야기 3스테이지를 무피해, 점수 공식 일치");
}

static void TestRescueSave()
{
    // 클리어한 판에서 구한 것만 남고, 한 번 남긴 것은 지워지지 않는다. 실패한 판은 남지 않는다.
    GameState state = NewStage(0);
    state.mode = GameMode::Result;
    state.babies[0].rescued = true;
    state.babies[2].rescued = true;
    state.resultSuccess = false;
    state.time = 70.0f;
    ApplyClearToSave(state);
    bool failedKept = state.save.rescued[0] == 0 && state.save.unlockedStages == 1 && state.save.bestTime[0] == 0.0f;
    state.resultSuccess = true;
    ApplyClearToSave(state);
    bool saved = state.save.rescued[0] == 0b101 && CountBits(RescuedMask(state)) == 2 && SavedRescueTotal(state.save) == 2 &&
                 state.save.unlockedStages == 2 && state.save.bestTime[0] == 70.0f && state.newRecord;
    state.babies[0].rescued = state.babies[2].rescued = false;
    state.babies[1].rescued = true;
    state.time = 80.0f;
    ApplyClearToSave(state);
    bool merged = state.save.rescued[0] == 0b111 && CountBits(RescuedMask(state)) == 1 && SavedRescueTotal(state.save) == 3 &&
                  state.save.bestTime[0] == 70.0f && !state.newRecord;
    state.stageIndex = TUTORIAL_STAGE;
    ApplyClearToSave(state);
    Check(failedKept && saved && merged && state.save.tutorialDone,
          "구조 저장: 실패한 판은 남지 않고, 클리어한 판의 아기만 비트로 더해지며 지워지지 않음, 훈련장 완료 기록");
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
    TestAimCircle();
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
    TestDanger();
    TestHardPathSpeeds();
    TestFork();
    TestMirroredLegs();
    TestInputBuffer();
    TestBabies();
    TestOncomers();
    TestSpeedLimits();
    TestTricks();
    TestRescueSave();
    failures += RunRecordTests();
    std::cout << (failures == 0 ? "SELFTEST OK" : "SELFTEST FAILED") << " (" << failures << " failed)\n";
    return failures;
}
