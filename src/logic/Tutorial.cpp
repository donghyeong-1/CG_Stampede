#include "logic/Tutorial.h"
#include "logic/Simulation.h"
#include "logic/Stage.h"

static const float STEER_GOAL = 1.0f; // 조향 단계: 좌우로 각각 이만큼(m) 움직여야 한다.

// 피하기 단계의 대상 통나무: 단계를 시작한 지점보다 앞에 있는 첫 통나무. 없으면 -1.
static int TutorialLogIndex(const GameState &state)
{
    for (size_t i = 0; i < state.hazards.size(); ++i)
    {
        const Hazard &hazard = state.hazards[i];
        if (hazard.position.z + hazard.halfSize.z > state.tutorial.stepStartZ) { return static_cast<int>(i); }
    }
    return -1;
}

// type 종류의 첫 장애물 번호. 없으면 -1.
static int FirstObstacleIndex(const GameState &state, ObstacleType type)
{
    for (size_t i = 0; i < state.obstacles.size(); ++i)
    {
        if (state.obstacles[i].type == type) { return static_cast<int>(i); }
    }
    return -1;
}

// 탄 동물을 빼고 원숭이와 가장 가까운 type 동물의 id. 없으면 -1.
static int NearestAnimal(const GameState &state, AnimalType type)
{
    int best = -1;
    float bestDistance = 1.0e9f;
    for (const Animal &animal : state.animals)
    {
        if (animal.type != type || animal.id == state.player.mountedAnimalId) { continue; }
        float distance = glm::distance(animal.position, state.player.position);
        if (distance < bestDistance)
        {
            bestDistance = distance;
            best = animal.id;
        }
    }
    return best;
}

// 다음 단계로 넘어간다: 시작 지점을 기록하고 안내 패널을 연다.
static void EnterStep(GameState &state, TutorialStep step)
{
    TutorialState &tutorial = state.tutorial;
    tutorial.step = step;
    tutorial.panelOpen = true;
    tutorial.hint = -1;
    tutorial.stepStartZ = state.player.position.z;
    tutorial.movedLeft = tutorial.movedRight = 0.0f;
    tutorial.lastMountId = -1;
}

// 지금 단계의 통과 조건을 채웠는가.
static bool StepCleared(GameState &state)
{
    TutorialState &tutorial = state.tutorial;
    const PlayerState &player = state.player;
    const Animal *mount = player.isJumping ? nullptr : FindAnimal(state, player.mountedAnimalId);
    switch (tutorial.step)
    {
    case TutorialStep::Steer:
    {
        // 탄 동물의 x 변화를 좌우로 나눠 쌓는다. 화면 왼쪽 = 월드 +X(STEER_RIGHT_SIGN 참고).
        if (!mount) { return false; }
        if (mount->id == tutorial.lastMountId)
        {
            float dx = mount->position.x - tutorial.lastMountX;
            if (dx > 0.0f) { tutorial.movedLeft += dx; }
            else { tutorial.movedRight -= dx; }
        }
        tutorial.lastMountId = mount->id;
        tutorial.lastMountX = mount->position.x;
        return tutorial.movedLeft >= STEER_GOAL && tutorial.movedRight >= STEER_GOAL;
    }
    case TutorialStep::Dodge:
    {
        // 통나무를 지나갔다(부딪히면 피해 → 단계 처음으로 돌아오므로 여기 닿지 않는다).
        int index = TutorialLogIndex(state);
        if (index < 0) { return true; }
        const Hazard &log = state.hazards[static_cast<size_t>(index)];
        return mount && mount->position.z - mount->halfSize.z > log.position.z + log.halfSize.z;
    }
    case TutorialStep::Mount:
    {
        // 다음 장애물(균열)에 맞는 동물에 올라탔다.
        const Obstacle *next = NextObstacle(state);
        return mount && next && mount->type == CounterAnimal(next->type);
    }
    case TutorialStep::Leap:
    {
        int crack = FirstObstacleIndex(state, ObstacleType::Crack);
        return crack < 0 || player.checkpoint > crack; // 균열을 지나 체크포인트가 올라갔다.
    }
    case TutorialStep::Charge:
    {
        int rock = FirstObstacleIndex(state, ObstacleType::Rock);
        return rock < 0 || state.obstacles[static_cast<size_t>(rock)].consumed; // 바위를 부쉈다.
    }
    default: return false; // None, Done: 출구에 닿으면 StepSimulation이 Result로 바꾼다.
    }
}

