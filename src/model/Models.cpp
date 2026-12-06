#include "model/Models.h"

// 행렬은 모두 단위행렬에서 만든 translate · rotate · scale의 곱이며, 곱셈은 오른쪽부터 정점에 적용된다.
// 예: parent * T(p) * R(a) → 먼저 a만큼 돌리고(R), p로 옮긴 뒤(T), 부모 좌표계에 붙인다(parent).

static const glm::vec3 AXIS_X(1, 0, 0), AXIS_Y(0, 1, 0), AXIS_Z(0, 0, 1);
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

// 모델(동물 몸통·장애물) 텍스처 상자: USE_MODEL_TEXTURES가 꺼지면 일반 단색 상자로 그린다.
static void ModelCube(const glm::mat4 &parent, const glm::vec3 &position, const glm::vec3 &size, const glm::vec3 &color,
                      WorldTexture texture, float tileMeters)
{
    if (USE_MODEL_TEXTURES) { DrawTexturedCube(parent, position, size, color, GetWorldTexture(texture), tileMeters); }
    else { DrawCube(parent, position, size, color); }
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

    ModelCube(body, {0, GAZELLE_BODY_Y, 0}, {GAZELLE_BODY_W, GAZELLE_BODY_H, GAZELLE_BODY_D}, coat, WorldTexture::CoatGazelle, 0.9f);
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
    // 밤의 재 바닥과 갈리도록 위에서 아래로 명암을 둔다(코끼리와 같은 3띠 방식, 겉 치수는 그대로):
    // 등과 어깨 혹 윗면은 한 단계 밝은 황갈색, 옆면은 갈색, 배와 다리는 짙은 고동색으로 바닥과 뚜렷이 나눈다.
    const glm::vec3 backTop = Highlight({0.86f, 0.70f, 0.50f}, highlight), humpTop = Highlight({0.76f, 0.58f, 0.38f}, highlight);
    const glm::vec3 coat = Highlight({0.36f, 0.22f, 0.14f}, highlight), mane = Highlight({0.14f, 0.09f, 0.06f}, highlight);
    const glm::vec3 dark = Highlight({0.08f, 0.05f, 0.035f}, highlight);
    const glm::vec3 horn = Highlight({0.96f, 0.92f, 0.82f}, highlight), nose = Highlight({0.09f, 0.06f, 0.05f}, highlight);
    const glm::mat4 body = AnimalModel(animal, boosted);

    const float bellyBand = 0.18f, backBand = 0.24f, sideBand = BISON_BODY_H - bellyBand - backBand;
    const float bodyBottom = BISON_BODY_Y - BISON_BODY_H * 0.5f;
    ModelCube(body, {0, bodyBottom + bellyBand * 0.5f, 0}, {BISON_BODY_W, bellyBand, BISON_BODY_D}, dark, WorldTexture::CoatBison, 0.85f);
    ModelCube(body, {0, bodyBottom + bellyBand + sideBand * 0.5f, 0}, {BISON_BODY_W, sideBand, BISON_BODY_D}, coat, WorldTexture::CoatBison, 0.85f);
    ModelCube(body, {0, BISON_BODY_Y + BISON_BODY_H * 0.5f - backBand * 0.5f, 0}, {BISON_BODY_W, backBand, BISON_BODY_D}, backTop,
              WorldTexture::CoatBison, 0.85f);
    // 어깨 혹(전체 높이 0.50 유지): 아래 갈기 0.34 + 윗면 밝은 띠 0.16.
    ModelCube(body, {0, BISON_BODY_Y + 0.37f, 0.52f}, {0.92f, 0.34f, 0.86f}, mane, WorldTexture::CoatBison, 0.85f);
    ModelCube(body, {0, BISON_BODY_Y + 0.62f, 0.52f}, {0.92f, 0.16f, 0.86f}, humpTop, WorldTexture::CoatBison, 0.85f);
    DrawCube(body, {0, BISON_BODY_Y - 0.05f, 1.05f}, {0.62f, 0.62f, 0.5f}, mane);  // 낮고 큰 머리.
    DrawCube(body, {0, BISON_BODY_Y + 0.24f, 1.05f}, {0.56f, 0.08f, 0.44f}, humpTop); // 정수리 밝은 띠.
    DrawCube(body, {0, BISON_BODY_Y - 0.42f, 1.12f}, {0.24f, 0.24f, 0.2f}, dark);  // 턱수염.
    DrawCube(body, {0, BISON_BODY_Y - 0.12f, 1.31f}, {0.34f, 0.2f, 0.04f}, nose);  // 코.
    for (float side : {-1.0f, 1.0f}) // 옆으로 뻗었다가 위로 꺾이는 뿔.
    {
        DrawCube(body, {side * 0.4f, BISON_BODY_Y + 0.2f, 1.05f}, {0.2f, 0.09f, 0.09f}, horn);
        DrawCube(body, {side * 0.47f, BISON_BODY_Y + 0.31f, 1.05f}, {0.08f, 0.2f, 0.08f}, horn);
    }
    DrawCube(body, {0, BISON_BODY_Y, -0.94f}, {0.08f, 0.5f, 0.08f}, dark); // 꼬리.

    const float swing = std::sin(legPhase) * 30.0f;
    const float x = BISON_BODY_W * 0.5f - BISON_LEG_THICKNESS * 0.5f, z = BISON_BODY_D * 0.5f - BISON_LEG_THICKNESS * 0.5f;
    DrawLeg(body, {-x, BISON_LEG_LENGTH, z}, BISON_LEG_LENGTH, BISON_LEG_THICKNESS, swing, dark);
    DrawLeg(body, {x, BISON_LEG_LENGTH, z}, BISON_LEG_LENGTH, BISON_LEG_THICKNESS, -swing, dark);
    DrawLeg(body, {-x, BISON_LEG_LENGTH, -z}, BISON_LEG_LENGTH, BISON_LEG_THICKNESS, -swing, dark);
    DrawLeg(body, {x, BISON_LEG_LENGTH, -z}, BISON_LEG_LENGTH, BISON_LEG_THICKNESS, swing, dark);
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
    ModelCube(body, {0, bodyBottom + bellyBand * 0.5f, 0}, {ELEPHANT_BODY_W, bellyBand, ELEPHANT_BODY_D}, belly,
              WorldTexture::CoatElephant, 1.15f);
    ModelCube(body, {0, bodyBottom + bellyBand + sideBand * 0.5f, 0}, {ELEPHANT_BODY_W, sideBand, ELEPHANT_BODY_D}, skin,
              WorldTexture::CoatElephant, 1.15f);
    ModelCube(body, {0, ELEPHANT_BODY_Y + ELEPHANT_BODY_H * 0.5f - backBand * 0.5f, 0}, {ELEPHANT_BODY_W, backBand, ELEPHANT_BODY_D}, top,
              WorldTexture::CoatElephant, 1.15f);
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

    ModelCube(body, {0, HIPPO_BODY_Y, 0}, {HIPPO_BODY_W, HIPPO_BODY_H, HIPPO_BODY_D}, skin, WorldTexture::CoatHippo, 1.1f);
    ModelCube(body, {0, HIPPO_BODY_Y + 0.45f, 0}, {1.1f, 0.1f, 1.8f}, skin, WorldTexture::CoatHippo, 1.1f);  // 등 덮개: 통처럼 둥글게, 윗면 = 1.2.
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
// 상자 34개(아기 동물·토끼 수준): 조끼 몸통(깃·단추·배) → 큰 머리(2등신에 가깝게) → 얼굴 판·주둥이·코·입·눈·볼 / 큰 귀(안쪽 살색),
// 팔·다리(끝에 살색 손발), 3마디로 끝이 말린 꼬리. UI 초상(assets/textures/ui/monkey.png: 둥근 얼굴, 큰 귀, 웃는 얼굴)과 닮게 했다.
// 계층: MonkeyModel(앉은 자리) → 몸통(들썩임·기울기) → 머리 / 팔·다리 관절 / 꼬리 마디(실습19·23의 부모 행렬 체인).
static const glm::vec3 MONKEY_FUR(0.50f, 0.30f, 0.16f), MONKEY_SKIN(0.96f, 0.80f, 0.62f), MONKEY_MUZZLE(1.0f, 0.89f, 0.74f);
static const glm::vec3 MONKEY_VEST(0.86f, 0.18f, 0.14f), MONKEY_COLLAR(0.98f, 0.88f, 0.62f), MONKEY_BUTTON(1.0f, 0.78f, 0.22f);
static const glm::vec3 MONKEY_DARK(0.12f, 0.07f, 0.05f), MONKEY_WHITE(0.98f, 0.97f, 0.94f), MONKEY_CHEEK(0.97f, 0.56f, 0.55f);
static const glm::vec3 MONKEY_MOUTH(0.55f, 0.12f, 0.12f), MONKEY_TONGUE(0.98f, 0.52f, 0.55f);

static glm::mat4 MonkeyModel(const glm::vec3 &position)
{
    return glm::translate(glm::mat4(1.0f), position);
}

// 팔·다리 하나: 관절 피벗에서 Z축으로 벌리고(angleZ) X축으로 앞뒤로 흔든 뒤(angleX) 아래(-Y)로 뻗는다. 끝에 살색 손·발.
static void DrawMonkeyLimb(const glm::mat4 &body, const glm::vec3 &pivot, float angleX, float angleZ, float length, float thickness,
                           const glm::vec3 &endSize, float endForward)
{
    // 오른쪽부터 적용: 앞뒤 흔들기(Rx) → 옆으로 벌리기(Rz) → 관절 자리로 이동(T) → 몸통 좌표계.
    glm::mat4 limb = body * glm::translate(glm::mat4(1.0f), pivot) * glm::rotate(glm::mat4(1.0f), glm::radians(angleZ), AXIS_Z) *
                     glm::rotate(glm::mat4(1.0f), glm::radians(angleX), AXIS_X);
    DrawCube(limb, {0.0f, -length * 0.5f, 0.0f}, {thickness, length, thickness}, MONKEY_FUR);
    DrawCube(limb, {0.0f, -length - endSize.y * 0.35f, endForward}, endSize, MONKEY_SKIN);
}

// 눈 하나(2상자). 보통은 흰자 + 검은 눈동자(가끔 깜빡이면 납작해진다), 묘기 중에는 웃는 눈(^), 피해 중에는 질끈 감은 눈(> <).
static void DrawMonkeyEye(const glm::mat4 &head, float side, MonkeyFace face, float open)
{
    const float x = side * 0.075f, y = 0.60f, z = 0.205f;
    if (face == MonkeyFace::Worried)
    {
        // 걱정: 보통 눈 위에 안쪽 끝이 올라가고 바깥 끝이 처진 눈썹(Z축으로 기울인 짧은 막대).
        // 오른쪽부터 적용: Z축으로 기울이고(R) → 눈 위 자리로 이동(T) → 머리 좌표계.
        glm::mat4 brow = head * glm::translate(glm::mat4(1.0f), glm::vec3(x, y + 0.075f, z + 0.01f)) *
                         glm::rotate(glm::mat4(1.0f), glm::radians(-side * 22.0f), AXIS_Z);
        DrawCube(brow, glm::vec3(0.0f), {0.075f, 0.018f, 0.02f}, MONKEY_DARK);
    }
    if (face == MonkeyFace::Normal || face == MonkeyFace::Worried)
    {
        DrawCube(head, {x, y, z}, {0.08f, 0.09f * open, 0.02f}, MONKEY_WHITE);
        DrawCube(head, {x - side * 0.008f, y - 0.006f * open, z + 0.012f}, {0.045f, 0.058f * open, 0.02f}, MONKEY_DARK);
        return;
    }
    // ^ 모양(웃음) 또는 > < 모양(질끈): 짧은 막대 두 개를 서로 반대로 기울여 붙인다.
    const float tilt = face == MonkeyFace::Joy ? 32.0f : 26.0f;
    for (float half : {-1.0f, 1.0f})
    {
        float angle = face == MonkeyFace::Joy ? -half * tilt : half * side * tilt;
        float dx = face == MonkeyFace::Joy ? half * 0.02f : 0.0f, dy = face == MonkeyFace::Joy ? 0.0f : half * 0.018f;
        // 오른쪽부터 적용: Z축으로 기울이고(R) → 눈 자리로 이동(T) → 머리 좌표계.
        glm::mat4 bar = head * glm::translate(glm::mat4(1.0f), glm::vec3(x + dx, y + dy, z + 0.01f)) *
                        glm::rotate(glm::mat4(1.0f), glm::radians(angle), AXIS_Z);
        DrawCube(bar, glm::vec3(0.0f), {0.05f, 0.018f, 0.02f}, MONKEY_DARK);
    }
}

// 원숭이 자세 값(몸통 들썩임·숙임, 고개, 팔·다리 관절 각도, 꼬리). 0번 = 왼쪽(-X) 팔·다리, 1번 = 오른쪽(+X).
struct MonkeyPose
{
    float bob = 0.0f, lean = 0.0f, nod = 0.0f;
    float armX[2]{}, armZ[2]{}, legX[2]{}, legZ[2]{};
    float tailSway = 0.0f;
    bool tailStraight = false; // 점프·환호: 꼬리를 덜 말고 뒤로 뻗는다.
};

static void DrawMonkeyPosed(const glm::vec3 &position, const MonkeyPose &pose, MonkeyFace face, float blink);

void DrawMonkey(const glm::vec3 &position, float time, bool jumping, MonkeyFace face)
{
    // 몸통: 탑승 중에는 달리는 박자(초당 약 2번)에 맞춰 조금 들썩이며 앞으로 숙인다. 점프 중에는 곧게 편다.
    const float beat = std::sin(time * 12.0f);
    MonkeyPose pose;
    pose.bob = jumping ? 0.04f : 0.025f * std::abs(beat);
    pose.lean = jumping ? -4.0f : 8.0f + 3.0f * beat;
    pose.nod = jumping ? -8.0f : 4.0f * beat - pose.lean * 0.6f;
    // 팔: 탑승 중에는 두 손을 앞쪽 아래로 뻗어 동물 등을 붙잡고 박자에 맞춰 당긴다. 점프 중에는 두 팔을 머리 위로 들어 벌린다.
    // 다리: 탑승 중에는 동물 등을 양옆으로 걸터앉고, 점프 중에는 벌린 채 번갈아 찬다.
    const float kick = std::sin(time * 18.0f) * 24.0f;
    for (int i = 0; i < 2; ++i)
    {
        float side = i == 0 ? -1.0f : 1.0f;
        pose.armX[i] = jumping ? -165.0f : -32.0f + 6.0f * beat;
        pose.armZ[i] = jumping ? -side * 28.0f : side * 8.0f;
        pose.legX[i] = jumping ? side * kick : -25.0f;
        pose.legZ[i] = jumping ? side * 32.0f : side * 62.0f;
    }
    // 꼬리: 달릴 때 좌우로 흔들리고, 점프 중에는 뒤로 곧게 뻗는다.
    pose.tailSway = jumping ? 6.0f * beat : 22.0f * std::sin(time * 6.0f);
    pose.tailStraight = jumping;
    const float blink = std::fmod(time + 1.3f, 3.2f) < 0.12f ? 0.15f : 1.0f; // 약 3.2초마다 0.12초 깜빡인다.
    DrawMonkeyPosed(position, pose, face, blink);
}

void DrawMonkeyTitle(const glm::vec3 &position, float time, bool comfort)
{
    MonkeyPose pose;
    if (comfort)
    {
        // 달래기: 앞(우는 아기 쪽)으로 몸을 기울이고 고개를 숙여 내려다본다. 왼팔(0번)을 앞으로 뻗어 아기 머리 위에서
        // 천천히 위아래로 쓰다듬고(약 2.4초에 한 번), 오른팔은 무릎에 둔다. 표정은 걱정(MonkeyFace::Worried).
        // (고침) 몸을 앞으로 숙이면 옆으로 쓰러지는 것처럼 보여서, 똑바로 서서 위쪽 단의 아기를 올려다보게 했다.
        // 아기 쪽 팔(0번)을 위·바깥으로 들어 아기를 토닥이고(약 1.6초에 한 번), 반대쪽 팔은 내려 둔다. 몸은 천천히 오르내린다.
        float pat = std::sin(time * 4.0f);
        pose.bob = 0.02f * (0.5f + 0.5f * std::sin(time * 2.0f));
        pose.lean = -3.0f;                                // 조금 뒤로 젖혀 올려다본다.
        pose.nod = -12.0f + 4.0f * std::sin(time * 1.3f); // 고개를 들어 아기를 본다(가끔 끄덕인다).
        pose.armX[0] = -142.0f + 12.0f * pat;             // 팔을 머리 높이 위로 들어 위아래로 토닥인다.
        pose.armZ[0] = 34.0f;                             // 아기 쪽(바깥)으로 벌린다.
        pose.armX[1] = -12.0f;
        pose.armZ[1] = -8.0f;
        pose.tailSway = 14.0f * std::sin(time * 1.5f);
    }
    else
    {
        // 환호: 두 팔을 번쩍 들어 흔들며 통통 뛴다(MonkeyFace::Joy).
        float hop = std::abs(std::sin(time * 5.5f));
        pose.bob = 0.18f * hop;
        pose.lean = -6.0f;
        pose.nod = -10.0f + 6.0f * hop;
        pose.tailSway = 12.0f * std::sin(time * 5.5f);
        pose.tailStraight = true;
    }
    for (int i = 0; i < 2; ++i)
    {
        float side = i == 0 ? -1.0f : 1.0f;
        pose.legX[i] = comfort ? 0.0f : side * std::sin(time * 11.0f) * 20.0f; // 달랠 때는 두 발로 곧게 선다.
        pose.legZ[i] = comfort ? side * 10.0f : side * 34.0f;
        if (!comfort)
        {
            pose.armX[i] = -165.0f + 14.0f * std::sin(time * 11.0f + side);
            pose.armZ[i] = -side * (30.0f + 10.0f * std::sin(time * 5.5f));
        }
    }
    const float blink = std::fmod(time + 0.7f, 3.6f) < 0.14f ? 0.15f : 1.0f;
    DrawMonkeyPosed(position, pose, comfort ? MonkeyFace::Worried : MonkeyFace::Joy, blink);
}

void DrawMonkeyGuide(const glm::vec3 &position, float time, float pointing, bool hopping)
{
    const float beat = std::sin(time * 12.0f);
    MonkeyPose pose;
    pose.bob = hopping ? 0.04f : 0.02f * std::abs(beat);
    pose.lean = hopping ? -4.0f : 16.0f + 2.0f * beat; // 플레이어 쪽(앞)으로 기울인다.
    pose.nod = hopping ? -8.0f : -6.0f;                // 앞의 플레이어를 보도록 고개를 든다.
    const float point = std::clamp(pointing, 0.0f, 1.0f);
    for (int i = 0; i < 2; ++i)
    {
        float side = i == 0 ? -1.0f : 1.0f;
        pose.armX[i] = hopping ? -165.0f : -32.0f + 6.0f * beat;
        pose.armZ[i] = hopping ? -side * 28.0f : side * 8.0f;
        pose.legX[i] = hopping ? side * std::sin(time * 18.0f) * 24.0f : -25.0f;
        pose.legZ[i] = hopping ? side * 32.0f : side * 62.0f;
    }
    if (!hopping && point > 0.0f)
    {
        // 오른팔(1번)을 앞 위로 들어 가리키고 손을 까딱인다.
        pose.armX[1] = glm::mix(pose.armX[1], -128.0f + 8.0f * std::sin(time * 9.0f), point);
        pose.armZ[1] = glm::mix(pose.armZ[1], -6.0f, point);
    }
    pose.tailSway = 16.0f * std::sin(time * 6.0f);
    pose.tailStraight = hopping;
    const float blink = std::fmod(time + 1.9f, 3.4f) < 0.12f ? 0.15f : 1.0f;
    DrawMonkeyPosed(position, pose, point > 0.5f ? MonkeyFace::Joy : MonkeyFace::Normal, blink);
}

static void DrawMonkeyPosed(const glm::vec3 &position, const MonkeyPose &pose, MonkeyFace face, float blink)
{
    const glm::mat4 model = MonkeyModel(position);
    const float bob = pose.bob, lean = pose.lean;
    // 오른쪽부터 적용: 앞으로 숙이기(Rx) → 들썩이는 높이만큼 올리기(T) → 앉은 자리 좌표계.
    const glm::mat4 body = model * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, bob, 0.0f)) *
                           glm::rotate(glm::mat4(1.0f), glm::radians(lean), AXIS_X);

    // 1) 조끼 몸통(1) + 열린 조끼 사이의 배(2) + 깃(3) + 단추 둘(4~5).
    DrawCube(body, {0.0f, 0.20f, 0.0f}, {0.30f, 0.30f, 0.22f}, MONKEY_VEST);
    DrawCube(body, {0.0f, 0.19f, 0.112f}, {0.12f, 0.22f, 0.01f}, MONKEY_MUZZLE);
    DrawCube(body, {0.0f, 0.36f, 0.0f}, {0.32f, 0.05f, 0.24f}, MONKEY_COLLAR);
    for (float side : {-1.0f, 1.0f}) { DrawCube(body, {side * 0.1f, 0.21f, 0.115f}, {0.035f, 0.035f, 0.012f}, MONKEY_BUTTON); }

    // 2) 큰 머리(6): 몸통 위에서 고개를 끄덕인다(자세 값 pose.nod).
    const float nod = pose.nod;
    // 오른쪽부터 적용: 고개 끄덕임(Rx) → 목 자리로 이동(T) → 몸통 좌표계.
    const glm::mat4 head = body * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.38f, 0.0f)) *
                           glm::rotate(glm::mat4(1.0f), glm::radians(nod), AXIS_X) *
                           glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -0.38f, 0.0f));
    DrawCube(head, {0.0f, 0.56f, 0.0f}, {0.42f, 0.36f, 0.36f}, MONKEY_FUR);
    // 얼굴 판: 아래 넓은 판(7) + 눈 자리의 좁은 판(8)으로 위가 둥근 얼굴. 튀어나온 밝은 주둥이(9)와 코(10).
    DrawCube(head, {0.0f, 0.505f, 0.185f}, {0.32f, 0.20f, 0.03f}, MONKEY_SKIN);
    DrawCube(head, {0.0f, 0.615f, 0.185f}, {0.27f, 0.10f, 0.03f}, MONKEY_SKIN);
    DrawCube(head, {0.0f, 0.475f, 0.22f}, {0.20f, 0.12f, 0.08f}, MONKEY_MUZZLE);
    DrawCube(head, {0.0f, 0.522f, 0.264f}, {0.07f, 0.035f, 0.02f}, MONKEY_DARK);
    // 입(11~13): 보통은 웃는 입(가로 막대 + 위로 올라간 양끝), 묘기 중에는 활짝 벌린 입과 혀, 피해 중에는 작게 벌린 입.
    if (face == MonkeyFace::Joy)
    {
        DrawCube(head, {0.0f, 0.448f, 0.262f}, {0.11f, 0.06f, 0.01f}, MONKEY_MOUTH);
        DrawCube(head, {0.0f, 0.432f, 0.266f}, {0.07f, 0.025f, 0.01f}, MONKEY_TONGUE);
    }
    else if (face == MonkeyFace::Hurt)
    {
        DrawCube(head, {0.0f, 0.45f, 0.262f}, {0.05f, 0.045f, 0.01f}, MONKEY_MOUTH);
    }
    else if (face == MonkeyFace::Worried)
    {
        // 걱정: 꼭 다문 짧은 입, 양끝이 살짝 처진다.
        DrawCube(head, {0.0f, 0.452f, 0.262f}, {0.06f, 0.016f, 0.01f}, MONKEY_DARK);
        for (float side : {-1.0f, 1.0f}) { DrawCube(head, {side * 0.036f, 0.443f, 0.262f}, {0.016f, 0.024f, 0.01f}, MONKEY_DARK); }
    }
    else
    {
        DrawCube(head, {0.0f, 0.452f, 0.262f}, {0.09f, 0.018f, 0.01f}, MONKEY_DARK);
        for (float side : {-1.0f, 1.0f}) { DrawCube(head, {side * 0.05f, 0.465f, 0.262f}, {0.018f, 0.035f, 0.01f}, MONKEY_DARK); }
    }
    // 눈(14~17): blink만큼 납작해진다(깜빡임). 볼 터치(18~19).
    for (float side : {-1.0f, 1.0f})
    {
        DrawMonkeyEye(head, side, face, blink);
        DrawCube(head, {side * 0.125f, 0.49f, 0.2f}, {0.06f, 0.035f, 0.02f}, MONKEY_CHEEK);
    }
    // 큰 귀(20~23): 머리 양옆의 갈색 판과 앞쪽의 살색 안쪽.
    for (float side : {-1.0f, 1.0f})
    {
        DrawCube(head, {side * 0.26f, 0.58f, 0.0f}, {0.12f, 0.16f, 0.07f}, MONKEY_FUR);
        DrawCube(head, {side * 0.27f, 0.58f, 0.04f}, {0.07f, 0.10f, 0.01f}, MONKEY_SKIN);
    }

    // 3) 팔(24~27)과 4) 다리(28~31): 자세 값의 관절 각도(0번 = 왼쪽 -X, 1번 = 오른쪽 +X).
    for (int i = 0; i < 2; ++i)
    {
        float side = i == 0 ? -1.0f : 1.0f;
        DrawMonkeyLimb(body, {side * 0.18f, 0.32f, 0.0f}, pose.armX[i], pose.armZ[i], 0.22f, 0.08f, {0.095f, 0.08f, 0.095f}, 0.0f);
        DrawMonkeyLimb(body, {side * 0.09f, 0.08f, 0.02f}, pose.legX[i], pose.legZ[i], 0.18f, 0.09f, {0.10f, 0.05f, 0.14f}, 0.03f);
    }

    // 5) 꼬리(32~34): 엉덩이에서 뒤로 뻗어 마디마다 위로 더 굽어 끝이 말린다(tailStraight면 덜 말고 뒤로 뻗는다).
    const float sway = pose.tailSway;
    const bool straight = pose.tailStraight;
    const float curl[3]{straight ? 8.0f : 28.0f, straight ? 4.0f : 42.0f, straight ? 10.0f : 60.0f};
    const float segLength[3]{0.16f, 0.13f, 0.10f}, segThick[3]{0.055f, 0.05f, 0.045f};
    // 오른쪽부터 적용: 좌우 흔들기(Ry) → 엉덩이 뒤쪽으로 이동(T) → 몸통 좌표계.
    glm::mat4 tail = body * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.1f, -0.11f)) *
                     glm::rotate(glm::mat4(1.0f), glm::radians(sway), AXIS_Y);
    for (int i = 0; i < 3; ++i)
    {
        // 오른쪽부터 적용: 이 마디를 위로 굽히고(Rx) → 앞 마디 끝으로 이동(T, 첫 마디는 이동 없음) → 앞 마디 좌표계.
        glm::vec3 joint(0.0f, 0.0f, i == 0 ? 0.0f : -segLength[i - 1]);
        tail = tail * glm::translate(glm::mat4(1.0f), joint) * glm::rotate(glm::mat4(1.0f), glm::radians(curl[i]), AXIS_X);
        DrawCube(tail, {0.0f, 0.0f, -segLength[i] * 0.5f}, {segThick[i], segThick[i], segLength[i]}, MONKEY_FUR);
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
        ModelCube(block, {0, 0, 0}, size, {gray, gray * 0.97f, gray * 1.05f}, WorldTexture::RockObstacle, 1.6f);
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
static constexpr int MAX_WALL_THEMES = 16;
static constexpr int MAX_WALL_RELIEF_ZONES = 96;

static const char *const WALL_BLOCK_KIND_NAMES[WALL_BLOCK_KIND_COUNT]{
    "기본", "계단", "기둥", "움푹", "무너짐", "굴", "폭포", "좁은 목"};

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
    WallBlockKind kind;
    float side, inner, height, upper, z, tone, maxHeight;
    int treeCount;
    WallTree trees[MAX_TREES_PER_BLOCK];
};

