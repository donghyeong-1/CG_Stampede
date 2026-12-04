#include "model/Models.h"

// 행렬은 모두 단위행렬에서 만든 translate · rotate · scale의 곱이며, 곱셈은 오른쪽부터 정점에 적용된다.
// 예: parent * T(p) * R(a) → 먼저 a만큼 돌리고(R), p로 옮긴 뒤(T), 부모 좌표계에 붙인다(parent).

static const glm::vec3 AXIS_X(1, 0, 0), AXIS_Y(0, 1, 0);
static const glm::vec3 HIGHLIGHT_COLOR(1.0f, 0.95f, 0.35f);

// 조준·능력 강조: 셰이더에 넘기기 전에 물체 색에 노란색을 섞는다(최대 45%).
static glm::vec3 Highlight(const glm::vec3 &color, float highlight)
{
    return glm::mix(color, HIGHLIGHT_COLOR, highlight * 0.45f);
}

// 정수에서 0~1 난수 비슷한 값을 만든다(매 프레임 같은 모양을 그리기 위한 고정 무늬).
static float Hash(int n)
{
    float s = std::sin(static_cast<float>(n) * 12.9898f) * 43758.5453f;
    return s - std::floor(s);
}

// 팔다리 좌표계: 부모의 pivot(어깨·엉덩이)으로 옮긴 뒤 X축으로 angleDeg만큼 흔든다.
// 양의 각도는 뒤쪽(-Z)으로, 음의 각도는 앞쪽(+Z)으로 흔든다.
static glm::mat4 LegModel(const glm::mat4 &parent, const glm::vec3 &pivot, float angleDeg)
{
    // 오른쪽부터 적용: X축 회전(R) → 피벗으로 이동(T) → 부모 좌표계.
    return parent * glm::translate(glm::mat4(1.0f), pivot) * glm::rotate(glm::mat4(1.0f), glm::radians(angleDeg), AXIS_X);
}

// 피벗에서 아래로 뻗은 팔다리 하나. 육면체 중심을 길이의 절반만큼 내려 피벗이 윗면에 오게 한다.
static void DrawLeg(const glm::mat4 &parent, const glm::vec3 &pivot, float length, float thickness, float angleDeg,
                    const glm::vec3 &color)
{
    DrawCube(LegModel(parent, pivot, angleDeg), {0, -length * 0.5f, 0}, {thickness, length, thickness}, color);
}

// ── 동물 ──
// 동물 전체 좌표계: 발바닥 중심으로 옮기고, 들소가 돌진 중이면 머리를 숙인다.
static glm::mat4 AnimalModel(const Animal &animal, bool boosted)
{
    glm::mat4 model = glm::translate(glm::mat4(1.0f), animal.position + glm::vec3(0.0f, animal.yOffset, 0.0f));
    if (boosted && animal.type == AnimalType::Bison)
    {
        model = model * glm::rotate(glm::mat4(1.0f), glm::radians(6.0f), AXIS_X); // 돌진: 앞으로 6도 숙인다.
    }
    return model;
}

static constexpr float GAZELLE_LEG_LENGTH = 0.75f, GAZELLE_LEG_THICKNESS = 0.13f;
static constexpr float GAZELLE_BODY_W = 0.55f, GAZELLE_BODY_H = 0.5f, GAZELLE_BODY_D = 1.3f;
static constexpr float GAZELLE_BODY_Y = GAZELLE_LEG_LENGTH + GAZELLE_BODY_H * 0.5f; // 몸통 중심 높이.

// 목 → 머리 → 뿔: 목을 앞으로 기울이고, 머리는 다시 수평으로 되돌린다.
static glm::mat4 GazelleNeckModel(const Animal &animal, bool boosted)
{
    // 오른쪽부터 적용: 앞으로 35도 기울이고(R) → 몸통 앞쪽 위 어깨 자리로 옮긴다(T) → 몸통 좌표계.
    return AnimalModel(animal, boosted) * glm::translate(glm::mat4(1.0f), glm::vec3(0, GAZELLE_BODY_Y + 0.15f, 0.55f)) *
           glm::rotate(glm::mat4(1.0f), glm::radians(35.0f), AXIS_X);
}

static glm::mat4 GazelleHeadModel(const Animal &animal, bool boosted)
{
    // 오른쪽부터 적용: 목 기울기만큼 되돌리고(R) → 목 끝으로 옮긴다(T) → 목 좌표계.
    return GazelleNeckModel(animal, boosted) * glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.62f, 0)) *
           glm::rotate(glm::mat4(1.0f), glm::radians(-35.0f), AXIS_X);
}

static glm::mat4 GazelleHornModel(const Animal &animal, bool boosted, float side)
{
    // 오른쪽부터 적용: 뒤로 18도 젖히고(R) → 머리 윗면 양쪽으로 옮긴다(T) → 머리 좌표계.
    return GazelleHeadModel(animal, boosted) * glm::translate(glm::mat4(1.0f), glm::vec3(side * 0.07f, 0.12f, -0.02f)) *
           glm::rotate(glm::mat4(1.0f), glm::radians(-18.0f), AXIS_X);
}

static void DrawGazelle(const Animal &animal, bool boosted, float legPhase, float highlight)
{
    const glm::vec3 coat = Highlight({0.86f, 0.62f, 0.3f}, highlight), dark = Highlight({0.35f, 0.2f, 0.1f}, highlight);
    const glm::vec3 cream = Highlight({0.95f, 0.9f, 0.8f}, highlight), horn = Highlight({0.2f, 0.16f, 0.14f}, highlight);
    const glm::mat4 body = AnimalModel(animal, boosted);

    DrawCube(body, {0, GAZELLE_BODY_Y, 0}, {GAZELLE_BODY_W, GAZELLE_BODY_H, GAZELLE_BODY_D}, coat);
    for (float side : {-1.0f, 1.0f}) // 옆구리의 짙은 줄무늬.
    {
        DrawCube(body, {side * 0.28f, GAZELLE_BODY_Y - 0.08f, 0}, {0.02f, 0.12f, 1.0f}, dark);
    }
    DrawCube(body, {0, GAZELLE_BODY_Y + 0.02f, -0.66f}, {0.4f, 0.3f, 0.04f}, cream); // 흰 엉덩이.
    DrawCube(body, {0, GAZELLE_BODY_Y + 0.12f, -0.72f}, {0.07f, 0.2f, 0.07f}, dark);  // 꼬리.

    DrawCube(GazelleNeckModel(animal, boosted), {0, 0.3f, 0}, {0.2f, 0.6f, 0.2f}, coat);
    const glm::mat4 head = GazelleHeadModel(animal, boosted);
    DrawCube(head, {0, 0.02f, 0.1f}, {0.22f, 0.22f, 0.42f}, coat);
    DrawCube(head, {0, -0.02f, 0.3f}, {0.16f, 0.12f, 0.06f}, dark); // 코.
    for (float side : {-1.0f, 1.0f})
    {
        DrawCube(head, {side * 0.15f, 0.12f, -0.06f}, {0.1f, 0.12f, 0.04f}, coat);                          // 귀.
        DrawCube(GazelleHornModel(animal, boosted, side), {0, 0.24f, 0}, {0.045f, 0.48f, 0.045f}, horn); // 가늘고 긴 뿔.
    }

    // 달리기: 대각선 다리가 같은 위상.
    const float swing = std::sin(legPhase) * 38.0f;
    const float x = GAZELLE_BODY_W * 0.5f - GAZELLE_LEG_THICKNESS * 0.5f;
    const float z = GAZELLE_BODY_D * 0.5f - GAZELLE_LEG_THICKNESS * 0.5f;
    DrawLeg(body, {-x, GAZELLE_LEG_LENGTH, z}, GAZELLE_LEG_LENGTH, GAZELLE_LEG_THICKNESS, swing, coat);
    DrawLeg(body, {x, GAZELLE_LEG_LENGTH, z}, GAZELLE_LEG_LENGTH, GAZELLE_LEG_THICKNESS, -swing, coat);
    DrawLeg(body, {-x, GAZELLE_LEG_LENGTH, -z}, GAZELLE_LEG_LENGTH, GAZELLE_LEG_THICKNESS, -swing, coat);
    DrawLeg(body, {x, GAZELLE_LEG_LENGTH, -z}, GAZELLE_LEG_LENGTH, GAZELLE_LEG_THICKNESS, swing, coat);
}

static constexpr float BISON_LEG_LENGTH = 0.5f, BISON_LEG_THICKNESS = 0.26f;
static constexpr float BISON_BODY_W = 1.0f, BISON_BODY_H = 0.8f, BISON_BODY_D = 1.8f;
static constexpr float BISON_BODY_Y = BISON_LEG_LENGTH + BISON_BODY_H * 0.5f;

