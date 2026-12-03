#include "core/Game.h"
#include "audio/Sound.h"
#include "fx/Particles.h"
#include "logic/AutoPlay.h"
#include "logic/Camera.h"
#include "logic/Picking.h"
#include "logic/Simulation.h"
#include "logic/Stage.h"
#include "model/Models.h"
#include "model/Scene.h"
#include "render/Renderer.h"
#include "ui/Hud.h"
#include "ui/Menu.h"
#include "ui/WorldGuides.h"
#include <iomanip>

static constexpr float SHAKE_TIME = 0.4f;
static constexpr float AUTO_MENU_DELAY = 0.6f; // 자동 플레이가 메뉴·인트로·안내 패널에서 기다리는 시간(초).
static const char *SAVE_FILE = "save.txt";     // 실행 파일 옆에 저장한다.

// ── 전역 상태 ──
static GLFWwindow *gameWindow = nullptr;
static GameState gameState;
static std::string lastTitle;
static bool autoPlay = false;
static bool saveEnabled = true;  // 자동 플레이·화면 지정(--screen) 중에는 저장 파일을 쓰지 않는다.
static int autoStage = 0;        // 자동 플레이가 고르는 스테이지(--stage).
static bool minimapOn = true;    // M 키로 켜고 끈다.
static float elapsed = 0.0f;     // 실행 후 지난 시간(초).
static float screenTime = 0.0f;  // 지금 화면(GameMode)에 들어온 뒤 지난 시간(초).
static GameMode lastMode = GameMode::Title;
static float panelTime = 0.0f;   // 튜토리얼 안내 패널이 떠 있은 시간(초).
static float shakeLeft = 0.0f;   // 남은 흔들림 시간.
static float shakePower = 0.0f;  // 흔들림 세기(m).

// ── [임시] 규칙 쪽(logic)이 만들고 있는 함수. 병합 때 logic 쪽 구현으로 교체하고 여기서 지운다. ──
AnimalType CounterAnimal(ObstacleType type)
{
    switch (type)
    {
    case ObstacleType::Crack: return AnimalType::Gazelle;
    case ObstacleType::Rock: return AnimalType::Bison;
    case ObstacleType::FireWall: return AnimalType::Elephant;
    case ObstacleType::River: return AnimalType::Hippo;
    }
    return AnimalType::Gazelle;
}

// [임시] 별 기준 시간: 스테이지 길이 1m당 0.4초(스테이지 1 = 40초). 병합 때 스테이지별 기준 시간으로 교체.
static float StarTimeLimit(const GameState &state)
{
    return state.stageLength * 0.4f;
}

// [임시] 별: 클리어 1 + 남은 체력 ≥ STAR_HP_REQUIRED 1 + 기준 시간 이내 1. 병합 때 logic 쪽 ComputeStars로 교체.
static int ComputeStars(const GameState &state)
{
    if (!state.resultSuccess) { return 0; }
    int stars = 1;
    if (state.player.hp >= STAR_HP_REQUIRED) { ++stars; }
    if (state.time <= StarTimeLimit(state)) { ++stars; }
    return stars;
}

// [임시] 클리어를 저장 기록에 반영: 다음 스테이지 열기, 더 좋은 기록·별만 갱신, 훈련장이면 tutorialDone. 병합 때 logic 쪽으로 교체.
static void ApplyClearToSave(GameState &state)
{
    SaveData &save = state.save;
    if (state.stageIndex == TUTORIAL_STAGE)
    {
        save.tutorialDone = true;
        return;
    }
    if (state.stageIndex < 0 || state.stageIndex >= PLAY_STAGE_COUNT) { return; }
    int stage = state.stageIndex;
    save.unlockedStages = std::clamp(std::max(save.unlockedStages, stage + 2), 1, PLAY_STAGE_COUNT);
    if (save.bestTime[stage] <= 0.0f || state.time < save.bestTime[stage]) { save.bestTime[stage] = state.time; }
    save.bestStars[stage] = std::max(save.bestStars[stage], state.stars);
}

