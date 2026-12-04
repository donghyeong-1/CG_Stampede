// [김동형] 쿼터뷰 카메라와 화면 좌표 → 월드 레이 변환.
// 실습19·20처럼 전역 변수 cameraPos / cameraTarget / cameraUp을 두고 glm::lookAt, glm::perspective로 행렬을 만든다.
// 탑승 동물을 지수 보간으로 추적하고, 사선 오프셋으로 진행 방향을 비스듬히 보여 준다.
#pragma once
#include "core/Platform.h"

struct Ray
{
    glm::vec3 origin{0};
    glm::vec3 direction{0, 0, 1}; // 정규화.
};

// 카메라 위치·바라보는 점·위쪽 방향. ResetCamera / FollowCamera / SetCameraShake가 갱신한다(읽기 전용으로 쓴다).
extern glm::vec3 cameraPos;
extern glm::vec3 cameraTarget;
extern glm::vec3 cameraUp;

// 꺾이는 길: 추적점(target)은 월드 좌표, yaw는 지금 구간의 방향각(라디안, 0 = +Z, model/Track의 PlayerLegYaw).
// 눈의 오프셋과 시선 앞쪽은 구간 안의 값(CAMERA_OFFSET 등)을 방향각만큼 y축으로 돌려 더한다.
// 추적 대상 위치·방향으로 카메라를 바로 옮긴다(시작·재시작·복귀처럼 순간 이동할 때. 보간을 끊는다).
void ResetCamera(const glm::vec3 &target, float yaw = 0.0f);
// 추적 대상 쪽으로 지수 보간으로 부드럽게 따라간다. 방향각도 같은 방식으로 CAMERA_TURN_RATE 빠르기로 돌린다(프레임 속도와 무관).
void FollowCamera(const glm::vec3 &target, float dt, float yaw = 0.0f);
// 갈림길 앞 시선(V7): 다음 갈림길이 CAMERA_FORK_VIEW_DISTANCE 안이면 forkAhead = true. 시선을 진행 방향으로 조금 더 앞으로
// 옮겨(눈은 그대로) 갈림길 벽의 표지판이 멀리서 보이게 한다. CAMERA_FORK_VIEW_TIME초에 걸쳐 부드럽게 옮기고, 지나면 되돌린다.
void UpdateForkView(bool forkAhead, float dt);
// 옮김 진행(0 ~ 1)을 바로 정한다(시작·재시작·검사용). ForkView는 지금 값.
void SetForkView(float amount);
float ForkView();
// 지금 카메라의 방향각(보간 중인 값). 미니맵이 위쪽을 진행 방향으로 돌릴 때 쓴다.
float CameraYaw();
// 화면 흔들림 오프셋(매 프레임 지정, 0이면 없음). 눈 위치와 바라보는 점에 함께 더한다.
void SetCameraShake(const glm::vec3 &offset);
glm::vec3 CameraEye();
glm::mat4 ViewMatrix();
glm::mat4 ProjectionMatrix(int framebufferWidth, int framebufferHeight);
// 프레임버퍼 픽셀(좌상단 원점) → 월드 레이. 창 크기가 바뀌어도 해당 프레임버퍼 크기를 그대로 사용한다.
Ray ScreenRay(float mouseX, float mouseY, int framebufferWidth, int framebufferHeight);