static void DrawBison(const Animal &animal, bool boosted, float legPhase, float highlight)
{
    const glm::vec3 coat = Highlight({0.42f, 0.27f, 0.18f}, highlight), mane = Highlight({0.24f, 0.15f, 0.1f}, highlight);
    const glm::vec3 horn = Highlight({0.92f, 0.88f, 0.78f}, highlight), nose = Highlight({0.12f, 0.08f, 0.06f}, highlight);
    const glm::mat4 body = AnimalModel(animal, boosted);

    DrawCube(body, {0, BISON_BODY_Y, 0}, {BISON_BODY_W, BISON_BODY_H, BISON_BODY_D}, coat);
    DrawCube(body, {0, BISON_BODY_Y + 0.45f, 0.52f}, {0.92f, 0.5f, 0.86f}, mane);  // 어깨 혹.
    DrawCube(body, {0, BISON_BODY_Y - 0.05f, 1.05f}, {0.62f, 0.62f, 0.5f}, mane);  // 낮고 큰 머리.
    DrawCube(body, {0, BISON_BODY_Y - 0.42f, 1.12f}, {0.24f, 0.24f, 0.2f}, mane);  // 턱수염.
    DrawCube(body, {0, BISON_BODY_Y - 0.12f, 1.31f}, {0.34f, 0.2f, 0.04f}, nose);  // 코.
    for (float side : {-1.0f, 1.0f}) // 옆으로 뻗었다가 위로 꺾이는 뿔.
    {
        DrawCube(body, {side * 0.4f, BISON_BODY_Y + 0.2f, 1.05f}, {0.2f, 0.09f, 0.09f}, horn);
        DrawCube(body, {side * 0.47f, BISON_BODY_Y + 0.31f, 1.05f}, {0.08f, 0.2f, 0.08f}, horn);
    }
    DrawCube(body, {0, BISON_BODY_Y, -0.94f}, {0.08f, 0.5f, 0.08f}, mane); // 꼬리.

    const float swing = std::sin(legPhase) * 30.0f;
    const float x = BISON_BODY_W * 0.5f - BISON_LEG_THICKNESS * 0.5f, z = BISON_BODY_D * 0.5f - BISON_LEG_THICKNESS * 0.5f;
    DrawLeg(body, {-x, BISON_LEG_LENGTH, z}, BISON_LEG_LENGTH, BISON_LEG_THICKNESS, swing, mane);
    DrawLeg(body, {x, BISON_LEG_LENGTH, z}, BISON_LEG_LENGTH, BISON_LEG_THICKNESS, -swing, mane);
    DrawLeg(body, {-x, BISON_LEG_LENGTH, -z}, BISON_LEG_LENGTH, BISON_LEG_THICKNESS, -swing, coat);
    DrawLeg(body, {x, BISON_LEG_LENGTH, -z}, BISON_LEG_LENGTH, BISON_LEG_THICKNESS, swing, coat);
}

// ── 코끼리: 몸통 → 머리 → 코 3마디(실습19 탱크의 몸체 → 포탑 → 포신처럼 마디마다 T(pivot) * R) → 귀·상아 ──
static constexpr float ELEPHANT_LEG_LENGTH = 0.9f, ELEPHANT_LEG_THICKNESS = 0.38f;
static constexpr float ELEPHANT_BODY_W = 1.4f, ELEPHANT_BODY_H = 1.1f, ELEPHANT_BODY_D = 2.3f;
static constexpr float ELEPHANT_BODY_Y = ELEPHANT_LEG_LENGTH + ELEPHANT_BODY_H * 0.5f; // 몸통 윗면 = 2.0(등 높이).
static const float TRUNK_LENGTH[3]{0.6f, 0.55f, 0.5f};     // 코 마디 길이(뿌리 → 끝).
static const float TRUNK_THICKNESS[3]{0.32f, 0.26f, 0.2f};
static const float TRUNK_REST_DEG[3]{-12.0f, -12.0f, -18.0f};  // 늘어뜨린 코: 아래로 살짝 앞으로 굽는다.
static const float TRUNK_RAISED_DEG[3]{-50.0f, -35.0f, -30.0f}; // 물 뿌리기: 합 -115도 → 코끝이 앞·위를 향한다.

static glm::mat4 ElephantHeadModel(const Animal &animal)
{
    // 달릴 때 머리가 살짝 끄덕이고, 물을 뿌릴 때는 고개를 든다(X축 음의 각도 = 앞쪽이 위로).
    float nod = std::sin(animal.legPhase * 2.0f) * 3.0f - animal.abilityPose * 10.0f;
    // 오른쪽부터 적용: 끄덕임(R) → 몸통 앞쪽 위 목 자리로 이동(T) → 몸통 좌표계.
    return AnimalModel(animal, false) * glm::translate(glm::mat4(1.0f), glm::vec3(0, ELEPHANT_BODY_Y + 0.3f, 1.15f)) *
           glm::rotate(glm::mat4(1.0f), glm::radians(nod), AXIS_X);
}

// 코 k번째 마디의 좌표계. 마디는 피벗에서 아래(-Y)로 뻗고, 다음 마디의 피벗은 이 마디의 끝이다.
static glm::mat4 TrunkModel(const Animal &animal, int k)
{
    float pose = std::clamp(animal.abilityPose, 0.0f, 1.0f);
    float sway = std::sin(animal.legPhase + static_cast<float>(k)) * 5.0f * (1.0f - pose); // 달릴 때 흔들림.
    float angle = glm::mix(TRUNK_REST_DEG[k], TRUNK_RAISED_DEG[k], pose) + sway;
    glm::mat4 parent;
    glm::vec3 pivot;
    if (k == 0)
    {
        parent = ElephantHeadModel(animal);
        pivot = glm::vec3(0, -0.2f, 0.66f); // 머리 앞면 아래쪽.
    }
    else
    {
        parent = TrunkModel(animal, k - 1);
        pivot = glm::vec3(0, -TRUNK_LENGTH[k - 1], 0); // 앞 마디의 끝.
    }
    // 오른쪽부터 적용: X축으로 굽히고(R) → 피벗으로 옮기고(T) → 부모(머리 또는 앞 마디) 좌표계.
    return parent * glm::translate(glm::mat4(1.0f), pivot) * glm::rotate(glm::mat4(1.0f), glm::radians(angle), AXIS_X);
}

static glm::mat4 ElephantEarModel(const Animal &animal, float side)
{
    // 귀는 앞쪽 가장자리를 경첩으로 Y축으로 펄럭인다. 바깥으로 벌어지려면 왼쪽(+X)은 음의 각도, 오른쪽은 양의 각도.
    float flap = 14.0f + 14.0f * std::sin(animal.legPhase * 2.0f);
    // 오른쪽부터 적용: Y축 펄럭임(R) → 머리 옆면으로 이동(T) → 머리 좌표계.
    return ElephantHeadModel(animal) * glm::translate(glm::mat4(1.0f), glm::vec3(side * 0.48f, 0.05f, 0.25f)) *
           glm::rotate(glm::mat4(1.0f), glm::radians(-side * flap), AXIS_Y);
}

static glm::mat4 ElephantTuskModel(const Animal &animal, float side)
{
    // 오른쪽부터 적용: 앞쪽이 위로 25도 들리게(R) → 입가로 이동(T) → 머리 좌표계.
    return ElephantHeadModel(animal) * glm::translate(glm::mat4(1.0f), glm::vec3(side * 0.28f, -0.3f, 0.62f)) *
           glm::rotate(glm::mat4(1.0f), glm::radians(-25.0f), AXIS_X);
}

glm::vec3 ElephantTrunkTip(const Animal &animal, glm::vec3 &direction)
{
    glm::mat4 tip = TrunkModel(animal, 2);
    direction = glm::normalize(glm::vec3(tip * glm::vec4(0.0f, -1.0f, 0.0f, 0.0f))); // 마디가 뻗는 방향(-Y).
    return glm::vec3(tip * glm::vec4(0.0f, -TRUNK_LENGTH[2], 0.0f, 1.0f));
}

