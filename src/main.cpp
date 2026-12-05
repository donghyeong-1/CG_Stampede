// STAMPEDE 협곡 탈출 — 진입점. 실습14의 main 순서를 따른다:
// GLFW/GLEW 초기화 → 콜백 등록 → 셰이더·버퍼·텍스처 준비 → (입력 → 갱신 → 그리기) 반복 → 해제.
#include "core/Game.h"
#include "audio/Sound.h"
#include "logic/AutoPlay.h"
#include "model/Props.h"
#include "model/TrackTest.h"
#include "render/Renderer.h"
#include <cctype>
#include <charconv>
#include <cstdio>
#include <cstdlib>

// --shot 옵션 하나: time초가 지나면 그 프레임의 화면을 path에 저장한다.
struct Shot
{
    double time;
    std::string path;
    bool done;
};

// --stage 값: 1~3은 본 스테이지(STAGES 인덱스 0~2), t는 훈련장. 잘못된 값은 -1.
static int ParseStage(const std::string &value)
{
    if (value == "t" || value == "T") { return TUTORIAL_STAGE; }
    int number = std::atoi(value.c_str());
    return number >= 1 && number <= PLAY_STAGE_COUNT ? number - 1 : -1;
}

constexpr int TEST_MONITOR_NUMBER = 2; // 검증 실행을 띄울 모니터(1 = 주 모니터).

// 창을 monitorNumber번째 모니터(1부터, glfwGetMonitors 순서. 첫 번째가 주 모니터)의 작업 영역 가운데로 옮긴다.
// 번호가 0이거나 그런 모니터가 없으면 아무것도 하지 않는다(운영체제가 정한 자리).
static void PlaceWindowOnMonitor(GLFWwindow *window, int monitorNumber, int windowWidth, int windowHeight)
{
    int count = 0;
    GLFWmonitor **monitors = glfwGetMonitors(&count);
    if (!monitors || monitorNumber < 1 || monitorNumber > count) { return; }
    int areaX = 0, areaY = 0, areaWidth = 0, areaHeight = 0;
    glfwGetMonitorWorkarea(monitors[monitorNumber - 1], &areaX, &areaY, &areaWidth, &areaHeight);
    // 창이 작업 영역보다 크면 왼쪽 위에 맞추되, 제목 표시줄이 화면 위로 나가지 않게 조금 내린다.
    int x = areaX + std::max((areaWidth - windowWidth) / 2, 0);
    int y = areaY + std::max((areaHeight - windowHeight) / 2, 32);
    glfwSetWindowPos(window, x, y);
}

// ── 영상 캡처(V8, --capture) ──
// 실시간 녹화 대신 게임이 직접 프레임과 소리를 내보낸다: 프레임마다 고정 dt(1 / fps)로 갱신하고, 그린 화면을 glReadPixels로 읽어
// ffmpeg에 파이프로 넘기며(<이름>.mp4, 소리 없음), 섞개가 프레임마다 22050 / fps개 표본을 만들어 <이름>.wav에 쓴다(docs/IMPLEMENTATION_NOTES.md).
struct Capture
{
    bool on = false;
    std::string name;       // 출력 이름(확장자 없이).
    int fps = 30;
    double start = 0.0;     // --capture-start: 이 시각 전의 프레임은 진행만 하고 쓰지 않는다.
    std::string ffmpeg;     // --ffmpeg 또는 환경 변수 STAMPEDE_FFMPEG, 없으면 "ffmpeg".
    FILE *pipe = nullptr;
    int width = 0, height = 0;
    std::vector<unsigned char> pixels;
    std::vector<short> audio;  // 쓸 소리(시작 시각 뒤).
    std::vector<short> scratch; // 이번 프레임에 섞은 소리.
    long long frames = 0, written = 0;
};

// ffmpeg를 열어 RGB 원시 프레임을 받게 한다. cmd.exe가 맨 앞뒤 따옴표를 벗기므로 명령 전체를 따옴표로 한 번 더 감싼다.
static bool OpenCapturePipe(Capture &capture, int width, int height)
{
    capture.width = width;
    capture.height = height;
    std::string command = "\"\"" + capture.ffmpeg + "\" -loglevel error -y -f rawvideo -pix_fmt rgb24 -s " + std::to_string(width) + "x" +
                          std::to_string(height) + " -r " + std::to_string(capture.fps) +
                          " -i - -vf vflip -c:v libx264 -preset veryfast -crf 14 -pix_fmt yuv420p \"" + capture.name + ".mp4\"\"";
    capture.pipe = _popen(command.c_str(), "wb");
    if (!capture.pipe) { std::cerr << "capture: ffmpeg를 열지 못했다 (" << capture.ffmpeg << ")\n"; }
    capture.pixels.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 3);
    return capture.pipe != nullptr;
}

