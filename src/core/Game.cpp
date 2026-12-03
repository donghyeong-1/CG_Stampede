#include "core/Game.h"
#include "audio/Sound.h"
#include "fx/Particles.h"
#include "logic/AutoPlay.h"
#include "logic/Camera.h"
#include "logic/Picking.h"
#include "logic/Simulation.h"
#include "logic/Stage.h"
#include "model/Models.h"
#include "render/Renderer.h"
#include "ui/Hud.h"

// 바닥·절벽을 그리는 z 범위. 불 위치 계산도 같은 범위를 쓴다.
static constexpr float WORLD_Z_START = -30.0f;
static constexpr float FLOOR_HALF_WIDTH = CANYON_HALF_WIDTH + 0.7f; // 절벽 안쪽 면이 들쭉날쭉하므로 조금 넓게 깐다.
static constexpr float SHAKE_TIME = 0.4f;
static const char *BEST_RECORD_FILE = "best_record.txt"; // 실행 파일 옆에 저장한다.

// ── 전역 상태 ──
static GLFWwindow *gameWindow = nullptr;
static GameState gameState;
static std::vector<FireSpot> fireSpots;
static std::string lastTitle;
static bool autoPlay = false;
static float elapsed = 0.0f;    // 실행 후 지난 시간(초).
static float shakeLeft = 0.0f;  // 남은 흔들림 시간.
static float shakePower = 0.0f; // 흔들림 세기(m).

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

// 바닥·절벽을 그리는 z 끝. 스테이지 길이에 따라 달라진다.
static float WorldZEnd()
{
    return gameState.stageLength + 40.0f;
}

static glm::vec3 CameraTarget()
{
    // 점프·도약·추락으로 높이가 바뀌어도 화면이 출렁이지 않도록 높이 변화는 조금만 따라간다.
    const float baseHeight = 1.3f;
    glm::vec3 target = gameState.player.position;
    target.y = baseHeight + (std::max(target.y, 0.0f) - baseHeight) * 0.25f;
    return target;
}

// 스테이지를 처음 상태로 만들고, 균열 자리를 비운 바닥 조각을 VBO에 다시 올린다.
static void ResetStage()
{
    BuildStage(gameState, gameState.stageIndex);
    std::vector<FloorPiece> pieces;
    float z = WORLD_Z_START;
    for (const Obstacle &obstacle : gameState.obstacles)
    {
        if (obstacle.type != ObstacleType::Crack)
        {
            continue;
        }
        pieces.push_back({z, obstacle.position.z - obstacle.halfSize.z});
        z = obstacle.position.z + obstacle.halfSize.z;
    }
    pieces.push_back({z, WorldZEnd()});
    BuildFloor(pieces, FLOOR_HALF_WIDTH);
    ResetCamera(CameraTarget());
}

// 모든 상태를 초기화하고 Playing으로 전환(재시작 포함).
static void StartGame()
{
    ResetStage();
    gameState.mode = GameMode::Playing;
    gameState.paused = false;
    gameState.newRecord = false;
    shakeLeft = 0.0f;
    PlaySfx(Sfx::Start);
}

void InitGame(GLFWwindow *window, bool autoPlayMode)
{
    gameWindow = window;
    autoPlay = autoPlayMode;
    SetSoundMuted(autoPlay);
    glfwGetFramebufferSize(window, &gameState.framebufferWidth, &gameState.framebufferHeight);
    fireSpots = CanyonFireSpots(CANYON_HALF_WIDTH, WORLD_Z_START, WorldZEnd());
    ResetStage(); // 타이틀 뒤에 보일 장면을 미리 구성.
    gameState.mode = GameMode::Title;

    std::ifstream file(ExecutableFolder() / BEST_RECORD_FILE);
    float best = 0.0f;
    if (file >> best && best > 0.0f)
    {
        gameState.bestTime = best;
    }
}