static void DrawElephant(const Animal &animal, float legPhase, float highlight)
{
    // 밤의 잿빛 바닥과 갈리도록 위에서 아래로 명암을 둔다: 등·정수리는 밝게, 옆은 그대로, 배·다리·코는 한 단계 짙게.
    // 몸통은 같은 크기를 세 띠(등 0.3 + 옆 0.6 + 배 0.2)로 나눠 그린다(겉 치수는 그대로).
    const glm::vec3 skin = Highlight({0.55f, 0.55f, 0.58f}, highlight), dark = Highlight({0.28f, 0.27f, 0.30f}, highlight);
    const glm::vec3 top = Highlight({0.70f, 0.69f, 0.70f}, highlight), belly = Highlight({0.40f, 0.39f, 0.42f}, highlight);
    const glm::vec3 inner = Highlight({0.62f, 0.5f, 0.52f}, highlight), ivory = Highlight({0.95f, 0.93f, 0.85f}, highlight);
    const glm::vec3 eye(0.08f, 0.07f, 0.07f);
    const glm::mat4 body = AnimalModel(animal, false);

    const float backBand = 0.3f, bellyBand = 0.2f, sideBand = ELEPHANT_BODY_H - backBand - bellyBand;
    const float bodyBottom = ELEPHANT_BODY_Y - ELEPHANT_BODY_H * 0.5f;
    DrawCube(body, {0, bodyBottom + bellyBand * 0.5f, 0}, {ELEPHANT_BODY_W, bellyBand, ELEPHANT_BODY_D}, belly);
    DrawCube(body, {0, bodyBottom + bellyBand + sideBand * 0.5f, 0}, {ELEPHANT_BODY_W, sideBand, ELEPHANT_BODY_D}, skin);
    DrawCube(body, {0, ELEPHANT_BODY_Y + ELEPHANT_BODY_H * 0.5f - backBand * 0.5f, 0}, {ELEPHANT_BODY_W, backBand, ELEPHANT_BODY_D}, top);
    DrawCube(body, {0, ELEPHANT_BODY_Y + 0.1f, -1.18f}, {1.2f, 0.85f, 0.08f}, dark); // 엉덩이(뒷면을 둥글게 보이게).

    const glm::mat4 head = ElephantHeadModel(animal);
    DrawCube(head, {0, 0, 0.3f}, {0.95f, 0.9f, 0.75f}, skin);
    DrawCube(head, {0, 0.42f, 0.25f}, {0.75f, 0.12f, 0.6f}, top); // 둥근 정수리(밝게).
    for (float side : {-1.0f, 1.0f})
    {
        DrawCube(head, {side * 0.48f, 0.15f, 0.52f}, {0.04f, 0.09f, 0.09f}, eye); // 눈.
        glm::mat4 ear = ElephantEarModel(animal, side);
        DrawCube(ear, {side * 0.035f, -0.05f, -0.33f}, {0.07f, 0.85f, 0.7f}, dark);   // 큰 귀.
        DrawCube(ear, {side * 0.075f, -0.05f, -0.33f}, {0.02f, 0.65f, 0.52f}, inner); // 귀 안쪽.
        DrawCube(ElephantTuskModel(animal, side), {0, 0, 0.25f}, {0.09f, 0.09f, 0.5f}, ivory); // 상아.
    }
    for (int k = 0; k < 3; ++k) // 코 3마디: 마디마다 부모가 바뀐다(머리 → 1마디 → 2마디).
    {
        // 코는 끝으로 갈수록 짙게(머리 아래 그늘 → 바닥과 갈린다).
        glm::vec3 trunkColor = glm::mix(skin, dark, 0.35f + 0.3f * static_cast<float>(k));
        DrawCube(TrunkModel(animal, k), {0, -TRUNK_LENGTH[k] * 0.5f, 0}, {TRUNK_THICKNESS[k], TRUNK_LENGTH[k], TRUNK_THICKNESS[k]}, trunkColor);
    }

    // 꼬리: 엉덩이에서 아래로 늘어져 달릴 때 흔들린다.
    DrawLeg(body, {0, ELEPHANT_BODY_Y + 0.3f, -1.2f}, 0.6f, 0.07f, 20.0f + std::sin(legPhase * 2.0f) * 10.0f, dark);

    const float swing = std::sin(legPhase) * 22.0f;
    const float x = ELEPHANT_BODY_W * 0.5f - ELEPHANT_LEG_THICKNESS * 0.5f - 0.03f;
    const float z = ELEPHANT_BODY_D * 0.5f - ELEPHANT_LEG_THICKNESS * 0.5f - 0.06f;
    const glm::vec3 pivots[4]{{-x, ELEPHANT_LEG_LENGTH, z}, {x, ELEPHANT_LEG_LENGTH, z}, {-x, ELEPHANT_LEG_LENGTH, -z}, {x, ELEPHANT_LEG_LENGTH, -z}};
    const float swings[4]{swing, -swing, -swing, swing}; // 대각선 다리가 같은 위상.
    for (int i = 0; i < 4; ++i)
    {
        glm::mat4 leg = LegModel(body, pivots[i], swings[i]);
        DrawCube(leg, {0, -ELEPHANT_LEG_LENGTH * 0.5f, 0}, {ELEPHANT_LEG_THICKNESS, ELEPHANT_LEG_LENGTH, ELEPHANT_LEG_THICKNESS}, dark);
        DrawCube(leg, {0, -ELEPHANT_LEG_LENGTH + 0.05f, ELEPHANT_LEG_THICKNESS * 0.5f}, {ELEPHANT_LEG_THICKNESS * 0.8f, 0.08f, 0.03f}, ivory); // 발톱.
    }
}

// ── 하마: 낮고 넓은 통 모양 몸통 → 머리 → 아래턱(입 벌리기) ──
static constexpr float HIPPO_LEG_LENGTH = 0.3f, HIPPO_LEG_THICKNESS = 0.32f;
static constexpr float HIPPO_BODY_W = 1.3f, HIPPO_BODY_H = 0.8f, HIPPO_BODY_D = 2.1f;
static constexpr float HIPPO_BODY_Y = HIPPO_LEG_LENGTH + HIPPO_BODY_H * 0.5f; // 몸통 중심. 위에 덮개를 얹어 등 높이 1.2.

static glm::mat4 HippoHeadModel(const Animal &animal)
{
    float lift = -animal.abilityPose * 8.0f + std::sin(animal.legPhase * 2.0f) * 2.0f; // 입을 벌릴 때 고개를 든다.
    // 오른쪽부터 적용: 고개 들기(R) → 몸통 앞쪽으로 이동(T) → 몸통 좌표계.
    return AnimalModel(animal, false) * glm::translate(glm::mat4(1.0f), glm::vec3(0, HIPPO_BODY_Y + 0.15f, 1.05f)) *
           glm::rotate(glm::mat4(1.0f), glm::radians(lift), AXIS_X);
}

static glm::mat4 HippoJawModel(const Animal &animal)
{
    float open = std::clamp(animal.abilityPose, 0.0f, 1.0f) * 40.0f; // X축 양의 각도 = 턱 앞쪽이 아래로.
    // 오른쪽부터 적용: 턱 벌리기(R) → 머리 아래 경첩으로 이동(T) → 머리 좌표계.
    return HippoHeadModel(animal) * glm::translate(glm::mat4(1.0f), glm::vec3(0, -0.2f, 0.42f)) *
           glm::rotate(glm::mat4(1.0f), glm::radians(open), AXIS_X);
}

