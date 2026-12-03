// STAMPEDE 협곡 탈출 — 진입점. 실습14의 main 순서를 따른다:
// GLFW/GLEW 초기화 → 콜백 등록 → 셰이더·버퍼·텍스처 준비 → (입력 → 갱신 → 그리기) 반복 → 해제.
#include "core/Game.h"
#include "logic/AutoPlay.h"
#include "render/Renderer.h"
#include <cctype>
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

// 실행 옵션(검증용. 옵션 없이 실행하면 일반 게임):
//   --selftest             창 없이 규칙을 검증하고 종료한다(실패 수가 종료 코드).
//   --savetest <파일>       저장 파일 쓰기·읽기를 그 파일로 왕복 확인하고 종료한다(실패 수가 종료 코드).
//   --autoplay             타이틀 → 스테이지 선택 → 인트로를 스스로 넘기고 플레이한다(소리 끔, 저장 안 함).
//   --stage <1|2|3|t>      그 스테이지로 바로 인트로를 시작한다(--autoplay·--screen과 함께 쓰면 그 스테이지).
//   --screen <이름>         그 화면을 바로 띄운다: title, select, intro, countdown, play, pause, result(성공, 별 2개), result-full(별 3개), fail(실패),
//                          fail-jump / -crack / -rock / -log / -fire / -water(피해 원인별 실패 화면), tutorial,
//                          tutorial-dodge / -mount / -leap / -charge(훈련장 그 단계로 바로, 패널 닫음).
//                          화면을 지정하면 저장 파일을 쓰지 않는다.
//   --window <폭> <높이>    창 크기(기본 1280 × 720).
//   --shot <초> <파일.bmp>  실행 후 해당 시각의 화면을 저장한다(여러 번 지정 가능).
//   --exit-after <초>      해당 시각에 종료한다.
//   --showcase [카메라] [바닥]  동물·장애물 전시 장면(카메라 0~4, 바닥 텍스처 0~2. 생략하면 0).
int main(int argc, char **argv)
{
    std::vector<Shot> shots;
    LaunchOptions options;
    int windowWidth = WINDOW_WIDTH, windowHeight = WINDOW_HEIGHT;
    double exitAfter = -1.0;
    int showcaseView = -1, showcaseFloor = 0; // --showcase [카메라 번호] [바닥 텍스처 번호]
    for (int i = 1; i < argc; ++i)
    {
        std::string arg = argv[i];
        if (arg == "--selftest") { return RunSelfTest(); }
        if (arg == "--savetest" && i + 1 < argc) { return RunSaveTest(argv[i + 1]); }
        if (arg == "--autoplay") { options.autoPlay = true; }
        if (arg == "--stage" && i + 1 < argc)
        {
            options.stage = ParseStage(argv[++i]);
            if (options.stage < 0) { std::cerr << "--stage: 1, 2, 3, t 중 하나\n"; }
        }
        if (arg == "--screen" && i + 1 < argc) { options.screen = argv[++i]; }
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
    GLFWwindow *window = glfwCreateWindow(windowWidth, windowHeight, "STAMPEDE", nullptr, nullptr);
    if (!window)
    {
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window); // OpenGL 함수를 호출하기 전에 현재 컨텍스트 지정.
    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK)
    {
        std::cerr << "GLEW initialization failed\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }
    glfwSwapInterval(1);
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

    double lastTime = glfwGetTime();
    const double startTime = lastTime;
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        double currentTime = glfwGetTime();
        float dt = static_cast<float>(std::min(currentTime - lastTime, 0.1)); // 긴 프레임 지연은 0.1초로 제한.
        lastTime = currentTime;
        InputProcess(window, dt);
        Update(dt);
        DrawScene();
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
    }
    DeleteShaderBuffer(); // 현재 OpenGL 컨텍스트가 살아 있을 때 해제.
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