// ── 입력 ──
void KeyCallback(GLFWwindow *window, int key, int, int action, int)
{
    if (action != GLFW_PRESS)
    {
        return;
    }
    if (key == GLFW_KEY_ESCAPE)
    {
        glfwSetWindowShouldClose(window, GLFW_TRUE);
        return;
    }
    switch (gameState.mode)
    {
    case GameMode::Title:
        if (key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER) { StartGame(); }
        if (key == GLFW_KEY_Q) { glfwSetWindowShouldClose(window, GLFW_TRUE); }
        break;
    case GameMode::Playing:
        if (key == GLFW_KEY_P)
        {
            gameState.paused = !gameState.paused;
            PlaySfx(Sfx::Pause);
        }
        if (key == GLFW_KEY_R) { StartGame(); }
        if (gameState.paused) { break; } // 멈춘 동안에는 조작을 받지 않는다.
        if (key == GLFW_KEY_SPACE) { UseAbility(gameState); }
        if (key == GLFW_KEY_K) { ApplyHurt(gameState, HurtCause::MissedJump); } // 디버그: 피해·복귀·실패 전환 확인.
        break;
    case GameMode::Result:
        if (key == GLFW_KEY_R) { StartGame(); }
        if (key == GLFW_KEY_Q) { glfwSetWindowShouldClose(window, GLFW_TRUE); }
        break;
    }
}

void MouseButtonCallback(GLFWwindow *window, int button, int action, int)
{
    if (button != GLFW_MOUSE_BUTTON_LEFT || action != GLFW_PRESS)
    {
        return;
    }
    if (gameState.mode == GameMode::Playing)
    {
        if (!gameState.paused)
        {
            StartJump(gameState, gameState.hoveredAnimalId); // 조준한 동물이 없으면 아무 일도 없다.
        }
        return;
    }
    UiButton hit = HitButton(gameState.mode, gameState.mouseX, gameState.mouseY, gameState.framebufferWidth,
                             gameState.framebufferHeight);
    if (hit == UiButton::Start || hit == UiButton::Restart) { StartGame(); }
    if (hit == UiButton::Quit) { glfwSetWindowShouldClose(window, GLFW_TRUE); }
}

void CursorPosCallback(GLFWwindow *window, double x, double y)
{
    // GLFW 커서 좌표는 창 좌표. 프레임버퍼 크기와 다를 수 있으므로(DPI) 비율로 변환한다.
    int windowWidth = 1, windowHeight = 1;
    glfwGetWindowSize(window, &windowWidth, &windowHeight);
    gameState.mouseX = static_cast<float>(x * gameState.framebufferWidth / std::max(windowWidth, 1));
    gameState.mouseY = static_cast<float>(y * gameState.framebufferHeight / std::max(windowHeight, 1));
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
static void FinishRecord()
{
    gameState.newRecord = gameState.bestTime <= 0.0f || gameState.time < gameState.bestTime;
    if (!gameState.newRecord)
    {
        return;
    }
    gameState.bestTime = gameState.time;
    if (autoPlay)
    {
        return; // 자동 플레이 기록은 저장하지 않는다.
    }
    std::ofstream file(ExecutableFolder() / BEST_RECORD_FILE);
    file << gameState.bestTime << '\n';
}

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
        if (gameState.resultSuccess) { FinishRecord(); }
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
    // 산불: 화면에 들어올 만한 범위의 나무와 통나무에서만 불꽃·연기를 낸다. 타이틀·결과 화면에서도 계속 탄다.
    glm::vec3 focus = CameraTarget();
    auto visible = [&focus](float z) { return z > focus.z - 14.0f && z < focus.z + 48.0f; };
    for (const FireSpot &spot : fireSpots)
    {
        if (visible(spot.position.z)) { EmitFire(spot.position, spot.scale, dt); }
    }
    for (const Hazard &hazard : gameState.hazards)
    {
        if (hazard.broken || !visible(hazard.position.z)) { continue; }
        for (float offset : {-0.6f, 0.6f}) // 통나무 양쪽에서 탄다.
        {
            EmitFire(hazard.position + glm::vec3(offset * hazard.halfSize.x, hazard.halfSize.y * 2.0f, 0.0f), 0.55f, dt);
        }
    }
    EmitEmbers(focus, dt);

    // 흙먼지: 땅을 딛고 달리는 동물의 뒷발 쪽에서 흙 조각이 튄다. 능력으로 빨라진 동물은 더 많이.
    if (gameState.mode == GameMode::Playing)
    {
        for (const Animal &animal : gameState.animals)
        {
            if (animal.waiting || std::abs(animal.yOffset) > 0.05f || !visible(animal.position.z)) { continue; }
            bool boosted = gameState.player.abilityActive && animal.id == gameState.player.mountedAnimalId;
            float rate = (animal.type == AnimalType::Bison ? 12.0f : 8.0f) * (boosted ? 3.5f : 1.0f);
            EmitDust(animal.position - glm::vec3(0.0f, 0.0f, animal.halfSize.z * 0.8f), rate, dt);
        }
    }
    UpdateParticles(dt);
}