static void DrawHippo(const Animal &animal, float legPhase, float highlight)
{
    const glm::vec3 skin = Highlight({0.5f, 0.42f, 0.52f}, highlight), dark = Highlight({0.36f, 0.3f, 0.38f}, highlight);
    const glm::vec3 belly = Highlight({0.72f, 0.52f, 0.56f}, highlight), mouth = Highlight({0.85f, 0.45f, 0.5f}, highlight);
    const glm::vec3 tooth = Highlight({0.95f, 0.93f, 0.85f}, highlight), black(0.06f, 0.05f, 0.06f);
    const glm::mat4 body = AnimalModel(animal, false);

    DrawCube(body, {0, HIPPO_BODY_Y, 0}, {HIPPO_BODY_W, HIPPO_BODY_H, HIPPO_BODY_D}, skin);
    DrawCube(body, {0, HIPPO_BODY_Y + 0.45f, 0}, {1.1f, 0.1f, 1.8f}, skin);  // 등 덮개: 통처럼 둥글게, 윗면 = 1.2.
    DrawCube(body, {0, HIPPO_BODY_Y - 0.42f, 0}, {1.1f, 0.06f, 1.8f}, belly); // 분홍빛 배.
    DrawCube(body, {0, HIPPO_BODY_Y + 0.1f, -1.08f}, {0.08f, 0.18f, 0.08f}, dark); // 짧은 꼬리.

    const glm::mat4 head = HippoHeadModel(animal);
    DrawCube(head, {0, 0.05f, 0.2f}, {0.95f, 0.55f, 0.5f}, skin);   // 머리.
    DrawCube(head, {0, -0.02f, 0.7f}, {1.1f, 0.38f, 0.6f}, skin);   // 넓은 윗주둥이.
    for (float side : {-1.0f, 1.0f})
    {
        DrawCube(head, {side * 0.3f, 0.36f, 0.15f}, {0.18f, 0.14f, 0.16f}, skin);   // 위로 솟은 눈두덩.
        DrawCube(head, {side * 0.3f, 0.38f, 0.235f}, {0.08f, 0.06f, 0.02f}, black); // 눈.
        DrawCube(head, {side * 0.38f, 0.37f, -0.02f}, {0.1f, 0.14f, 0.08f}, dark);  // 작은 귀.
        DrawCube(head, {side * 0.22f, 0.175f, 0.86f}, {0.12f, 0.03f, 0.1f}, black); // 콧구멍.
        DrawCube(head, {side * 0.4f, -0.25f, 0.94f}, {0.08f, 0.1f, 0.06f}, tooth);  // 윗니.
    }

    const glm::mat4 jaw = HippoJawModel(animal);
    DrawCube(jaw, {0, -0.11f, 0.3f}, {1.0f, 0.22f, 0.6f}, skin);   // 아래턱.
    DrawCube(jaw, {0, 0.005f, 0.28f}, {0.85f, 0.02f, 0.5f}, mouth); // 입속(벌리면 보인다).
    for (float side : {-1.0f, 1.0f})
    {
        DrawCube(jaw, {side * 0.36f, 0.08f, 0.52f}, {0.1f, 0.2f, 0.08f}, tooth); // 아래 송곳니.
    }

    const float swing = std::sin(legPhase) * 25.0f;
    const float x = HIPPO_BODY_W * 0.5f - HIPPO_LEG_THICKNESS * 0.5f - 0.04f;
    const float z = HIPPO_BODY_D * 0.5f - HIPPO_LEG_THICKNESS * 0.5f - 0.1f;
    DrawLeg(body, {-x, HIPPO_LEG_LENGTH, z}, HIPPO_LEG_LENGTH, HIPPO_LEG_THICKNESS, swing, dark);
    DrawLeg(body, {x, HIPPO_LEG_LENGTH, z}, HIPPO_LEG_LENGTH, HIPPO_LEG_THICKNESS, -swing, dark);
    DrawLeg(body, {-x, HIPPO_LEG_LENGTH, -z}, HIPPO_LEG_LENGTH, HIPPO_LEG_THICKNESS, -swing, dark);
    DrawLeg(body, {x, HIPPO_LEG_LENGTH, -z}, HIPPO_LEG_LENGTH, HIPPO_LEG_THICKNESS, swing, dark);
}

void DrawAnimal(const Animal &animal, bool hovered, bool boosted)
{
    if (animal.yOffset < -6.0f)
    {
        return; // 균열 아래로 떨어져 보이지 않는다.
    }
    float highlight = hovered ? 1.0f : (boosted ? 0.55f : 0.0f);
    float legPhase = animal.waiting ? 0.0f : animal.legPhase;
    switch (animal.type)
    {
    case AnimalType::Gazelle: DrawGazelle(animal, boosted, legPhase, highlight); break;
    case AnimalType::Bison: DrawBison(animal, boosted, legPhase, highlight); break;
    case AnimalType::Elephant: DrawElephant(animal, legPhase, highlight); break;
    case AnimalType::Hippo: DrawHippo(animal, legPhase, highlight); break;
    }
}

// ── 원숭이 ──
static glm::mat4 MonkeyModel(const glm::vec3 &position)
{
    return glm::translate(glm::mat4(1.0f), position);
}

void DrawMonkey(const glm::vec3 &position, float time, bool jumping)
{
    const glm::vec3 fur(0.5f, 0.3f, 0.16f), skin(0.93f, 0.76f, 0.6f), shirt(0.85f, 0.2f, 0.15f);
    const glm::mat4 model = MonkeyModel(position);
    DrawCube(model, {0, 0.24f, 0}, {0.3f, 0.36f, 0.24f}, shirt);   // 몸통(눈에 띄는 빨간 조끼).
    DrawCube(model, {0, 0.55f, 0.03f}, {0.3f, 0.27f, 0.27f}, fur);  // 머리.
    DrawCube(model, {0, 0.52f, 0.17f}, {0.2f, 0.16f, 0.04f}, skin); // 얼굴.
    for (float side : {-1.0f, 1.0f})
    {
        DrawCube(model, {side * 0.18f, 0.57f, 0.02f}, {0.07f, 0.11f, 0.05f}, skin); // 귀.
    }
    DrawCube(model, {0, 0.14f, -0.24f}, {0.06f, 0.06f, 0.28f}, fur); // 꼬리.
    DrawCube(model, {0, 0.3f, -0.36f}, {0.06f, 0.32f, 0.06f}, fur);

    // 탑승 중: 팔다리를 앞으로 뻗어 동물을 붙잡는다. 점프 중: 팔을 들고 다리를 흔든다.
    float wobble = std::sin(time * 12.0f) * 8.0f;
    float arm = jumping ? -150.0f : -55.0f + wobble;
    float leg = jumping ? std::sin(time * 18.0f) * 30.0f : -70.0f;
    for (float side : {-1.0f, 1.0f})
    {
        DrawLeg(model, {side * 0.19f, 0.38f, 0}, 0.28f, 0.08f, arm, fur);                       // 팔.
        DrawLeg(model, {side * 0.09f, 0.1f, 0}, 0.24f, 0.09f, jumping ? leg * side : leg, fur); // 다리.
    }
}

// ── 장애물 ──
void DrawRockWall(const Obstacle &obstacle, float time)
{
    const int count = 7;
    float elapsed = obstacle.consumed ? time - obstacle.breakTime : 0.0f;
    if (obstacle.consumed && elapsed > 1.4f)
    {
        return;
    }
    float width = obstacle.halfSize.x * 2.0f / count;
    for (int i = 0; i < count; ++i)
    {
        float x = obstacle.position.x - obstacle.halfSize.x + (static_cast<float>(i) + 0.5f) * width;
        float height = obstacle.halfSize.y * (1.4f + Hash(i * 3 + 1) * 0.9f);
        glm::vec3 size(width * (1.05f + Hash(i * 3 + 2) * 0.3f), height, obstacle.halfSize.z * (1.6f + Hash(i * 3) * 0.6f));
        glm::vec3 center(x, height * 0.5f, obstacle.position.z);
        float gray = 0.4f + Hash(i + 20) * 0.14f;
        float yaw = (Hash(i + 40) - 0.5f) * 40.0f, spin = 0.0f;
        if (obstacle.consumed)
        {
            // 부서진 바위: 진행 방향으로 튕겨 나가며 회전하고, 중력으로 떨어지면서 작아진다.
            glm::vec3 velocity((Hash(i + 60) - 0.5f) * 7.0f, 4.0f + Hash(i + 80) * 3.0f, 5.0f + Hash(i + 100) * 5.0f);
            center += velocity * elapsed + glm::vec3(0.0f, -0.5f * 9.8f * elapsed * elapsed, 0.0f);
            size *= std::max(0.0f, 1.0f - elapsed / 1.4f);
            spin = elapsed * (200.0f + Hash(i + 120) * 300.0f);
        }
        // 오른쪽부터 적용: X축으로 굴리고(spin) → Y축으로 비틀고(yaw) → 바위 자리로 옮긴다.
        glm::mat4 block = glm::translate(glm::mat4(1.0f), center) * glm::rotate(glm::mat4(1.0f), glm::radians(yaw), AXIS_Y) *
                          glm::rotate(glm::mat4(1.0f), glm::radians(spin), AXIS_X);
        DrawCube(block, {0, 0, 0}, size, {gray, gray * 0.97f, gray * 1.05f});
    }
}

void DrawCrackPit(const Obstacle &obstacle, float halfWidth)
{
    const glm::mat4 world(1.0f);
    const glm::vec3 cliff(0.3f, 0.17f, 0.12f);
    const float depth = 5.0f, width = halfWidth * 2.0f;
    float front = obstacle.position.z - obstacle.halfSize.z, back = obstacle.position.z + obstacle.halfSize.z;
    // 바닥과 겹쳐 깜빡이지 않도록 절벽 윗면을 바닥보다 살짝 낮춘다.
    DrawCube(world, {0, -depth * 0.5f - 0.01f, front - 0.5f}, {width, depth, 1.0f}, cliff);
    DrawCube(world, {0, -depth * 0.5f - 0.01f, back + 0.5f}, {width, depth, 1.0f}, cliff);
    // 바닥 깊은 곳의 불빛: 조명과 무관하게 빛난다.
    DrawGlowCube(world, {0, -depth + 0.4f, obstacle.position.z}, {width, 0.2f, obstacle.halfSize.z * 2.0f}, {0.95f, 0.38f, 0.08f});
    DrawGlowCube(world, {0, -depth + 0.55f, obstacle.position.z}, {width, 0.1f, obstacle.halfSize.z * 0.7f}, {1.0f, 0.75f, 0.25f});
}

