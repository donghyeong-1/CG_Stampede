#include "model/Rabbit.h"
#include "model/Models.h"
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
    // 오른쪽부터 적용: 토끼 크기를 맞추고(S) → 몸을 기울이고(R) → 도약 높이를 더한 자리로 옮긴다(T).
    return glm::translate(glm::mat4(1.0f), position + glm::vec3(0.0f, (0.22f + hop * HOP_HEIGHT) * RABBIT_SCALE, 0.0f)) *
           glm::rotate(glm::mat4(1.0f), glm::radians(-12.0f * hop), glm::vec3(1.0f, 0.0f, 0.0f)) *
           glm::scale(glm::mat4(1.0f), glm::vec3(RABBIT_SCALE));
}

// 머리: 몸통 앞 위쪽.
static glm::mat4 RabbitHeadModel(const glm::mat4 &body)
{
    // 오른쪽부터 적용: 몸통에서 머리 자리로 옮기고(T) → 몸통의 부모 행렬을 적용한다.
    return body * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.16f, 0.2f));
}

// 귀: 머리 위 피벗에서 뒤로 젖힌다(side = -1 왼쪽, +1 오른쪽). 뛸 때 더 젖혀진다.
static glm::mat4 RabbitEarModel(const glm::mat4 &head, float side, float hop)
{
    // 오른쪽부터 적용: 귀를 좌우로 벌리고(Rz) → 앞뒤로 기울이고(Rx) → 귀 뿌리로 옮겨(T) 머리에 붙인다.
    return head * glm::translate(glm::mat4(1.0f), glm::vec3(side * 0.05f, 0.08f, -0.02f)) *
           glm::rotate(glm::mat4(1.0f), glm::radians(-5.0f - 20.0f * hop), glm::vec3(1.0f, 0.0f, 0.0f)) *
           glm::rotate(glm::mat4(1.0f), glm::radians(side * 8.0f), glm::vec3(0.0f, 0.0f, 1.0f));
}

// 토끼 한 마리(상자 21개, 원숭이·아기 동물과 같은 세밀함): 몸통·가슴 털·꼬리·앞발 둘·뒷발 둘 → 머리·주둥이 털·코·입·
// 눈(검은 눈 + 흰 반짝임)·볼 → 귀 두 개(안쪽 분홍). 좌표는 몸통 좌표계(RABBIT_SCALE 배 하기 전 크기).
// pawUp > 0이면 오른쪽 앞발을 머리 옆 앞쪽으로 들어 앞을 가리킨다(값 = 드는 정도 0~1, 훈련장 안내자).
static void DrawRabbit(const glm::mat4 &body, float earMotion, float pawUp = 0.0f)
{
    const glm::vec3 white(0.99f, 0.98f, 0.96f), cheek(0.97f, 0.62f, 0.64f);
    DrawCube(body, {0.0f, 0.0f, 0.0f}, {0.26f, 0.24f, 0.36f}, FUR);                 // 몸통
    DrawCube(body, {0.0f, -0.01f, 0.181f}, {0.15f, 0.15f, 0.01f}, white);           // 가슴 털
    DrawCube(body, {0.0f, 0.04f, -0.2f}, {0.12f, 0.12f, 0.1f}, white);              // 꼬리
    for (float side : {-1.0f, 1.0f})
    {
        if (side > 0.0f && pawUp > 0.0f)
        {
            // 든 앞발: 가슴 앞에서 머리 옆 앞쪽으로(pawUp만큼) 올라가며 앞으로 뻗는다.
            DrawCube(body, {side * 0.07f, -0.13f + 0.27f * pawUp, 0.13f + 0.13f * pawUp}, {0.065f, 0.06f + 0.08f * pawUp, 0.09f},
                     FUR * 0.92f);
            continue;
        }
        DrawCube(body, {side * 0.06f, -0.13f, 0.13f}, {0.07f, 0.06f, 0.1f}, FUR * 0.92f);  // 앞발
    }
    for (float side : {-1.0f, 1.0f})
    {
        DrawCube(body, {side * 0.085f, -0.12f, -0.1f}, {0.09f, 0.08f, 0.2f}, FUR * 0.9f); // 뒷발(길쭉한 토끼 발)
    }
    glm::mat4 head = RabbitHeadModel(body);
    DrawCube(head, {0.0f, 0.0f, 0.0f}, {0.21f, 0.19f, 0.18f}, FUR);
    DrawCube(head, {0.0f, -0.035f, 0.1f}, {0.11f, 0.06f, 0.03f}, white);           // 볼록한 주둥이 털
    DrawCube(head, {0.0f, -0.012f, 0.117f}, {0.04f, 0.028f, 0.012f}, PINK);        // 코
    for (float side : {-1.0f, 1.0f})
    {
        DrawCube(head, {side * 0.06f, 0.03f, 0.092f}, {0.042f, 0.05f, 0.02f}, DARK);            // 눈
        DrawCube(head, {side * 0.06f - 0.01f, 0.043f, 0.103f}, {0.014f, 0.014f, 0.006f}, white); // 눈의 반짝임
        DrawCube(head, {side * 0.085f, -0.03f, 0.092f}, {0.04f, 0.025f, 0.02f}, cheek);          // 볼
        DrawCube(head, {side * 0.014f, -0.062f, 0.113f}, {0.022f, 0.012f, 0.008f}, DARK);         // 입(ㅅ 모양 양쪽)
    }
    for (float side : {-1.0f, 1.0f})
    {
        glm::mat4 ear = RabbitEarModel(head, side, earMotion);
        DrawCube(ear, {0.0f, 0.16f, 0.0f}, {0.07f, 0.32f, 0.035f}, FUR);
        DrawCube(ear, {0.0f, 0.16f, 0.019f}, {0.035f, 0.25f, 0.005f}, PINK);
    }
}

