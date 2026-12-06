#include "core/Game.h"
#include "core/Save.h"
#include "audio/Sound.h"
#include "fx/Particles.h"
#include "logic/AutoPlay.h"
#include "logic/Camera.h"
#include "logic/Picking.h"
#include "logic/Simulation.h"
#include "logic/Stage.h"
#include "logic/Tutorial.h"
#include "model/Models.h"
#include "model/Scene.h"
#include "model/Sky.h"
#include "model/Track.h"
#include "render/Renderer.h"
#include "ui/Hud.h"
#include "ui/Menu.h"
#include "ui/WorldGuides.h"
#include <chrono>

static constexpr float SHAKE_TIME = 0.4f;
static constexpr float AUTO_MENU_DELAY = 0.6f; // 자동 플레이가 메뉴·인트로·안내 패널에서 기다리는 시간(초).
static const char *SAVE_FILE = "save.txt";     // 실행 파일 옆에 저장한다.

// ── 전역 상태 ──
static GLFWwindow *gameWindow = nullptr;
static GameState gameState;
static std::string lastTitle;
static bool autoPlay = false;
static bool saveEnabled = true;  // 자동 플레이·화면 지정(--screen) 중에는 저장 파일을 쓰지 않는다.
static bool traceRun = false;    // 검증 실행에서 결과와 바퀴 전환을 출력한다.
static int autoStage = 0;        // 자동 플레이가 고르는 스테이지(--stage).
static bool minimapOn = true;    // M 키로 켜고 끈다.
static float elapsed = 0.0f;     // 실행 후 지난 시간(초).
static float screenTime = 0.0f;  // 지금 화면(GameMode)에 들어온 뒤 지난 시간(초).
static GameMode lastMode = GameMode::Title;
static float panelTime = 0.0f;   // 튜토리얼 안내 패널이 떠 있은 시간(초).
static float shakeLeft = 0.0f;   // 남은 흔들림 시간.
static float shakePower = 0.0f;  // 흔들림 세기(m).
static int showcaseView = -1;    // 0 이상이면 전시 장면(--showcase)의 카메라 번호.
static Trick previewTrick = Trick::None; // 검증 화면(--screen trick-*): 묘기가 끝나면 같은 묘기를 다시 시작해 언제 찍어도 보이게 한다.
static int previewAim = 0;               // 검증 화면(--screen aim-*): 1 = 사거리 안의 동물, 2 = 사거리 밖의 동물, 3 = 빈 곳에 마우스를 둔다.

// ── 영상 캡처(V8, --capture) ──
// 사람이 보기 좋은 빠르기: 자동 플레이가 타이틀·스테이지 선택·안내 종이에서 기다리는 시간(초). 인트로는 건너뛰지 않는다.
static constexpr float CAPTURE_TITLE_TIME = 6.0f;
static constexpr float CAPTURE_SELECT_STEP = 1.4f; // 스테이지 선택: 스테이지 카드 → 캐릭터 판 → 스테이지 카드, 한 칸에 이만큼.
static constexpr float CAPTURE_PANEL_TIME = 3.0f;
static constexpr float CAPTURE_AIM_AHEAD = 0.45f;  // 봇이 점프하기 이만큼 전부터 마우스를 대상 동물 쪽으로 옮긴다.
static bool captureRun = false;
static bool volumeDemo = false;  // 검증 화면 pause-volume-demo: 일시정지 메뉴의 "소리"를 차례로 눌러 크기 단계를 한 바퀴 돌린다.
static int volumeDemoSteps = 0;

// ── 화면 흐름 ──
// 종류가 type인 장애물 중 consumed가 된 것의 수(바위 = 부서짐, 불길 장벽 = 꺼짐).
static int ConsumedObstacles(ObstacleType type)
{
    int count = 0;
    for (const Obstacle &obstacle : gameState.obstacles)
    {
        count += obstacle.type == type && obstacle.consumed ? 1 : 0;
    }
    return count;
}

static int BrokenLogs()
{
    int count = 0;
    for (const Hazard &hazard : gameState.hazards)
    {
        count += hazard.broken ? 1 : 0;
    }
    return count;
}

// 플레이어가 탄 동물(하마)이 강 위에 있는가. 강의 z 범위 안이면 물속이다.
static bool PlayerInRiver()
{
    const Animal *mount = FindAnimal(gameState, gameState.player.mountedAnimalId);
    if (!mount) { return false; }
    for (const Obstacle &obstacle : gameState.obstacles)
    {
        if (obstacle.type == ObstacleType::River && std::abs(mount->position.z - obstacle.position.z) <= obstacle.halfSize.z)
        {
            return true;
        }
    }
    return false;
}

// 지난 갱신이 끝났을 때의 상태. 점프(클릭)·능력(Space)은 콜백에서 바로 시작되므로,
// 한 프레임 안의 전후가 아니라 "지난 갱신 끝 ↔ 이번 갱신 끝"을 비교해야 그 순간의 소리·연출을 놓치지 않는다.
struct WatchState
{
    PlayerState player;
    int legIndex = 0;
    int brokenRocks = 0, brokenLogs = 0, outFires = 0;
    bool inRiver = false;
    bool valid = false; // 스테이지를 새로 만들면 false(첫 갱신은 비교하지 않는다).
    int lap = 0, leg = 0;
    float distance = 0.0f;
    int score = 0;
    int rescues = 0, trickScore = 0, trickCount = 0;
    int oncomersAwake = 0;      // 달리기 시작한 적이 있는 마주 오는 동물 수(경고음).
    int hoofMount = -1;         // 탄 동물 번호와 다리 위상(발굽 소리).
    float hoofPhase = 0.0f;
};
static WatchState watched;

static WatchState Watch()
{
    WatchState now;
    now.player = gameState.player;
    now.legIndex = gameState.legIndex;
    now.brokenRocks = ConsumedObstacles(ObstacleType::Rock);
    now.brokenLogs = BrokenLogs();
    now.outFires = ConsumedObstacles(ObstacleType::FireWall);
    now.inRiver = PlayerInRiver();
    now.lap = gameState.lap;
    now.leg = gameState.legIndex;
    now.distance = RecordDistance(gameState);
    now.score = gameState.score;
    now.rescues = gameState.rescueCount;
    now.trickScore = gameState.trickScore;
    now.trickCount = gameState.trickCount;
    for (const Oncomer &oncomer : gameState.oncomers) { now.oncomersAwake += oncomer.activeTime >= 0.0f ? 1 : 0; }
    if (const Animal *mount = FindAnimal(gameState, gameState.player.mountedAnimalId))
    {
        now.hoofMount = mount->id;
        now.hoofPhase = mount->legPhase;
    }
    now.valid = true;
    return now;
}

static glm::vec3 CameraTarget()
{
    // 점프·도약·추락으로 높이가 바뀌어도 화면이 출렁이지 않도록 높이 변화는 조금만 따라간다.
    const float baseHeight = 1.3f;
    glm::vec3 target = gameState.player.position;
    target.y = baseHeight + (std::max(target.y, 0.0f) - baseHeight) * 0.25f;
    return target;
}

// 카메라가 따라갈 월드 점(규칙 좌표의 추적점을 탄 동물의 구간 행렬로 옮긴 것)과 방향각.
static glm::vec3 CameraTargetWorld()
{
    return glm::vec3(PlayerDrawBase(gameState) * glm::vec4(CameraTarget(), 1.0f));
}

// 다음 갈림길이 가까운가(카메라가 표지판 쪽으로 조금 더 멀리 볼 때. 플레이 화면에서만).
static bool ForkAhead()
{
    float distance = NextForkDistance(gameState);
    return gameState.mode == GameMode::Playing && distance >= 0.0f && distance <= CAMERA_FORK_VIEW_DISTANCE;
}

// 카메라를 보간 없이 바로 옮긴다(시작·재시작·복귀처럼 순간 이동한 때. 지수 보간으로 쓸려 가지 않게).
static void SnapCamera()
{
    UpdateTurnBlend(gameState, 0.0f);
    SetForkView(ForkAhead() ? 1.0f : 0.0f);
    ResetCamera(CameraTargetWorld(), PlayerLegYaw(gameState));
}

// stageIndex 스테이지를 처음 상태로 만들고, 그 스테이지의 바닥·불 위치를 다시 준비한다.
static void ResetStage(int stageIndex)
{
    BuildStage(gameState, stageIndex); // 훈련장이면 튜토리얼 상태를 켜고 첫 안내 패널을 연다.
    BuildStageWorld(gameState);
    ClearParticles();
    ResetTurnBlend();
    SnapCamera();
    gameState.paused = false;
    gameState.newRecord = false;
    gameState.bestTime = gameState.stageIndex < PLAY_STAGE_COUNT ? gameState.save.bestTime[gameState.stageIndex] : 0.0f;
    shakeLeft = 0.0f;
    watched.valid = false;
}

// 화면을 바꾼다. 메뉴 커서는 첫 항목으로, 일시정지는 푼다.
static void SetMode(GameMode mode)
{
    gameState.mode = mode;
    gameState.menuCursor = 0;
    gameState.paused = false;
}

// 타이틀로 간다. 타이틀의 무리(원숭이와 아기 동물)는 스테이지 1의 출발점에 서 있고 카메라도 그 자리를 본다.
// 다른 스테이지나 훈련장, 기록 모드를 하다가 돌아오면 플레이어가 길 어딘가에 있어 무리가 화면 밖에 놓이므로,
// 스테이지 1의 장면을 다시 만든다(저장 내용과 고른 캐릭터는 그대로다).
static void EnterTitle(bool rebuildWorld = true)
{
    if (rebuildWorld) { ResetStage(0); }
    SetMode(GameMode::Title);
}

static void EnterStageSelect()
{
    SetMode(GameMode::StageSelect);
    // 커서는 가장 최근에 열린 스테이지 카드에 둔다.
    gameState.menuCursor = std::clamp(std::min(gameState.save.unlockedStages, STAGE_COUNT) - 1, 0, PLAY_STAGE_COUNT - 1);
}