// 지금 그린 화면(백 버퍼, 아래 행부터)을 ffmpeg로 보낸다. 위아래는 ffmpeg의 vflip이 뒤집는다.
static void WriteCaptureFrame(Capture &capture)
{
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, capture.width, capture.height, GL_RGB, GL_UNSIGNED_BYTE, capture.pixels.data());
    fwrite(capture.pixels.data(), 1, capture.pixels.size(), capture.pipe);
}

// 16비트 모노 PCM WAV.
static bool WriteWav(const std::string &path, const std::vector<short> &samples, int rate)
{
    std::ofstream file(std::filesystem::u8path(path), std::ios::binary);
    if (!file) { return false; }
    auto put = [&file](unsigned int value, int bytes) {
        for (int i = 0; i < bytes; ++i) { file.put(static_cast<char>((value >> (8 * i)) & 0xFFu)); }
    };
    unsigned int dataBytes = static_cast<unsigned int>(samples.size() * 2);
    file.write("RIFF", 4);
    put(36 + dataBytes, 4);
    file.write("WAVEfmt ", 8);
    put(16, 4);
    put(1, 2); // PCM
    put(1, 2); // 모노
    put(static_cast<unsigned int>(rate), 4);
    put(static_cast<unsigned int>(rate * 2), 4);
    put(2, 2);
    put(16, 2);
    file.write("data", 4);
    put(dataBytes, 4);
    file.write(reinterpret_cast<const char *>(samples.data()), static_cast<std::streamsize>(dataBytes));
    return static_cast<bool>(file);
}