// 통나무 하나: 껍질 상자 + 테(어두운 띠) 두 줄. 부모 좌표계의 position이 통나무 가운데, length는 세로 길이.
static void DrawLogPost(const glm::mat4 &parent, const glm::vec3 &position, float length, float thickness)
{
    const glm::vec3 bark(0.42f, 0.30f, 0.20f), barkDark(0.30f, 0.21f, 0.14f), cut(0.70f, 0.56f, 0.38f);
    DrawCube(parent, position, {thickness, length, thickness}, bark);
    for (float t : {-0.3f, 0.22f})
    {
        DrawCube(parent, position + glm::vec3(0, length * t, 0), {thickness + 0.06f, 0.16f, thickness + 0.06f}, barkDark);
    }
    DrawCube(parent, position + glm::vec3(0, length * 0.5f + 0.04f, 0), {thickness - 0.1f, 0.08f, thickness - 0.1f}, cut); // 자른 면.
}

void DrawExitMarker(float z, float halfWidth)
{
    const glm::mat4 world(1.0f);
    const glm::vec3 bark(0.42f, 0.30f, 0.20f), cut(0.70f, 0.56f, 0.38f), stone(0.46f, 0.44f, 0.42f);
    const glm::vec3 board(0.74f, 0.58f, 0.40f), rope(0.62f, 0.54f, 0.40f);
    const float postX = halfWidth + 0.3f, postHeight = 6.4f, beamY = 6.0f;
    for (float side : {-1.0f, 1.0f})
    {
        DrawCube(world, {side * postX, 0.25f, z}, {1.1f, 0.5f, 1.1f}, stone); // 기둥 밑 받침돌.
        DrawLogPost(world, {side * postX, postHeight * 0.5f, z}, postHeight, 0.7f);
        // 가로대를 받치는 버팀목: 오른쪽부터 적용 — Z축으로 45도 기울이고(R) → 기둥과 가로대 사이로 옮긴다(T).
        glm::mat4 brace = glm::translate(glm::mat4(1.0f), glm::vec3(side * (postX - 0.85f), beamY - 0.75f, z)) *
                          glm::rotate(glm::mat4(1.0f), glm::radians(side * -45.0f), glm::vec3(0, 0, 1));
        DrawCube(brace, {0, 0, 0}, {1.7f, 0.26f, 0.3f}, bark * 0.9f);
    }
    // 가로대: 기둥보다 조금 더 길게 걸치고 양 끝에 자른 면.
    const float beamLength = postX * 2.0f + 1.6f;
    DrawCube(world, {0, beamY, z}, {beamLength, 0.6f, 0.6f}, bark);
    for (float side : {-1.0f, 1.0f})
    {
        DrawCube(world, {side * (beamLength * 0.5f + 0.03f), beamY, z}, {0.06f, 0.5f, 0.5f}, cut);
    }

    // 매달린 표지판: 밧줄 두 가닥 + 널빤지 판. 앞면(-Z, 다가오는 쪽)에 깃발·발자국 그림(UI 그림)을 서로 겹치지 않게 붙인다.
    const float boardY = 4.6f, boardWidth = 3.0f, boardHeight = 1.0f, boardFront = z - 0.09f;
    for (float side : {-1.0f, 1.0f})
    {
        DrawCube(world, {side * 1.1f, (beamY + boardY) * 0.5f, z}, {0.07f, beamY - boardY - 0.2f, 0.07f}, rope);
    }
    DrawCube(world, {0, boardY + boardHeight * 0.25f, z}, {boardWidth, boardHeight * 0.5f - 0.02f, 0.16f}, board); // 널빤지 두 장.
    DrawCube(world, {0, boardY - boardHeight * 0.25f, z}, {boardWidth, boardHeight * 0.5f - 0.02f, 0.16f}, board * 0.92f);
    // 텍스처 사각형: 다가오는 쪽(-Z)에서 볼 때 화면 왼쪽이 +X다. 꼭짓점은 보이는 쪽에서 반시계(왼위 → 왼아래 → 오른아래 → 오른위).
    auto picture = [&](float centerX, float centerY, float width, float height, float front, GLuint texture) {
        const glm::vec3 corners[4]{{centerX + width * 0.5f, centerY + height * 0.5f, front},
                                   {centerX + width * 0.5f, centerY - height * 0.5f, front},
                                   {centerX - width * 0.5f, centerY - height * 0.5f, front},
                                   {centerX - width * 0.5f, centerY + height * 0.5f, front}};
        const glm::vec2 uvs[4]{{0, 0}, {0, 1}, {1, 1}, {1, 0}};
        DrawTransparentQuad(corners, uvs, texture, glm::vec3(1.0f), 1.0f, false); // 조명 없이 그림 색 그대로(밤에도 읽히게).
    };
    picture(0, boardY + 0.02f, 0.85f, 0.85f, boardFront, UiTexture(UiImage::Flag));
    for (float side : {-1.0f, 1.0f})
    {
        picture(side * 1.0f, boardY, 0.5f, 0.5f, boardFront, UiTexture(UiImage::Paw));
    }
    DrawGlowCube(world, {0, 0.02f, z}, {halfWidth * 2, 0.04f, 0.4f}, {0.85f, 1.0f, 0.85f}); // 결승선.
}

// ── 협곡 ──
static constexpr float WALL_STEP = WALL_BLOCK_LENGTH;
static constexpr int MAX_TREES_PER_BLOCK = 3;

// 그을린 나무 한 그루(밑동 위치·높이·불붙음·가지 모양 번호).
struct WallTree
{
    glm::vec3 base;
    float height;
    bool burning;
    int seed;
};

// 절벽 한 덩어리의 모양. 그리기와 불 위치 계산이 같은 값을 쓰도록 한곳에서 만든다.
struct WallBlock
{
    float side, inner, height, upper, z, tone;
    int treeCount;
    WallTree trees[MAX_TREES_PER_BLOCK];
};

// 마지막 CanyonFireSpots 호출의 인자. 구조물(Props.cpp)이 같은 덩어리 모양을 물어볼 때 쓴다.
static float wallHalfWidth = CANYON_HALF_WIDTH, wallZStart = -30.0f, wallZEnd = 100.0f;
static WallStyle wallStyle = WallStyle::Canyon;

// 구간의 강약 표(SetWallFireZones). 비어 있으면 모든 나무가 탄다.
static constexpr int MAX_WALL_FIRE_ZONES = 32;
static WallFireZone wallFireZones[MAX_WALL_FIRE_ZONES];
static int wallFireZoneCount = 0;
static float wallFireDefaultKeep = 1.0f;

void SetWallFireZones(const WallFireZone *zones, int count, float defaultKeep)
{
    wallFireZoneCount = std::clamp(count, 0, MAX_WALL_FIRE_ZONES);
    for (int i = 0; i < wallFireZoneCount; ++i)
    {
        wallFireZones[i] = zones[i];
    }
    wallFireDefaultKeep = defaultKeep;
}

bool WallFireKept(const glm::vec3 &base)
{
    float keep = wallFireDefaultKeep;
    for (int i = 0; i < wallFireZoneCount; ++i)
    {
        if (base.z >= wallFireZones[i].zStart && base.z < wallFireZones[i].zEnd)
        {
            keep = wallFireZones[i].keep;
            break;
        }
    }
    // 나무마다 고정된 난수: 밑동 z(10cm 단위)와 쪽(x 부호)으로 정한다. 그리기와 불 위치 거르기가 같은 값을 쓴다.
    int key = static_cast<int>(std::floor(base.z * 10.0f)) * 2 + (base.x < 0.0f ? 0 : 1);
    return Hash(key + 7300) < keep;
}

// 카메라 쪽(+X) 나무의 키 상한. 카메라 눈은 추적점 + (4, 8, -9)라, 길 끝(x = 3.2)을 달리는 원숭이(높이 1.3)에서
// 눈으로 가는 시선은 x가 1m 바깥일수록 2m 높아진다. 가지는 줄기의 1.4배 높이까지, 줄기에서 0.1m 안쪽까지 닿으므로
// 그만큼 빼고 0.3m 여유를 둔다(--proptest의 시선 검사가 확인한다).
static constexpr float SIGHT_LANE_X = 3.2f, SIGHT_RIDER_Y = 1.3f, SIGHT_SLOPE = 2.0f;
static constexpr float MIN_TREE_HEIGHT = 0.7f; // 이보다 낮아지면 나무를 세우지 않는다.
static float CameraSideTreeLimit(float x, float baseY)
{
    float sightY = SIGHT_RIDER_Y + SIGHT_SLOPE * (x - 0.1f - SIGHT_LANE_X) - 0.3f;
    return (sightY - baseY) / 1.4f;
}