// 스테이지를 새로 만들고 인트로(소개 카드 → 3·2·1)로 간다. introTime = COUNTDOWN_TIME이면 카운트다운만.
static void EnterIntro(int stageIndex, float introTime)
{
    ResetStage(stageIndex);
    SetMode(GameMode::Intro);
    gameState.introLeft = introTime;
}

static unsigned int NewRecordSeed()
{
    auto ticks = static_cast<unsigned long long>(std::chrono::steady_clock::now().time_since_epoch().count());
    return static_cast<unsigned int>(ticks ^ (ticks >> 32));
}

static void EnterRecord(unsigned int seed, float introTime = INTRO_TIME + COUNTDOWN_TIME)
{
    StartRecordRun(gameState, seed);
    BuildStageWorld(gameState);
    ClearParticles();
    ResetTurnBlend();
    SnapCamera(); // 첫 구간부터 다시: 꺾는 연출을 지우고 카메라를 바로 옮긴다.
    shakeLeft = 0.0f;
    watched.valid = false;
    SetMode(GameMode::Intro);
    gameState.introLeft = introTime;
}

static void StartPlaying()
{
    SetMode(GameMode::Playing);
    gameState.introLeft = 0.0f;
    watched = Watch(); // 첫 갱신 전 같은 이벤트 묶음에서 들어오는 점프·능력·피해도 비교한다.
    PlaySfx(Sfx::Start);
}

static void RestartStage()
{
    if (gameState.playMode == PlayMode::Record) { EnterRecord(NewRecordSeed(), COUNTDOWN_TIME); }
    else { EnterIntro(gameState.stageIndex, COUNTDOWN_TIME); }
}

// ── 소리 크기 ──
static float volumeBadgeLeft = 0.0f; // 화면 위쪽 스피커 판을 보여 줄 남은 시간(초).

static void ApplyVolume()
{
    gameState.save.volume = std::clamp(gameState.save.volume, 0, VOLUME_STEP_COUNT - 1);
    SetMasterVolume(VOLUME_LEVELS[gameState.save.volume]);
}

// 소리 크기 단계를 바꾼다: step +1 = 한 단계 작게, -1 = 한 단계 크게(양 끝에서 멈춘다). wrap이면 끔 다음에 크게로 돌아간다(일시정지 메뉴).
static void ChangeVolume(int step, bool wrap)
{
    int level = gameState.save.volume + step;
    level = wrap ? (level + VOLUME_STEP_COUNT) % VOLUME_STEP_COUNT : std::clamp(level, 0, VOLUME_STEP_COUNT - 1);
    volumeBadgeLeft = VOLUME_BADGE_TIME;
    if (level == gameState.save.volume) { return; }
    gameState.save.volume = level;
    ApplyVolume();
    PlaySfx(Sfx::MenuMove); // 바뀐 크기로 한 번 들려준다.
    if (saveEnabled) { WriteSaveFile(ExecutableFolder() / SAVE_FILE, gameState.save); }
}

static void TogglePause()
{
    ClearInputBuffer(gameState); // 멈추기 전에 눌러 둔 Space·클릭이 풀린 뒤에 실행되지 않게.
    gameState.paused = !gameState.paused;
    gameState.menuCursor = 0;
    PlaySfx(Sfx::Pause);
}

// 결과가 나온 순간 한 번: 구한 아기·최고 기록을 저장 상태에 반영(logic의 ApplyClearToSave) → 파일 저장.
static void FinishResult()
{
    gameState.newRecord = false;
    if (gameState.playMode == PlayMode::Record)
    {
        bool changed = ApplyRecordToSave(gameState); // 새 기록은 점수로, 가장 먼 거리는 따로.
        if (changed && saveEnabled) { WriteSaveFile(ExecutableFolder() / SAVE_FILE, gameState.save); }
        return;
    }
    if (!gameState.resultSuccess) { return; }
    ApplyClearToSave(gameState); // 구한 아기, 신기록 여부, 다음 스테이지 열기, 훈련장 완료 기록.
    if (saveEnabled) { WriteSaveFile(ExecutableFolder() / SAVE_FILE, gameState.save); }
}

// 메뉴 항목 하나를 실행한다(키보드 Enter·Space와 마우스 클릭이 같은 함수를 부른다).
static void ActivateMenuItem(const MenuItem &item)
{
    if (item.locked)
    {
        PlaySfx(Sfx::MenuLocked); // 잠긴 항목: 둔탁한 소리만 내고 들어가지 않는다.
        return;
    }
    PlaySfx(Sfx::MenuSelect);
    switch (item.action)
    {
    case MenuAction::Start:
        // 튜토리얼을 아직 안 했으면 훈련장부터, 했으면 스테이지 선택.
        if (StagePlayable(gameState, TUTORIAL_STAGE) && !gameState.save.tutorialDone) { EnterIntro(TUTORIAL_STAGE, INTRO_TIME + COUNTDOWN_TIME); }
        else { EnterStageSelect(); }
        break;
    case MenuAction::OpenSelect: EnterStageSelect(); break;
    case MenuAction::StartRecord: EnterRecord(NewRecordSeed()); break;
    case MenuAction::SameRoute: EnterRecord(gameState.runSeed, COUNTDOWN_TIME); break;
    case MenuAction::SelectCharacter:
        gameState.character = item.character;
        gameState.save.character = item.character;
        if (saveEnabled) { WriteSaveFile(ExecutableFolder() / SAVE_FILE, gameState.save); }
        break;
    case MenuAction::Quit: glfwSetWindowShouldClose(gameWindow, GLFW_TRUE); break;
    case MenuAction::PlayStage: EnterIntro(item.stage, INTRO_TIME + COUNTDOWN_TIME); break;
    case MenuAction::Back: EnterTitle(); break;
    case MenuAction::Resume: gameState.paused = false; break;
    case MenuAction::Volume: ChangeVolume(1, true); break; // 크게 → 보통 → 작게 → 끔 → 크게.
    case MenuAction::Restart: RestartStage(); break;
    case MenuAction::SkipTutorial:
        // 훈련장 일시정지 메뉴: 튜토리얼을 마친 것으로 기록하고 스테이지 선택으로 간다(검증 실행 중에는 파일에 쓰지 않는다).
        gameState.save.tutorialDone = true;
        if (saveEnabled) { WriteSaveFile(ExecutableFolder() / SAVE_FILE, gameState.save); }
        EnterStageSelect();
        break;
    default: break;
    }
}

void StartShowcase(int view, int floorTexture)
{
    showcaseView = std::max(view, 0);
    BuildShowcase(gameState, floorTexture);
}

// 검증 화면에 쓰는 예시 클리어 시간(초).
static float PreviewTime(int stageIndex)
{
    return 70.0f + 12.0f * static_cast<float>(stageIndex);
}

// 검증 화면에서 이번 판에 아기 count마리를 구한 것으로 둔다(앞 갈림길부터).
static void PreviewRescues(int count)
{
    for (int i = 0; i < gameState.babyCount; ++i)
    {
        Baby &baby = gameState.babies[i];
        baby.rescued = i < count;
        baby.missed = i >= count;
        baby.rescueTime = baby.rescued ? 1.0f : -1.0f;
    }
    gameState.rescueCount = std::min(count, gameState.babyCount);
}

// 검증용(--screen): 그 화면을 바로 띄운다. 결과 화면은 성공(result)·실패(fail)를 고른다.
static void SetPreviewProgress(bool rabbitUnlocked)
{
    gameState.save.tutorialDone = true;
    gameState.save.unlockedStages = PLAY_STAGE_COUNT;
    for (int i = 0; i < PLAY_STAGE_COUNT; ++i)
    {
        gameState.save.bestTime[i] = PreviewTime(i);
        gameState.save.rescued[i] = (1 << BABIES_PER_STAGE) - 1;
    }
    if (!rabbitUnlocked) // 마지막 스테이지는 아직 깨지 않았다(아기 6마리).
    {
        gameState.save.bestTime[PLAY_STAGE_COUNT - 1] = 0.0f;
        gameState.save.rescued[PLAY_STAGE_COUNT - 1] = 0;
    }
    gameState.save.rabbitUnlocked = rabbitUnlocked;
}

static void ShowRecordPreview(const std::string &screen, unsigned int seed)
{
    SetPreviewProgress(true);
    EnterRecord(seed);
    if (screen == "record-intro") { return; }
    StartPlaying();
    int index = static_cast<int>(gameState.character);
    gameState.save.recordDistance[index] = 836.0f;
    gameState.save.recordScore[index] = 950; // 순위는 점수로 매긴다.
    if (screen == "record-trick") // 기록 모드 묘기 중(끝나면 다시 시작해 점수 "+25"가 계속 떠오른다).
    {
        gameState.hazards.clear();
        gameState.hintsShown = ~0u;
        previewTrick = Trick::Dance;
        StartTrick(gameState, previewTrick);
        return;
    }
    if (screen == "record-lap")
    {
        // 출구 바로 앞부터 실제 바퀴 전환 경로를 실행한다.
        gameState.legIndex = gameState.legCount - 1;
        gameState.player.checkpoint = static_cast<int>(gameState.obstacles.size());
        Animal *mount = FindAnimal(gameState, gameState.player.mountedAnimalId);
        mount->position.z = gameState.stageLength - 0.008f;
        gameState.player.position = RiderPosition(*mount);
        return;
    }
    if (screen == "record-result" || screen == "record-result-best")
    {
        // 예시: record-result는 745m·아기 3·묘기 35점 = 870점(최고 950점 아래), -best는 912m·아기 4·묘기 60점 = 1092점(새 기록).
        bool best = screen == "record-result-best";
        gameState.lap = 2;
        gameState.distance = best ? 912.0f : 745.0f;
        gameState.rescueCount = best ? 4 : 3;
        gameState.trickScore = best ? 60 : 35;
        gameState.trickCount = best ? 4 : 2;
        gameState.player.hp = 0;
        gameState.player.hurtCause = HurtCause::Fork;
        SetMode(GameMode::Result);
        FinishResult();
    }
}