// 실행 옵션(검증용. 옵션 없이 실행하면 일반 게임):
//   --selftest             창 없이 규칙을 검증하고 종료한다(실패 수가 종료 코드).
//   --proptest             창 없이 스테이지 4개의 구조물이 놓는 규칙(길 안, 높이, 장애물 주변)을 지키는지 검사한다(위반 수가 종료 코드).
//   --savetest <파일>       지정한 이름에서 만든 임시 파일로 저장 왕복을 확인하고 종료한다(실패 수가 종료 코드).
//   --autoplay             타이틀 → 스테이지 선택 → 인트로를 스스로 넘기고 플레이한다(소리 끔, 저장 안 함).
//   --stage <1|2|3|t>      그 스테이지로 바로 인트로를 시작한다(--autoplay·--screen과 함께 쓰면 그 스테이지).
//   --screen <이름>         그 화면을 바로 띄운다: title, select, intro, countdown, play, pause, result(성공, 아기 1마리),
//                          result-rescued-2(3마리 중 2마리), result-full(3마리), fail(실패),
//                          fail-jump / -crack / -rock / -log / -fire / -water / -fork / -oncoming(피해 원인별 실패 화면), tutorial,
//                          tutorial-dodge / -mount / -leap / -charge(훈련장 그 단계로 바로, 패널 닫음),
//                          rescue(아기를 막 구한 장면), oncoming(마주 오는 동물이 막 달려오기 시작), trick-tumble / trick-dance(묘기 중),
//                          aim-near / aim-far / aim-none(마우스를 사거리 안의 동물 / 사거리 밖의 동물 / 빈 곳에 둔 조준 원),
//                          fork-next / fork-next-saved(첫 갈림길 12m 앞의 예고 판, -saved는 아기를 저장에 구해 둔 상태),
//                          record-play(기록 모드 플레이), record-trick(기록 모드 묘기 중, 점수 "+25").
//                          화면을 지정하면 저장 파일을 쓰지 않는다.
//   --window <폭> <높이>    창 크기(기본 1280 × 720).
//   --shot <초> <파일.bmp>  실행 후 해당 시각의 화면을 저장한다(여러 번 지정 가능).
//   --exit-after <초>      해당 시각에 종료한다.
//   --showcase [카메라] [바닥]  동물·장애물 전시 장면(카메라 0~4, 바닥 텍스처 0~2. 생략하면 0).
//   --monitor <번호>        창을 그 모니터에 띄운다(1 = 주 모니터, 2 = 두 번째 …). 검증용 옵션(--autoplay, --screen, --shot,
//                          --exit-after, --fps, --showcase)으로 실행하면 따로 지정하지 않아도 두 번째 모니터에 띄우고
//                          키보드 초점을 가져가지 않는다(작업 중인 주 모니터를 가리지 않게). 모니터가 하나뿐이면 그대로 띄운다.
//   --path <경로>           자동 플레이가 갈림길 3번에서 고를 방향(예: LRL. L = 왼쪽, R = 오른쪽). easy면 늘 쉬운 길, hard면 늘 험한 길
//                          (험한 길에서는 아기 쪽으로 붙어 구한다). 없으면 탄 동물에 맞는 쪽. C(영상용)는 아직 피해를 받지 않았으면
//                          가운데로 가서 갈림길 바위에 부딪힌다(그 뒤에는 기본 쪽).
//   --tricks               자동 플레이가 앞쪽이 안전할 때 묘기(덤블링·춤)를 한다(검증용. 없으면 묘기를 쓰지 않는다).
//                          --testlegs는 같은 뜻의 옛 이름이다(규칙 쪽 구간이 들어오기 전의 화면 검증용 옵션이었다).
//   --soundtest            창 없이 모든 효과음을 불러(파일 / 합성 / 없음) 길이·최대 진폭을 출력하고, 섞개를 소리 없이 2초 돌려
//                          닫히는지 확인한다(실패 수가 종료 코드). 소리 파일은 assets/sounds/<이름>.wav(16비트 PCM).
//   --tracktest            창 없이 꺾이는 길을 검사한다: 구간 행렬, 꺾인 구간의 피킹(왼쪽·오른쪽), 꺾는 동안 카메라가 바위 속에
//                          들어가거나 탄 동물이 가려지는지(실패 수가 종료 코드).
//   --fps                  수직 동기를 끄고 프레임 시간을 잰다. 처음 1초는 버리고, 끝날 때 평균·95번째 백분위·최댓값(ms)과
//                          프레임당 그리기 호출 수를 출력한다(성능 전후 비교용. --autoplay --exit-after와 함께 쓴다).
//   --record [시드]        기록 인트로에서 시작한다. 시드는 0부터 입력할 수 있다.
//   --character <monkey|rabbit>  검증 실행의 캐릭터를 선택한다.
//   --capture <이름> [fps]  영상 캡처(V8): 고정 dt = 1 / fps(기본 30)로 진행하며 <이름>.mp4(화면, ffmpeg)와 <이름>.wav(소리)를 쓴다.
//                          --exit-after와 함께 쓴다(시각은 프레임 수로 센다). --capture-start <초>는 그 전의 프레임을 쓰지 않는다.
//                          ffmpeg 경로는 --ffmpeg <경로> 또는 환경 변수 STAMPEDE_FFMPEG.
int main(int argc, char **argv)
{
    std::vector<Shot> shots;
    LaunchOptions options;
    Capture capture;
    char *ffmpegEnv = nullptr;
    size_t ffmpegEnvLength = 0;
    if (_dupenv_s(&ffmpegEnv, &ffmpegEnvLength, "STAMPEDE_FFMPEG") == 0 && ffmpegEnv) { capture.ffmpeg = ffmpegEnv; }
    free(ffmpegEnv);
    if (capture.ffmpeg.empty()) { capture.ffmpeg = "ffmpeg"; }
    int windowWidth = WINDOW_WIDTH, windowHeight = WINDOW_HEIGHT;
    double exitAfter = -1.0;
    int showcaseView = -1, showcaseFloor = 0; // --showcase [카메라 번호] [바닥 텍스처 번호]
    bool measureFps = false;                  // --fps
    int monitorNumber = 0;                    // --monitor <번호>. 0이면 지정하지 않음.
    for (int i = 1; i < argc; ++i)
    {
        std::string arg = argv[i];
        if (arg == "--selftest") { return RunSelfTest(); }
        if (arg == "--proptest") { return RunPropTest(); }
        if (arg == "--savetest")
        {
            if (i + 1 < argc && argv[i + 1][0] != '\0' && std::string(argv[i + 1]).rfind("--", 0) != 0)
            {
                return RunSaveTest(argv[i + 1]);
            }
            std::cerr << "--savetest: 검사용 파일 이름을 지정하세요\n";
            return 2;
        }
        if (arg == "--autoplay") { options.autoPlay = true; }
        if (arg == "--record")
        {
            options.record = true;
            if (i + 1 < argc && std::string(argv[i + 1]).rfind("--", 0) != 0)
            {
                std::string value = argv[++i];
                unsigned int seed = 0;
                auto parsed = std::from_chars(value.data(), value.data() + value.size(), seed);
                if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size())
                {
                    std::cerr << "--record: 시드는 0 이상인 정수\n";
                    return 2;
                }
                options.recordSeed = seed;
            }
        }
        if (arg == "--character")
        {
            std::string value = i + 1 < argc ? argv[++i] : "";
            if (value == "monkey") { options.character = Character::Monkey; }
            else if (value == "rabbit") { options.character = Character::Rabbit; }
            else
            {
                std::cerr << "--character: monkey 또는 rabbit\n";
                return 2;
            }
        }
        if (arg == "--stage" && i + 1 < argc)
        {
            options.stage = ParseStage(argv[++i]);
            if (options.stage < 0) { std::cerr << "--stage: 1, 2, 3, t 중 하나\n"; }
        }
        if (arg == "--screen")
        {
            if (i + 1 >= argc || argv[i + 1][0] == '\0' || std::string(argv[i + 1]).rfind("--", 0) == 0)
            {
                std::cerr << "--screen: 검사용 화면 이름을 지정하세요\n";
                return 2;
            }
            options.screen = argv[++i];
        }
        if ((arg == "--path" || arg == "--testlegs") && i + 1 < argc) { options.path = argv[++i]; }
        if (arg == "--tricks") { options.tricks = true; }
        if (arg == "--tracktest") { return RunTrackTest(); }
        if (arg == "--soundtest") { return RunSoundTest(); }
        if (arg == "--window" && i + 2 < argc)
        {
            windowWidth = std::max(320, std::atoi(argv[i + 1]));
            windowHeight = std::max(240, std::atoi(argv[i + 2]));
            i += 2;
        }
        if (arg == "--shot" && i + 2 < argc)
        {
            shots.push_back({std::atof(argv[i + 1]), argv[i + 2], false});
            i += 2;
        }
        if (arg == "--exit-after" && i + 1 < argc) { exitAfter = std::atof(argv[++i]); }
        if (arg == "--fps") { measureFps = true; }
        if (arg == "--capture" && i + 1 < argc)
        {
            capture.on = true;
            capture.name = argv[++i];
            if (i + 1 < argc && std::isdigit(static_cast<unsigned char>(argv[i + 1][0]))) { capture.fps = std::clamp(std::atoi(argv[++i]), 1, 120); }
        }
        if (arg == "--capture-start" && i + 1 < argc) { capture.start = std::atof(argv[++i]); }
        if (arg == "--ffmpeg" && i + 1 < argc) { capture.ffmpeg = argv[++i]; }
        if (arg == "--monitor" && i + 1 < argc) { monitorNumber = std::atoi(argv[++i]); }
        if (arg == "--showcase")
        {
            showcaseView = 0;
            if (i + 1 < argc && std::isdigit(static_cast<unsigned char>(argv[i + 1][0]))) { showcaseView = std::atoi(argv[++i]); }
            if (i + 1 < argc && std::isdigit(static_cast<unsigned char>(argv[i + 1][0]))) { showcaseFloor = std::atoi(argv[++i]); }
        }
    }

    if (!glfwInit())
    {
        std::cerr << "GLFW initialization failed\n";
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    // 검증 실행(사람이 직접 하는 플레이가 아닌 것)은 두 번째 모니터에 띄우고 초점을 가져가지 않는다.
    bool testRun = options.autoPlay || !options.screen.empty() || !shots.empty() || exitAfter >= 0.0 || measureFps || showcaseView >= 0;
    testRun = testRun || options.record || options.character.has_value() || capture.on;
    options.verification = testRun;
    options.capture = capture.on;
    if (monitorNumber == 0 && testRun) { monitorNumber = TEST_MONITOR_NUMBER; }
    if (testRun)
    {
        glfwWindowHint(GLFW_FOCUSED, GLFW_FALSE);
        glfwWindowHint(GLFW_FOCUS_ON_SHOW, GLFW_FALSE);
    }
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE); // 자리를 잡은 뒤에 보여 준다(주 모니터에 잠깐 떴다 옮겨 가지 않게).
    GLFWwindow *window = glfwCreateWindow(windowWidth, windowHeight, "STAMPEDE", nullptr, nullptr);
    if (!window)
    {
        glfwTerminate();
        return -1;
    }
    PlaceWindowOnMonitor(window, monitorNumber, windowWidth, windowHeight);
    glfwShowWindow(window);
    glfwMakeContextCurrent(window); // OpenGL 함수를 호출하기 전에 현재 컨텍스트 지정.
    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK)
    {
        std::cerr << "GLEW initialization failed\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }
    glfwSwapInterval(measureFps || capture.on ? 0 : 1); // 수직 동기가 켜져 있으면 빠른 프레임도 느린 프레임도 같은 60fps로 보여 잴 수 없다.
    glfwSetKeyCallback(window, KeyCallback);
    glfwSetMouseButtonCallback(window, MouseButtonCallback);
    glfwSetCursorPosCallback(window, CursorPosCallback);
    glfwSetFramebufferSizeCallback(window, FramebufferSizeCallback);

    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(window, &width, &height);
    glViewport(0, 0, width, height);
    make_vertexShaders();
    make_fragmentShaders();
    shaderProgramID = make_shaderProgram();
    if (!shaderProgramID)
    {
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }
    InitBuffer();
    InitTexture();
    InitGame(window, options);
    if (showcaseView >= 0) { StartShowcase(showcaseView, showcaseFloor); }

    if (capture.on && !OpenCapturePipe(capture, width, height))
    {
        DeleteShaderBuffer();
        ShutdownSound();
        glfwDestroyWindow(window);
        glfwTerminate();
        return 3;
    }

    double lastTime = glfwGetTime();
    const double startTime = lastTime;
    std::vector<double> frameMs; // --fps: 프레임마다 걸린 시간(ms).
    double drawCallSum = 0.0;
    double frameStart = lastTime;
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        double currentTime = glfwGetTime();
        float dt = static_cast<float>(std::min(currentTime - lastTime, 0.1)); // 긴 프레임 지연은 0.1초로 제한.
        lastTime = currentTime;
        if (capture.on) // 영상 캡처: 실제 시간 대신 프레임 수로 센 시각과 고정 dt(느린 PC에서도 같은 결과).
        {
            dt = 1.0f / static_cast<float>(capture.fps);
            currentTime = startTime + static_cast<double>(capture.frames + 1) / capture.fps;
        }
        InputProcess(window, dt);
        Update(dt);
        DrawScene();
        if (capture.on)
        {
            // 소리: 이 프레임 끝까지의 표본 수(누적 반올림)만큼 섞는다. 30fps면 프레임마다 735개.
            ++capture.frames;
            long long total = capture.frames * SOUND_SAMPLE_RATE / capture.fps;
            capture.scratch.clear();
            MixOffline(capture.scratch, static_cast<int>(total - capture.written));
            capture.written = total;
            if (currentTime - startTime > capture.start + 1e-6)
            {
                WriteCaptureFrame(capture);
                capture.audio.insert(capture.audio.end(), capture.scratch.begin(), capture.scratch.end());
            }
        }
        for (Shot &shot : shots) // 검증용 화면 저장은 버퍼를 교체하기 전에 한다.
        {
            if (!shot.done && currentTime - startTime >= shot.time)
            {
                shot.done = true;
                std::cout << (SaveScreenshot(shot.path) ? "saved " : "failed to save ") << shot.path << std::endl;
            }
        }
        if (exitAfter >= 0.0 && currentTime - startTime >= exitAfter) { glfwSetWindowShouldClose(window, GLFW_TRUE); }
        glfwSwapBuffers(window);
        if (measureFps)
        {
            double frameEnd = glfwGetTime();
            if (frameEnd - startTime > 1.0) // 처음 1초(읽어 들이기, 첫 그리기)는 버린다.
            {
                frameMs.push_back((frameEnd - frameStart) * 1000.0);
                drawCallSum += drawCallCount;
            }
            frameStart = frameEnd;
            drawCallCount = 0;
        }
    }
    if (measureFps && !frameMs.empty())
    {
        std::sort(frameMs.begin(), frameMs.end());
        double sum = 0.0;
        for (double ms : frameMs) { sum += ms; }
        size_t count = frameMs.size();
        std::printf("FRAME frames=%zu avg=%.3fms p95=%.3fms max=%.3fms draws=%.0f\n", count, sum / static_cast<double>(count),
                    frameMs[std::min(count - 1, static_cast<size_t>(static_cast<double>(count) * 0.95))], frameMs.back(),
                    drawCallSum / static_cast<double>(count));
    }
    if (capture.on)
    {
        int status = _pclose(capture.pipe);
        bool wav = WriteWav(capture.name + ".wav", capture.audio, SOUND_SAMPLE_RATE);
        std::printf("CAPTURE frames=%lld written=%.2fs video=%s audio=%s\n", capture.frames,
                    static_cast<double>(capture.audio.size()) / SOUND_SAMPLE_RATE, status == 0 ? "ok" : "fail", wav ? "ok" : "fail");
    }
    DeleteShaderBuffer(); // 현재 OpenGL 컨텍스트가 살아 있을 때 해제.
    ShutdownSound();      // 섞개 스레드를 멈추고 소리 장치를 닫는다.
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