// 마지막 CanyonFireSpots 호출의 인자. 구조물(Props.cpp)이 같은 덩어리 모양을 물어볼 때 쓴다.
static float wallHalfWidth = CANYON_HALF_WIDTH, wallZStart = -30.0f, wallZEnd = 100.0f;
static WallStyle wallStyle = WallStyle::Canyon;
static float wallTime = 0.0f; // 폭포 물줄기 흐름 시각(초). SetWallTime으로 갱신.

// 구간의 강약 표(SetWallFireZones). 비어 있으면 모든 나무가 탄다.
static constexpr int MAX_WALL_FIRE_ZONES = 64;
static WallFireZone wallFireZones[MAX_WALL_FIRE_ZONES];
static int wallFireZoneCount = 0;
static float wallFireDefaultKeep = 1.0f;

// 구역별 절벽 주제 표(SetWallThemes). 비어 있으면 스테이지 길이를 4등분한 기본 주제를 쓴다.
static WallTheme wallThemes[MAX_WALL_THEMES];
static int wallThemeCount = 0;

// 장애물 앞뒤 강약(좁은 목·무너짐) 및 큰 모양 회피 구역(SetWallReliefZones).
static WallReliefZone wallReliefZones[MAX_WALL_RELIEF_ZONES];
static int wallReliefZoneCount = 0;