// 검증 화면: 갈림길 1~leg를 모두 험한 쪽으로 지나 구간 leg에 들어선 플레이 상태로 만든다(장애물은 그 구간 것까지 지난 것으로).
static void EnterPreviewHardLeg(int leg)
{
    for (int k = 1; k <= leg && k < gameState.legCount; ++k)
    {
        Animal *mount = FindAnimal(gameState, gameState.player.mountedAnimalId);
        if (!mount) { return; }
        mount->position.z = gameState.legs[k - 1].zEnd - 0.01f; // 갈림길 바로 앞에서 험한 쪽으로 들어간다.
        EnterNextLeg(gameState, gameState.hardTurn[k]);
    }
    const TrackLeg &track = gameState.legs[gameState.legIndex];
    for (Obstacle &obstacle : gameState.obstacles)
    {
        if (obstacle.position.z >= track.zEnd) { break; }
        obstacle.consumed = obstacle.type == ObstacleType::Rock || obstacle.type == ObstacleType::FireWall;
        gameState.player.checkpoint = static_cast<int>(&obstacle - gameState.obstacles.data()) + 1;
    }
    gameState.hintsShown = ~0u; // 첫 만남 안내 종이가 가리지 않게.
}

// 탄 동물을 (x, z)로 옮기고 장면·카메라를 다시 맞춘다.
static void MovePreviewMount(float x, float z)
{
    Animal *mount = FindAnimal(gameState, gameState.player.mountedAnimalId);
    if (!mount) { return; }
    mount->position = {x, 0.0f, z};
    gameState.player.position = RiderPosition(*mount);
    BuildStageWorld(gameState);
    ResetTurnBlend();
    SnapCamera();
    watched.valid = false;
}

// 검증 화면(aim-*): 매 프레임 마우스를 고른 자리로 옮긴다. 사거리 안(1)·밖(2)의 탑승하지 않은 동물 중 가장 가까운 것의 등 가운데,
// 또는 빈 하늘(3). 동물이 움직여도 조준 원이 그 동물을 따라간다.
static void UpdatePreviewAim()
{
    if (previewAim == 3)
    {
        gameState.mouseX = gameState.framebufferWidth * 0.5f;
        gameState.mouseY = gameState.framebufferHeight * 0.12f;
        return;
    }
    const Animal *best = nullptr;
    float bestDistance = 1e9f;
    for (const Animal &animal : gameState.animals)
    {
        if (animal.id == gameState.player.mountedAnimalId) { continue; }
        float distance = glm::distance(animal.position, gameState.player.position);
        if ((previewAim == 1) != (distance <= JumpRange(gameState))) { continue; }
        glm::vec2 point;
        if (distance < bestDistance && AnimalScreenPoint(gameState, animal, point)) { best = &animal; bestDistance = distance; }
    }
    glm::vec2 point;
    if (best && AnimalScreenPoint(gameState, *best, point))
    {
        gameState.mouseX = point.x + AimRadiusPixels(gameState) * 0.3f; // 조금 비껴 두어 레이가 빗나가도 원 안이면 잡히는지 보인다.
        gameState.mouseY = point.y;
    }
}

// 4차 확장 확인용 플레이 장면(모델·화면 작업자가 찍는다):
//   rescue: 첫 험한 구간의 아기를 막 구한 순간. oncoming: 마주 오는 동물이 막 달려오기 시작한 순간(아기 쪽 줄이라 부딪히지 않음).
//   trick-tumble, trick-dance: 그 묘기를 하는 중(끝나면 다시 시작한다. 길의 통나무는 치운다. 7초쯤 뒤 첫 균열에 닿는다).
static void ShowV4PlayPreview(const std::string &screen)
{
    if (screen == "rescue" && gameState.babyCount > 0)
    {
        EnterPreviewHardLeg(gameState.babies[0].leg);
        Baby &baby = gameState.babies[0];
        float side = baby.position.x > 0.0f ? 1.0f : -1.0f;
        gameState.time = 40.0f;
        MovePreviewMount(baby.position.x - side * 1.0f, baby.position.z + 0.4f);
        baby.rescued = true;
        baby.rescueTime = gameState.time - 0.3f;
        gameState.rescueCount = 1;
    }
    if (screen == "oncoming")
    {
        for (int leg = 1; leg < gameState.legCount; ++leg)
        {
            if (StageLegForTurn(CurrentStage(gameState), leg, gameState.hardTurn[leg]).oncomers.empty()) { continue; }
            EnterPreviewHardLeg(leg);
            const Oncomer &oncomer = gameState.oncomers.front();
            MovePreviewMount(oncomer.position.x > 0.0f ? -1.4f : 1.4f, oncomer.startZ - ONCOMER_TRIGGER + 0.5f);
            break;
        }
    }
    if (screen == "fork-next" || screen == "fork-next-saved")
    {
        // 첫 갈림길 12m 앞(그 구간의 장애물은 모두 지남): 오른쪽 위 예고 판이 갈림길 두 줄로 바뀐다. -saved는 그 아기를 저장에 구해 둔 상태.
        if (screen == "fork-next-saved") { SetPreviewProgress(true); }
        EnterPreviewHardLeg(0);
        MovePreviewMount(0.0f, gameState.legs[0].zEnd - 12.0f);
    }
    // 갈림길 앞 카메라 확인(V7): 첫 갈림길 35·30·20·10m 앞(fork-approach-35 …). 그 구간의 장애물은 모두 지난 것으로 둔다.
    for (int ahead : {35, 30, 20, 10})
    {
        if (screen != "fork-approach-" + std::to_string(ahead)) { continue; }
        EnterPreviewHardLeg(0);
        MovePreviewMount(0.0f, gameState.legs[0].zEnd - static_cast<float>(ahead));
    }
    if (screen == "aim-near") { previewAim = 1; }
    if (screen == "aim-far") { previewAim = 2; }
    if (screen == "aim-none") { previewAim = 3; }
    if (screen == "trick-tumble" || screen == "trick-dance")
    {
        gameState.hazards.clear();
        gameState.hintsShown = ~0u;
        previewTrick = screen == "trick-tumble" ? Trick::Tumble : Trick::Dance;
        StartTrick(gameState, previewTrick);
    }
}

