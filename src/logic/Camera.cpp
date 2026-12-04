#include "logic/Camera.h"
#include "core/Config.h"

static const glm::vec3 CAMERA_OFFSET{4.0f, 8.0f, -9.0f};    // 추적점에서 눈까지: 진행 방향(+Z) 뒤쪽·위쪽·옆(실습20 쿼터뷰 오프셋).
static const glm::vec3 CAMERA_LOOK_AHEAD{0.0f, 0.0f, 3.0f}; // 시선은 추적점보다 진행 방향 앞쪽을 향한다.
// 갈림길 앞(V7): 시선을 진행 방향으로 이만큼 더 앞으로 옮긴다. 눈은 그대로 두고 바라보는 점만 옮기므로 내려다보는 각도가
// 32°에서 28°로 줄어 화면 위 가장자리가 수평 아래 약 5.5°까지 올라가고(갈림길 벽의 표지판이 30m 앞부터 보인다), 원숭이는
// 화면 위에서 64% → 74% 자리로 내려가 아래 4분의 1 선 안에 남는다. 눈이 움직이지 않아 절벽 속·가림 검사와 상관없다.
static const glm::vec3 CAMERA_FORK_LOOK_AHEAD{0.0f, 0.0f, 2.5f};

glm::vec3 cameraPos{0.0f};
glm::vec3 cameraTarget{0.0f};
glm::vec3 cameraUp{0.0f, 1.0f, 0.0f};

static glm::vec3 cameraFocus{0.0f}; // 지수 보간으로 따라가는 추적점(탑승 동물 근처).
static glm::vec3 cameraShake{0.0f}; // 화면 흔들림 오프셋.
static float cameraYaw = 0.0f;      // 지수 보간으로 따라가는 방향각(라디안). 꺾이는 길에서 구간의 방향을 따라 돈다.
static float forkView = 0.0f;       // 갈림길 앞 시선 옮김의 진행(0 ~ 1). UpdateForkView가 CAMERA_FORK_VIEW_TIME에 걸쳐 옮긴다.

// 추적점·방향각·흔들림에서 cameraPos / cameraTarget을 다시 계산한다.
static void UpdateCameraVectors()
{
    // 구간 안의 오프셋을 방향각만큼 y축으로 돌린다: 어느 방향으로 꺾여도 카메라는 진행 방향의 뒤·왼쪽 위에 있다.
    glm::mat4 turn = glm::rotate(glm::mat4(1.0f), cameraYaw, glm::vec3(0.0f, 1.0f, 0.0f));
    glm::vec3 offset = glm::vec3(turn * glm::vec4(CAMERA_OFFSET, 0.0f));
    // 갈림길 앞 시선 옮김은 smoothstep(3k² - 2k³)으로 시작과 끝을 부드럽게 한다(멀미 나지 않게).
    float ease = forkView * forkView * (3.0f - 2.0f * forkView);
    glm::vec3 lookAhead = glm::vec3(turn * glm::vec4(CAMERA_LOOK_AHEAD + CAMERA_FORK_LOOK_AHEAD * ease, 0.0f));
    // 흔들림은 추적·회전을 마친 뒤 마지막에 더한다(흔들림이 보간에 섞여 끌려다니지 않게).
    cameraPos = cameraFocus + offset + cameraShake;
    cameraTarget = cameraFocus + lookAhead + cameraShake;
}

// 각도 차이를 -π ~ π로(359°에서 1°로 갈 때 2°만 돌도록).
static float WrapAngle(float angle)
{
    const float pi = glm::pi<float>();
    while (angle > pi) { angle -= 2.0f * pi; }
    while (angle < -pi) { angle += 2.0f * pi; }
    return angle;
}

void ResetCamera(const glm::vec3 &target, float yaw)
{
    cameraFocus = target;
    cameraYaw = yaw;
    UpdateCameraVectors();
}