void SetWallThemes(const WallTheme *themes, int count)
{
    wallThemeCount = std::clamp(count, 0, MAX_WALL_THEMES);
    for (int i = 0; i < wallThemeCount; ++i)
    {
        wallThemes[i] = themes[i];
    }
}

void SetWallReliefZones(const WallReliefZone *zones, int count)
{
    wallReliefZoneCount = std::clamp(count, 0, MAX_WALL_RELIEF_ZONES);
    for (int i = 0; i < wallReliefZoneCount; ++i)
    {
        wallReliefZones[i] = zones[i];
    }
}

void SetWallTime(float time)
{
    wallTime = time;
}

const char *WallBlockKindName(WallBlockKind kind)
{
    int index = std::clamp(static_cast<int>(kind), 0, WALL_BLOCK_KIND_COUNT - 1);
    return WALL_BLOCK_KIND_NAMES[index];
}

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

// 카메라 쪽(+X) 높이·나무 키 상한. 카메라 눈은 추적점 + (4, 8, -9)라, 길 끝(x = 3.2)을 달리는 원숭이(높이 1.3)에서
// 눈으로 가는 시선은 x가 1m 바깥일수록 2m 높아진다. 상자 윗면은 이 선 아래에, 그리고 눈높이(9.3m) 아래에 둔다.
static constexpr float SIGHT_LANE_X = 3.2f, SIGHT_RIDER_Y = 1.3f, SIGHT_SLOPE = 2.0f;
static constexpr float CAMERA_SIDE_MAX_Y = 6.8f; // 카메라 쪽 절벽 절대 상한(눈높이 9.3m 아래, 구조물 제한 7m 안).
static constexpr float MIN_TREE_HEIGHT = 0.7f;   // 이보다 낮아지면 나무를 세우지 않는다.

static float CameraSideMaxY(float minX, float margin = 0.25f)
{
    float sightY = SIGHT_RIDER_Y + SIGHT_SLOPE * (minX - SIGHT_LANE_X) - margin;
    return std::min(sightY, CAMERA_SIDE_MAX_Y);
}

static float CameraSideTreeLimit(float x, float baseY)
{
    // 가지는 줄기의 1.4배 높이까지, 줄기에서 0.1m 안쪽까지 닿으므로 그만큼 빼고 0.3m 여유를 둔다(--proptest 시선 검사).
    float sightY = SIGHT_RIDER_Y + SIGHT_SLOPE * (x - 0.1f - SIGHT_LANE_X) - 0.3f;
    return (sightY - baseY) / 1.4f;
}