static void ShowTestScreen(const std::string &screen, int stageIndex, unsigned int seed)
{
    // 타이틀의 아홉 친구(V6): 저장 파일은 건드리지 않고 메모리의 값만 바꾼다. title = title-none(0마리).
    if (screen == "title" || screen == "title-none") { gameState.save = SaveData{}; return; }
    if (screen == "title-return") // 훈련장을 하다가 타이틀로 돌아온 경우(무리가 화면에 그대로 보여야 한다).
    {
        gameState.save = SaveData{};
        ResetStage(TUTORIAL_STAGE);
        gameState.player.position.z += 30.0f; // 길을 얼마간 달린 뒤.
        EnterTitle();
        return;
    }
    if (screen == "title-some") // 스테이지 1의 셋 + 스테이지 2의 하나.
    {
        gameState.save = SaveData{};
        gameState.save.rescued[0] = (1 << BABIES_PER_STAGE) - 1;
        gameState.save.rescued[1] = 1;
        return;
    }
    if (screen == "title-all") { SetPreviewProgress(true); return; } // 아홉 마리, 토끼도 나온다.
    if (screen == "title-record-locked") { gameState.save = SaveData{}; return; }
    if (screen == "title-record-open") { SetPreviewProgress(true); return; }
    if (screen.rfind("record-", 0) == 0) { ShowRecordPreview(screen, seed); return; }
    if (screen == "select" || screen == "select-rabbit-locked" || screen == "select-rabbit-open")
    {
        if (screen != "select") { SetPreviewProgress(screen == "select-rabbit-open"); }
        EnterStageSelect();
        if (screen != "select")
        {
            Menu menu = CurrentMenu(gameState);
            for (int i = 0; i < menu.count; ++i)
            {
                if (menu.items[i].action == MenuAction::SelectCharacter && menu.items[i].character == Character::Rabbit)
                {
                    gameState.menuCursor = i;
                }
            }
        }
        return;
    }
    if (screen == "intro" || screen == "countdown")
    {
        EnterIntro(stageIndex, screen == "intro" ? INTRO_TIME + COUNTDOWN_TIME : COUNTDOWN_TIME);
        return;
    }
    bool rabbitDemo = screen == "rabbit-ride" || screen == "rabbit-jump";
    if (rabbitDemo) { gameState.character = Character::Rabbit; }
    int previewStage = screen.rfind("tutorial", 0) == 0 ? TUTORIAL_STAGE : stageIndex;
    if (screen == "result-rabbit-unlock")
    {
        SetPreviewProgress(false);
        previewStage = PLAY_STAGE_COUNT - 1;
    }
    EnterIntro(previewStage, 0.0f); // 나머지는 플레이 화면에서 시작한다.
    StartPlaying();
    if (screen == "rabbit-jump" && gameState.animals.size() > 1)
    {
        StartJump(gameState, gameState.animals[1].id);
    }
    if (screen == "pause") { gameState.paused = true; }
    if (screen == "pause-volume") // 일시정지 메뉴의 소리 판(보통 = 두 칸)과 위쪽 스피커 판을 함께.
    {
        gameState.paused = true;
        gameState.save.volume = 1;
        volumeBadgeLeft = 1.0e9f;
    }
    if (screen == "pause-volume-demo") // 영상용(V8): 일시정지 메뉴에서 "소리"를 1.3초마다 눌러 크게 → 보통 → 작게 → 끔 → 크게.
    {
        gameState.paused = true;
        gameState.save.volume = 0;
        volumeDemo = true;
    }
    if (screen == "volume") // 플레이 화면 위쪽 스피커 판(작게 = 한 칸)이 계속 떠 있게.
    {
        gameState.save.volume = 2;
        volumeBadgeLeft = 1.0e9f;
    }
    ShowV4PlayPreview(screen);
    // 훈련장 단계 강조 확인용: 그 단계로 바로 옮기고 패널을 닫는다(tutorial-dodge, -mount, -leap, -charge).
    const char *steps[]{"tutorial-dodge", "tutorial-mount", "tutorial-leap", "tutorial-charge"};
    const TutorialStep stepValues[]{TutorialStep::Dodge, TutorialStep::Mount, TutorialStep::Leap, TutorialStep::Charge};
    for (int i = 0; i < 4; ++i)
    {
        if (screen != steps[i]) { continue; }
        gameState.tutorial.step = stepValues[i];
        CloseTutorialPanel(gameState);
    }
    // 토끼 안내 종이 확인용: 훈련장 그 단계의 종이를 연 채로(tutorial-panel-steer … -done), 첫 만남 종이(hint-fire, hint-river, hint-fork).
    const char *panels[]{"tutorial-panel-steer", "tutorial-panel-dodge", "tutorial-panel-mount", "tutorial-panel-leap", "tutorial-panel-charge",
                         "tutorial-panel-done"};
    for (int i = 0; i < 6; ++i)
    {
        if (screen != panels[i]) { continue; }
        gameState.tutorial.step = static_cast<TutorialStep>(i + 1); // Steer = 1 … Done = 6
        gameState.tutorial.panelOpen = true;
    }
    if (screen == "hint-fire" || screen == "hint-river")
    {
        gameState.tutorial.hint = static_cast<int>(screen == "hint-fire" ? ObstacleType::FireWall : ObstacleType::River);
        gameState.tutorial.panelOpen = true;
    }
    // 갈림길·아기 구조·마주 오는 애·묘기 안내 종이(hint-fork, hint-rescue, hint-oncoming, hint-trick).
    const char *hintScreens[]{"hint-fork", "hint-rescue", "hint-oncoming", "hint-trick"};
    for (int i = 0; i < 4; ++i)
    {
        if (screen != hintScreens[i]) { continue; }
        gameState.tutorial.hint = FORK_HINT + i;
        gameState.tutorial.panelOpen = true;
    }
    // 실패 화면의 피해 원인(토끼의 한마디 확인용): fail-jump, -crack, -rock, -log, -fire, -water, -fork. 그냥 fail은 착지 실패.
    const char *causes[]{"fail-jump", "fail-crack", "fail-rock", "fail-log", "fail-fire", "fail-water", "fail-fork", "fail-oncoming"};
    const HurtCause causeValues[]{HurtCause::MissedJump, HurtCause::Crack, HurtCause::Rock, HurtCause::Log, HurtCause::Fire, HurtCause::Water,
                                   HurtCause::Fork, HurtCause::Oncoming};
    bool fail = screen == "fail";
    for (int i = 0; i < 8; ++i)
    {
        if (screen == causes[i])
        {
            fail = true;
            gameState.player.hurtCause = causeValues[i];
        }
    }
    if (screen == "fail") { gameState.player.hurtCause = HurtCause::MissedJump; }
    if (screen == "result" || screen == "result-full" || screen == "result-rescued-2" || screen == "result-rabbit-unlock" || fail)
    {
        // 예시 값: result는 체력 1·아기 1마리, result-rescued-2는 3마리 중 2마리, result-full은 체력 3·아기 3마리, 실패는 체력 0.
        gameState.mode = GameMode::Result;
        gameState.resultSuccess = !fail;
        bool full = screen == "result-full" || screen == "result-rabbit-unlock";
        gameState.player.hp = fail ? 0 : (full ? StartHp(gameState) : 1);
        gameState.time = PreviewTime(gameState.stageIndex);
        PreviewRescues(full ? BABIES_PER_STAGE : (screen == "result-rescued-2" ? 2 : (fail ? 0 : 1)));
        FinishResult();
    }
}

static void UpdateMousePosition(GLFWwindow *window, double x, double y)
{
    // GLFW 커서 좌표는 창 좌표다. DPI가 다르면 프레임버퍼 크기와 창 크기의 비율로 옮긴다.
    int windowWidth = 1, windowHeight = 1;
    glfwGetWindowSize(window, &windowWidth, &windowHeight);
    gameState.mouseX = static_cast<float>(x * gameState.framebufferWidth / std::max(windowWidth, 1));
    gameState.mouseY = static_cast<float>(y * gameState.framebufferHeight / std::max(windowHeight, 1));
}

static void RefreshMousePosition(GLFWwindow *window)
{
    double x = 0.0, y = 0.0;
    glfwGetCursorPos(window, &x, &y);
    UpdateMousePosition(window, x, y);
}

void InitGame(GLFWwindow *window, const LaunchOptions &options)
{
    gameWindow = window;
    autoPlay = options.autoPlay;
    traceRun = options.verification;
    saveEnabled = !options.verification && !autoPlay && options.screen.empty() && !options.record && !options.character;
    autoStage = options.stage >= 0 ? options.stage : 0;
    SetAutoPlayPath(options.path.c_str()); // 봇이 갈림길에서 고를 방향(비어 있으면 탄 동물에 맞는 쪽).
    SetAutoPlayTricks(options.tricks);
    captureRun = options.capture;
    SetSoundOffline(captureRun); // 영상 캡처는 장치를 열지 않고 프레임마다 섞어 WAV로 쓴다(main.cpp).
    SetSoundMuted(!captureRun && (autoPlay || !options.screen.empty())); // 자동 플레이와 화면 지정(찍기용) 실행은 소리를 끈다(캡처는 켠다).
    glfwGetFramebufferSize(window, &gameState.framebufferWidth, &gameState.framebufferHeight);
    if (captureRun) // 실제 마우스 대신 화면 가운데 조금 위에서 시작한다.
    {
        gameState.mouseX = gameState.framebufferWidth * 0.5f;
        gameState.mouseY = gameState.framebufferHeight * 0.42f;
    }
    else { RefreshMousePosition(window); }
    if (saveEnabled) { ReadSaveFile(ExecutableFolder() / SAVE_FILE, gameState.save); } // 없거나 깨졌으면 처음 상태.
    ApplyVolume(); // 저장해 둔 소리 크기 단계(없으면 크게).
    gameState.character = options.character.value_or(gameState.save.character);
    if (!options.character && gameState.character == Character::Rabbit && !gameState.save.rabbitUnlocked)
    {
        gameState.character = Character::Monkey;
    }

    ResetStage(autoStage); // 타이틀 뒤에 보일 장면을 미리 구성.
    EnterTitle(false);     // 방금 만든 장면을 그대로 쓴다(검증용 --stage로 고른 장면 포함).
    if (!options.screen.empty()) { ShowTestScreen(options.screen, autoStage, options.recordSeed.value_or(7u)); }
    else if (options.record)
    {
        if (autoPlay) { SetPreviewProgress(true); } // 봇은 이야기 진행을 마친 조건에서 모든 배치를 검증한다.
        EnterRecord(options.recordSeed ? *options.recordSeed : NewRecordSeed());
    }
    else if (options.stage >= 0) { EnterIntro(options.stage, INTRO_TIME + COUNTDOWN_TIME); } // --stage: 그 스테이지로 바로.
    lastMode = gameState.mode;
}

// ── 입력 ──
// 메뉴가 떠 있으면 방향키·W/S(가로 메뉴는 A/D도)로 커서를 옮기고 Enter·Space로 고른다. 처리했으면 true.
static bool HandleMenuKey(int key)
{
    Menu menu = CurrentMenu(gameState);
    if (menu.count == 0) { return false; }
    int step = 0;
    if (key == GLFW_KEY_UP || key == GLFW_KEY_W || key == GLFW_KEY_LEFT || key == GLFW_KEY_A) { step = -1; }
    if (key == GLFW_KEY_DOWN || key == GLFW_KEY_S || key == GLFW_KEY_RIGHT || key == GLFW_KEY_D) { step = 1; }
    if (step != 0)
    {
        gameState.menuCursor = (std::clamp(gameState.menuCursor, 0, menu.count - 1) + step + menu.count) % menu.count;
        PlaySfx(Sfx::MenuMove);
        return true;
    }
    if (key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER || key == GLFW_KEY_SPACE)
    {
        gameState.menuCursor = std::clamp(gameState.menuCursor, 0, menu.count - 1);
        ActivateMenuItem(menu.items[gameState.menuCursor]);
        return true;
    }
    return false;
}

static bool IsConfirmKey(int key)
{
    return key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER || key == GLFW_KEY_SPACE;
}