// [임시] 안내 패널 닫기. 병합 때 logic 쪽 CloseTutorialPanel로 교체.
static void CloseTutorialPanel(GameState &state)
{
    state.tutorial.panelOpen = false;
}

// [임시] 훈련장 시작: 첫 단계 패널을 띄운다. 병합 때 logic 쪽 튜토리얼 상태 머신(BuildStage 등)이 맡는다.
static void BeginTutorial(GameState &state)
{
    state.tutorial.active = true;
    state.tutorial.step = TutorialStep::Steer;
    state.tutorial.panelOpen = true;
    state.tutorial.stepStartZ = state.player.position.z;
}

// ── 저장 파일 ──
// 형식(글자 파일, 줄마다 이름과 값. '#'으로 시작하는 줄은 주석):
//   tutorialDone 1
//   unlockedStages 2
//   stage 1 33.25 3      ← 스테이지 번호, 최고 기록(초, 0이면 없음), 최고 별 수
bool ReadSaveFile(const std::filesystem::path &path, SaveData &save)
{
    std::ifstream file(path);
    if (!file) { return false; }
    SaveData loaded;
    std::string key;
    while (file >> key)
    {
        if (key[0] == '#')
        {
            std::getline(file, key);
            continue;
        }
        if (key == "tutorialDone")
        {
            int done = 0;
            file >> done;
            loaded.tutorialDone = done != 0;
        }
        else if (key == "unlockedStages") { file >> loaded.unlockedStages; }
        else if (key == "stage")
        {
            int number = 0, stars = 0;
            float best = 0.0f;
            file >> number >> best >> stars;
            if (number >= 1 && number <= PLAY_STAGE_COUNT)
            {
                loaded.bestTime[number - 1] = std::max(best, 0.0f);
                loaded.bestStars[number - 1] = std::clamp(stars, 0, 3);
            }
        }
        else { std::getline(file, key); } // 모르는 줄은 건너뛴다.
        if (file.fail()) { return false; } // 값이 숫자가 아니면 깨진 파일로 보고 쓰지 않는다.
    }
    loaded.unlockedStages = std::clamp(loaded.unlockedStages, 1, PLAY_STAGE_COUNT);
    save = loaded;
    return true;
}

bool WriteSaveFile(const std::filesystem::path &path, const SaveData &save)
{
    std::ofstream file(path);
    if (!file) { return false; }
    file << "# STAMPEDE save\n";
    file << "tutorialDone " << (save.tutorialDone ? 1 : 0) << '\n';
    file << "unlockedStages " << save.unlockedStages << '\n';
    file << std::setprecision(9); // float를 다시 읽었을 때 같은 값이 되는 자릿수.
    for (int i = 0; i < PLAY_STAGE_COUNT; ++i)
    {
        file << "stage " << i + 1 << ' ' << save.bestTime[i] << ' ' << save.bestStars[i] << '\n';
    }
    return static_cast<bool>(file);
}

static bool SameSave(const SaveData &a, const SaveData &b)
{
    if (a.tutorialDone != b.tutorialDone || a.unlockedStages != b.unlockedStages) { return false; }
    for (int i = 0; i < PLAY_STAGE_COUNT; ++i)
    {
        if (a.bestTime[i] != b.bestTime[i] || a.bestStars[i] != b.bestStars[i]) { return false; }
    }
    return true;
}