static WallBlock MakeWallBlock(int index, int sideIndex, float halfWidth, float zStart, WallStyle style)
{
    int seed = index * 2 + sideIndex;
    WallBlock block{};
    block.side = sideIndex == 0 ? -1.0f : 1.0f;
    block.inner = halfWidth + Hash(seed) * 0.6f; // 절벽 안쪽 면의 |x|.
    block.z = zStart + static_cast<float>(index) * WALL_STEP;
    block.tone = 0.9f + Hash(seed + 600) * 0.25f;
    if (style == WallStyle::Canyon)
    {
        block.height = 2.2f + Hash(seed + 300) * 1.6f;
        block.upper = 1.0f + Hash(seed + 900) * 1.6f; // 뒤로 물러난 위층. 카메라(높이 약 9m)를 가리지 않게 낮게 둔다.
        if (block.side > 0.0f) // 카메라 쪽 두 층은 윗면이 원숭이로 가는 시선 아래에 오게 깎는다(나무와 같은 상한 식).
        {
            float lowerSight = SIGHT_RIDER_Y + SIGHT_SLOPE * (block.inner - SIGHT_LANE_X) - 0.2f;
            float upperSight = SIGHT_RIDER_Y + SIGHT_SLOPE * (block.inner + 1.2f - SIGHT_LANE_X) - 0.3f;
            block.height = std::clamp(lowerSight, 1.6f, block.height);
            block.upper = std::clamp(upperSight - block.height, 0.4f, block.upper);
        }
        // 열 중 여덟아홉 곳에 불붙을 수 있는 나무 한 그루. 아래층 위, 위층 앞의 턱(폭 1.2m) 가운데에 선다.
        // 실제로 탈지는 구간의 강약 표(WallFireKept)가 정한다: 장애물 직전은 거의 다, 복귀 지점 주변은 드물게.
        // 카메라 쪽(+X)은 키 상한(CameraSideTreeLimit)에 맞춰 줄이고, 너무 낮아지는 턱(높은 아래층)에는 세우지 않는다.
        if (Hash(seed + 1200) > 0.15f)
        {
            float treeZ = block.z + WALL_STEP * (0.25f + Hash(seed + 1500) * 0.5f);
            float x = block.inner + 0.6f, height = 1.1f + Hash(seed + 1800) * 0.9f;
            if (block.side > 0.0f) { height = std::min(height, CameraSideTreeLimit(x, block.height)); }
            if (height >= MIN_TREE_HEIGHT)
            {
                block.trees[0] = {{block.side * x, block.height, treeZ}, height, true, seed + 2000};
                block.treeCount = 1;
            }
        }
        return block;
    }
    // 숲: 낮은 둔덕 두 층 위에 키 큰 불탄 나무가 세 그루씩 촘촘히 선다. 불붙을 수 있는 나무는 열 중 여섯쯤
    // (구간의 강약 표가 다시 거른다).
    block.height = 0.5f + Hash(seed + 300) * 0.5f;
    block.upper = 0.3f + Hash(seed + 900) * 0.5f;
    // 카메라 쪽(+X)은 길에 가까울수록 키를 줄인다(길에서 먼 나무만 크게 남는다). 상한이 너무 낮으면 세우지 않는다.
    block.treeCount = 0;
    for (int t = 0; t < MAX_TREES_PER_BLOCK; ++t)
    {
        float offset = 0.3f + Hash(seed * 3 + t + 2100) * 1.8f; // 안쪽 면에서 바깥으로 떨어진 거리.
        float baseY = offset < 1.2f ? block.height : block.height + block.upper;
        float treeZ = block.z + WALL_STEP * (static_cast<float>(t) + 0.2f + Hash(seed * 3 + t + 1500) * 0.6f) / MAX_TREES_PER_BLOCK;
        float height = 2.6f + Hash(seed * 3 + t + 1800) * 1.6f;
        if (block.side > 0.0f) { height = std::min(height, CameraSideTreeLimit(block.inner + offset, baseY)); }
        if (height < MIN_TREE_HEIGHT) { continue; }
        block.trees[block.treeCount++] = {{block.side * (block.inner + offset), baseY, treeZ}, height,
                                          Hash(seed * 3 + t + 1200) > 0.4f, seed * 3 + t + 5000};
    }
    return block;
}

static glm::mat4 TreeModel(const WallTree &tree)
{
    return glm::translate(glm::mat4(1.0f), tree.base);
}

// 가지 하나의 좌표계: 줄기 높이 heightOnTrunk에서 yaw만큼 돌아선 뒤 tilt만큼 바깥으로 기운다.
static glm::mat4 BranchModel(const glm::mat4 &tree, float heightOnTrunk, float yaw, float tilt)
{
    // 오른쪽부터 적용: X축으로 기울이고(tilt) → Y축으로 돌리고(yaw) → 줄기 위 높이로 옮긴다 → 나무 좌표계.
    return tree * glm::translate(glm::mat4(1.0f), glm::vec3(0, heightOnTrunk, 0)) *
           glm::rotate(glm::mat4(1.0f), glm::radians(yaw), AXIS_Y) * glm::rotate(glm::mat4(1.0f), glm::radians(tilt), AXIS_X);
}

// 검증(--proptest)용 기록: 둘 중 하나라도 켜져 있으면 그리지 않고 상자의 모델 행렬(단위 육면체 기준)만 모은다.
static std::vector<glm::mat4> *rockRecord = nullptr, *treeRecord = nullptr;

static void RecordOrDraw(std::vector<glm::mat4> *record, const glm::mat4 &parent, const glm::vec3 &position, const glm::vec3 &size,
                         const glm::vec3 &color, bool glow)
{
    if (rockRecord || treeRecord)
    {
        // 오른쪽부터 적용: 크기(S) → 자리(T) → 부모. DrawCube와 같은 행렬.
        if (record) { record->push_back(parent * glm::translate(glm::mat4(1.0f), position) * glm::scale(glm::mat4(1.0f), size)); }
        return;
    }
    if (glow) { DrawGlowCube(parent, position, size, color); }
    else { DrawCube(parent, position, size, color); }
}

static void RockCube(const glm::mat4 &parent, const glm::vec3 &position, const glm::vec3 &size, const glm::vec3 &color)
{
    RecordOrDraw(rockRecord, parent, position, size, color, false);
}

static void TreeCube(const glm::mat4 &parent, const glm::vec3 &position, const glm::vec3 &size, const glm::vec3 &color, bool glow = false)
{
    RecordOrDraw(treeRecord, parent, position, size, color, glow);
}

static void DrawBurntTree(const WallTree &wallTree)
{
    const glm::vec3 charred(0.1f, 0.07f, 0.06f), ember(1.0f, 0.45f, 0.1f), ash(0.22f, 0.2f, 0.19f);
    const glm::mat4 tree = TreeModel(wallTree);
    float h = wallTree.height;
    int seed = wallTree.seed;
    TreeCube(tree, {0, h * 0.5f, 0}, {0.2f, h, 0.2f}, charred); // 줄기.
    for (int i = 0; i < 3; ++i) // 비스듬히 뻗은 가지.
    {
        // 카메라 쪽(+X) 나무의 가지는 바깥(+X, yaw 20~160°)으로만 뻗어 길 쪽 시선을 가로지르지 않는다.
        float yaw = wallTree.base.x > 0.0f ? 20.0f + Hash(seed + i * 7) * 140.0f : Hash(seed + i * 7) * 360.0f;
        float tilt = 35.0f + Hash(seed + i * 11) * 30.0f;
        float length = h * (0.35f + Hash(seed + i * 13) * 0.3f);
        glm::mat4 branch = BranchModel(tree, h * (0.45f + 0.2f * static_cast<float>(i)), yaw, tilt);
        TreeCube(branch, {0, length * 0.5f, 0}, {0.1f, length, 0.1f}, charred);
    }
    if (wallTree.burning)
    {
        TreeCube(tree, {0, 0.12f, 0}, {0.5f, 0.24f, 0.5f}, ember, true); // 밑동의 달아오른 숯불.
    }
    else
    {
        TreeCube(tree, {0, 0.08f, 0}, {0.45f, 0.16f, 0.45f}, ash); // 다 타 버린 잿더미.
    }
}