void UpdateTutorial(GameState &state)
{
    TutorialState &tutorial = state.tutorial;
    if (!tutorial.active || tutorial.panelOpen || state.player.respawnTimer > 0.0f) { return; }
    if (!StepCleared(state)) { return; }
    switch (tutorial.step)
    {
    case TutorialStep::Steer: EnterStep(state, TutorialStep::Dodge); break;
    case TutorialStep::Dodge: EnterStep(state, TutorialStep::Mount); break;
    case TutorialStep::Mount: EnterStep(state, TutorialStep::Leap); break;
    case TutorialStep::Leap: EnterStep(state, TutorialStep::Charge); break;
    case TutorialStep::Charge: EnterStep(state, TutorialStep::Done); break;
    default: break;
    }
}

void CloseTutorialPanel(GameState &state)
{
    state.tutorial.panelOpen = false;
    state.tutorial.hint = -1;
}

void RestartTutorialStep(GameState &state)
{
    TutorialState &tutorial = state.tutorial;
    PlayerState &player = state.player;
    int checkpoint = player.checkpoint;
    SpawnHerd(state, checkpoint); // 체크포인트 자리에 기본 동물 떼를 만든 뒤 단계 시작 지점으로 옮긴다.

    // 복귀 z: 단계 시작 지점. 지나온 장애물 뒤(기본 복귀 지점)보다 뒤로, 다음 장애물 앞 TUTORIAL_RESPAWN_GAP보다 앞으로 가지 않는다.
    Animal &mount = state.animals[0];
    float defaultZ = mount.position.z;
    float z = tutorial.stepStartZ;
    const Obstacle *next = NextObstacle(state);
    if (next) { z = std::min(z, next->position.z - next->halfSize.z - TUTORIAL_RESPAWN_GAP); }
    z = std::max(z, defaultZ);

    // 탈 동물: 도약 단계는 이미 가젤에 올라탄 상태에서 시작한다. 그 밖에는 기본(지나온 장애물에 맞는 동물·시작 동물).
    AnimalType ride = mount.type;
    if (tutorial.step == TutorialStep::Leap && next) { ride = CounterAnimal(next->type); }
    mount = MakeAnimal(mount.id, ride, 0.0f, z, mount.speed, 0);

    // 이 구간에서 함께 달리던 동물도 같은 거리만큼 옮겨 갈아탈 동물이 옆에 있게 한다.
    float shift = z - defaultZ;
    for (size_t i = 1; i < state.animals.size(); ++i)
    {
        if (state.animals[i].segment == checkpoint) { state.animals[i].position.z += shift; }
    }
    player.position = RiderPosition(mount);

    tutorial.panelOpen = true; // 같은 안내를 다시 보여 준다.
    tutorial.hint = -1;
    tutorial.movedLeft = tutorial.movedRight = 0.0f;
    tutorial.lastMountId = -1;
}

// 첫 만남 안내를 띄우는 장애물 종류: 스테이지 2·3에서 새로 나오는 불길 장벽과 강.
static bool NeedsHint(ObstacleType type)
{
    return type == ObstacleType::FireWall || type == ObstacleType::River;
}

// 안내 종류 kind를 아직 안 보여 줬으면 비트를 켜고 종이를 연다. 띄웠으면 true.
static bool ShowHintOnce(GameState &state, int kind)
{
    unsigned int bit = 1u << kind;
    if (state.hintsShown & bit) { return false; } // 종류마다 한 번만.
    state.hintsShown |= bit;
    state.tutorial.hint = kind;
    state.tutorial.panelOpen = true;
    return true;
}

