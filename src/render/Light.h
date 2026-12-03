// [장수현] 조명. 수업의 점광원(lightPos) 식을 그대로 쓰고, 광원을 플레이어 기준으로 높고 먼 곳에 두어
// 장면 전체를 거의 같은 방향에서 비추게 한다(방향광처럼 보인다). 진행도(0~1)에 따라 광원이 하늘에서 호를 그리며 움직이고
// lightColor의 색·세기가 바뀐다(실습26 광원 공전, 실습27·29 색·세기). 스테이지마다 해의 길·색·안개가 다르다(src/model/Sky.cpp).
// 주 광원 밖에 가까운 불 MAX_FIRE_LIGHTS개를 보조 점광원으로 넘긴다(산란 반사만, 거리 감쇠).
#pragma once
#include "core/Config.h"
#include "core/Platform.h"

constexpr int MAX_FIRE_LIGHTS = 4; // shaders/fragment.glsl의 MAX_FIRES와 같아야 한다.

// BeginScene이 셰이더에 한 번 넘기는 조명·안개 값 묶음.
struct Light
{
    glm::vec3 position{0};             // lightPos(월드 좌표).
    glm::vec3 color{1};                // lightColor(세기가 곱해진 색).
    float ambient = AMBIENT_STRENGTH;  // ambientStrength. 밤 스테이지는 높여 어둠 속에서도 길과 동물이 보이게 한다.
    glm::vec3 fogColor{0.6f};          // 안개색(지평선 하늘색과 같다).
    float fogStart = 25.0f;            // 안개가 시작되는 거리(m).
    float fogRange = 70.0f;            // 안개가 0 → 1로 짙어지는 거리(m).
    float fogMax = 0.6f;               // 가장 먼 곳에서 섞이는 최대 비율(0이면 안개 없음).
    int fireCount = 0;                 // 불빛 수(0 ~ MAX_FIRE_LIGHTS).
    glm::vec3 firePos[MAX_FIRE_LIGHTS]{};
    glm::vec3 fireColor[MAX_FIRE_LIGHTS]{}; // 세기가 곱해진 불빛 색.
};

// 방위각·고도(도)를 하늘의 방향(정규화)으로 바꾼다. 방위각 0 = 출구 쪽(+Z), 90 = 화면 오른쪽 너머(-X),
// 180 = 출발 쪽(-Z), -90 = 카메라 쪽(+X). 고도 0 = 지평선, 90 = 머리 위.
inline glm::vec3 SkyDirection(float azimuthDeg, float elevationDeg)
{
    float azimuth = glm::radians(azimuthDeg), elevation = glm::radians(elevationDeg);
    return glm::vec3(-std::sin(azimuth) * std::cos(elevation), std::sin(elevation), std::cos(azimuth) * std::cos(elevation));
}