// ── 절벽의 빈 자리 ──
static constexpr int MAX_WALL_GAPS = 16;
static WallGap wallGaps[MAX_WALL_GAPS];
static int wallGapCount = 0;

void SetWallGaps(const WallGap *gaps, int count)
{
    wallGapCount = std::min(std::max(count, 0), MAX_WALL_GAPS);
    for (int i = 0; i < wallGapCount; ++i) { wallGaps[i] = gaps[i]; }
}

bool WallGapAt(float side, float blockZ)
{
    for (int i = 0; i < wallGapCount; ++i)
    {
        const WallGap &gap = wallGaps[i];
        if (static_cast<float>(gap.side) * side > 0.0f && blockZ + WALL_STEP > gap.zStart && blockZ < gap.zEnd) { return true; }
    }
    return false;
}

void DrawCanyonWalls(float halfWidth, float zStart, float zEnd, const glm::vec3 &wallColor, WallStyle style, float visibleStart,
                     float visibleEnd)
{
    // 크기·색이 조금씩 다른 암석 덩어리를 두 층으로 쌓아 절벽을 만든다. 안쪽 면은 바닥 가장자리 밖에 둔다.
    // 협곡은 아래층을 지층처럼 띠로 나눈다: 아래 몸통 + 햇볕에 바랜 윗띠 + 안쪽 면에서 조금 튀어나온 어두운 줄.
    const glm::mat4 world(1.0f);
    const float depth = 4.0f, bandHeight = 0.7f;
    int count = static_cast<int>(std::ceil((zEnd - zStart) / WALL_STEP));
    for (int index = 0; index < count; ++index)
    {
        for (int sideIndex = 0; sideIndex < 2; ++sideIndex)
        {
            WallBlock block = MakeWallBlock(index, sideIndex, halfWidth, zStart, style);
            // 보이는 구간 밖의 덩어리는 그리지 않는다(모양은 index로 정해지므로 건너뛰어도 나머지가 달라지지 않는다).
            if (block.z + WALL_STEP < visibleStart || block.z > visibleEnd) { continue; }
            if (WallGapAt(block.side, block.z)) { continue; } // 갈림길에서 옆으로 열리는 자리.
            glm::vec3 color = wallColor * block.tone;
            float centerZ = block.z + WALL_STEP * 0.5f;
            float lowerX = block.side * (block.inner + depth * 0.5f);
            if (style == WallStyle::Canyon)
            {
                // 아래쪽은 균열 깊이까지 내려가 구덩이의 옆면이 된다.
                float bodyTop = block.height - bandHeight;
                RockCube(world, {lowerX, (bodyTop - 5.0f) * 0.5f, centerZ}, {depth, bodyTop + 5.0f, WALL_STEP}, color);
                RockCube(world, {lowerX, block.height - bandHeight * 0.5f, centerZ}, {depth, bandHeight, WALL_STEP},
                         glm::mix(color, glm::vec3(0.85f, 0.75f, 0.6f), 0.22f));
                float stripeY = 0.55f + Hash(index * 2 + sideIndex + 2400) * (bodyTop - 1.0f); // 층마다 높이가 다른 줄.
                RockCube(world, {block.side * (block.inner - 0.06f + depth * 0.5f), stripeY, centerZ}, {depth, 0.24f, WALL_STEP},
                         color * 0.72f);
            }
            else
            {
                RockCube(world, {lowerX, (block.height - 5.0f) * 0.5f, centerZ}, {depth, block.height + 5.0f, WALL_STEP}, color);
            }
            RockCube(world, {block.side * (block.inner + 1.2f + depth * 0.5f), block.height + block.upper * 0.5f, centerZ},
                     {depth, block.upper, WALL_STEP}, color * 0.9f);
            for (int t = 0; t < block.treeCount; ++t)
            {
                WallTree tree = block.trees[t];
                tree.burning = tree.burning && WallFireKept(tree.base); // 구간의 강약.
                DrawBurntTree(tree);
            }
        }
    }
}

std::vector<FireSpot> CanyonFireSpots(float halfWidth, float zStart, float zEnd, WallStyle style)
{
    wallHalfWidth = halfWidth;
    wallZStart = zStart;
    wallZEnd = zEnd;
    wallStyle = style;
    std::vector<FireSpot> spots;
    int count = static_cast<int>(std::ceil((zEnd - zStart) / WALL_STEP));
    for (int index = 0; index < count; ++index)
    {
        for (int sideIndex = 0; sideIndex < 2; ++sideIndex)
        {
            WallBlock block = MakeWallBlock(index, sideIndex, halfWidth, zStart, style);
            if (WallGapAt(block.side, block.z)) { continue; }
            for (int t = 0; t < block.treeCount; ++t)
            {
                const WallTree &tree = block.trees[t];
                if (!tree.burning)
                {
                    continue;
                }
                FireSpot spot;
                spot.position = tree.base + glm::vec3(0.0f, tree.height * 0.45f, 0.0f);
                spot.scale = 0.8f + tree.height * 0.35f;
                spots.push_back(spot);
            }
        }
    }
    return spots;
}

int CanyonWallBlockCount()
{
    return static_cast<int>(std::ceil((wallZEnd - wallZStart) / WALL_STEP));
}

void CanyonWallBoxes(std::vector<glm::mat4> &rocks, std::vector<glm::mat4> &trees)
{
    rockRecord = &rocks;
    treeRecord = &trees;
    DrawCanyonWalls(wallHalfWidth, wallZStart, wallZEnd, glm::vec3(1.0f), wallStyle, wallZStart, wallZEnd);
    rockRecord = nullptr;
    treeRecord = nullptr;
}

WallShape CanyonWallBlockShape(int index, int sideIndex)
{
    WallBlock block = MakeWallBlock(index, sideIndex, wallHalfWidth, wallZStart, wallStyle);
    WallShape shape{block.inner, block.height, block.upper, block.z, -1000.0f};
    if (wallStyle == WallStyle::Canyon && block.treeCount > 0) { shape.treeZ = block.trees[0].base.z; }
    return shape;
}

void DrawBurningLog(const Hazard &hazard, float time)
{
    const glm::vec3 bark(0.2f, 0.12f, 0.08f), charred(0.08f, 0.06f, 0.05f);
    glm::vec3 size = hazard.halfSize * 2.0f;
    const glm::mat4 base = glm::translate(glm::mat4(1.0f), hazard.position);
    DrawCube(base, {0, hazard.halfSize.y, 0}, size, bark);
    for (float side : {-1.0f, 1.0f}) // 양 끝의 그을린 단면.
    {
        DrawCube(base, {side * (hazard.halfSize.x + 0.03f), hazard.halfSize.y, 0}, {0.06f, size.y * 0.8f, size.z * 0.8f}, charred);
    }
    // 갈라진 틈으로 보이는 숯불: 조각마다 다른 박자로 밝기와 크기가 일렁인다.
    for (int i = 0; i < 5; ++i)
    {
        float flicker = 0.75f + 0.25f * std::sin(time * (7.0f + static_cast<float>(i) * 1.7f) + static_cast<float>(i));
        float x = (static_cast<float>(i) - 2.0f) * hazard.halfSize.x * 0.4f;
        DrawGlowCube(base, {x, size.y + 0.01f, (Hash(i + 500) - 0.5f) * size.z * 0.5f},
                     {size.x * 0.14f * flicker, 0.06f, size.z * 0.35f}, glm::vec3(1.0f, 0.5f, 0.1f) * flicker);
    }
}

// ── 불길 장벽 ──
// 꺼진 정도: 1 = 활활 탐, 0 = 다 꺼짐. 꺼진 시각(breakTime)부터 FIRE_FADE_TIME 동안 1 → 0으로 줄어든다.
static float FireStrength(const Obstacle &obstacle, float stateTime)
{
    if (!obstacle.consumed)
    {
        return 1.0f;
    }
    return std::clamp(1.0f - (stateTime - obstacle.breakTime) / FIRE_FADE_TIME, 0.0f, 1.0f);
}