void DrawRabbitBuddy(const glm::vec3 &position, float time)
{
    float hop = std::abs(std::sin(time * HOP_SPEED));
    DrawRabbit(RabbitBodyModel(position, hop), hop);
}

void DrawRabbitRider(const glm::vec3 &position, float time, bool jumping)
{
    float motion = std::sin(time * 11.0f);
    float rise = jumping ? 0.32f : 0.23f + motion * 0.025f;
    float lean = jumping ? 8.0f : 10.0f + motion * 3.0f;
    // 오른쪽부터 적용: 토끼 크기를 맞추고(S) → 몸을 기울이고(R) → 들썩이는 높이를 더한 탑승 위치로 옮긴다(T).
    glm::mat4 body = glm::translate(glm::mat4(1.0f), position + glm::vec3(0.0f, rise, 0.0f)) *
                     glm::rotate(glm::mat4(1.0f), glm::radians(lean), glm::vec3(1.0f, 0.0f, 0.0f)) *
                     glm::scale(glm::mat4(1.0f), glm::vec3(RABBIT_SCALE));
    // 몸통 기울기까지 감안해 귀 각도를 보정한다.
    DrawRabbit(body, jumping ? 0.1f : 1.9f + motion * 0.2f);
}

void DrawPlayerCharacter(const GameState &state, float time)
{
    const PlayerState &player = state.player;
    if (state.character == Character::Rabbit) { DrawRabbitRider(player.position, time, player.isJumping); }
    else
    {
        // 표정: 피해 연출 중에는 눈을 질끈 감고, 묘기 중에는 활짝 웃는다.
        MonkeyFace face = MonkeyFace::Normal;
        if (player.respawnTimer > 0.0f) { face = MonkeyFace::Hurt; }
        else if (player.trick != Trick::None && player.trickLeft > 0.0f) { face = MonkeyFace::Joy; }
        DrawMonkey(player.position, time, player.isJumping, face);
    }
}

void DrawTutorialGuide(Character player, float time, float pointing, bool hopping)
{
    if (player == Character::Rabbit)
    {
        DrawMonkeyGuide(glm::vec3(0.0f), time, pointing, hopping); // 토끼로 플레이하면 원숭이가 안내한다.
        return;
    }
    // 토끼 안내자: 탄 토끼(DrawRabbitRider)와 같은 자리 높이에서 앞(플레이어 쪽)으로 더 기울이고, 가리킬 때는 오른쪽 앞발을 든다.
    float motion = std::sin(time * 11.0f);
    float rise = hopping ? 0.32f : 0.23f + motion * 0.02f;
    float lean = hopping ? 6.0f : 18.0f + motion * 3.0f;
    float paw = std::clamp(pointing, 0.0f, 1.0f) * (0.85f + 0.15f * std::sin(time * 9.0f)); // 가리키며 까딱인다.
    // 오른쪽부터 적용: 토끼 크기를 맞추고(S) → 앞으로 기울이고(R) → 들썩이는 높이를 더한 자리로 옮긴다(T).
    glm::mat4 body = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, rise, 0.0f)) *
                     glm::rotate(glm::mat4(1.0f), glm::radians(lean), glm::vec3(1.0f, 0.0f, 0.0f)) *
                     glm::scale(glm::mat4(1.0f), glm::vec3(RABBIT_SCALE));
    DrawRabbit(body, hopping ? 0.1f : 1.9f + motion * 0.2f, paw);
}
