#include "model/Rabbit.h"
#include "render/Renderer.h"

static constexpr float HOP_SPEED = 7.0f;   // 1초에 뛰는 횟수 × π.
static constexpr float HOP_HEIGHT = 0.35f; // 가장 높이 뛰었을 때(m).
static constexpr float RABBIT_SCALE = 1.7f; // 원숭이 옆에서 알아볼 수 있는 크기.
static const glm::vec3 FUR(0.93f, 0.9f, 0.84f);
static const glm::vec3 PINK(0.88f, 0.62f, 0.62f);
static const glm::vec3 DARK(0.2f, 0.12f, 0.08f);

// 몸통: 발 위치에서 뜀 높이만큼 올리고, 뛰는 동안 앞으로 조금 숙인다(+Z가 진행 방향). T · R · S 순서로 크기를 키운다.
static glm::mat4 RabbitBodyModel(const glm::vec3 &position, float hop)
{
    return glm::translate(glm::mat4(1.0f), position + glm::vec3(0.0f, (0.22f + hop * HOP_HEIGHT) * RABBIT_SCALE, 0.0f)) *
           glm::rotate(glm::mat4(1.0f), glm::radians(-12.0f * hop), glm::vec3(1.0f, 0.0f, 0.0f)) *
           glm::scale(glm::mat4(1.0f), glm::vec3(RABBIT_SCALE));
}

// 머리: 몸통 앞 위쪽.
static glm::mat4 RabbitHeadModel(const glm::mat4 &body)
{
    return body * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.16f, 0.2f));
}

// 귀: 머리 위 피벗에서 뒤로 젖힌다(side = -1 왼쪽, +1 오른쪽). 뛸 때 더 젖혀진다.
static glm::mat4 RabbitEarModel(const glm::mat4 &head, float side, float hop)
{
    return head * glm::translate(glm::mat4(1.0f), glm::vec3(side * 0.05f, 0.08f, -0.02f)) *
           glm::rotate(glm::mat4(1.0f), glm::radians(-5.0f - 20.0f * hop), glm::vec3(1.0f, 0.0f, 0.0f)) *
           glm::rotate(glm::mat4(1.0f), glm::radians(side * 8.0f), glm::vec3(0.0f, 0.0f, 1.0f));
}

void DrawRabbitBuddy(const glm::vec3 &position, float time)
{
    float hop = std::abs(std::sin(time * HOP_SPEED)); // 0(땅) ~ 1(가장 높이)
    glm::mat4 body = RabbitBodyModel(position, hop);
    DrawCube(body, {0.0f, 0.0f, 0.0f}, {0.26f, 0.24f, 0.36f}, FUR);
    DrawCube(body, {0.0f, 0.04f, -0.2f}, {0.12f, 0.12f, 0.1f}, glm::vec3(1.0f)); // 꼬리
    DrawCube(body, {0.0f, -0.13f, 0.12f}, {0.2f, 0.06f, 0.1f}, FUR * 0.9f);      // 앞발
    DrawCube(body, {0.0f, -0.12f, -0.12f}, {0.24f, 0.08f, 0.16f}, FUR * 0.9f);   // 뒷발
    glm::mat4 head = RabbitHeadModel(body);
    DrawCube(head, {0.0f, 0.0f, 0.0f}, {0.2f, 0.18f, 0.18f}, FUR);
    DrawCube(head, {0.06f, 0.03f, 0.09f}, {0.035f, 0.035f, 0.02f}, DARK); // 눈
    DrawCube(head, {-0.06f, 0.03f, 0.09f}, {0.035f, 0.035f, 0.02f}, DARK);
    DrawCube(head, {0.0f, -0.02f, 0.1f}, {0.04f, 0.03f, 0.02f}, PINK);    // 코
    for (float side : {-1.0f, 1.0f})
    {
        glm::mat4 ear = RabbitEarModel(head, side, hop);
        DrawCube(ear, {0.0f, 0.16f, 0.0f}, {0.07f, 0.32f, 0.035f}, FUR);
        DrawCube(ear, {0.0f, 0.16f, 0.019f}, {0.035f, 0.25f, 0.005f}, PINK);
    }
}