// 구역 주제가 따로 지정되지 않았을 때(예: 전시 장면) 쓰는 4등분 기본 주제.
static WallTheme DefaultWallThemeAt(float z, float zEnd, WallStyle style)
{
    float stageLength = std::max(zEnd - 40.0f, 40.0f);
    int zone = std::clamp(static_cast<int>(std::floor(z / (stageLength * 0.25f))), 0, 3);
    WallTheme t{};
    if (style == WallStyle::Forest)
    {
        if (zone == 0)
        {
            t.heightScale = 0.92f; t.upperScale = 0.90f; t.shadeBias = 1.04f;
            t.weights[static_cast<int>(WallBlockKind::Basic)] = 0.45f;
            t.weights[static_cast<int>(WallBlockKind::Collapsed)] = 0.25f;
            t.weights[static_cast<int>(WallBlockKind::Alcove)] = 0.20f;
            t.weights[static_cast<int>(WallBlockKind::Stepped)] = 0.10f;
        }
        else if (zone == 1)
        {
            t.heightScale = 1.05f; t.upperScale = 1.05f; t.shadeBias = 0.96f;
            t.weights[static_cast<int>(WallBlockKind::Cave)] = 0.30f;
            t.weights[static_cast<int>(WallBlockKind::Alcove)] = 0.25f;
            t.weights[static_cast<int>(WallBlockKind::Basic)] = 0.25f;
            t.weights[static_cast<int>(WallBlockKind::Stepped)] = 0.20f;
        }
        else if (zone == 2)
        {
            t.heightScale = 0.92f; t.upperScale = 0.85f; t.shadeBias = 1.00f;
            t.weights[static_cast<int>(WallBlockKind::Collapsed)] = 0.35f;
            t.weights[static_cast<int>(WallBlockKind::Alcove)] = 0.25f;
            t.weights[static_cast<int>(WallBlockKind::Cave)] = 0.20f;
            t.weights[static_cast<int>(WallBlockKind::Basic)] = 0.20f;
        }
        else
        {
            t.heightScale = 1.12f; t.upperScale = 1.20f; t.shadeBias = 0.94f;
            t.weights[static_cast<int>(WallBlockKind::Narrow)] = 0.30f;
            t.weights[static_cast<int>(WallBlockKind::Stepped)] = 0.25f;
            t.weights[static_cast<int>(WallBlockKind::Cave)] = 0.20f;
            t.weights[static_cast<int>(WallBlockKind::Basic)] = 0.25f;
        }
        return t;
    }
    if (zone == 0)
    {
        t.heightScale = 0.95f; t.upperScale = 1.00f; t.shadeBias = 1.04f;
        t.weights[static_cast<int>(WallBlockKind::Stepped)] = 0.45f;
        t.weights[static_cast<int>(WallBlockKind::Basic)] = 0.30f;
        t.weights[static_cast<int>(WallBlockKind::Alcove)] = 0.15f;
        t.weights[static_cast<int>(WallBlockKind::Collapsed)] = 0.10f;
    }
    else if (zone == 1)
    {
        t.heightScale = 1.08f; t.upperScale = 1.15f; t.shadeBias = 0.96f;
        t.weights[static_cast<int>(WallBlockKind::Pillar)] = 0.35f;
        t.weights[static_cast<int>(WallBlockKind::Narrow)] = 0.25f;
        t.weights[static_cast<int>(WallBlockKind::Stepped)] = 0.20f;
        t.weights[static_cast<int>(WallBlockKind::Basic)] = 0.15f;
        t.weights[static_cast<int>(WallBlockKind::Alcove)] = 0.05f;
    }
    else if (zone == 2)
    {
        t.heightScale = 0.88f; t.upperScale = 0.85f; t.shadeBias = 1.00f;
        t.weights[static_cast<int>(WallBlockKind::Collapsed)] = 0.40f;
        t.weights[static_cast<int>(WallBlockKind::Alcove)] = 0.25f;
        t.weights[static_cast<int>(WallBlockKind::Basic)] = 0.20f;
        t.weights[static_cast<int>(WallBlockKind::Stepped)] = 0.15f;
    }
    else
    {
        t.heightScale = 1.15f; t.upperScale = 1.30f; t.shadeBias = 0.92f;
        t.weights[static_cast<int>(WallBlockKind::Stepped)] = 0.35f;
        t.weights[static_cast<int>(WallBlockKind::Narrow)] = 0.25f;
        t.weights[static_cast<int>(WallBlockKind::Pillar)] = 0.20f;
        t.weights[static_cast<int>(WallBlockKind::Basic)] = 0.20f;
    }
    return t;
}

static WallTheme WallThemeAt(float z, float zEnd, WallStyle style)
{
    if (wallThemeCount <= 0) { return DefaultWallThemeAt(z, zEnd, style); }
    for (int i = 0; i < wallThemeCount; ++i)
    {
        if (z >= wallThemes[i].zStart && z < wallThemes[i].zEnd) { return wallThemes[i]; }
    }
    return z < wallThemes[0].zStart ? wallThemes[0] : wallThemes[wallThemeCount - 1];
}

// 눈에 띄는 큰 모양(기둥·굴·폭포)인가: 장애물 주변 ±2m와 카메라 쪽(+X)에는 놓지 않는다.
static bool IsFeatureWallKind(WallBlockKind kind)
{
    return kind == WallBlockKind::Pillar || kind == WallBlockKind::Cave || kind == WallBlockKind::Waterfall;
}

// 덩어리 번호와 구역 주제·강약 표만으로 1차 종류를 고른다(연속 반복 완화 전).
static WallBlockKind RawBlockKind(int index, int sideIndex, float zStart, WallStyle style, const WallTheme &theme)
{
    float centerZ = zStart + (static_cast<float>(index) + 0.5f) * WALL_STEP;
    bool avoidFeature = false;
    WallBlockKind forced = WallBlockKind::Basic;
    bool hasForced = false;
    for (int i = 0; i < wallReliefZoneCount; ++i)
    {
        const WallReliefZone &zone = wallReliefZones[i];
        if (centerZ >= zone.zStart && centerZ < zone.zEnd)
        {
            if (zone.avoidFeature) { avoidFeature = true; }
            if (!hasForced && zone.forcedKind != WallBlockKind::Basic)
            {
                forced = zone.forcedKind;
                hasForced = true;
            }
        }
    }
    if (hasForced)
    {
        // 강제 종류가 큰 특징인데 카메라 쪽이나 회피 구역이면 기본으로 돌린다.
        if (IsFeatureWallKind(forced) && (sideIndex == 1 || avoidFeature)) { return WallBlockKind::Basic; }
        return forced;
    }

    float weights[WALL_BLOCK_KIND_COUNT];
    float total = 0.0f;
    for (int k = 0; k < WALL_BLOCK_KIND_COUNT; ++k)
    {
        WallBlockKind kind = static_cast<WallBlockKind>(k);
        float w = std::max(theme.weights[k], 0.0f);
        if (sideIndex == 1 && IsFeatureWallKind(kind)) { w = 0.0f; } // 기둥·굴·폭포는 건너편(-X)에만.
        if (avoidFeature && IsFeatureWallKind(kind)) { w = 0.0f; }   // 장애물 자리 ±2m에는 큰 모양 금지.
        if (style == WallStyle::Forest && (kind == WallBlockKind::Pillar || kind == WallBlockKind::Waterfall)) { w = 0.0f; }
        weights[k] = w;
        total += w;
    }
    if (total <= 1e-4f) { return WallBlockKind::Basic; }
    float pick = Hash(index * 2 + sideIndex + 1050) * total;
    float accum = 0.0f;
    for (int k = 0; k < WALL_BLOCK_KIND_COUNT; ++k)
    {
        accum += weights[k];
        if (pick <= accum && weights[k] > 0.0f) { return static_cast<WallBlockKind>(k); }
    }
    return WallBlockKind::Basic;
}

static WallBlockKind PickBlockKind(int index, int sideIndex, float zStart, float zEnd, WallStyle style, const WallTheme &theme)
{
    WallBlockKind kind = RawBlockKind(index, sideIndex, zStart, style, theme);
    // 건너편에 기둥·굴·폭포가 바로 앞 덩어리와 똑같이 연달아 나오면 계단이나 기본으로 엇갈려 반복을 줄인다.
    if (index > 0 && IsFeatureWallKind(kind))
    {
        float prevZ = zStart + (static_cast<float>(index - 1) + 0.5f) * WALL_STEP;
        WallTheme prevTheme = WallThemeAt(prevZ, zEnd, style);
        if (RawBlockKind(index - 1, sideIndex, zStart, style, prevTheme) == kind)
        {
            return style == WallStyle::Forest ? WallBlockKind::Basic : WallBlockKind::Stepped;
        }
    }
    return kind;
}

// z 위치에 적용되는 양쪽 절벽 최대 높이 제한(갈림길 전후 10m 등). 제한이 없으면 0.
static float ReliefMaxHeightAt(float centerZ)
{
    float limit = 0.0f;
    for (int i = 0; i < wallReliefZoneCount; ++i)
    {
        const WallReliefZone &zone = wallReliefZones[i];
        if (zone.maxHeight > 0.0f && centerZ >= zone.zStart && centerZ < zone.zEnd)
        {
            limit = limit <= 0.0f ? zone.maxHeight : std::min(limit, zone.maxHeight);
        }
    }
    return limit;
}