int RunSaveTest(const std::string &path)
{
    int failures = 0;
    auto check = [&failures](bool condition, const char *name)
    {
        std::cout << (condition ? "[PASS] " : "[FAIL] ") << name << '\n';
        if (!condition) { ++failures; }
    };
    std::filesystem::path file = std::filesystem::u8path(path);
    SaveData sample;
    sample.tutorialDone = true;
    sample.unlockedStages = 3;
    sample.bestTime[0] = 31.4f;
    sample.bestTime[1] = 47.25f;
    sample.bestStars[0] = 3;
    sample.bestStars[1] = 2;
    SaveData loaded;
    check(WriteSaveFile(file, sample), "save: write sample");
    check(ReadSaveFile(file, loaded) && SameSave(loaded, sample), "save: read back same values");
    SaveData fresh;
    check(WriteSaveFile(file, fresh) && ReadSaveFile(file, loaded) && SameSave(loaded, fresh), "save: default values round trip");
    {
        std::ofstream broken(file);
        broken << "tutorialDone 1\nunlockedStages two\n";
    }
    SaveData kept = sample;
    check(!ReadSaveFile(file, kept) && SameSave(kept, sample), "save: broken file is rejected and keeps old values");
    std::filesystem::remove(file);
    check(!ReadSaveFile(file, loaded), "save: missing file returns false");
    std::cout << (failures == 0 ? "SAVETEST OK" : "SAVETEST FAILED") << " (" << failures << " failed)" << std::endl;
    return failures;
}