// 아기 구조 안내: 지금 구간(험한 길)에 아직 구할 수 있는 아기가 앞쪽 RESCUE_HINT_DISTANCE 안에 있는가.
static bool RescuableBabyNear(const GameState &state)
{
    for (int i = 0; i < state.babyCount; ++i)
    {
        const Baby &baby = state.babies[i];
        if (baby.rescued || baby.missed || baby.leg != state.legIndex || state.legs[baby.leg].turn != baby.turn) { continue; }
        float ahead = baby.position.z - state.player.position.z;
        if (ahead >= 0.0f && ahead <= RESCUE_HINT_DISTANCE) { return true; }
    }
    return false;
}

// 마주 오는 동물 안내: 방금 달리기 시작한(켜진) 마주 오는 동물이 있는가.
// StepSimulation이 켜진 그 서브스텝 바로 뒤에 부르므로, 종이가 떠 있는 동안 규칙이 멈춰 부딪히기까지의 1.8초가 그대로 남는다.
static bool OncomerRunning(const GameState &state)
{
    for (const Oncomer &oncomer : state.oncomers)
    {
        if (oncomer.active && !oncomer.passed) { return true; }
    }
    return false;
}

// 묘기 안내: 기록 모드 첫 바퀴의 첫 구간이고, 앞쪽 TRICK_HINT_CLEAR 안에 장애물·통나무·갈림길이 없다.
static bool QuietStretch(const GameState &state)
{
    if (state.lap != 0 || state.legIndex != 0) { return false; }
    float z = state.player.position.z;
    const Obstacle *next = NextObstacle(state);
    if (next && next->position.z - next->halfSize.z - z < TRICK_HINT_CLEAR) { return false; }
    for (const Hazard &hazard : state.hazards)
    {
        float ahead = hazard.position.z + hazard.halfSize.z - z;
        if (!hazard.broken && ahead > 0.0f && ahead < TRICK_HINT_CLEAR) { return false; }
    }
    float forkDistance = NextForkDistance(state);
    return forkDistance < 0.0f || forkDistance > TRICK_HINT_CLEAR;
}

void CheckFirstMeeting(GameState &state)
{
    TutorialState &tutorial = state.tutorial;
    const PlayerState &player = state.player;
    if (tutorial.active || tutorial.panelOpen || player.respawnTimer > 0.0f) { return; }
    // 마주 오는 동물은 점프 중에도 켜질 수 있으므로 점프 검사보다 먼저 본다(켜진 순간에 멈춰야 피할 시간이 남는다).
    if (OncomerRunning(state) && ShowHintOnce(state, ONCOMING_HINT)) { return; }
    if (player.isJumping) { return; }
    if (state.playMode == PlayMode::Record)
    {
        // 이야기에서 이미 만난 장애물만 기록 모드에 나온다. 묘기는 기록 모드에서만 점수가 되므로 여기서 알려 준다.
        if (QuietStretch(state)) { ShowHintOnce(state, TRICK_HINT); }
        return;
    }
    if (RescuableBabyNear(state) && ShowHintOnce(state, RESCUE_HINT)) { return; }
    float forkDistance = NextForkDistance(state);
    unsigned int forkBit = 1u << FORK_HINT;
    if (state.stageIndex == 0 && state.legIndex == 0 && forkDistance >= 0.0f &&
        forkDistance <= FORK_LOOKAHEAD && !(state.hintsShown & forkBit))
    {
        ShowHintOnce(state, FORK_HINT);
        return;
    }
    const Obstacle *next = NextObstacle(state);
    if (!next || !NeedsHint(next->type)) { return; }
    if (forkDistance >= 0.0f && next->position.z >= state.legs[state.legIndex].zEnd) { return; }
    unsigned int bit = 1u << static_cast<int>(next->type);
    if (state.hintsShown & bit) { return; } // 이미 보여 줬다.
    if (next->position.z - next->halfSize.z - player.position.z > HINT_DISTANCE) { return; }
    state.hintsShown |= bit;
    tutorial.hint = static_cast<int>(next->type);
    tutorial.panelOpen = true;
}

const char *TutorialTitle(TutorialStep step)
{
    switch (step)
    {
    case TutorialStep::Steer: return "좌우 이동";
    case TutorialStep::Dodge: return "피하기";
    case TutorialStep::Mount: return "갈아타기";
    case TutorialStep::Leap: return "도약";
    case TutorialStep::Charge: return "돌진";
    case TutorialStep::Done: return "준비 끝";
    default: return "";
    }
}