static void UpdateWindowTitle()
{
    std::string title = "STAMPEDE";
    if (gameState.mode == GameMode::Playing) { title += " | HP " + std::to_string(gameState.player.hp); }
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
    if (autoPlay)
    {
        if (gameState.mode == GameMode::Title && elapsed > 1.0f) { StartGame(); }
        AutoPlayStep(gameState);
    }
    if (gameState.mode == GameMode::Playing && !gameState.paused) { UpdatePlaying(dt); }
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
    BeginScene(ViewMatrix(), ProjectionMatrix(gameState.framebufferWidth, gameState.framebufferHeight), CameraEye(),
               LightForProgress(player.progress, CameraTarget()));

    // 1) 불투명 물체: 바닥(균열 자리는 비어 있다) → 균열 구덩이 → 협곡 → 장애물 → 동물 → 원숭이 → 효과 조각.
    DrawFloor();
    for (const Obstacle &obstacle : gameState.obstacles)
    {
        if (obstacle.type == ObstacleType::Crack) { DrawCrackPit(obstacle, FLOOR_HALF_WIDTH); }
    }
    DrawCanyonWalls(CANYON_HALF_WIDTH, WORLD_Z_START, WorldZEnd());
    DrawExitMarker(gameState.stageLength, CANYON_HALF_WIDTH);
    for (const Obstacle &obstacle : gameState.obstacles)
    {
        if (obstacle.type == ObstacleType::Rock) { DrawRockWall(obstacle, gameState.time); }
    }
    for (const Hazard &hazard : gameState.hazards)
    {
        if (!hazard.broken) { DrawBurningLog(hazard, elapsed); }
    }
    for (const Animal &animal : gameState.animals)
    {
        bool boosted = player.abilityActive && animal.id == player.mountedAnimalId;
        DrawAnimal(animal, animal.id == gameState.hoveredAnimalId, boosted);
    }
    // 복귀 직후 무적 시간에는 원숭이를 깜빡여 알린다.
    bool blinkHidden = player.invincibleLeft > 0.0f && std::fmod(player.invincibleLeft * 10.0f, 2.0f) < 1.0f;
    if (!blinkHidden && player.position.y > -6.0f)
    {
        DrawMonkey(player.position, elapsed, player.isJumping);
    }
    DrawParticles();

    // 2) 반투명 물체: DrawTransparentCube로 모아 둔 것을 먼 것부터(깊이 쓰기 끔).
    DrawTransparentObjects();

    // 3) UI: 직교 투영, 깊이 검사 끔, 블렌딩.
    BeginUi(gameState.framebufferWidth, gameState.framebufferHeight);
    if (gameState.mode == GameMode::Title) { DrawTitle(gameState); }
    if (gameState.mode == GameMode::Playing) { DrawPlayingHud(gameState); }
    if (gameState.mode == GameMode::Result) { DrawResult(gameState); }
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