void FollowCamera(const glm::vec3 &target, float dt, float yaw)
{
    float blend = 1.0f - std::exp(-CAMERA_FOLLOW_SPEED * dt); // 프레임 속도와 무관한 보간 비율.
    cameraFocus += (target - cameraFocus) * blend;
    // 방향각도 같은 꼴의 보간: 남은 각도의 (1 - e^(-rate·dt))만큼 돈다. 0.4초면 95%를 돈다.
    float turnBlend = 1.0f - std::exp(-CAMERA_TURN_RATE * dt);
    cameraYaw = WrapAngle(cameraYaw + WrapAngle(yaw - cameraYaw) * turnBlend);
    UpdateCameraVectors();
}

void UpdateForkView(bool forkAhead, float dt)
{
    // 일정한 빠르기로 0 ↔ 1을 오간다(CAMERA_FORK_VIEW_TIME초에 끝까지). 보간 모양은 UpdateCameraVectors의 smoothstep.
    float step = dt / CAMERA_FORK_VIEW_TIME;
    forkView = forkAhead ? std::min(1.0f, forkView + step) : std::max(0.0f, forkView - step);
    UpdateCameraVectors();
}

void SetForkView(float amount)
{
    forkView = std::clamp(amount, 0.0f, 1.0f);
    UpdateCameraVectors();
}

float ForkView()
{
    return forkView;
}

float CameraYaw()
{
    return cameraYaw;
}

void SetCameraShake(const glm::vec3 &offset)
{
    cameraShake = offset;
    UpdateCameraVectors();
}

glm::vec3 CameraEye()
{
    return cameraPos;
}

glm::mat4 ViewMatrix()
{
    return glm::lookAt(cameraPos, cameraTarget, cameraUp);
}

glm::mat4 ProjectionMatrix(int framebufferWidth, int framebufferHeight)
{
    // 화면비는 프레임버퍼 크기에서 구한다(창 크기를 바꾸면 함께 바뀐다).
    float aspect = static_cast<float>(std::max(framebufferWidth, 1)) / std::max(framebufferHeight, 1);
    return glm::perspective(glm::radians(CAMERA_FOV_DEG), aspect, 0.1f, 200.0f);
}

Ray ScreenRay(float mouseX, float mouseY, int framebufferWidth, int framebufferHeight)
{
    // 그릴 때는 정점 v가 Vclip = P·V·M·v → (÷w) NDC → 화면 픽셀 순서로 바뀐다.
    // 피킹은 이 좌표 변환 파이프라인을 거꾸로 간다: 화면 픽셀 → NDC → (P·V)⁻¹ → ÷w → 월드 좌표.
    float width = static_cast<float>(std::max(framebufferWidth, 1));
    float height = static_cast<float>(std::max(framebufferHeight, 1));

    // 1) 화면 픽셀 → NDC(실습14 MousePosition 식). 마우스 y는 아래로 커지므로 뒤집는다.
    float x = mouseX / width * 2.0f - 1.0f;
    float y = 1.0f - mouseY / height * 2.0f;

    // 2) 클립 좌표 → 월드 좌표: P·V의 역행렬을 곱한다(동물마다 다른 M은 레이를 월드에서 쓰므로 빼 둔다).
    glm::mat4 inverseViewProjection = glm::inverse(ProjectionMatrix(framebufferWidth, framebufferHeight) * ViewMatrix());
    glm::vec4 nearClip = inverseViewProjection * glm::vec4(x, y, -1.0f, 1.0f); // NDC z=-1: 근평면.
    glm::vec4 farClip = inverseViewProjection * glm::vec4(x, y, 1.0f, 1.0f);   // NDC z=+1: 원평면.

    // 3) 투영 행렬이 만든 w로 나눠 동차 좌표를 3차원 점으로 되돌린다(원근 나눗셈의 반대).
    glm::vec3 nearPoint = glm::vec3(nearClip) / nearClip.w;
    glm::vec3 farPoint = glm::vec3(farClip) / farClip.w;

    // 4) 근평면 점에서 원평면 점으로 가는 레이.
    return {nearPoint, glm::normalize(farPoint - nearPoint)};
}