// ── 화면 흐름 ──
static int BrokenRocks()
{
    int count = 0;
    for (const Obstacle &obstacle : gameState.obstacles)
    {
        count += obstacle.consumed ? 1 : 0;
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

static glm::vec3 CameraTarget()
{
    // 점프·도약·추락으로 높이가 바뀌어도 화면이 출렁이지 않도록 높이 변화는 조금만 따라간다.
    const float baseHeight = 1.3f;
    glm::vec3 target = gameState.player.position;
    target.y = baseHeight + (std::max(target.y, 0.0f) - baseHeight) * 0.25f;
    return target;
}

// stageIndex 스테이지를 처음 상태로 만들고, 그 스테이지의 바닥·불 위치를 다시 준비한다.
static void ResetStage(int stageIndex)
{
    gameState.tutorial = TutorialState{};
    BuildStage(gameState, stageIndex); // 정의가 없는 번호는 BuildStage가 STAGE_COUNT 안으로 막는다.
    if (gameState.stageIndex == TUTORIAL_STAGE) { BeginTutorial(gameState); }
    BuildStageWorld(gameState);
    ClearParticles();
    ResetCamera(CameraTarget());
    gameState.paused = false;
    gameState.newRecord = false;
    gameState.stars = 0;
    gameState.bestTime = gameState.stageIndex < PLAY_STAGE_COUNT ? gameState.save.bestTime[gameState.stageIndex] : 0.0f;
    shakeLeft = 0.0f;
}

// 화면을 바꾼다. 메뉴 커서는 첫 항목으로, 일시정지는 푼다.
static void SetMode(GameMode mode)
{
    gameState.mode = mode;
    gameState.menuCursor = 0;
    gameState.paused = false;
}

static void EnterTitle()
{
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

static void StartPlaying()
{
    SetMode(GameMode::Playing);
    gameState.introLeft = 0.0f;
    PlaySfx(Sfx::Start);
}

static void RestartStage()
{
    EnterIntro(gameState.stageIndex, COUNTDOWN_TIME);
}

static void TogglePause()
{
    gameState.paused = !gameState.paused;
    gameState.menuCursor = 0;
    PlaySfx(Sfx::Pause);
}

// 결과가 나온 순간 한 번: 별 계산 → 저장 기록 반영 → 파일 저장.
static void FinishResult()
{
    gameState.stars = 0;
    gameState.newRecord = false;
    if (!gameState.resultSuccess) { return; }
    int stage = gameState.stageIndex;
    bool playStage = stage >= 0 && stage < PLAY_STAGE_COUNT;
    float oldBest = playStage ? gameState.save.bestTime[stage] : 0.0f;
    gameState.stars = ComputeStars(gameState);
    ApplyClearToSave(gameState);
    if (playStage)
    {
        gameState.newRecord = oldBest <= 0.0f || gameState.time < oldBest;
        gameState.bestTime = gameState.save.bestTime[stage];
    }
    if (saveEnabled) { WriteSaveFile(ExecutableFolder() / SAVE_FILE, gameState.save); }
}

// 메뉴 항목 하나를 실행한다(키보드 Enter·Space와 마우스 클릭이 같은 함수를 부른다).
static void ActivateMenuItem(const MenuItem &item)
{
    if (item.locked)
    {
        PlaySfx(Sfx::Land); // 잠긴 항목: 둔탁한 소리만 내고 들어가지 않는다.
        return;
    }
    PlaySfx(Sfx::Jump);
    switch (item.action)
    {
    case MenuAction::Start:
        // 튜토리얼을 아직 안 했으면 훈련장부터, 했으면 스테이지 선택.
        if (StagePlayable(gameState, TUTORIAL_STAGE) && !gameState.save.tutorialDone) { EnterIntro(TUTORIAL_STAGE, INTRO_TIME + COUNTDOWN_TIME); }
        else { EnterStageSelect(); }
        break;
    case MenuAction::OpenSelect: EnterStageSelect(); break;
    case MenuAction::Quit: glfwSetWindowShouldClose(gameWindow, GLFW_TRUE); break;
    case MenuAction::PlayStage: EnterIntro(item.stage, INTRO_TIME + COUNTDOWN_TIME); break;
    case MenuAction::Back: EnterTitle(); break;
    case MenuAction::Resume: gameState.paused = false; break;
    case MenuAction::Restart: RestartStage(); break;
    default: break;
    }
}

// 검증용(--screen): 그 화면을 바로 띄운다. 결과 화면은 성공(result)·실패(fail)를 고른다.
static void ShowTestScreen(const std::string &screen, int stageIndex)
{
    if (screen == "title") { return; }
    if (screen == "select")
    {
        EnterStageSelect();
        return;
    }
    if (screen == "intro" || screen == "countdown")
    {
        EnterIntro(stageIndex, screen == "intro" ? INTRO_TIME + COUNTDOWN_TIME : COUNTDOWN_TIME);
        return;
    }
    EnterIntro(stageIndex, 0.0f); // 나머지는 플레이 화면에서 시작한다.
    StartPlaying();
    if (screen == "pause") { gameState.paused = true; }
    if (screen == "tutorial") { BeginTutorial(gameState); } // 훈련장 정의가 없어도 패널 모양을 확인한다.
    if (screen == "result" || screen == "fail")
    {
        // 예시 값: 성공은 기준 시간 안·체력 1(별 2개), 실패는 체력 0.
        gameState.mode = GameMode::Result;
        gameState.resultSuccess = screen == "result";
        gameState.player.hp = gameState.resultSuccess ? 1 : 0;
        gameState.time = StarTimeLimit(gameState) * 0.8f;
        FinishResult();
    }
}

void InitGame(GLFWwindow *window, const LaunchOptions &options)
{
    gameWindow = window;
    autoPlay = options.autoPlay;
    saveEnabled = !autoPlay && options.screen.empty();
    autoStage = options.stage >= 0 ? options.stage : 0;
    SetSoundMuted(autoPlay);
    glfwGetFramebufferSize(window, &gameState.framebufferWidth, &gameState.framebufferHeight);
    if (!autoPlay) { ReadSaveFile(ExecutableFolder() / SAVE_FILE, gameState.save); } // 없거나 깨졌으면 처음 상태.

    ResetStage(autoStage); // 타이틀 뒤에 보일 장면을 미리 구성.
    EnterTitle();
    if (!options.screen.empty()) { ShowTestScreen(options.screen, autoStage); }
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
        PlaySfx(Sfx::Pause);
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
    if (action != GLFW_PRESS) { return; }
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
                PlaySfx(Sfx::Pause);
            }
            break;
        }
        if (key == GLFW_KEY_R) { RestartStage(); }
        if (key == GLFW_KEY_SPACE) { UseAbility(gameState); }
        if (key == GLFW_KEY_K) { ApplyHurt(gameState, HurtCause::MissedJump); } // 디버그: 피해·복귀·실패 전환 확인.
        break;
    case GameMode::Result:
        if (key == GLFW_KEY_R) { RestartStage(); }
        if (key == GLFW_KEY_ESCAPE) { EnterStageSelect(); }
        if (key == GLFW_KEY_Q) { glfwSetWindowShouldClose(window, GLFW_TRUE); }
        break;
    }
}

