// [공통] 게임 진행: 입력 → 갱신 → 그리기와 화면 흐름(Title → StageSelect → Intro → Playing → Result).
// 실습14의 main 루프(glfwPollEvents → dt → InputProcess → Update → DrawScene → glfwSwapBuffers)가 부르는 함수들이다.
// 메뉴가 떠 있는 화면(타이틀·선택·일시정지·결과)에서는 방향키·Enter와 마우스가 같은 메뉴 항목(ui/Menu)을 고른다.
// 규칙 자체(점프·능력·충돌)는 logic/Simulation에 있고, 여기서는 입력·화면·효과·소리·저장을 연결한다.
#pragma once
#include "core/GameState.h"

// 실행 옵션(main.cpp가 명령줄에서 읽는다). 모두 검증용이며 없으면 일반 게임이다.
struct LaunchOptions
{
    bool autoPlay = false; // --autoplay: 스스로 메뉴를 넘기고 플레이한다. 소리를 끄고 저장하지 않는다.
    int stage = -1;        // --stage: 시작할 스테이지(STAGES 인덱스). -1이면 지정 안 함.
    std::string screen;    // --screen: 바로 띄울 화면(title, select, intro, play, pause, result, fail, tutorial).
    std::string testLegs;  // --testlegs: 화면 검증용 꺾이는 길(예: "LRL"). 스테이지를 같은 길이의 구간 4개로 나누고
                           // 갈림길 3번의 방향을 정한다. 규칙은 곧은 길 그대로 돈다(plan_v3.md 3장 화면 작업의 검증용).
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

// 저장 파일(글자 파일, 줄마다 이름과 값) 읽기·쓰기. 읽기에 실패하면 save를 바꾸지 않고 false.
bool ReadSaveFile(const std::filesystem::path &path, SaveData &save);
bool WriteSaveFile(const std::filesystem::path &path, const SaveData &save);
// 검증용(--savetest): 예시 값을 path에 쓰고 다시 읽어 같은지 확인한다. 실패 수를 반환한다.
int RunSaveTest(const std::string &path);