void KeyCallback(GLFWwindow *window, int key, int, int action, int)
{
    if (action != GLFW_PRESS || captureRun) { return; } // 영상 캡처 중에는 실제 키보드를 받지 않는다.
    // 소리 크기는 어느 화면에서나: - 키(숫자판 -) 한 단계 작게, = 키(숫자판 +) 한 단계 크게.
    if (key == GLFW_KEY_MINUS || key == GLFW_KEY_KP_SUBTRACT)
    {
        ChangeVolume(1, false);
        return;
    }
    if (key == GLFW_KEY_EQUAL || key == GLFW_KEY_KP_ADD)
    {
        ChangeVolume(-1, false);
        return;
    }
    if (HandleMenuKey(key)) { return; }
    switch (gameState.mode)
    {
    case GameMode::Title:
        if (key == GLFW_KEY_ESCAPE || key == GLFW_KEY_Q) { glfwSetWindowShouldClose(window, GLFW_TRUE); }
        break;
    case GameMode::StageSelect:
        if (key == GLFW_KEY_ESCAPE) { EnterTitle(); }
        if (key == GLFW_KEY_Q) { glfwSetWindowShouldClose(window, GLFW_TRUE); }
        break;
    case GameMode::Intro:
        if (IsConfirmKey(key)) { StartPlaying(); } // 건너뛰기.
        if (key == GLFW_KEY_ESCAPE) { EnterStageSelect(); }
        break;
    case GameMode::Playing:
        if (key == GLFW_KEY_P || key == GLFW_KEY_ESCAPE)
        {
            TogglePause(); // Esc는 종료가 아니라 일시정지 메뉴.
            break;
        }
        if (key == GLFW_KEY_M) { minimapOn = !minimapOn; }
        if (gameState.paused) { break; } // 멈춘 동안에는 메뉴 조작(HandleMenuKey)만 받는다.
        if (gameState.tutorial.panelOpen)
        {
            if (IsConfirmKey(key))
            {
                CloseTutorialPanel(gameState);
                PlaySfx(Sfx::MenuSelect);
            }
            break;
        }
        if (key == GLFW_KEY_R) { RestartStage(); }
        if (key == GLFW_KEY_SPACE) { UseAbility(gameState); }
        if (key == GLFW_KEY_Q) { StartTrick(gameState, Trick::Tumble); } // 묘기: Q 덤블링, E 춤(플레이 중에만. 타이틀·결과의 Q는 종료).
        if (key == GLFW_KEY_E) { StartTrick(gameState, Trick::Dance); }
        if (key == GLFW_KEY_K) { ApplyHurt(gameState, HurtCause::MissedJump); } // 디버그: 피해·복귀·실패 전환 확인.
        break;
    case GameMode::Result:
        if (key == GLFW_KEY_R) { RestartStage(); }
        if (key == GLFW_KEY_ESCAPE) { EnterStageSelect(); }
        if (key == GLFW_KEY_Q) { glfwSetWindowShouldClose(window, GLFW_TRUE); }
        break;
    }
}

void MouseButtonCallback(GLFWwindow *window, int button, int action, int)
{
    if (button != GLFW_MOUSE_BUTTON_LEFT || action != GLFW_PRESS || captureRun) { return; } // 영상 캡처 중에는 실제 마우스를 받지 않는다.
    RefreshMousePosition(window);
    // 메뉴 화면: 클릭한 항목을 고르고 실행한다(그리기와 같은 사각형으로 판정).
    Menu menu = CurrentMenu(gameState);
    if (menu.count > 0)
    {
        int hit = HitMenuItem(gameState, menu, gameState.mouseX, gameState.mouseY);
        if (hit >= 0)
        {
            gameState.menuCursor = hit;
            ActivateMenuItem(menu.items[hit]);
        }
        return;
    }
    if (gameState.mode == GameMode::Intro)
    {
        StartPlaying(); // 건너뛰기.
        return;
    }
    if (gameState.mode == GameMode::Playing)
    {
        if (gameState.tutorial.panelOpen)
        {
            CloseTutorialPanel(gameState);
            PlaySfx(Sfx::MenuSelect);
            return;
        }
        // 클릭은 사거리와 무관하게 가리킨 동물을 고른다. 너무 멀면 StartJump가 "너무 멀다" 알림을 띄우고 거절한다.
        // 조준 원 안의 동물도 고른다(레이가 상자를 살짝 빗나간 클릭). 강조와 같은 함수다.
        StartJump(gameState, PickAnimalAt(gameState, gameState.mouseX, gameState.mouseY, false)); // 가리킨 동물이 없으면 아무 일도 없다.
    }
}

void CursorPosCallback(GLFWwindow *window, double x, double y)
{
    if (captureRun) { return; }
    UpdateMousePosition(window, x, y);

    // 메뉴 항목을 가리키면 그 항목으로 커서를 옮긴다(키보드 커서와 같은 강조를 쓴다).
    Menu menu = CurrentMenu(gameState);
    int hit = HitMenuItem(gameState, menu, gameState.mouseX, gameState.mouseY);
    if (hit >= 0 && hit != gameState.menuCursor)
    {
        gameState.menuCursor = hit;
        PlaySfx(Sfx::MenuMove);
    }
}

void FramebufferSizeCallback(GLFWwindow *window, int width, int height)
{
    glViewport(0, 0, width, height);
    gameState.framebufferWidth = std::max(width, 1);
    gameState.framebufferHeight = std::max(height, 1);
    if (!captureRun) { RefreshMousePosition(window); }
}

void InputProcess(GLFWwindow *window, float)
{
    if (captureRun) { return; } // 영상 캡처: 조향은 자동 플레이만 한다.
    float steer = 0.0f;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS) { steer -= 1.0f; }
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) { steer += 1.0f; }
    gameState.player.steerInput = steer;
}

// ── 갱신 ──
// 탑승 동물의 능력 시작 소리: 가젤 도약, 들소 돌진, 코끼리 물 뿌리기, 하마 가속(hippo_rush. 파일이 없으면 돌진 소리).
static Sfx AbilitySound(AnimalType type)
{
    switch (type)
    {
    case AnimalType::Gazelle: return Sfx::Leap;
    case AnimalType::Bison: return Sfx::Charge;
    case AnimalType::Elephant: return Sfx::Spray;
    case AnimalType::Hippo: return Sfx::HippoRush;
    }
    return Sfx::Count;
}

// 발굽과 아기 울음(UpdatePlaying이 부른다).
//  발굽: 탄 동물의 다리 위상이 반 바퀴(π)를 지날 때마다 한 번. 땅에 있을 때만(도약·물속·피해 연출·기다림 중에는 없다).
//  아기 울음: 아직 구하지 않은 아기가 지금 길(같은 구간, 같은 쪽)에서 12m 안에 있으면 1.4~2.4초마다 한 번.
static float cryCooldown = 0.0f;

static void UpdateCreatureSounds(const WatchState &before, const WatchState &now, bool steady, float dt)
{
    const Animal *mount = FindAnimal(gameState, gameState.player.mountedAnimalId);
    if (mount && steady && now.hoofMount == before.hoofMount && !mount->waiting && mount->yOffset <= 0.001f && !now.inRiver)
    {
        const float PI_F = 3.14159265f;
        if (std::floor(now.hoofPhase / PI_F) != std::floor(before.hoofPhase / PI_F)) { PlayHoof(static_cast<int>(mount->type)); }
    }
    cryCooldown = std::max(0.0f, cryCooldown - dt);
    if (cryCooldown > 0.0f) { return; }
    const glm::vec3 &player = gameState.player.position;
    for (int i = 0; i < gameState.babyCount; ++i)
    {
        const Baby &baby = gameState.babies[i];
        if (baby.rescued || baby.missed || baby.leg != gameState.legIndex || gameState.legs[gameState.legIndex].turn != baby.turn) { continue; }
        float dx = baby.position.x - player.x, dz = baby.position.z - player.z;
        if (dx * dx + dz * dz > 12.0f * 12.0f) { continue; }
        float r = 0.5f + 0.5f * std::sin(elapsed * 12.9898f + static_cast<float>(i) * 4.1f); // 0~1, 울음마다 조금 다르게.
        PlayBabyVoice(static_cast<int>(baby.kind), false, 1.0f, 0.95f + 0.15f * r); // 그 종류의 울음(없으면 공통 울음).
        cryCooldown = 1.4f + 1.0f * r;
        return;
    }
}

// 영상 캡처(V8): 자막 시각을 맞추도록 사건이 난 시각(실행 뒤 초)을 출력한다. 출력만 하고 상태는 바꾸지 않는다.
static void TraceCaptureEvents(const WatchState &before, const WatchState &now)
{
    static bool panelWasOpen = false;
    auto event = [](const std::string &name) { std::cout << "event " << name << " at " << elapsed << "s" << std::endl; };
    const PlayerState &p = now.player, &b = before.player;
    if (p.isJumping && !b.isJumping) { event("jump"); }
    if (p.mountedAnimalId >= 0 && b.mountedAnimalId < 0 && b.isJumping) { event("land"); }
    if (const Animal *mount = FindAnimal(gameState, p.mountedAnimalId); mount && p.abilityActive && !b.abilityActive)
    {
        event("ability-" + std::to_string(static_cast<int>(mount->type)));
    }
    if (now.rescues > before.rescues) { event("rescue"); }
    if (now.oncomersAwake > before.oncomersAwake) { event("oncomer"); }
    if (p.respawnTimer > 0.0f && b.respawnTimer <= 0.0f) { event("hurt"); }
    if (p.respawnTimer <= 0.0f && b.respawnTimer > 0.0f) { event("respawn"); }
    if (p.trick != Trick::None && b.trick == Trick::None) { event("trick"); }
    if (now.brokenRocks > before.brokenRocks) { event("rock-break"); }
    if (now.brokenLogs > before.brokenLogs) { event("log-break"); }
    if (now.outFires > before.outFires) { event("fire-out"); }
    if (now.inRiver != before.inRiver) { event(now.inRiver ? "river-in" : "river-out"); }
    if (gameState.tutorial.panelOpen != panelWasOpen) { event(gameState.tutorial.panelOpen ? "panel-open" : "panel-close"); }
    panelWasOpen = gameState.tutorial.panelOpen;
}

static void StartShake(float time, float power)
{
    shakeLeft = time;
    shakePower = power;
}