const char *TutorialText(TutorialStep step)
{
    switch (step)
    {
    case TutorialStep::Steer: return "A, D 누르면 옆으로 움직여! 왼쪽, 오른쪽 한 번씩 가 봐.";
    case TutorialStep::Dodge: return "통나무는 옆으로 피해야 해! A, D로 비켜 가면 돼.";
    case TutorialStep::Mount: return "가젤을 클릭해서 갈아타! 노란 원 안에 있는 애한테만 닿아.";
    case TutorialStep::Leap: return "균열 앞에서 Space야! 가젤이 뛰어넘어 줄 거야.";
    case TutorialStep::Charge: return "들소로 갈아타고 Space! 바위 바로 앞에서 눌러야 부서져.";
    case TutorialStep::Done: return "이제 다 배웠어! 출구까지 달려가면 돼.";
    default: return "";
    }
}

const char *PanelTitle(const GameState &state)
{
    switch (state.tutorial.hint)
    {
    case FORK_HINT: return "갈림길";
    case RESCUE_HINT: return "아기 동물";
    case ONCOMING_HINT: return "마주 오는 애";
    case TRICK_HINT: return "묘기";
    case static_cast<int>(ObstacleType::FireWall): return "불길";
    case static_cast<int>(ObstacleType::River): return "강";
    case static_cast<int>(ObstacleType::Crack): return "균열";
    case static_cast<int>(ObstacleType::Rock): return "바위";
    default: return TutorialTitle(state.tutorial.step);
    }
}

const char *PanelText(const GameState &state)
{
    switch (state.tutorial.hint)
    {
    case FORK_HINT: return "길이 갈라져! 들소 표지판 쪽이 위험한 길이야."; // 갈림길 벽의 위험 판(들소)이 걸린 쪽.
    // 아래 세 안내: "! " 앞이 큰 줄, 뒤가 작은 줄(HUD의 SplitSentences).
    case RESCUE_HINT: return "우는 아기가 있어! 옆으로 바짝 지나가면 태울 수 있어.";
    case ONCOMING_HINT: return "앞에서 달려온다! 붉은 띠가 깔린 줄에서 옆으로 비켜.";
    case TRICK_HINT: return "Q랑 E로 묘기를 부려 봐! 하는 동안은 못 움직이니까 조심해.";
    case static_cast<int>(ObstacleType::FireWall):
        return "불길은 코끼리가 꺼 줘! 갈아타고 불길 앞에서 Space 눌러.";
    case static_cast<int>(ObstacleType::River):
        return "강은 하마를 타고 건너야 해! 다른 애들은 물에 빠져.";
    case static_cast<int>(ObstacleType::Crack): return "균열은 가젤로 뛰어넘어! 균열 앞에서 Space야.";
    case static_cast<int>(ObstacleType::Rock): return "바위는 들소가 부숴 줘! 갈아타고 바위 앞에서 Space 눌러.";
    default: return TutorialText(state.tutorial.step);
    }
}

TutorialFocus TutorialHighlight(const GameState &state)
{
    TutorialFocus focus;
    if (!state.tutorial.active) { return focus; }
    const Obstacle *next = NextObstacle(state);
    int nextIndex = next ? state.player.checkpoint : -1;
    const Animal *mount = FindAnimal(state, state.player.mountedAnimalId);
    switch (state.tutorial.step)
    {
    case TutorialStep::Dodge: focus.hazardIndex = TutorialLogIndex(state); break;
    case TutorialStep::Mount:
        if (next) { focus.animalId = NearestAnimal(state, CounterAnimal(next->type)); }
        break;
    case TutorialStep::Leap: focus.obstacleIndex = nextIndex; break;
    case TutorialStep::Charge:
        focus.obstacleIndex = nextIndex;
        if (next && (!mount || mount->type != CounterAnimal(next->type))) { focus.animalId = NearestAnimal(state, CounterAnimal(next->type)); }
        break;
    default: break;
    }
    return focus;
}
