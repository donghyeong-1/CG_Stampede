// [공통] 게임 진행: 입력 → 갱신 → 그리기와 상태 전환(Title/Playing/Result).
// 실습14의 main 루프(glfwPollEvents → dt → InputProcess → Update → DrawScene → glfwSwapBuffers)가 부르는 함수들이다.
// 상태 전환 규칙: 마우스 좌클릭은 Title/Result에서는 버튼, Playing에서는 점프로 해석한다.
// 규칙 자체(점프·능력·충돌)는 logic/Simulation에 있고, 여기서는 입력·화면·효과·소리를 연결한다.
#pragma once
#include "core/GameState.h"

// 셰이더·버퍼·텍스처를 만든 뒤 한 번 호출한다. 스테이지를 만들고 최고 기록을 읽어 타이틀 화면으로 둔다.
// autoPlay: 검증용(--autoplay). 스스로 시작하고 플레이하며, 소리를 끄고 최고 기록을 저장하지 않는다.
void InitGame(GLFWwindow *window, bool autoPlay);

void InputProcess(GLFWwindow *window, float dt); // A/D 조향처럼 누르고 있는 키(glfwGetKey 폴링).
void Update(float dt);                           // 자동 플레이 → 규칙 → 효과·화면 흔들림 → 창 제목.
void DrawScene();                                // 월드(불투명 → 반투명) → UI.

// GLFW 콜백(한 번 누르는 키·클릭·커서·창 크기).
void KeyCallback(GLFWwindow *window, int key, int scancode, int action, int mods);
void MouseButtonCallback(GLFWwindow *window, int button, int action, int mods);
void CursorPosCallback(GLFWwindow *window, double x, double y);
void FramebufferSizeCallback(GLFWwindow *window, int width, int height);

// 전시 장면(--showcase): 동물·장애물을 한 화면에 늘어놓고 카메라를 view 번 자리에 고정한다. UI는 그리지 않는다.
void StartShowcase(int view, int floorTexture);

// 지금 그려진 화면(백 버퍼)을 24비트 BMP로 저장한다. 버퍼를 교체하기 전에 호출한다.
bool SaveScreenshot(const std::string &path);