static void UpdatePlaying(float dt)
{
    // 규칙을 한 단계 진행하고, 지난 갱신 이후 바뀐 것(점프·착지·능력·파괴·불 끄기·강·피해·결과)에 효과와 소리를 붙인다.
    if (!watched.valid) { watched = Watch(); }
    const WatchState before = watched;

    StepSimulation(gameState, dt);
    if (previewTrick != Trick::None && gameState.player.trick == Trick::None) { StartTrick(gameState, previewTrick); }

    const WatchState now = Watch();
    watched = now;
    if (captureRun) { TraceCaptureEvents(before, now); }
    // 갈림길을 지나 구간이 바뀐 순간: 규칙이 고른 길의 장애물로 바꿔 놓았으므로 바닥의 빈 자리(균열·강)와 구조물·불 위치를
    // 다시 만든다(효과 조각은 지우지 않는다).
    if (now.legIndex != before.legIndex && now.lap == before.lap) // 바퀴가 넘어간 순간은 아래에서 따로 다시 만든다.
    {
        BuildStageWorld(gameState);
        // 검증 실행(자동 플레이)에서는 갈림길을 지난 시각을 알려 화면 찍을 때를 맞추게 한다.
        if (autoPlay) { std::cout << "fork " << gameState.legIndex << " turn " << gameState.legs[gameState.legIndex].turn << " at " << elapsed << "s" << std::endl; }
    }
    const PlayerState &player = gameState.player;
    const Animal *mount = FindAnimal(gameState, player.mountedAnimalId);
    bool steady = player.respawnTimer <= 0.0f && before.player.respawnTimer <= 0.0f; // 피해·복귀 순간이 아니다.
    // 소리는 섞개가 겹쳐 내므로 사건마다 바로 낸다(예전 한 채널 때처럼 하나만 고르지 않는다).
    bool record = gameState.playMode == PlayMode::Record;
    int character = static_cast<int>(gameState.character);
    int bestScore = gameState.save.recordScore[character]; // 기록 모드의 순위는 점수로 매긴다.
    bool ranked = record && bestScore > 0 && before.score <= bestScore && now.score > bestScore;
    if (now.leg > before.leg && now.lap == before.lap) { PlaySfx(Sfx::Fork); } // 갈림길에서 길을 고른 순간.
    // 기록 모드: 묘기를 해내거나 아기를 구해 점수가 오른 순간 점수 판 옆에 "+25"를 띄운다(거리로 1점씩 오르는 것은 띄우지 않는다).
    if (record && now.lap == before.lap)
    {
        if (now.trickScore > before.trickScore) { AddScorePopup(now.trickScore - before.trickScore, gameState.time); }
        if (now.rescues > before.rescues) { AddScorePopup((now.rescues - before.rescues) * BABY_SCORE, gameState.time); }
    }

    if (player.isJumping && !before.player.isJumping) { PlaySfx(Sfx::Jump); }
    if (mount) { SetParticleLeg(LegOf(gameState, mount->position.z)); } // 아래 흙먼지 조각은 탄 동물의 구간에서 생긴다.
    if (mount && before.player.mountedAnimalId < 0 && before.player.isJumping)
    {
        BurstDust(mount->position, 10, 0.8f); // 점프 착지.
        PlaySfx(Sfx::Land);
    }
    if (player.abilityActive && !before.player.abilityActive && mount) { PlaySfx(AbilitySound(mount->type)); }
    if (mount && before.player.abilityActive && !player.abilityActive && mount->type == AnimalType::Gazelle)
    {
        BurstDust(mount->position, 12, 1.0f); // 가젤 도약 착지: 균열을 넘은 순간을 알리는 소리.
        PlaySfx(Sfx::LeapLand);
    }
    // 장애물을 지난 순간(체크포인트가 늘었다): 강을 다 건넜으면 건넌 소리(성공 알림 문구 대신).
    if (now.player.checkpoint > before.player.checkpoint && steady)
    {
        size_t passed = static_cast<size_t>(now.player.checkpoint - 1);
        if (passed < gameState.obstacles.size() && gameState.obstacles[passed].type == ObstacleType::River) { PlaySfx(Sfx::RiverCross); }
    }
    if (player.trick != Trick::None && before.player.trick == Trick::None) { PlaySfx(Sfx::TrickStart); }
    if (now.trickCount > before.trickCount)
    {
        PlaySfx(Sfx::TrickDone);
        if (record) { PlaySfx(Sfx::Score); }
    }
    if (now.rescues > before.rescues)
    {
        PlaySfx(Sfx::Rescue);
        // 방금 구한 아기(구한 시각이 가장 늦은 아기)의 기쁜 소리를 함께(파일이 없으면 rescue만).
        const Baby *saved = nullptr;
        for (int i = 0; i < gameState.babyCount; ++i)
        {
            const Baby &baby = gameState.babies[i];
            if (baby.rescued && (!saved || baby.rescueTime > saved->rescueTime)) { saved = &baby; }
        }
        if (saved) { PlayBabyVoice(static_cast<int>(saved->kind), true); }
        if (record) { PlaySfx(Sfx::Score, 0.8f, 1.1f); }
    }
    if (now.oncomersAwake > before.oncomersAwake) { PlaySfx(Sfx::Oncoming); }
    UpdateCreatureSounds(before, now, steady, dt);
    if (now.brokenLogs > before.brokenLogs && mount)
    {
        BurstDust(mount->position + glm::vec3(0.0f, 0.0f, 1.0f), 24, 1.2f); // 통나무 파괴.
        PlaySfx(Sfx::LogBreak);
        StartShake(SHAKE_TIME * 0.6f, 0.12f);
    }
    if (steady && now.inRiver != before.inRiver) { PlaySfx(Sfx::Splash); } // 하마가 강에 들어가고 나올 때.
    if (now.outFires > before.outFires)
    {
        PlaySfx(Sfx::FireOut); // 불길이 꺼진 순간: 꺼지는 소리와 짧은 흔들림(바위보다 약하게).
        StartShake(SHAKE_TIME * 0.5f, 0.1f);
    }
    if (now.brokenRocks > before.brokenRocks && mount)
    {
        BurstDust(mount->position + glm::vec3(0.0f, 0.0f, 1.5f), 45, 1.8f); // 바위 파괴(불길이 꺼진 것은 세지 않는다).
        PlaySfx(Sfx::RockBreak);
        StartShake(SHAKE_TIME, 0.25f);
    }
    // 피해: 튜토리얼은 체력이 줄지 않으므로 체력 대신 피해 연출이 시작된 순간(respawnTimer)으로 본다.
    if (player.respawnTimer > 0.0f && before.player.respawnTimer <= 0.0f)
    {
        PlaySfx(player.hurtCause == HurtCause::Water ? Sfx::Splash : Sfx::Hurt); // 물에 빠지면 첨벙, 나머지는 피해음.
        StartShake(SHAKE_TIME, 0.3f);
    }
    if (record && now.lap != before.lap)
    {
        BuildStageWorld(gameState);
        ClearParticles();
        // 새 바퀴는 첫 구간(곧은 방향)부터 다시 시작한다: 꺾는 연출을 지우고 카메라를 새 구간 방향으로 바로 옮긴다.
        ResetTurnBlend();
        SnapCamera();
        shakeLeft = 0.0f;
        if (autoPlay) { std::cout << "lap " << now.lap << " at " << elapsed << "s" << std::endl; }
        gameState.notice = EXTENSION_COPY.newLap;
        gameState.noticeLeft = 1.55f;
        PlaySfx(Sfx::Lap);
        if (traceRun)
        {
            std::cout << "RECORD completed=" << now.lap << " distance=" << now.distance << " hp=" << player.hp
                      << " rescued=" << gameState.rescueCount << " score=" << gameState.score << " speed=" << gameState.speedScale
                      << " seed=" << gameState.runSeed << '\n';
        }
    }
    if (ranked)
    {
        gameState.notice = EXTENSION_COPY.newRecord;
        gameState.noticeLeft = 1.55f;
        PlaySfx(Sfx::NewRecord);
    }
    if (gameState.mode == GameMode::Result)
    {
        FinishResult();
        if (autoPlay)
        {
            std::cout << "result " << (gameState.resultSuccess ? "success" : "fail") << " " << gameState.time << "s hp " << gameState.player.hp
                      << " rescued " << gameState.rescueCount << " score " << gameState.score << std::endl;
        }
        if (record) { PlaySfx(gameState.newRecord ? Sfx::NewRecord : Sfx::Fail); } // 기록 모드는 쓰러져야 끝난다.
        else { PlaySfx(gameState.resultSuccess ? Sfx::Clear : Sfx::Fail); }
        if (!record && gameState.newRabbitUnlock) { PlaySfx(Sfx::NewRecord, 0.8f, 1.12f); } // 토끼가 열린 판: 밝은 소리를 겹친다.
        if (traceRun)
        {
            std::cout << "RESULT mode=" << (record ? "record" : "story") << " stage=" << gameState.stageIndex
                      << " success=" << gameState.resultSuccess << " hp=" << player.hp << " distance=" << gameState.distance
                      << " seed=" << gameState.runSeed << " newRecord=" << gameState.newRecord << '\n';
        }
    }

    // 꺾는 연출을 갱신하고 카메라를 따라가게 한다. 복귀처럼 한 프레임에 크게 옮겨 갔으면(z가 3m 넘게) 보간 없이 바로 옮긴다
    // (plan_v3.md E2: 복귀 때 카메라가 쓸려 가지 않게).
    UpdateTurnBlend(gameState, dt);
    if (std::abs(player.position.z - before.player.position.z) > 3.0f) { SnapCamera(); }
    else
    {
        UpdateForkView(ForkAhead(), dt); // 갈림길 40m 앞부터 0.6초에 걸쳐 조금 더 멀리 본다(지나면 되돌린다).
        FollowCamera(CameraTargetWorld(), dt, PlayerLegYaw(gameState));
    }
}

// 인트로: 소개 카드 → 3·2·1. 그동안 규칙은 멈춰 있고 월드만 보인다. 숫자가 바뀔 때마다 짧은 소리.
static void UpdateIntro(float dt)
{
    float before = gameState.introLeft;
    gameState.introLeft -= dt;
    if (gameState.introLeft <= 0.0f)
    {
        StartPlaying();
        return;
    }
    if (gameState.introLeft <= COUNTDOWN_TIME && std::ceil(before) != std::ceil(gameState.introLeft)) { PlaySfx(Sfx::Countdown); }
}

