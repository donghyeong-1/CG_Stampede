// [장수현] 조명. 수업의 점광원(lightPos) 식을 그대로 쓰고, 광원을 플레이어 기준으로 높고 먼 곳에 두어
// 장면 전체를 거의 같은 방향에서 비추게 한다(방향광처럼 보인다). 진행도(0~1)에 따라 lightColor의 색·세기가 바뀐다(실습27·29).
#pragma once
#include "core/Config.h"
#include "core/Platform.h"

struct Light
{
    glm::vec3 position{0}; // lightPos(월드 좌표).
    glm::vec3 color{1};    // lightColor(세기가 곱해진 색).
};

// focus: 카메라가 따라가는 지점. 광원은 여기서 LIGHT_DIRECTION 쪽으로 LIGHT_DISTANCE만큼 떨어진 곳에 둔다.
inline Light LightForProgress(float progress, const glm::vec3 &focus)
{
    const glm::vec3 LIGHT_DIRECTION(-0.4f, 1.0f, -0.3f); // 바닥에서 광원 쪽 방향(위쪽, 진행 방향 뒤쪽, -X 쪽).
    const glm::vec3 startColor(1.0f, 0.95f, 0.80f);       // 시작: 따뜻한 낮빛.
    const glm::vec3 endColor(1.0f, 0.55f, 0.35f);         // 끝: 산불의 붉은빛.
    float t = std::clamp(progress, 0.0f, 1.0f);
    Light light;
    light.position = focus + glm::normalize(LIGHT_DIRECTION) * LIGHT_DISTANCE;
    light.color = glm::mix(startColor, endColor, t) * glm::mix(LIGHT_INTENSITY_START, LIGHT_INTENSITY_END, t);
    return light;
}
