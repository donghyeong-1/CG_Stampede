// [공통] 게임 진행: 입력 → 갱신 → 그리기와 화면 흐름(Title → StageSelect → Intro → Playing → Result).
// 실습14의 main 루프(glfwPollEvents → dt → InputProcess → Update → DrawScene → glfwSwapBuffers)가 부르는 함수들이다.
// 메뉴가 떠 있는 화면(타이틀·선택·일시정지·결과)에서는 방향키·Enter와 마우스가 같은 메뉴 항목(ui/Menu)을 고른다.
// 규칙 자체(점프·능력·충돌)는 logic/Simulation에 있고, 여기서는 입력·화면·효과·소리·저장을 연결한다.
#pragma once
#include "core/GameState.h"
#include "core/Save.h"
#include <optional>

// 실행 옵션(main.cpp가 명령줄에서 읽는다). 모두 검증용이며 없으면 일반 게임이다.
struct LaunchOptions
{
    bool autoPlay = false; // --autoplay: 스스로 메뉴를 넘기고 플레이한다. 소리를 끄고 저장하지 않는다.
    int stage = -1;        // --stage: 시작할 스테이지(STAGES 인덱스). -1이면 지정 안 함.
    std::string screen;    // --screen: 바로 띄울 화면(title, select, intro, play, pause, result, fail, tutorial).
    std::string path;      // --path(또는 --testlegs): 자동 플레이가 갈림길 3번에서 고를 방향(예: "LRL", easy, hard). 비우면 탄 동물에 맞는 쪽.
    bool tricks = false;   // --tricks: 자동 플레이가 안전할 때 묘기를 한다(검증용).
    bool record = false;   // --record: 바로 기록 모드로 들어간다.
    std::optional<unsigned int> recordSeed; // 생략하면 매번 새 길을 뽑는다.
    std::optional<Character> character;    // --character: 검증용 캐릭터 선택.
    bool verification = false; // 검증 실행에서는 실제 진행 파일을 건드리지 않는다.
    bool capture = false;      // --capture(V8 영상 캡처): 소리를 켜되 장치 없이 섞고, 실제 마우스·키보드를 무시하며,
                               // 자동 플레이는 사람이 보기 좋은 빠르기로 메뉴를 넘기고 점프할 동물을 미리 조준한다.
};

// 셰이더·버퍼·텍스처를 만든 뒤 한 번 호출한다. 저장 파일을 읽고 타이틀 화면(또는 옵션의 화면)으로 둔다.
void InitGame(GLFWwindow *window, const LaunchOptions &options);

void InputProcess(GLFWwindow *window, float dt); // A/D 조향처럼 누르고 있는 키(glfwGetKey 폴링).
void Update(float dt);                           // 자동 플레이 → 화면별 갱신(인트로·규칙) → 효과·화면 흔들림 → 창 제목.
void DrawScene();                                // 월드(불투명 → 안내 표시 → 반투명) → 미니맵 → UI.

// GLFW 콜백(한 번 누르는 키·클릭·커서·창 크기).
void KeyCallback(GLFWwindow *window, int key, int scancode, int action, int mods);
void MouseButtonCallback(GLFWwindow *window, int button, int action, int mods);
void CursorPosCallback(GLFWwindow *window, double x, double y);
void FramebufferSizeCallback(GLFWwindow *window, int width, int height);

// 전시 장면(--showcase): 동물·장애물을 한 화면에 늘어놓고 카메라를 view 번 자리에 고정한다. UI는 그리지 않는다.
void StartShowcase(int view, int floorTexture);

// 지금 그려진 화면(백 버퍼)을 24비트 BMP로 저장한다. 버퍼를 교체하기 전에 호출한다.
bool SaveScreenshot(const std::string &path);