// 자동 플레이(검증용): 메뉴는 그 항목에 커서를 두고 고르며, 인트로·안내 패널은 잠깐 보여 준 뒤 넘긴다.
// 영상 캡처의 자동 플레이(V8): 사람이 보기 좋은 빠르기로 넘긴다. 타이틀은 CAPTURE_TITLE_TIME 동안 보여 주고, 스테이지 선택은
// 스테이지 카드 → 지금 캐릭터 판 → 스테이지 카드로 커서를 옮긴 뒤 들어가며, 인트로(소개 카드·3·2·1)는 끝까지, 안내 종이는
// CAPTURE_PANEL_TIME 동안 보여 준 뒤 닫는다. 처리했으면 true(그 밖의 화면은 보통 자동 플레이와 같다).
static bool UpdateCaptureAutoPlay()
{
    switch (gameState.mode)
    {
    case GameMode::Title:
        if (screenTime > CAPTURE_TITLE_TIME)
        {
            gameState.menuCursor = 1; // "스테이지 선택"
            ActivateMenuItem(CurrentMenu(gameState).items[1]);
        }
        return true;
    case GameMode::StageSelect:
    {
        int stageCursor = std::min(autoStage, PLAY_STAGE_COUNT), characterCursor = stageCursor;
        Menu menu = CurrentMenu(gameState);
        for (int i = 0; i < menu.count; ++i)
        {
            if (menu.items[i].action == MenuAction::SelectCharacter && menu.items[i].character == gameState.character) { characterCursor = i; }
        }
        int step = static_cast<int>(screenTime / CAPTURE_SELECT_STEP);
        int cursor = step == 1 ? characterCursor : stageCursor;
        if (cursor != gameState.menuCursor && screenTime > 0.1f) { PlaySfx(Sfx::MenuMove); }
        gameState.menuCursor = cursor;
        if (step >= 3)
        {
            PlaySfx(Sfx::MenuSelect);
            EnterIntro(autoStage, INTRO_TIME + COUNTDOWN_TIME); // 검증용이라 잠김은 무시한다.
        }
        return true;
    }
    case GameMode::Intro: return true; // 인트로는 저절로 끝난다.
    case GameMode::Playing:
        if (gameState.tutorial.panelOpen)
        {
            if (panelTime > CAPTURE_PANEL_TIME)
            {
                CloseTutorialPanel(gameState);
                PlaySfx(Sfx::MenuSelect);
            }
            return true; // 종이가 떠 있는 동안에는 봇도 기다린다.
        }
        return false;
    default: return false;
    }
}

// 영상 캡처: 봇이 CAPTURE_AIM_AHEAD초 안에 점프할 동물을 미리 알아낸다. 지금 상태를 복사해 봇과 규칙을 같은 dt로 돌려 볼 뿐
// 진짜 상태와 봇의 판단은 바꾸지 않는다(화면의 마우스 좌표만 옮긴다). 점프 중이면 그 대상, 없으면 -1.
static int PredictBotJump(float dt)
{
    if (gameState.player.isJumping) { return gameState.player.jumpTargetId; }
    GameState ahead = gameState;
    for (float t = 0.0f; t < CAPTURE_AIM_AHEAD && dt > 0.0f; t += dt)
    {
        if (ahead.mode != GameMode::Playing || ahead.paused || ahead.tutorial.panelOpen) { break; }
        AutoPlayStep(ahead);
        if (ahead.player.isJumping) { return ahead.player.jumpTargetId; }
        StepSimulation(ahead, dt);
    }
    return -1;
}

// 영상 캡처: 마우스를 점프할 동물의 등 쪽으로 부드럽게 옮기고(조준 원·강조가 화면에 보인다), 대상이 없으면 화면 가운데 조금 위로 천천히 돌아온다.
static void UpdateCaptureAim(float dt)
{
    glm::vec2 goal(gameState.framebufferWidth * 0.5f, gameState.framebufferHeight * 0.42f);
    float rate = 2.5f;
    int target = PredictBotJump(dt);
    const Animal *animal = target >= 0 ? FindAnimal(gameState, target) : nullptr;
    glm::vec2 point;
    if (animal && AnimalScreenPoint(gameState, *animal, point))
    {
        goal = point;
        rate = 11.0f; // 약 0.4초면 거의 다 옮겨 간다.
    }
    float k = 1.0f - std::exp(-rate * dt);
    gameState.mouseX += (goal.x - gameState.mouseX) * k;
    gameState.mouseY += (goal.y - gameState.mouseY) * k;
}

// 영상 캡처(pause-volume-demo): 1초 뒤 커서를 "소리"에 두고, 1.3초마다 한 번씩 눌러 네 단계를 한 바퀴 돈다.
static void UpdateVolumeDemo()
{
    if (!gameState.paused || volumeDemoSteps >= VOLUME_STEP_COUNT) { return; }
    Menu menu = CurrentMenu(gameState);
    int volumeItem = -1;
    for (int i = 0; i < menu.count; ++i) { volumeItem = menu.items[i].action == MenuAction::Volume ? i : volumeItem; }
    if (volumeItem < 0 || screenTime < 1.0f) { return; }
    if (gameState.menuCursor != volumeItem)
    {
        gameState.menuCursor = volumeItem;
        PlaySfx(Sfx::MenuMove);
    }
    if (screenTime >= 2.2f + 1.3f * static_cast<float>(volumeDemoSteps))
    {
        ++volumeDemoSteps;
        ActivateMenuItem(menu.items[volumeItem]);
    }
}

static void UpdateAutoPlay()
{
    if (captureRun && UpdateCaptureAutoPlay()) { return; }
    switch (gameState.mode)
    {
    case GameMode::Title:
        if (screenTime > 1.0f)
        {
            gameState.menuCursor = 1; // "스테이지 선택"
            ActivateMenuItem(CurrentMenu(gameState).items[1]);
        }
        break;
    case GameMode::StageSelect:
        if (screenTime > AUTO_MENU_DELAY) { EnterIntro(autoStage, INTRO_TIME + COUNTDOWN_TIME); } // 검증용이라 잠김은 무시한다.
        else { gameState.menuCursor = std::min(autoStage, PLAY_STAGE_COUNT); }
        break;
    case GameMode::Intro:
        if (screenTime > AUTO_MENU_DELAY) { StartPlaying(); }
        break;
    case GameMode::Playing:
        if (gameState.tutorial.panelOpen && panelTime > AUTO_MENU_DELAY) { CloseTutorialPanel(gameState); }
        break;
    default:
        break;
    }
    AutoPlayStep(gameState);
}

// 타이틀·스테이지 선택 배경: 카메라가 천천히 앞으로 나아갔다 물러나고 좌우로 흔들려 정지 화면이 아니게 한다.
// 인트로에 들어가면 ResetStage가 카메라를 제자리로 되돌린다.
static void UpdateMenuCamera(float dt)
{
    glm::vec3 drift(1.6f * std::sin(elapsed * 0.35f), 0.0f, 3.0f - 3.0f * std::cos(elapsed * 0.12f));
    UpdateTurnBlend(gameState, dt);
    UpdateForkView(false, dt);
    FollowCamera(CameraTargetWorld() + drift, dt, PlayerLegYaw(gameState));
}

static void UpdateShake(float dt)
{
    shakeLeft = std::max(0.0f, shakeLeft - dt);
    if (shakeLeft <= 0.0f)
    {
        SetCameraShake(glm::vec3(0.0f));
        return;
    }
    // 서로 다른 빠르기의 사인파를 섞어 불규칙하게 흔들고, 남은 시간에 비례해 잦아들게 한다.
    float amount = shakePower * shakeLeft / SHAKE_TIME;
    SetCameraShake(glm::vec3(std::sin(elapsed * 71.0f), std::sin(elapsed * 97.0f + 1.3f), std::sin(elapsed * 83.0f + 2.1f)) * amount);
}

// 불꽃·연기·불티·흙먼지 블록.
static void UpdateEffects(float dt)
{
    UpdateWorldEffects(gameState, CameraTarget(), dt);
    UpdateParticles(dt);
}

static void UpdateWindowTitle()
{
    // 창 제목은 게임 이름과, 스테이지 안에서는 스테이지 이름만(상태 표시는 화면 안에서 한다).
    std::string title = "STAMPEDE";
    bool inStage = gameState.mode == GameMode::Intro || gameState.mode == GameMode::Playing || gameState.mode == GameMode::Result;
    if (inStage && showcaseView < 0)
    {
        title += " - ";
        title += gameState.playMode == PlayMode::Record ? EXTENSION_COPY.record : StageName(gameState.stageIndex);
    }
    if (title != lastTitle)
    {
        glfwSetWindowTitle(gameWindow, title.c_str());
        lastTitle = title;
    }
}

// 지금 스테이지의 곡: 훈련장 = 스테이지 1 곡, 그 밖에는 바닥·하늘과 같은 기준(CurrentStage의 바닥 텍스처 번호 = 분위기:
// 0 협곡, 1 잿빛 숲, 2 강기슭). 기록 모드는 따로 만든 기록 모드 곡(V8)을 바퀴가 바뀌어도 끊지 않고 이어 간다.
static Music StageMusic()
{
    if (gameState.playMode == PlayMode::Record) { return Music::Record; }
    if (gameState.stageIndex == TUTORIAL_STAGE) { return Music::Stage1; }
    int mood = std::clamp(CurrentStage(gameState).floorTexture, 0, 2);
    return static_cast<Music>(static_cast<int>(Music::Stage1) + mood);
}

// 타이틀의 아기 소리(V7): 4~7초에 한 번, 아홉 마리 가운데 한 마리가 낸다. 구한 아기는 기쁜 소리, 못 구한 아기는 울음.
// 메뉴 음악을 방해하지 않게 작게(울음 0.5 × 0.5 = 0.25, 기쁜 소리 0.6 × 0.45 ≈ 0.27).
static float titleVoiceLeft = 2.5f;
static unsigned int titleVoiceTurn = 0;

