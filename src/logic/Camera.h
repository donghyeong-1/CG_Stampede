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

// 추적 대상 위치로 카메라를 바로 옮긴다(시작·재시작).
void ResetCamera(const glm::vec3 &target);
// 추적 대상 쪽으로 지수 보간으로 부드럽게 따라간다(프레임 속도와 무관).
void FollowCamera(const glm::vec3 &target, float dt);
// 화면 흔들림 오프셋(매 프레임 지정, 0이면 없음). 눈 위치와 바라보는 점에 함께 더한다.
void SetCameraShake(const glm::vec3 &offset);
glm::vec3 CameraEye();
glm::mat4 ViewMatrix();
glm::mat4 ProjectionMatrix(int framebufferWidth, int framebufferHeight);
// 프레임버퍼 픽셀(좌상단 원점) → 월드 레이. 창 크기가 바뀌어도 해당 프레임버퍼 크기를 그대로 사용한다.
Ray ScreenRay(float mouseX, float mouseY, int framebufferWidth, int framebufferHeight);