static WallBlock MakeWallBlock(int index, int sideIndex, float halfWidth, float zStart, float zEnd, WallStyle style)
{
    int seed = index * 2 + sideIndex;
    WallBlock block{};
    block.side = sideIndex == 0 ? -1.0f : 1.0f;
    block.z = zStart + static_cast<float>(index) * WALL_STEP;
    float centerZ = block.z + WALL_STEP * 0.5f;
    WallTheme theme = WallThemeAt(centerZ, zEnd, style);
    block.kind = PickBlockKind(index, sideIndex, zStart, zEnd, style, theme);
    block.maxHeight = ReliefMaxHeightAt(centerZ);
    block.tone = std::clamp((0.90f + Hash(seed + 600) * 0.22f) * theme.shadeBias, 0.78f, 1.18f);

    // 안쪽 면 |x|: 좁은 목은 바닥 가장자리(halfWidth) 바로 바깥까지 다가오고, 나머지는 0~0.6m 들쭉날쭉.
    if (block.kind == WallBlockKind::Narrow)
    {
        block.inner = halfWidth + 0.04f + Hash(seed) * 0.08f;
    }
    else
    {
        block.inner = halfWidth + Hash(seed) * 0.6f;
    }

    if (style == WallStyle::Canyon)
    {
        block.height = (2.2f + Hash(seed + 300) * 1.5f) * theme.heightScale;
        block.upper = (1.1f + Hash(seed + 900) * 1.5f) * theme.upperScale;
        switch (block.kind)
        {
        case WallBlockKind::Collapsed: // 낮고 트인 비탈 벽(장애물 직후 복귀 지점·갈림길 전후).
            block.height = std::clamp(block.height * 0.58f, 1.25f, 1.95f);
            block.upper = std::clamp(block.upper * 0.45f, 0.45f, 0.95f);
            break;
        case WallBlockKind::Narrow: // 장애물 직전: 길 쪽으로 다가오고 높아진다.
            block.height = std::clamp(block.height * 1.22f, 2.8f, 4.6f);
            block.upper = std::clamp(block.upper * 1.28f, 1.5f, 3.2f);
            break;
        case WallBlockKind::Cave: // 굴: 입구 높이(2.4~2.8m)와 지붕을 확보한다.
            block.height = std::clamp(block.height * 1.12f, 3.1f, 3.9f);
            block.upper = std::clamp(block.upper * 1.05f, 1.2f, 2.4f);
            break;
        case WallBlockKind::Waterfall: // 폭포: 물줄기가 떨어질 높이 확보.
            block.height = std::clamp(block.height * 1.10f, 3.0f, 4.2f);
            block.upper = std::clamp(block.upper * 1.12f, 1.4f, 2.6f);
            break;
        case WallBlockKind::Pillar: // 기둥: 뒤 벽은 적당히, 앞 기둥이 솟는다.
            block.height = std::clamp(block.height * 0.96f, 2.2f, 3.6f);
            block.upper = std::clamp(block.upper * 1.15f, 1.4f, 2.8f);
            break;
        default:
            block.height = std::clamp(block.height, 1.6f, 4.4f);
            block.upper = std::clamp(block.upper, 0.7f, 3.0f);
            break;
        }
        if (block.maxHeight > 0.0f) // 갈림길 전후: 양쪽 모두 maxHeight(6m) 아래로 낮춘다.
        {
            block.height = std::min(block.height, std::max(block.maxHeight * 0.45f, 1.2f));
            block.upper = std::min(block.upper, std::max(block.maxHeight - block.height - 0.5f, 0.4f));
        }
        if (block.side > 0.0f) // 카메라 쪽(+X)은 윗면이 원숭이로 가는 시선 아래에 오게 깎는다.
        {
            float lowerSight = CameraSideMaxY(block.inner, 0.25f);
            float upperSight = CameraSideMaxY(block.inner + 1.2f, 0.30f);
            block.height = std::clamp(block.height, 1.15f, std::max(lowerSight, 1.15f));
            block.upper = std::clamp(block.upper, 0.35f, std::max(upperSight - block.height, 0.35f));
        }
        // 협곡 턱 위 불타는 나무: 기둥·굴·폭포·무너짐·갈림길 전후 자리에는 세우지 않아 조형과 푯말·모퉁이 시야가 깨끗이 보인다.
        bool allowTree = block.maxHeight <= 0.0f &&
                         (block.kind == WallBlockKind::Basic || block.kind == WallBlockKind::Stepped ||
                          block.kind == WallBlockKind::Alcove || block.kind == WallBlockKind::Narrow);
        if (allowTree && Hash(seed + 1200) > 0.15f)
        {
            float treeZ = block.z + WALL_STEP * (0.25f + Hash(seed + 1500) * 0.5f);
            float offset = block.kind == WallBlockKind::Stepped ? 0.55f : 0.6f;
            float baseY = block.kind == WallBlockKind::Stepped ? block.height * 0.65f : block.height;
            float x = block.inner + offset;
            float height = 1.1f + Hash(seed + 1800) * 0.9f;
            if (block.side > 0.0f) { height = std::min(height, CameraSideTreeLimit(x, baseY)); }
            if (height >= MIN_TREE_HEIGHT)
            {
                block.trees[0] = {{block.side * x, baseY, treeZ}, height, true, seed + 2000};
                block.treeCount = 1;
            }
        }
        return block;
    }

    // 숲: 낮은 둔덕 두 층 위에 불탄 나무를 세운다. 화면이 시끄럽지 않게 나무 수를 줄이되 건너편에는 밤의 숲 실루엣을 남긴다.
    // 카메라 쪽(+X)은 특히 성기게, 갈림길 전후 10m(maxHeight > 0)는 나무 없이 낮게 비운다.
    block.height = (0.5f + Hash(seed + 300) * 0.5f) * theme.heightScale;
    block.upper = (0.35f + Hash(seed + 900) * 0.45f) * theme.upperScale;
    int maxTrees = 0;
    if (block.kind == WallBlockKind::Collapsed)
    {
        block.height = std::clamp(block.height * 0.7f, 0.35f, 0.65f);
        block.upper = std::clamp(block.upper * 0.6f, 0.25f, 0.5f);
    }
    else if (block.kind == WallBlockKind::Cave)
    {
        block.height = std::clamp(2.5f + Hash(seed + 300) * 0.45f, 2.5f, 3.0f);
        block.upper = 0.8f + Hash(seed + 900) * 0.5f;
    }
    else if (block.kind == WallBlockKind::Alcove)
    {
        block.height = std::clamp(block.height * 1.15f, 0.65f, 1.25f);
    }
    else if (block.kind == WallBlockKind::Narrow)
    {
        block.height = std::clamp(block.height * 1.45f, 0.85f, 1.55f);
        block.upper = std::clamp(block.upper * 1.5f, 0.65f, 1.35f);
    }
    if (block.maxHeight > 0.0f)
    {
        block.height = std::min(block.height, std::max(block.maxHeight * 0.35f, 0.45f));
        block.upper = std::min(block.upper, std::max(block.maxHeight - block.height - 0.5f, 0.25f));
        maxTrees = 0; // 갈림길 전후 10m는 양쪽 모두 낮고 트이게 비운다.
    }
    else if (block.side < 0.0f) // 건너편(-X): 밤의 숲 느낌을 남기되 2그루 이하로 정리.
    {
        if (block.kind == WallBlockKind::Narrow) { maxTrees = 2; }
        else if (block.kind == WallBlockKind::Cave || block.kind == WallBlockKind::Collapsed) { maxTrees = 1; }
        else { maxTrees = Hash(seed + 1310) < 0.52f ? 2 : 1; }
    }
    else // 카메라 쪽(+X): 길에 가까우므로 특히 성기게(장애물 직전 좁은 목만 1그루, 나머지는 약 1/3 덩어리에만 1그루).
    {
        if (block.kind == WallBlockKind::Narrow) { maxTrees = 1; }
        else { maxTrees = Hash(seed + 1350) < 0.32f ? 1 : 0; }
    }
    if (block.side > 0.0f)
    {
        float lowerSight = CameraSideMaxY(block.inner, 0.25f);
        float upperSight = CameraSideMaxY(block.inner + 1.2f, 0.30f);
        block.height = std::min(block.height, lowerSight);
        block.upper = std::min(block.upper, std::max(upperSight - block.height, 0.2f));
    }

    block.treeCount = 0;
    float burnThreshold = block.side > 0.0f ? 0.65f : 0.45f; // 카메라 쪽 불 후보는 더 드물게.
    for (int t = 0; t < maxTrees; ++t)
    {
        float offset = 0.4f + Hash(seed * 3 + t + 2100) * 1.7f;
        if (block.kind == WallBlockKind::Cave) { offset = 1.55f + Hash(seed * 3 + t + 2100) * 0.9f; }
        else if (block.kind == WallBlockKind::Alcove) { offset = 1.25f + Hash(seed * 3 + t + 2100) * 1.0f; }
        float baseY = offset < 1.2f ? block.height : block.height + block.upper;
        float treeZ = block.z + WALL_STEP * (static_cast<float>(t) + 0.25f + Hash(seed * 3 + t + 1500) * 0.5f) /
                      static_cast<float>(maxTrees);
        float height = 2.4f + Hash(seed * 3 + t + 1800) * 1.5f;
        if (block.side > 0.0f) { height = std::min(height, CameraSideTreeLimit(block.inner + offset, baseY)); }
        if (height < MIN_TREE_HEIGHT) { continue; }
        block.trees[block.treeCount++] = {{block.side * (block.inner + offset), baseY, treeZ}, height,
                                          Hash(seed * 3 + t + 1200) > burnThreshold, seed * 3 + t + 5000};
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
static GLuint activeWallTexture = 0;            // DrawCanyonWalls 진행 중 묶어 쓸 절벽 텍스처(0이면 단색).
static constexpr float WALL_TILE_METERS = 3.2f; // 절벽 텍스처 한 장이 덮는 월드 길이(m).

static GLuint ChooseWallTexture(WallStyle style, const glm::vec3 &wallColor)
{
    if (!USE_WALL_TEXTURES) { return 0; }
    if (style == WallStyle::Forest) { return GetWorldTexture(WorldTexture::WallForest); }
    // 강기슭 절벽은 붉은 기가 적거나(r - g < 0.12) 전시 장면에서 풀 바닥(2번)을 쓴다.
    if ((wallColor.r - wallColor.g) < 0.12f || LastFloorTextureIndex() == 2) { return GetWorldTexture(WorldTexture::WallRiver); }
    return GetWorldTexture(WorldTexture::WallCanyon);
}

static void RecordOrDraw(std::vector<glm::mat4> *record, const glm::mat4 &parent, const glm::vec3 &position, const glm::vec3 &size,
                         const glm::vec3 &color, bool glow, GLuint texture = 0, float tileMeters = 3.0f)
{
    if (rockRecord || treeRecord)
    {
        // 오른쪽부터 적용: 크기(S) → 자리(T) → 부모. DrawCube와 같은 행렬.
        if (record) { record->push_back(parent * glm::translate(glm::mat4(1.0f), position) * glm::scale(glm::mat4(1.0f), size)); }
        return;
    }
    if (glow) { DrawGlowCube(parent, position, size, color); }
    else if (texture != 0) { DrawTexturedCube(parent, position, size, color, texture, tileMeters); }
    else { DrawCube(parent, position, size, color); }
}

static void RockCube(const glm::mat4 &parent, const glm::vec3 &position, const glm::vec3 &size, const glm::vec3 &color)
{
    RecordOrDraw(rockRecord, parent, position, size, color, false, activeWallTexture, WALL_TILE_METERS);
}

// 절벽 안의 비-암석 소품(덤불·그루터기·뼈·굴 나무 받침목): 단색으로 그리되 --proptest 검사 기록에는 포함한다.
static void RockPlainCube(const glm::mat4 &parent, const glm::vec3 &position, const glm::vec3 &size, const glm::vec3 &color)
{
    RecordOrDraw(rockRecord, parent, position, size, color, false, 0);
}

// 반투명 절벽 요소(폭포 물줄기·거품): 검증 기록 중에는 rockRecord에 담아 길 안·시선 검사를 받는다.
static void RockTransparentCube(const glm::mat4 &parent, const glm::vec3 &position, const glm::vec3 &size,
                                const glm::vec3 &color, float alpha, bool lit = true)
{
    if (rockRecord || treeRecord)
    {
        if (rockRecord) { rockRecord->push_back(parent * glm::translate(glm::mat4(1.0f), position) * glm::scale(glm::mat4(1.0f), size)); }
        return;
    }
    DrawTransparentCube(parent, position, size, color, alpha, lit);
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

void DrawBurntTree(const glm::vec3 &base, float height, bool burning, int seed)
{
    WallTree wallTree{base, height, burning, seed};
    DrawBurntTree(wallTree);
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

// ── 절벽 덩어리 종류별 그리기 ──
// 절벽 색 변주: wallColor에서 크게 벗어나지 않게 밝기만 달리하고, 밤 스테이지에서 검은 얼룩이 되지 않게 하한을 둔다.
static glm::vec3 WallCapColor(const glm::vec3 &color)
{
    return glm::mix(color, color * 1.18f + glm::vec3(0.10f, 0.09f, 0.07f), 0.24f);
}

static glm::vec3 WallShadeColor(const glm::vec3 &color)
{
    return glm::max(color * 0.72f, glm::vec3(0.09f, 0.08f, 0.09f));
}

static glm::vec3 WallCrackColor(const glm::vec3 &color)
{
    return glm::max(color * 0.50f, glm::vec3(0.085f, 0.078f, 0.092f));
}

// 안쪽 벽면에 어두운 갈라진 틈(가는 세로 상자 1개)을 붙여 큰 면이 단색으로 보이지 않게 한다.
static void DrawWallCrack(const glm::mat4 &world, const WallBlock &block, float wallHeight, int seed, const glm::vec3 &color)
{
    if (wallHeight < 1.1f || Hash(seed + 2600) > 0.52f) { return; }
    float crackZ = block.z + 1.0f + Hash(seed + 2620) * (WALL_STEP - 2.0f);
    float crackH = std::clamp(wallHeight * (0.48f + Hash(seed + 2640) * 0.26f), 0.55f, wallHeight - 0.35f);
    float crackY = 0.22f + crackH * 0.5f + Hash(seed + 2660) * std::max(wallHeight - crackH - 0.45f, 0.0f);
    float crackX = block.inner - 0.02f;
    if (block.side > 0.0f)
    {
        float maxY = CameraSideMaxY(crackX - 0.04f, 0.25f);
        if (crackY + crackH * 0.5f > maxY) { crackH = std::max(0.0f, (maxY - (crackY - crackH * 0.5f))); }
        if (crackH < 0.35f) { return; }
        crackY = std::min(crackY, maxY - crackH * 0.5f);
    }
    RockCube(world, {block.side * crackX, crackY, crackZ}, {0.06f, crackH, 0.14f + Hash(seed + 2680) * 0.08f}, WallCrackColor(color));
}

// 기본: 두 층 + 층 띠·그늘 띠·갈라진 틈.
static void DrawBasicBlock(const glm::mat4 &world, const WallBlock &block, WallStyle style, int seed, const glm::vec3 &color)
{
    const float depth = 4.0f, bandHeight = 0.65f;
    float centerZ = block.z + WALL_STEP * 0.5f;
    float lowerX = block.side * (block.inner + depth * 0.5f);
    if (style == WallStyle::Canyon)
    {
        float bodyTop = std::max(block.height - bandHeight, 0.4f);
        RockCube(world, {lowerX, (bodyTop - 5.0f) * 0.5f, centerZ}, {depth, bodyTop + 5.0f, WALL_STEP}, color);
        RockCube(world, {lowerX, block.height - bandHeight * 0.5f, centerZ}, {depth, bandHeight, WALL_STEP}, WallCapColor(color));
        float stripeY = 0.55f + Hash(seed + 2400) * std::max(bodyTop - 1.0f, 0.1f);
        RockCube(world, {block.side * (block.inner - 0.05f + depth * 0.5f), stripeY, centerZ}, {depth, 0.24f, WALL_STEP},
                 WallShadeColor(color));
        DrawWallCrack(world, block, bodyTop, seed, color);
    }
    else
    {
        RockCube(world, {lowerX, (block.height - 5.0f) * 0.5f, centerZ}, {depth, block.height + 5.0f, WALL_STEP}, color);
        if (Hash(seed + 2420) < 0.55f && block.height > 0.45f)
        {
            RockCube(world, {block.side * (block.inner - 0.04f + depth * 0.5f), block.height * 0.55f, centerZ}, {depth, 0.16f, WALL_STEP},
                     WallShadeColor(color));
        }
    }
    RockCube(world, {block.side * (block.inner + 1.2f + depth * 0.5f), block.height + block.upper * 0.5f, centerZ},
             {depth, block.upper, WALL_STEP}, color * 0.90f);
}

// 계단: 세 층으로 물러나는 단. 층마다 밝기와 그늘 띠를 달리해 층리가 드러나게 한다.
static void DrawSteppedBlock(const glm::mat4 &world, const WallBlock &block, WallStyle style, int seed, const glm::vec3 &color)
{
    const float depth = 3.8f;
    float centerZ = block.z + WALL_STEP * 0.5f;
    float h1 = std::max(block.height * 0.62f, style == WallStyle::Forest ? 0.38f : 1.15f);
    float h2 = std::max(block.height * 1.04f, h1 + 0.35f);
    float h3 = h2 + std::max(block.upper * 1.15f, 0.45f);
    if (block.side > 0.0f)
    {
        h1 = std::min(h1, CameraSideMaxY(block.inner, 0.25f));
        h2 = std::min(h2, CameraSideMaxY(block.inner + 0.95f, 0.30f));
        h3 = std::min(h3, CameraSideMaxY(block.inner + 2.0f, 0.35f));
    }
    // 1층(균열 깊이 -5m까지) + 윗면 띠.
    RockCube(world, {block.side * (block.inner + depth * 0.5f), (h1 - 5.0f) * 0.5f, centerZ}, {depth, h1 + 5.0f, WALL_STEP}, color * 1.03f);
    if (style == WallStyle::Canyon && h1 > 0.8f)
    {
        RockCube(world, {block.side * (block.inner - 0.04f + depth * 0.5f), h1 - 0.14f, centerZ}, {depth, 0.22f, WALL_STEP},
                 WallCapColor(color));
    }
    // 2층(0.95m 물러남).
    if (h2 > h1 + 0.1f)
    {
        RockCube(world, {block.side * (block.inner + 0.95f + depth * 0.5f), (h1 + h2) * 0.5f, centerZ},
                 {depth, h2 - h1, WALL_STEP}, color * 0.93f);
    }
    // 3층(2.0m 물러남, 가장 어둡고 높음).
    if (h3 > h2 + 0.1f)
    {
        RockCube(world, {block.side * (block.inner + 2.0f + depth * 0.5f), (h2 + h3) * 0.5f, centerZ},
                 {depth, h3 - h2, WALL_STEP}, WallShadeColor(color) * 1.12f);
    }
    DrawWallCrack(world, block, h1, seed, color);
}

// 기둥: 절벽에서 조금 떨어져 선 독립 바위 기둥(건너편 -X에만). 뒤쪽 본 벽은 안쪽으로 물러난다.
static void DrawPillarBlock(const glm::mat4 &world, const WallBlock &block, int seed, const glm::vec3 &color)
{
    const float depth = 4.0f;
    float centerZ = block.z + WALL_STEP * 0.5f;
    // 바닥 아래 기초(-5m~0)와 뒤로 1.45m 물러난 본 절벽.
    RockCube(world, {block.side * (block.inner + depth * 0.5f), -2.5f, centerZ}, {depth, 5.0f, WALL_STEP}, WallShadeColor(color));
    float backInner = block.inner + 1.45f;
    RockCube(world, {block.side * (backInner + depth * 0.5f), block.height * 0.5f, centerZ}, {depth, block.height, WALL_STEP},
             color * 0.85f);
    RockCube(world, {block.side * (backInner + 1.1f + depth * 0.5f), block.height + block.upper * 0.5f, centerZ},
             {depth, block.upper, WALL_STEP}, color * 0.78f);

    // 독립 바위 기둥: 길 가장자리 바깥(inner + 0.08~1.28)에 우뚝 선다.
    float pWidth = 1.15f + Hash(seed + 2700) * 0.22f;
    float pDepthZ = 1.40f + Hash(seed + 2720) * 0.35f;
    float pHeight = block.height + block.upper * (0.78f + Hash(seed + 2740) * 0.25f);
    float pX = block.side * (block.inner + 0.08f + pWidth * 0.5f);
    float pZ = centerZ + (Hash(seed + 2760) - 0.5f) * 1.1f;
    // 오른쪽부터 적용: Y축 미세 회전(R) → 기둥 밑면 중심(T) → 부모 좌표계.
    glm::mat4 pillar = glm::translate(world, glm::vec3(pX, 0.0f, pZ)) *
                       glm::rotate(glm::mat4(1.0f), glm::radians((Hash(seed + 2780) - 0.5f) * 14.0f), AXIS_Y);
    RockCube(pillar, {0.0f, pHeight * 0.5f, 0.0f}, {pWidth, pHeight, pDepthZ}, color * 1.07f);                  // 기둥 몸통.
    RockCube(pillar, {0.0f, pHeight * 0.52f, 0.0f}, {pWidth + 0.10f, 0.28f, pDepthZ + 0.10f}, WallShadeColor(color)); // 허리 지층 띠.
    RockCube(pillar, {0.0f, pHeight + 0.22f, 0.0f}, {pWidth + 0.22f, 0.44f, pDepthZ + 0.22f}, WallCapColor(color));   // 꼭대기 덮개돌.
}

// 움푹 파인 자리 안의 작은 소품(덤불·그루터기·뼈). 모두 RockCube로 그려 --proptest 검사 대상에 포함한다.
static void DrawAlcoveContent(const glm::mat4 &world, const WallBlock &block, WallStyle style, int seed)
{
    float itemX = block.side * (block.inner + 0.55f);
    float itemZ = block.z + WALL_STEP * 0.5f + (Hash(seed + 2860) - 0.5f) * 0.7f;
    // 오른쪽부터 적용: Y축 회전(R) → 파인 바닥 자리(T) → 부모 좌표계.
    glm::mat4 base = glm::translate(world, glm::vec3(itemX, 0.0f, itemZ)) *
                     glm::rotate(glm::mat4(1.0f), glm::radians(Hash(seed + 2880) * 180.0f), AXIS_Y);
    int kind = static_cast<int>(Hash(seed + 2900) * 3.0f) % 3;
    if (style == WallStyle::Forest && kind == 2) { kind = 1; } // 숲은 그루터기·덤불 위주.
    if (kind == 0) // 마른 덤불(또는 그을린 덤불).
    {
        glm::vec3 leaf = style == WallStyle::Forest ? glm::vec3(0.22f, 0.19f, 0.16f) : glm::vec3(0.42f, 0.40f, 0.26f);
        RockPlainCube(base, {0.0f, 0.22f, 0.0f}, {0.62f, 0.42f, 0.58f}, leaf * 0.9f);
        // 오른쪽부터 적용: 윗 덤불을 돌리고(R) → 아랫 덤불 위로 옮겨(T) 파인 자리의 부모 행렬을 적용한다.
        glm::mat4 top = base * glm::translate(glm::mat4(1.0f), glm::vec3(0.10f, 0.40f, 0.06f)) *
                        glm::rotate(glm::mat4(1.0f), glm::radians(32.0f), AXIS_Y);
        RockPlainCube(top, {0.0f, 0.0f, 0.0f}, {0.42f, 0.30f, 0.42f}, leaf * 1.08f);
    }
    else if (kind == 1) // 그루터기.
    {
        const glm::vec3 bark(0.28f, 0.21f, 0.15f), cut(0.56f, 0.45f, 0.32f);
        RockPlainCube(base, {0.0f, 0.24f, 0.0f}, {0.52f, 0.48f, 0.52f}, bark);
        RockPlainCube(base, {0.0f, 0.49f, 0.0f}, {0.42f, 0.04f, 0.42f}, cut);
    }
    else // 동물 뼈.
    {
        const glm::vec3 bone(0.70f, 0.66f, 0.58f);
        RockPlainCube(base, {0.0f, 0.11f, 0.32f}, {0.26f, 0.22f, 0.32f}, bone);
        RockPlainCube(base, {0.0f, 0.06f, -0.06f}, {0.10f, 0.09f, 0.72f}, bone * 0.94f);
        RockPlainCube(base, {0.0f, 0.08f, -0.04f}, {0.52f, 0.07f, 0.12f}, bone * 0.88f);
    }
}

// 움푹: 안으로 1.15m 파인 자리 + 양옆 기둥 턱 + 위층 + 안의 작은 소품(덤불·그루터기·뼈).
static void DrawAlcoveBlock(const glm::mat4 &world, const WallBlock &block, WallStyle style, int seed, const glm::vec3 &color)
{
    const float depth = 3.8f, recess = 1.15f;
    float centerZ = block.z + WALL_STEP * 0.5f;
    // 기초(-5m~0): 파인 바닥 아래가 비지 않게 막는다.
    RockCube(world, {block.side * (block.inner + depth * 0.5f), -2.5f, centerZ}, {depth, 5.0f, WALL_STEP}, color * 0.88f);
    // 파인 뒤쪽 벽(안쪽으로 1.15m 물러남, 어두운 그늘 색).
    RockCube(world, {block.side * (block.inner + recess + depth * 0.5f), block.height * 0.5f, centerZ},
             {depth, block.height, WALL_STEP}, WallShadeColor(color));
    // 양옆 턱 기둥 두 개(앞·뒤 0.95m씩): 가운데 3.1m가 움푹 파인 자리.
    for (float dz : {-2.02f, 2.02f})
    {
        RockCube(world, {block.side * (block.inner + recess * 0.5f), block.height * 0.5f, centerZ + dz},
                 {recess, block.height, 0.96f}, color);
    }
    // 위층(파인 자리 위를 덮는 턱/처마).
    float upperInner = block.side > 0.0f ? block.inner + 1.2f : block.inner + 0.55f;
    RockCube(world, {block.side * (upperInner + depth * 0.5f), block.height + block.upper * 0.5f, centerZ},
             {depth, block.upper, WALL_STEP}, WallCapColor(color) * 0.92f);
    DrawAlcoveContent(world, block, style, seed);
}

// 무너짐: 비탈진 돌무더기로 된 낮은 벽(장애물 직후 복귀 지점 주변).
static void DrawCollapsedBlock(const glm::mat4 &world, const WallBlock &block, WallStyle style, int seed, const glm::vec3 &color)
{
    const float depth = 4.0f;
    float centerZ = block.z + WALL_STEP * 0.5f;
    // 바닥 아래 기초(-5m~0.02m): 균열 옆면을 메우고 돌무더기 받침이 된다.
    RockCube(world, {block.side * (block.inner + depth * 0.5f), -2.49f, centerZ}, {depth, 5.02f, WALL_STEP}, color * 0.88f);
    // 낮은 뒷벽(턱 높이 block.height에 맞춰 체크포인트 표지판이 자연스럽게 얹힌다).
    RockCube(world, {block.side * (block.inner + 0.95f + depth * 0.5f), block.height * 0.5f, centerZ},
             {depth, block.height, WALL_STEP}, color * 0.92f);
    RockCube(world, {block.side * (block.inner + 1.9f + depth * 0.5f), block.height + block.upper * 0.5f, centerZ},
             {depth, block.upper, WALL_STEP}, color * 0.84f);

    // 앞쪽 비탈진 돌무더기 3덩이: Z축으로 기울여(side 방향 바깥으로 올라가는 경사) 무너진 사면을 만든다.
    const float zOffsets[3]{-1.55f, 0.05f, 1.55f};
    for (int i = 0; i < 3; ++i)
    {
        float rockW = 1.05f + Hash(seed + i * 19 + 3000) * 0.35f;
        float rockH = std::min(block.height * (0.62f + Hash(seed + i * 23 + 3010) * 0.30f), style == WallStyle::Forest ? 0.55f : 1.45f);
        float rockZLen = 1.45f + Hash(seed + i * 29 + 3020) * 0.45f;
        float tiltDeg = block.side * -(20.0f + Hash(seed + i * 31 + 3030) * 10.0f); // 길 쪽으로 비탈지게.
        float tiltRad = std::abs(glm::radians(tiltDeg));
        float halfSpanX = 0.5f * (rockW * std::cos(tiltRad) + rockH * std::sin(tiltRad));
        float halfSpanY = 0.5f * (rockW * std::sin(tiltRad) + rockH * std::cos(tiltRad));
        float rockX = block.inner + 0.08f + halfSpanX; // 회전 후 가장 안쪽도 inner + 0.08 바깥.
        float rockY = halfSpanY * 0.65f;
        if (block.side > 0.0f)
        {
            float maxY = CameraSideMaxY(rockX - halfSpanX, 0.25f);
            rockY = std::min(rockY, std::max(maxY - halfSpanY, 0.1f));
        }
        // 오른쪽부터 적용: Z축 비탈 기울임(R) → 돌무더기 자리(T) → 부모 좌표계.
        glm::mat4 rubble = glm::translate(world, glm::vec3(block.side * rockX, rockY, centerZ + zOffsets[i])) *
                           glm::rotate(glm::mat4(1.0f), glm::radians(tiltDeg), AXIS_Z);
        RockCube(rubble, {0.0f, 0.0f, 0.0f}, {rockW, rockH, rockZLen},
                 color * (0.86f + 0.20f * Hash(seed + i * 37 + 3040)));
    }

    // 갈림길 전후 10m(maxHeight > 0)의 카메라 쪽(+X) 낮은 뒷벽 윗면이 한 장의 평판처럼 보이지 않게 작은 돌덩이 두 개를 얹는다.
    if (block.maxHeight > 0.0f && block.side > 0.0f)
    {
        const float capOffsets[2]{-1.25f, 1.35f};
        for (int i = 0; i < 2; ++i)
        {
            float baseX = block.inner + (i == 0 ? 1.45f : 2.35f);
            float baseY = i == 0 ? block.height : block.height + block.upper;
            float stoneW = 0.85f + Hash(seed + i * 17 + 3200) * 0.45f;
            float stoneZ = 1.05f + Hash(seed + i * 23 + 3210) * 0.55f;
            float stoneH = style == WallStyle::Forest ? 0.18f + Hash(seed + i * 29 + 3220) * 0.12f
                                                      : 0.28f + Hash(seed + i * 29 + 3220) * 0.20f;
            float maxTop = std::min(CameraSideMaxY(baseX - stoneW * 0.55f, 0.30f), block.maxHeight - 0.1f);
            float clampedH = std::min(stoneH, maxTop - baseY);
            if (clampedH < 0.10f) { continue; }
            float yawDeg = (Hash(seed + i * 31 + 3230) - 0.5f) * 32.0f;
            // 오른쪽부터 적용: Y축 회전(R) → 뒷벽 윗면 자리(T) → 부모 좌표계.
            glm::mat4 cap = glm::translate(world, glm::vec3(block.side * baseX, baseY + clampedH * 0.5f, centerZ + capOffsets[i])) *
                            glm::rotate(glm::mat4(1.0f), glm::radians(yawDeg), AXIS_Y);
            RockCube(cap, {0.0f, 0.0f, 0.0f}, {stoneW, clampedH, stoneZ},
                     i == 0 ? WallCapColor(color) * 0.92f : WallShadeColor(color) * 1.15f);
        }
    }
}

// 굴: 어두운 입구와 그 앞의 받침목(숲·강기슭, 건너편 -X에만). 밤에도 검은 얼룩이 되지 않게 하한 색과 밝은 나무틀을 쓴다.
static void DrawCaveBlock(const glm::mat4 &world, const WallBlock &block, int seed, const glm::vec3 &color)
{
    (void)seed;
    const float depth = 4.0f;
    float centerZ = block.z + WALL_STEP * 0.5f;
    float openingH = std::clamp(block.height - 0.72f, 1.85f, 2.55f);
    float openingW = 2.6f; // z 방향 입구 폭.
    float cheekW = (WALL_STEP - openingW) * 0.5f;
    float caveDepth = 1.55f;

    // 기초(-5m~0)와 입구 바닥.
    RockCube(world, {block.side * (block.inner + depth * 0.5f), -2.5f, centerZ}, {depth, 5.0f, WALL_STEP}, color * 0.85f);
    // 굴 안쪽 어두운 벽(완전 검정 대신 푸른빛 그늘 하한으로 밤 스테이지 검은 얼룩 방지).
    glm::vec3 darkInner = glm::max(color * 0.34f, glm::vec3(0.065f, 0.062f, 0.082f));
    RockCube(world, {block.side * (block.inner + caveDepth + depth * 0.5f), openingH * 0.5f, centerZ},
             {depth, openingH + 0.1f, openingW + 0.4f}, darkInner);
    // 입구 양옆 암벽(좌우 기둥 벽)과 입구 위 암벽 지붕.
    for (float s : {-1.0f, 1.0f})
    {
        float cz = centerZ + s * (openingW * 0.5f + cheekW * 0.5f);
        RockCube(world, {block.side * (block.inner + depth * 0.5f), block.height * 0.5f, cz}, {depth, block.height, cheekW}, color);
    }
    float roofH = std::max(block.height - openingH, 0.65f);
    RockCube(world, {block.side * (block.inner + depth * 0.5f), openingH + roofH * 0.5f, centerZ}, {depth, roofH, openingW},
             WallCapColor(color));
    RockCube(world, {block.side * (block.inner + 1.2f + depth * 0.5f), block.height + block.upper * 0.5f, centerZ},
             {depth, block.upper, WALL_STEP}, color * 0.88f);

    // 입구 앞 받침목(양쪽 나무 기둥 + 위 가로대): 따뜻한 나무색이라 밤 스테이지에서도 입구 구조가 또렷하다.
    glm::vec3 wood = glm::mix(glm::vec3(0.48f, 0.35f, 0.23f), color * 1.15f, 0.22f);
    float frameX = block.side * (block.inner + 0.16f);
    for (float s : {-1.0f, 1.0f})
    {
        RockPlainCube(world, {frameX, openingH * 0.5f, centerZ + s * (openingW * 0.5f - 0.14f)}, {0.26f, openingH, 0.26f}, wood * 0.92f);
    }
    RockPlainCube(world, {frameX, openingH - 0.12f, centerZ}, {0.30f, 0.28f, openingW + 0.24f}, wood * 1.06f);
}

// 폭포·물길: 벽을 타고 내리는 반투명 물(강기슭, 건너편 -X에만). 반투명 판 몇 겹의 높이·알파를 sin으로 움직인다.
static void DrawWaterfallBlock(const glm::mat4 &world, const WallBlock &block, int seed, const glm::vec3 &color)
{
    const float depth = 4.0f;
    float centerZ = block.z + WALL_STEP * 0.5f;
    float channelW = 1.85f;
    float cheekW = (WALL_STEP - channelW) * 0.5f;
    float fallTop = block.height + block.upper * 0.65f;
    glm::vec3 wetRock = color * 0.78f;

    // 기초(-5m~0)와 물길이 파인 뒤쪽 젖은 암벽.
    RockCube(world, {block.side * (block.inner + depth * 0.5f), -2.5f, centerZ}, {depth, 5.0f, WALL_STEP}, wetRock);
    RockCube(world, {block.side * (block.inner + 0.55f + depth * 0.5f), (block.height + block.upper) * 0.5f, centerZ},
             {depth, block.height + block.upper, WALL_STEP}, wetRock * 0.92f);
    // 물길 양옆 바위 턱 두 개(물줄기를 감싸는 수직 바위).
    for (float s : {-1.0f, 1.0f})
    {
        float cz = centerZ + s * (channelW * 0.5f + cheekW * 0.5f);
        RockCube(world, {block.side * (block.inner + 0.35f), block.height * 0.5f, cz}, {0.7f, block.height, cheekW}, color * 0.94f);
    }

    // 흐르는 반투명 물줄기 3겹 + 발치 물보라 거품(전부 길 바깥 |x| >= inner).
    float phase = Hash(seed + 3100) * 6.283f;
    float p1 = std::sin(wallTime * 4.2f + phase);
    float p2 = std::sin(wallTime * 6.3f + phase * 1.7f + 1.4f);
    float p3 = std::sin(wallTime * 5.4f + phase * 0.8f + 3.0f);
    const glm::vec3 waterMain(0.46f, 0.76f, 0.92f), waterFoam(0.86f, 0.95f, 1.0f);

    float h1 = fallTop * (0.95f + 0.04f * p1);
    RockTransparentCube(world, {block.side * (block.inner + 0.38f), h1 * 0.5f, centerZ},
                        {0.18f, h1, channelW * 0.90f}, waterMain, 0.58f + 0.12f * p1, true);
    float h2 = fallTop * (0.72f + 0.14f * p2);
    RockTransparentCube(world, {block.side * (block.inner + 0.24f), fallTop * (0.48f - 0.07f * p2), centerZ - 0.28f},
                        {0.10f, h2, 0.64f}, glm::mix(waterMain, waterFoam, 0.58f), 0.44f + 0.16f * p2, true);
    float h3 = fallTop * (0.68f + 0.14f * p3);
    RockTransparentCube(world, {block.side * (block.inner + 0.22f), fallTop * (0.50f - 0.07f * p3), centerZ + 0.32f},
                        {0.10f, h3, 0.56f}, glm::mix(waterMain, waterFoam, 0.72f), 0.40f + 0.15f * p3, true);
    // 발치 물보라 거품(길 안과 분리된 수직 폭포 끝표시: 가장 안쪽 |x| = inner + 0.04 >= 4.04m).
    float foamH = 0.38f + 0.11f * p2;
    RockTransparentCube(world, {block.side * (block.inner + 0.34f), foamH * 0.5f, centerZ},
                        {0.60f, foamH, channelW + 0.20f * p1}, waterFoam, 0.58f + 0.14f * p2, true);
}

// 좁은 목: 양쪽 벽이 바닥 가장자리까지 다가오고 가파르게 높아진다(장애물 직전).
static void DrawNarrowBlock(const glm::mat4 &world, const WallBlock &block, WallStyle style, int seed, const glm::vec3 &color)
{
    const float depth = 4.0f, bandHeight = 0.55f;
    float centerZ = block.z + WALL_STEP * 0.5f;
    float lowerX = block.side * (block.inner + depth * 0.5f);
    if (style == WallStyle::Canyon)
    {
        float bodyTop = std::max(block.height - bandHeight, 0.5f);
        RockCube(world, {lowerX, (bodyTop - 5.0f) * 0.5f, centerZ}, {depth, bodyTop + 5.0f, WALL_STEP}, color * 0.96f);
        RockCube(world, {lowerX, block.height - bandHeight * 0.5f, centerZ}, {depth, bandHeight, WALL_STEP}, WallCapColor(color));
        // 어두운 그늘 띠 + 세로 갈라진 틈.
        RockCube(world, {block.side * (block.inner - 0.04f + depth * 0.5f), bodyTop * 0.55f, centerZ}, {depth, 0.26f, WALL_STEP},
                 WallShadeColor(color));
        DrawWallCrack(world, block, bodyTop, seed, color);
    }
    else
    {
        RockCube(world, {lowerX, (block.height - 5.0f) * 0.5f, centerZ}, {depth, block.height + 5.0f, WALL_STEP}, color * 0.94f);
    }
    // 위층 + 바깥쪽 3층으로 좁아드는 협곡의 위압감을 준다(카메라 쪽은 시선 아래).
    float tier2Inner = block.inner + 1.05f;
    float tier2Top = block.height + block.upper;
    if (block.side > 0.0f) { tier2Top = std::min(tier2Top, CameraSideMaxY(tier2Inner, 0.30f)); }
    if (tier2Top > block.height + 0.1f)
    {
        RockCube(world, {block.side * (tier2Inner + depth * 0.5f), (block.height + tier2Top) * 0.5f, centerZ},
                 {depth, tier2Top - block.height, WALL_STEP}, color * 0.88f);
    }
    float tier3Inner = block.inner + 2.15f;
    float tier3Top = tier2Top + (style == WallStyle::Forest ? 0.7f : 1.35f);
    if (block.side > 0.0f) { tier3Top = std::min(tier3Top, CameraSideMaxY(tier3Inner, 0.35f)); }
    if (tier3Top > tier2Top + 0.15f)
    {
        RockCube(world, {block.side * (tier3Inner + depth * 0.5f), (tier2Top + tier3Top) * 0.5f, centerZ},
                 {depth, tier3Top - tier2Top, WALL_STEP}, WallShadeColor(color) * 1.08f);
    }
}

void DrawCanyonWalls(float halfWidth, float zStart, float zEnd, const glm::vec3 &wallColor, WallStyle style, float visibleStart,
                     float visibleEnd)
{
    // 덩어리 번호·구역 주제·구간 강약에 따라 8가지 절벽 종류를 조합해 그린다. 안쪽 면은 바닥 가장자리 밖에 둔다.
    // 같은 질감의 절벽 바위를 이어서 그린 뒤(텍스처 바인딩 1회), 단색 그을린 나무를 이어서 그린다.
    const glm::mat4 world(1.0f);
    int count = static_cast<int>(std::ceil((zEnd - zStart) / WALL_STEP));
    struct VisibleWall
    {
        WallBlock block;
        int seed;
    };
    static std::vector<VisibleWall> visibleWalls;
    visibleWalls.clear();
    for (int index = 0; index < count; ++index)
    {
        for (int sideIndex = 0; sideIndex < 2; ++sideIndex)
        {
            WallBlock block = MakeWallBlock(index, sideIndex, halfWidth, zStart, zEnd, style);
            // 보이는 구간 밖의 덩어리는 그리지 않는다(모양은 index로 정해지므로 건너뛰어도 나머지가 달라지지 않는다).
            if (block.z + WALL_STEP < visibleStart || block.z > visibleEnd) { continue; }
            if (WallGapAt(block.side, block.z)) { continue; } // 갈림길에서 옆으로 열리는 자리.
            visibleWalls.push_back({block, index * 2 + sideIndex});
        }
    }
    // 1패스: 절벽 바위(같은 절벽 텍스처로 이어 그린다).
    activeWallTexture = (rockRecord || treeRecord) ? 0 : ChooseWallTexture(style, wallColor);
    for (const VisibleWall &vw : visibleWalls)
    {
        const WallBlock &block = vw.block;
        glm::vec3 color = wallColor * block.tone;
        switch (block.kind)
        {
        case WallBlockKind::Stepped: DrawSteppedBlock(world, block, style, vw.seed, color); break;
        case WallBlockKind::Pillar: DrawPillarBlock(world, block, vw.seed, color); break;
        case WallBlockKind::Alcove: DrawAlcoveBlock(world, block, style, vw.seed, color); break;
        case WallBlockKind::Collapsed: DrawCollapsedBlock(world, block, style, vw.seed, color); break;
        case WallBlockKind::Cave: DrawCaveBlock(world, block, vw.seed, color); break;
        case WallBlockKind::Waterfall: DrawWaterfallBlock(world, block, vw.seed, color); break;
        case WallBlockKind::Narrow: DrawNarrowBlock(world, block, style, vw.seed, color); break;
        default: DrawBasicBlock(world, block, style, vw.seed, color); break;
        }
    }
    activeWallTexture = 0;
    // 2패스: 절벽 턱 위의 그을린 나무(단색 상자).
    for (const VisibleWall &vw : visibleWalls)
    {
        const WallBlock &block = vw.block;
        for (int t = 0; t < block.treeCount; ++t)
        {
            WallTree tree = block.trees[t];
            tree.burning = tree.burning && WallFireKept(tree.base); // 구간의 강약.
            DrawBurntTree(tree);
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
            WallBlock block = MakeWallBlock(index, sideIndex, halfWidth, zStart, zEnd, style);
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
    WallBlock block = MakeWallBlock(index, sideIndex, wallHalfWidth, wallZStart, wallZEnd, wallStyle);
    WallShape shape{block.inner, block.height, block.upper, block.z, -1000.0f};
    if (wallStyle == WallStyle::Canyon && block.treeCount > 0) { shape.treeZ = block.trees[0].base.z; }
    return shape;
}

WallBlockKind CanyonWallBlockKind(int index, int sideIndex)
{
    WallBlock block = MakeWallBlock(index, sideIndex, wallHalfWidth, wallZStart, wallZEnd, wallStyle);
    return block.kind;
}

void CanyonWallKindCounts(int counts[WALL_BLOCK_KIND_COUNT])
{
    for (int k = 0; k < WALL_BLOCK_KIND_COUNT; ++k) { counts[k] = 0; }
    int count = CanyonWallBlockCount();
    for (int index = 0; index < count; ++index)
    {
        for (int sideIndex = 0; sideIndex < 2; ++sideIndex)
        {
            WallBlock block = MakeWallBlock(index, sideIndex, wallHalfWidth, wallZStart, wallZEnd, wallStyle);
            if (WallGapAt(block.side, block.z)) { continue; }
            ++counts[static_cast<int>(block.kind)];
        }
    }
}

void DrawBurningLog(const Hazard &hazard, float time)
{
    // 밤의 어두운 재 바닥에서도 위험한 장애물로 먼저 보이게, 양 끝 자른 단면을 밝게 두고
    // 윗면과 앞면에 넓은 발광 숯불 띠를 깐다(치수와 위치는 그대로).
    const glm::vec3 bark(0.22f, 0.13f, 0.08f), cut(0.80f, 0.64f, 0.42f);
    glm::vec3 size = hazard.halfSize * 2.0f;
    const glm::mat4 base = glm::translate(glm::mat4(1.0f), hazard.position);
    ModelCube(base, {0, hazard.halfSize.y, 0}, size, bark, WorldTexture::LogBark, 1.1f);
    for (float side : {-1.0f, 1.0f}) // 양 끝의 밝은 단면(어두운 바닥에서도 통나무 폭이 또렷이 보인다).
    {
        DrawCube(base, {side * (hazard.halfSize.x + 0.03f), hazard.halfSize.y, 0}, {0.06f, size.y * 0.84f, size.z * 0.84f}, cut);
    }
    float pulse = 0.86f + 0.14f * std::sin(time * 5.2f);
    // 윗면을 가로지르는 넓은 숯불 바닥 띠 + 다가오는 쪽(-Z) 앞면의 갈라진 불씨 틈.
    DrawGlowCube(base, {0.0f, size.y + 0.015f, 0.0f}, {size.x * 0.92f, 0.055f, size.z * 0.70f}, glm::vec3(1.0f, 0.58f, 0.14f) * pulse);
    DrawGlowCube(base, {0.0f, size.y * 0.64f, -hazard.halfSize.z - 0.015f}, {size.x * 0.84f, 0.12f, 0.03f},
                 glm::vec3(1.0f, 0.68f, 0.18f) * pulse);
    // 숯불 위에서 밝게 일렁이는 노란 불씨 조각 5개.
    for (int i = 0; i < 5; ++i)
    {
        float flicker = 0.86f + 0.14f * std::sin(time * (7.0f + static_cast<float>(i) * 1.7f) + static_cast<float>(i));
        float x = (static_cast<float>(i) - 2.0f) * hazard.halfSize.x * 0.4f;
        DrawGlowCube(base, {x, size.y + 0.045f, (Hash(i + 500) - 0.5f) * size.z * 0.32f},
                     {size.x * 0.19f * flicker, 0.085f, size.z * 0.54f}, glm::vec3(1.0f, 0.82f, 0.28f) * flicker);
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
        ModelCube(log, {0, 0, 0}, {width * 0.95f, 0.26f, 0.26f}, bark, WorldTexture::LogBark, 1.1f);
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