void DrawFireWall(const Obstacle &obstacle, float time, float stateTime)
{
    const glm::vec3 charcoal(0.12f, 0.09f, 0.08f), bark(0.2f, 0.12f, 0.08f), ash(0.3f, 0.28f, 0.27f);
    const float width = obstacle.halfSize.x * 2.0f;
    const glm::mat4 base = glm::translate(glm::mat4(1.0f), glm::vec3(obstacle.position.x, 0.0f, obstacle.position.z));
    float strength = FireStrength(obstacle, stateTime);

    // 1) 불투명: 숯 더미(크기가 다른 덩어리 9개) + 엇갈려 쌓인 통나무 2개.
    const int pieces = 9;
    for (int i = 0; i < pieces; ++i)
    {
        float x = -obstacle.halfSize.x + (static_cast<float>(i) + 0.5f) * width / pieces;
        float h = 0.25f + Hash(i + 700) * 0.25f;
        float yaw = (Hash(i + 720) - 0.5f) * 30.0f;
        // 오른쪽부터 적용: Y축으로 비틀고(R) → 더미 자리로 옮긴다(T) → 장벽 좌표계.
        glm::mat4 lump = base * glm::translate(glm::mat4(1.0f), glm::vec3(x, h * 0.5f, (Hash(i + 740) - 0.5f) * 0.4f)) *
                         glm::rotate(glm::mat4(1.0f), glm::radians(yaw), AXIS_Y);
        DrawCube(lump, {0, 0, 0}, {width / pieces * 1.15f, h, 0.8f + Hash(i + 760) * 0.4f}, charcoal * (0.8f + Hash(i + 780) * 0.4f));
    }
    for (float side : {-1.0f, 1.0f})
    {
        // 오른쪽부터 적용: Y축으로 12도 엇갈리게(R) → 더미 위로 올린다(T).
        glm::mat4 log = base * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.42f, side * 0.15f)) *
                        glm::rotate(glm::mat4(1.0f), glm::radians(side * 6.0f), AXIS_Y);
        DrawCube(log, {0, 0, 0}, {width * 0.95f, 0.26f, 0.26f}, bark);
    }
    // 숯불: 타는 동안은 스스로 빛나고, 다 꺼지면 회색 재로 남는다.
    for (int i = 0; i < 7; ++i)
    {
        float x = (static_cast<float>(i) - 3.0f) * width / 8.0f + (Hash(i + 800) - 0.5f) * 0.4f;
        glm::vec3 position(x, 0.56f, (Hash(i + 820) - 0.5f) * 0.5f);
        glm::vec3 size(0.5f, 0.06f, 0.35f);
        if (strength > 0.0f)
        {
            float flicker = 0.75f + 0.25f * std::sin(time * (6.0f + static_cast<float>(i)) + static_cast<float>(i) * 2.0f);
            DrawGlowCube(base, position, size, glm::mix(glm::vec3(0.3f, 0.1f, 0.05f), glm::vec3(1.0f, 0.5f, 0.1f) * flicker, strength));
        }
        else
        {
            DrawCube(base, position, size, ash);
        }
    }

    // 2) 반투명: 불길 판 3겹(뒤 빨강 → 가운데 주황 → 앞 노랑) × 6칸. 높이·알파가 칸마다 다른 박자의 sin으로 일렁이고,
    //    스스로 빛나므로 조명을 끈다(lit = false). 목록에 넣기만 하고 DrawTransparentObjects()가 먼 것부터 그린다.
    if (strength <= 0.0f)
    {
        return;
    }
    const glm::vec3 layerColor[3]{{1.0f, 0.3f, 0.05f}, {1.0f, 0.55f, 0.1f}, {1.0f, 0.85f, 0.3f}};
    const float layerHeight[3]{2.6f, 2.0f, 1.4f};
    const float layerZ[3]{0.3f, 0.0f, -0.3f}; // 진행 방향(+Z) 쪽이 뒤.
    const int columns = 6;
    const float columnWidth = width / columns;
    for (int layer = 0; layer < 3; ++layer)
    {
        for (int c = 0; c < columns; ++c)
        {
            float phase = time * (2.6f + 0.7f * static_cast<float>(layer)) + static_cast<float>(c) * 1.9f + static_cast<float>(layer) * 1.3f;
            float h = layerHeight[layer] * (0.8f + 0.2f * std::sin(phase)) * strength;
            float alpha = (0.38f + 0.14f * std::sin(phase * 1.3f + 1.0f)) * strength;
            float x = -obstacle.halfSize.x + (static_cast<float>(c) + 0.5f) * columnWidth;
            DrawTransparentCube(base, {x, 0.3f + h * 0.5f, layerZ[layer]}, {columnWidth, h, 0.12f}, layerColor[layer], alpha, false);
            // 판 위의 혀 모양 불꽃: 더 좁고 노랗게.
            float tip = h * (0.35f + 0.15f * std::sin(phase * 1.7f));
            DrawTransparentCube(base, {x + std::sin(phase) * columnWidth * 0.15f, 0.3f + h + tip * 0.5f, layerZ[layer]},
                                {columnWidth * 0.45f, tip, 0.1f}, glm::mix(layerColor[layer], glm::vec3(1.0f, 0.95f, 0.5f), 0.5f),
                                alpha * 0.8f, false);
        }
    }
}

// ── 강 ──
void DrawRiver(const Obstacle &obstacle, float halfWidth, float time)
{
    const glm::mat4 world(1.0f);
    const glm::vec3 mud(0.28f, 0.22f, 0.17f), bank(0.34f, 0.26f, 0.19f), wetBank(0.26f, 0.22f, 0.18f), stone(0.42f, 0.42f, 0.44f);
    const float width = halfWidth * 2.0f;
    const float front = obstacle.position.z - RIVER_HALF_LENGTH, back = obstacle.position.z + RIVER_HALF_LENGTH;

    // 1) 불투명: 강바닥(바닥보다 RIVER_BED_DEPTH 낮다)과 앞뒤 강둑 벽(바닥 아래에 놓아 윗면이 바닥과 겹치지 않게).
    DrawCube(world, {0, -RIVER_BED_DEPTH - 0.25f, obstacle.position.z}, {width, 0.5f, RIVER_HALF_LENGTH * 2.0f}, mud);
    DrawCube(world, {0, -RIVER_BED_DEPTH * 0.5f - 0.01f, front - 0.5f}, {width, RIVER_BED_DEPTH, 1.0f}, bank);
    DrawCube(world, {0, -RIVER_BED_DEPTH * 0.5f - 0.01f, back + 0.5f}, {width, RIVER_BED_DEPTH, 1.0f}, bank);
    for (int i = 0; i < 10; ++i) // 강바닥의 돌.
    {
        float size = 0.2f + Hash(i + 900) * 0.35f;
        glm::vec3 position((Hash(i + 910) - 0.5f) * (width - 1.0f), -RIVER_BED_DEPTH + size * 0.3f,
                           obstacle.position.z + (Hash(i + 920) - 0.5f) * (RIVER_HALF_LENGTH * 2.0f - 0.6f));
        // 오른쪽부터 적용: Y축으로 돌리고(R) → 강바닥 위로 옮긴다(T).
        glm::mat4 rock = glm::translate(glm::mat4(1.0f), position) * glm::rotate(glm::mat4(1.0f), glm::radians(Hash(i + 930) * 90.0f), AXIS_Y);
        DrawCube(rock, {0, 0, 0}, {size, size * 0.6f, size * 0.8f}, stone * (0.8f + Hash(i + 940) * 0.3f));
    }
    // 강기슭 턱: 물이 넘치지 않도록 둑 가장자리에 낮은 턱과 돌을 둔다.
    for (float edge : {front - 0.2f, back + 0.2f})
    {
        DrawCube(world, {0, 0.09f, edge}, {width, 0.18f, 0.4f}, wetBank);
        for (int i = 0; i < 5; ++i)
        {
            float size = 0.25f + Hash(i + static_cast<int>(edge) * 7 + 960) * 0.2f;
            float x = -halfWidth + (static_cast<float>(i) + 0.2f + Hash(i + 970) * 0.6f) * width / 5.0f;
            DrawCube(world, {x, 0.15f, edge}, {size, size * 0.7f, size}, stone * 0.85f);
        }
    }

    // 2) 반투명: 물 평면. 꼭짓점을 월드 좌표로 넘기고 UV = 월드 (x, z) / 3m. 강은 협곡을 가로질러(x 방향) 흐르므로
    //    매 프레임 u에 시간 × 흐름 속도를 더해 무늬를 민다. 1을 넘는 UV는 GL_REPEAT로 반복된다.
    const float tile = 3.0f, flow = 0.25f;
    const glm::vec3 corners[4]{{-halfWidth, WATER_LEVEL, front}, {-halfWidth, WATER_LEVEL, back},
                               {halfWidth, WATER_LEVEL, back}, {halfWidth, WATER_LEVEL, front}}; // 위에서 볼 때 반시계 방향.
    glm::vec2 uvs[4];
    for (int i = 0; i < 4; ++i)
    {
        uvs[i] = glm::vec2(corners[i].x / tile + time * flow, corners[i].z / tile);
    }
    DrawTransparentQuad(corners, uvs, waterTexture, glm::vec3(0.9f, 1.0f, 1.0f), 0.62f);
}