void MouseButtonCallback(GLFWwindow *, int button, int action, int)
{
    if (button != GLFW_MOUSE_BUTTON_LEFT || action != GLFW_PRESS) { return; }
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
            PlaySfx(Sfx::Pause);
            return;
        }
        StartJump(gameState, gameState.hoveredAnimalId); // 조준한 동물이 없으면 아무 일도 없다.
    }
}

void CursorPosCallback(GLFWwindow *window, double x, double y)
{
    // GLFW 커서 좌표는 창 좌표. 프레임버퍼 크기와 다를 수 있으므로(DPI) 비율로 변환한다.
    int windowWidth = 1, windowHeight = 1;
    glfwGetWindowSize(window, &windowWidth, &windowHeight);
    gameState.mouseX = static_cast<float>(x * gameState.framebufferWidth / std::max(windowWidth, 1));
    gameState.mouseY = static_cast<float>(y * gameState.framebufferHeight / std::max(windowHeight, 1));

    // 메뉴 항목을 가리키면 그 항목으로 커서를 옮긴다(키보드 커서와 같은 강조를 쓴다).
    Menu menu = CurrentMenu(gameState);
    int hit = HitMenuItem(gameState, menu, gameState.mouseX, gameState.mouseY);
    if (hit >= 0 && hit != gameState.menuCursor)
    {
        gameState.menuCursor = hit;
        PlaySfx(Sfx::Pause);
    }
}

void FramebufferSizeCallback(GLFWwindow *, int width, int height)
{
    glViewport(0, 0, width, height);
    gameState.framebufferWidth = std::max(width, 1);
    gameState.framebufferHeight = std::max(height, 1);
}

void InputProcess(GLFWwindow *window, float)
{
    float steer = 0.0f;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS) { steer -= 1.0f; }
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) { steer += 1.0f; }
    gameState.player.steerInput = steer;
}