static void UpdateTitleVoices(float dt)
{
    titleVoiceLeft -= dt;
    if (titleVoiceLeft > 0.0f) { return; }
    ++titleVoiceTurn;
    float r = 0.5f + 0.5f * std::sin(static_cast<float>(titleVoiceTurn) * 12.9898f); // 0~1, 차례마다 다르게.
    titleVoiceLeft = 4.0f + 3.0f * r;
    int i = static_cast<int>(titleVoiceTurn * 4u % static_cast<unsigned int>(BABY_KIND_COUNT)); // 4칸씩 건너 아홉 마리를 고루 돈다.
    int stage = i / BABIES_PER_STAGE, fork = i % BABIES_PER_STAGE;
    BabyKind kind = BabyKind::Gazelle;
    if (!StageBabyKind(stage, fork, kind)) { return; }
    bool rescued = ((gameState.save.rescued[stage] >> fork) & 1) != 0; // 타이틀 장면(Scene.cpp)과 같은 비트.
    PlayBabyVoice(static_cast<int>(kind), rescued, rescued ? 0.45f : 0.5f, 0.95f + 0.1f * r);
}

// 배경 음악 고르기(매 프레임): 타이틀·스테이지 선택 = 메뉴 곡, 인트로·플레이 = 스테이지 곡, 결과 = 잠깐 스테이지 곡을 줄였다가
// 메뉴 곡으로. 일시정지 중과 안내 종이가 떠 있을 때는 더 작게. 같은 곡이면 섞개가 그대로 이어 간다.
static void UpdateMusic()
{
    static constexpr float RESULT_MUSIC_DELAY = 1.6f; // 결과 화면의 성공·실패 소리가 지나간 뒤 메뉴 곡으로 넘어가는 시각(초).
    Music music = Music::Menu;
    float level = 1.0f;
    switch (gameState.mode)
    {
    case GameMode::Title:
    case GameMode::StageSelect: break;
    case GameMode::Intro: music = StageMusic(); break;
    case GameMode::Playing:
        music = StageMusic();
        if (gameState.paused) { level = 0.4f; }
        else if (gameState.tutorial.panelOpen) { level = 0.55f; }
        break;
    case GameMode::Result:
        if (screenTime < RESULT_MUSIC_DELAY)
        {
            music = StageMusic();
            level = 0.3f;
        }
        else { level = 0.8f; }
        break;
    }
    PlayMusic(music);
    SetMusicLevel(level);
}

void Update(float dt)
{
    elapsed += dt;
    volumeBadgeLeft = std::max(0.0f, volumeBadgeLeft - dt);
    if (gameState.mode != lastMode)
    {
        lastMode = gameState.mode;
        screenTime = 0.0f;
    }
    screenTime += dt;
    if (autoPlay) { UpdateAutoPlay(); }
    if (gameState.mode == GameMode::Intro) { UpdateIntro(dt); }
    if ((gameState.mode == GameMode::Title || gameState.mode == GameMode::StageSelect) && showcaseView < 0) { UpdateMenuCamera(dt); }
    if (gameState.mode == GameMode::Playing && !gameState.paused)
    {
        // 안내 패널이 떠 있는 동안 규칙은 멈춘다(Enter·클릭으로 닫는다).
        if (gameState.tutorial.panelOpen) { panelTime += dt; }
        else
        {
            panelTime = 0.0f;
            UpdatePlaying(dt);
        }
    }
    if (!gameState.paused)
    {
        UpdateEffects(dt);
        UpdateShake(dt);
    }
    // 조준 강조와 클릭은 그리기와 같은 카메라를 사용한다. 흔들림을 적용한 뒤 대상을 고른다.
    gameState.hoveredAnimalId = -1;
    if (previewAim != 0 && gameState.mode == GameMode::Playing) { UpdatePreviewAim(); }
    if (captureRun && autoPlay && gameState.mode == GameMode::Playing && !gameState.paused) { UpdateCaptureAim(dt); }
    if (volumeDemo) { UpdateVolumeDemo(); }
    if (gameState.mode == GameMode::Playing && !gameState.paused && !gameState.tutorial.panelOpen &&
        !gameState.player.isJumping && gameState.player.respawnTimer <= 0.0f)
    {
        gameState.hoveredAnimalId = PickAnimalAt(gameState, gameState.mouseX, gameState.mouseY);
    }
    // 주변음(불 + 바람): 플레이·인트로는 그대로, 메뉴는 작게, 일시정지 중에는 멈춘다.
    float ambience = 0.4f;
    if (gameState.mode == GameMode::Playing) { ambience = gameState.paused ? 0.0f : 1.0f; }
    if (gameState.mode == GameMode::Intro) { ambience = 1.0f; }
    SetAmbienceLevel(ambience);
    if (showcaseView < 0) { UpdateMusic(); } // 전시 장면(검증용 고정 화면)에는 음악을 틀지 않는다.
    if (gameState.mode == GameMode::Title && showcaseView < 0) { UpdateTitleVoices(dt); }
    UpdateWindowTitle();
}

// ── 그리기 ──
void DrawScene()
{
    glm::mat4 view = ViewMatrix();
    glm::vec3 eye = CameraEye();
    if (showcaseView >= 0) // 전시 장면은 고정 카메라.
    {
        glm::vec3 target;
        ShowcaseCamera(showcaseView, eye, target);
        view = glm::lookAt(eye, target, glm::vec3(0.0f, 1.0f, 0.0f));
    }
    else if (gameState.mode == GameMode::Title) // 타이틀은 출발점에서 해(달)가 있는 하늘을 올려다본다.
    {
        glm::vec3 target;
        TitleCamera(gameState, CameraTarget(), eye, target);
        view = glm::lookAt(eye, target, glm::vec3(0.0f, 1.0f, 0.0f));
    }
    // 조명: 해(달)의 위치·색, 주변광, 안개, 가까운 불의 불빛(Sky.cpp). 지평선 색으로 화면을 지운 뒤 하늘 배경을 먼저 깐다.
    glm::mat4 projection = ProjectionMatrix(gameState.framebufferWidth, gameState.framebufferHeight);
    Light light = StageLight(gameState, CameraTargetWorld(), elapsed); // 광원·불빛은 월드 좌표의 추적점 기준.
    BeginScene(view, projection, eye, light, WorldSkyColor(gameState));
    DrawSky(gameState, view, projection, eye, elapsed);

    // 1) 불투명 물체: 바닥 → 협곡 → 장애물 → 동물 → 원숭이 → 효과 조각. 반투명 물체는 목록에 모아 둔다.
    DrawWorld(gameState, elapsed);
    DrawParticles(gameState);
    // 2) 월드 안내 표시: 맞는 동물 화살표(불투명, 발광)와 사거리 원(반투명 목록에 추가).
    DrawWorldGuides(gameState, elapsed);

    // 3) 반투명 물체: DrawTransparentCube로 모아 둔 것을 먼 것부터(깊이 쓰기 끔).
    DrawTransparentObjects();

    // 4) 미니맵: 오른쪽 아래 영역만 뷰포트·시저로 잡아 위에서 본 직교 투영으로 다시 그린다(실습22).
    bool playing = gameState.mode == GameMode::Playing;
    if (playing && minimapOn) { DrawMinimapWorld(gameState, elapsed, light); }

    // 5) UI: 직교 투영, 깊이 검사 끔, 블렌딩.
    BeginUi(gameState.framebufferWidth, gameState.framebufferHeight);
    SetUiTime(elapsed); // 판이 튀어나오는 이징·흔들림·아기 얼굴 찍기에 쓰는 시간.
    switch (gameState.mode)
    {
    case GameMode::Title:
        if (showcaseView < 0) { DrawTitleScreen(gameState); } // 전시 장면에는 UI가 없다.
        break;
    case GameMode::StageSelect: DrawStageSelect(gameState); break;
    case GameMode::Intro: DrawIntro(gameState); break;
    case GameMode::Playing:
        if (!gameState.paused) // 일시정지 중에는 HUD를 숨겨 메뉴 판과 겹치지 않게 한다.
        {
            DrawWorldGuideLabels(gameState);
            DrawPlayingHud(gameState);
        }
        if (minimapOn) { DrawMinimapFrame(gameState); }
        if (gameState.paused) { DrawPauseMenu(gameState); } // 일시정지 메뉴가 안내 패널을 덮어 글자가 겹치지 않게 패널은 숨긴다.
        else { DrawTutorialPanel(gameState); }
        break;
    case GameMode::Result: DrawResult(gameState, screenTime); break;
    }
    if (showcaseView < 0) { DrawVolumeBadge(gameState, volumeBadgeLeft); } // 소리 크기를 바꾼 뒤 1.5초, 모든 화면 위에.
    EndUi();
}

bool SaveScreenshot(const std::string &path)
{
    int width = gameState.framebufferWidth, height = gameState.framebufferHeight;
    size_t rowSize = (static_cast<size_t>(width) * 3 + 3) / 4 * 4; // BMP 행은 4바이트 단위.
    std::vector<unsigned char> pixels(rowSize * static_cast<size_t>(height));
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, width, height, GL_BGR, GL_UNSIGNED_BYTE, pixels.data()); // BMP와 같은 순서(아래 행부터, BGR).

    unsigned char header[54]{};
    auto put32 = [&header](size_t offset, unsigned int value)
    {
        for (size_t i = 0; i < 4; ++i) { header[offset + i] = static_cast<unsigned char>((value >> (8 * i)) & 0xFFu); }
    };
    header[0] = 'B';
    header[1] = 'M';
    put32(2, static_cast<unsigned int>(sizeof(header) + pixels.size()));
    put32(10, sizeof(header));
    put32(14, 40);
    put32(18, static_cast<unsigned int>(width));
    put32(22, static_cast<unsigned int>(height));
    header[26] = 1;
    header[28] = 24;
    put32(34, static_cast<unsigned int>(pixels.size()));
    std::ofstream file(std::filesystem::u8path(path), std::ios::binary);
    if (!file) { return false; }
    file.write(reinterpret_cast<const char *>(header), sizeof(header));
    file.write(reinterpret_cast<const char *>(pixels.data()), static_cast<std::streamsize>(pixels.size()));
    return static_cast<bool>(file);
}