// ── 갱신 ──
static void UpdatePlaying(float dt)
{
    // 규칙을 한 단계 진행하고, 그 사이에 바뀐 것(점프·착지·능력·파괴·피해·결과)에 효과와 소리를 붙인다.
    const PlayerState before = gameState.player;
    const int rocksBefore = BrokenRocks(), logsBefore = BrokenLogs();

    StepSimulation(gameState, dt);

    const PlayerState &player = gameState.player;
    const Animal *mount = FindAnimal(gameState, player.mountedAnimalId);
    Sfx sound = Sfx::Count; // 한 프레임에 여러 일이 겹치면 뒤에 검사한 것(더 중요한 것)이 이긴다.

    if (player.isJumping && !before.isJumping) { sound = Sfx::Jump; }
    if (mount && before.mountedAnimalId < 0 && before.isJumping)
    {
        BurstDust(mount->position, 10, 0.8f); // 점프 착지.
        sound = Sfx::Land;
    }
    if (player.abilityActive && !before.abilityActive && mount)
    {
        sound = mount->type == AnimalType::Gazelle ? Sfx::Leap : Sfx::Charge;
    }
    if (mount && before.abilityActive && !player.abilityActive && mount->type == AnimalType::Gazelle)
    {
        BurstDust(mount->position, 12, 1.0f); // 가젤 도약 착지.
    }
    if (BrokenLogs() > logsBefore && mount)
    {
        BurstDust(mount->position + glm::vec3(0.0f, 0.0f, 1.0f), 24, 1.2f); // 통나무 파괴.
        sound = Sfx::LogBreak;
        shakeLeft = SHAKE_TIME * 0.6f;
        shakePower = 0.12f;
    }
    if (BrokenRocks() > rocksBefore && mount)
    {
        BurstDust(mount->position + glm::vec3(0.0f, 0.0f, 1.5f), 45, 1.8f); // 바위 파괴.
        sound = Sfx::RockBreak;
        shakeLeft = SHAKE_TIME;
        shakePower = 0.25f;
    }
    if (player.hp < before.hp)
    {
        sound = Sfx::Hurt;
        shakeLeft = SHAKE_TIME;
        shakePower = 0.3f;
    }
    if (gameState.mode == GameMode::Result)
    {
        sound = gameState.resultSuccess ? Sfx::Clear : Sfx::Fail;
        FinishResult();
    }
    PlaySfx(sound);

    FollowCamera(CameraTarget(), dt);

    // 마우스 조준: 점프할 수 있을 때만 대상을 고른다.
    gameState.hoveredAnimalId = -1;
    if (gameState.mode == GameMode::Playing && !player.isJumping && player.respawnTimer <= 0.0f)
    {
        Ray ray = ScreenRay(gameState.mouseX, gameState.mouseY, gameState.framebufferWidth, gameState.framebufferHeight);
        gameState.hoveredAnimalId = PickAnimal(gameState, ray);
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
    if (gameState.introLeft <= COUNTDOWN_TIME && std::ceil(before) != std::ceil(gameState.introLeft)) { PlaySfx(Sfx::Pause); }
}

// 자동 플레이(검증용): 메뉴는 그 항목에 커서를 두고 고르며, 인트로·안내 패널은 잠깐 보여 준 뒤 넘긴다.
static void UpdateAutoPlay()
{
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
    std::string title = "STAMPEDE";
    if (gameState.mode == GameMode::Playing) { title += " | " + StageLabel(gameState.stageIndex) + " | HP " + std::to_string(gameState.player.hp); }
    if (gameState.mode == GameMode::Playing && gameState.paused) { title += " | PAUSED"; }
    if (gameState.mode == GameMode::Result) { title += gameState.resultSuccess ? " | CLEAR" : " | FAILED"; }
    if (title != lastTitle)
    {
        glfwSetWindowTitle(gameWindow, title.c_str());
        lastTitle = title;
    }
}

void Update(float dt)
{
    elapsed += dt;
    if (gameState.mode != lastMode)
    {
        lastMode = gameState.mode;
        screenTime = 0.0f;
    }
    screenTime += dt;
    if (autoPlay) { UpdateAutoPlay(); }
    if (gameState.mode == GameMode::Intro) { UpdateIntro(dt); }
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
    UpdateWindowTitle();
}

// ── 그리기 ──
void DrawScene()
{
    const PlayerState &player = gameState.player;
    Light light = LightForProgress(player.progress, CameraTarget());
    BeginScene(ViewMatrix(), ProjectionMatrix(gameState.framebufferWidth, gameState.framebufferHeight), CameraEye(), light);

    // 1) 불투명 물체: 바닥 → 협곡 → 장애물 → 동물 → 원숭이 → 효과 조각. 반투명 물체는 목록에 모아 둔다.
    DrawWorld(gameState, elapsed);
    DrawParticles();
    // 2) 월드 안내 표시: 맞는 동물 화살표(불투명, 발광)와 사거리 원(반투명 목록에 추가).
    DrawWorldGuides(gameState, elapsed);

    // 3) 반투명 물체: DrawTransparentCube로 모아 둔 것을 먼 것부터(깊이 쓰기 끔).
    DrawTransparentObjects();

    // 4) 미니맵: 오른쪽 아래 영역만 뷰포트·시저로 잡아 위에서 본 직교 투영으로 다시 그린다(실습22).
    bool playing = gameState.mode == GameMode::Playing;
    if (playing && minimapOn) { DrawMinimapWorld(gameState, elapsed, light); }

    // 5) UI: 직교 투영, 깊이 검사 끔, 블렌딩.
    BeginUi(gameState.framebufferWidth, gameState.framebufferHeight);
    switch (gameState.mode)
    {
    case GameMode::Title: DrawTitleScreen(gameState); break;
    case GameMode::StageSelect: DrawStageSelect(gameState); break;
    case GameMode::Intro: DrawIntro(gameState); break;
    case GameMode::Playing:
        DrawPlayingHud(gameState);
        if (minimapOn) { DrawMinimapFrame(gameState); }
        DrawTutorialPanel(gameState);
        if (gameState.paused) { DrawPauseMenu(gameState); }
        break;
    case GameMode::Result: DrawResult(gameState, screenTime); break;
    }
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
