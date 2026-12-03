#include "ui/UiCommon.h"
#include "logic/Stage.h"
#include "render/Texture.h"

const glm::vec4 UI_INK(0.24f, 0.14f, 0.08f, 1.0f);
const glm::vec4 UI_CREAM(0.96f, 0.9f, 0.77f, 1.0f);
const glm::vec4 UI_EMBER(0.93f, 0.52f, 0.16f, 1.0f);
const glm::vec4 UI_LEAF(0.52f, 0.66f, 0.3f, 1.0f);
const glm::vec4 UI_SCORCH(0.7f, 0.22f, 0.13f, 1.0f);
const glm::vec4 UI_EMBER_LIGHT(0.99f, 0.68f, 0.32f, 1.0f);
const glm::vec4 UI_SCORCH_INK(0.55f, 0.14f, 0.08f, 1.0f);
const glm::vec4 UI_LEAF_INK(0.2f, 0.33f, 0.09f, 1.0f);

static const glm::vec4 EDGE_LIGHT(0.27f, 0.16f, 0.08f, 1.0f); // 밝은 판의 두께(옆면) 색.
static const glm::vec4 EDGE_DARK(0.15f, 0.09f, 0.05f, 1.0f);  // 짙은 판의 두께 색.
static const glm::vec4 OUTLINE(0.17f, 0.1f, 0.05f, 1.0f);     // 월드 위 글자의 외곽선.

static float uiTime = 0.0f;

// 순서는 enum class AnimalType과 같다.
static const AnimalInfo ANIMAL_INFOS[ANIMAL_TYPE_COUNT]{
    {"가젤", "도약", {0.86f, 0.63f, 0.36f}},
    {"들소", "돌진", {0.45f, 0.28f, 0.16f}},
    {"코끼리", "물 뿌리기", {0.62f, 0.63f, 0.66f}},
    {"하마", "헤엄", {0.58f, 0.46f, 0.64f}},
};
// 순서는 enum class ObstacleType과 같다.
static const UiImage OBSTACLE_IMAGES[OBSTACLE_TYPE_COUNT]{UiImage::IconCrack, UiImage::IconRock, UiImage::IconFire,
                                                          UiImage::IconRiver};

const AnimalInfo &GetAnimalInfo(AnimalType type)
{
    return ANIMAL_INFOS[std::clamp(static_cast<int>(type), 0, ANIMAL_TYPE_COUNT - 1)];
}

int ObstacleImage(ObstacleType type)
{
    return static_cast<int>(OBSTACLE_IMAGES[std::clamp(static_cast<int>(type), 0, OBSTACLE_TYPE_COUNT - 1)]);
}

float UiUnit(int framebufferWidth, int framebufferHeight)
{
    return std::max(1.0f, std::min(static_cast<float>(framebufferHeight), static_cast<float>(framebufferWidth) * 0.75f));
}

void SetUiTime(float seconds) { uiTime = seconds; }
float UiTime() { return uiTime; }

float UiHash(int n)
{
    // 모델의 Hash()와 같은 식: sin에 큰 수를 곱해 소수 부분만 남긴다(같은 n이면 언제나 같은 값).
    float s = std::sin(static_cast<float>(n) * 12.9898f + 1.7f) * 43758.5453f;
    return s - std::floor(s);
}

float PlankTilt(int seed, float maxDegrees)
{
    return (UiHash(seed * 7 + 3) * 2.0f - 1.0f) * maxDegrees;
}

float Ink(const glm::mat4 &frame, const std::string &text, float x, float y, float size, const glm::vec4 &color, TextAlign align)
{
    return DrawUiLabel(frame, text, x, y, size, color, align);
}

float Label(const std::string &text, float x, float y, float size, const glm::vec4 &color, TextAlign align)
{
    return DrawLabel(text, x, y, size, color, align);
}

float OutlinedLabel(const glm::mat4 &frame, const std::string &text, float x, float y, float size, const glm::vec4 &color,
                    TextAlign align)
{
    // 같은 글자를 짙은 갈색으로 여덟 방향으로 조금씩 밀어 먼저 그리면 테두리가 생긴다(밝은 불길·바닥 앞에서도 읽힌다).
    float o = std::max(1.5f, size * 0.07f);
    glm::vec4 outline(glm::vec3(OUTLINE), color.a);
    for (int i = 0; i < 8; ++i)
    {
        float a = static_cast<float>(i) * 0.785398f;
        DrawUiLabel(frame, text, x + std::cos(a) * o, y + std::sin(a) * o, size, outline, align);
    }
    return DrawUiLabel(frame, text, x, y, size, color, align);
}

float TextWidth(const std::string &text, float size)
{
    if (text.empty()) { return 0.0f; }
    return static_cast<float>(GetTextTexture(text, static_cast<int>(std::lround(size))).width);
}

void DrawIcon(const glm::mat4 &frame, int image, float cx, float cy, float size, const glm::vec4 &tint, float angle)
{
    // 그림 가운데를 피벗으로 돌린다: frame · T(cx, cy) · R(angle) · T(-size/2, -size/2) · S(size).
    glm::mat4 local = frame * UiPivot(cx, cy, angle);
    DrawUiRect(local, -size * 0.5f, -size * 0.5f, size, size, tint, uiTextures[std::clamp(image, 0, UI_IMAGE_COUNT - 1)]);
}

void DrawPlank(const glm::mat4 &frame, float width, float height, WoodTone tone, int seed, bool board, int nails)
{
    float hw = width * 0.5f, hh = height * 0.5f;
    bool light = tone == WoodTone::Light;
    // 1) 두께: 판보다 조금 아래·오른쪽으로 밀린 짙은 면. 판이 벽에서 떠 있는 널빤지처럼 보인다.
    float thick = std::max(2.0f, std::min(height, width) * (board ? 0.035f : 0.08f));
    DrawUiRect(frame, -hw + thick * 0.5f, -hh + thick, width, height, light ? EDGE_LIGHT : EDGE_DARK);
    // 2) 나무 그림. 판마다 색을 아주 조금 다르게 한다.
    UiImage image = board ? (light ? UiImage::BoardLight : UiImage::BoardDark) : (light ? UiImage::PlankLight : UiImage::PlankDark);
    float tint = 0.93f + 0.12f * UiHash(seed);
    DrawUiRect(frame, -hw, -hh, width, height, {tint, tint * 0.98f, tint * 0.95f, 1.0f}, UiTexture(image));
    // 3) 덧그린 결과 갈라진 틈: 위치·길이는 seed로 고정.
    glm::vec4 grain(0.22f, 0.12f, 0.06f, light ? 0.28f : 0.35f);
    for (int i = 0; i < 2; ++i)
    {
        float gx = -hw + width * (0.08f + 0.6f * UiHash(seed * 13 + i));
        float gy = -hh + height * (0.22f + 0.56f * UiHash(seed * 17 + i));
        DrawUiRect(frame, gx, gy, width * (0.12f + 0.2f * UiHash(seed * 19 + i)), std::max(1.0f, height * (board ? 0.008f : 0.025f)), grain);
    }
    if (UiHash(seed * 23) > 0.45f)
    {
        float cx = -hw + width * (0.2f + 0.6f * UiHash(seed * 29));
        glm::mat4 crack = frame * UiPivot(cx, -hh, 18.0f + 20.0f * UiHash(seed * 31));
        DrawUiRect(crack, 0.0f, 0.0f, std::max(1.5f, height * 0.025f), height * (board ? 0.08f : 0.3f), {glm::vec3(grain), 0.55f});
    }
    // 4) 못: 널빤지는 양 끝, 큰 판은 네 귀퉁이.
    float nail = board ? std::min(width, height) * 0.06f : std::min(height * 0.22f, width * 0.08f);
    if (board)
    {
        for (int i = 0; i < 4 && i < nails * 2; ++i)
        {
            float sx = (i % 2 == 0 ? -1.0f : 1.0f), sy = (i < 2 ? -1.0f : 1.0f);
            DrawIcon(frame, static_cast<int>(UiImage::Nail), sx * (hw - nail * 1.1f), sy * (hh - nail * 1.1f), nail);
        }
        return;
    }
    for (int i = 0; i < nails; ++i)
    {
        float sx = (i == 0 ? -1.0f : 1.0f);
        DrawIcon(frame, static_cast<int>(UiImage::Nail), sx * (hw - nail * 1.2f), (UiHash(seed * 37 + i) - 0.5f) * height * 0.2f, nail);
    }
}

void DrawPaper(const glm::mat4 &frame, float width, float height)
{
    float hw = width * 0.5f, hh = height * 0.5f;
    DrawUiRect(frame, -hw, -hh, width, height, glm::vec4(1.0f), UiTexture(UiImage::Paper));
    float nail = std::min(width, height) * 0.06f;
    DrawIcon(frame, static_cast<int>(UiImage::Nail), -hw * 0.82f, -hh + nail * 1.2f, nail);
    DrawIcon(frame, static_cast<int>(UiImage::Nail), hw * 0.82f, -hh + nail * 1.2f, nail);
}

void DrawRope(float x0, float y0, float x1, float y1, float thickness)
{
    float dx = x1 - x0, dy = y1 - y0;
    float length = std::sqrt(dx * dx + dy * dy);
    if (length < 1.0f) { return; }
    // 시작점을 피벗으로 방향만큼 돌린 좌표계에서, 길이 × 굵기 사각형에 밧줄 그림을 입힌다.
    glm::mat4 frame = UiPivot(x0, y0, glm::degrees(std::atan2(dy, dx)));
    DrawUiRect(frame, 0.0f, -thickness * 0.5f, length, thickness, glm::vec4(1.0f), UiTexture(UiImage::Rope));
}

float DrawKey(const glm::mat4 &frame, const std::string &key, float x, float y, float height, bool lit)
{
    float size = height * 0.44f;
    float width = std::max(height, TextWidth(key, size) + height * 0.55f);
    glm::vec4 tint = lit ? glm::vec4(1.0f) : glm::vec4(0.75f, 0.7f, 0.62f, 0.55f);
    DrawUiRect(frame, x, y, width, height, tint, UiTexture(UiImage::Key));
    Ink(frame, key, x + width * 0.5f, y + height * 0.2f, size, lit ? UI_INK : glm::vec4(glm::vec3(UI_INK), 0.5f), TextAlign::Center);
    return width;
}

void DrawWarmShade(float w, float h, bool left, bool topBottom, float strength)
{
    const glm::vec3 shade(0.16f, 0.08f, 0.04f);
    const int steps = 14;
    for (int i = 0; i < steps; ++i)
    {
        float t = static_cast<float>(i) / steps;
        float a = strength * (1.0f - t) * (1.0f - t) / 2.2f;
        if (left) { DrawRect(w * 0.6f * t, 0.0f, w * 0.6f / steps + 1.0f, h, {shade, a}); }
        if (topBottom)
        {
            DrawRect(0.0f, h * 0.2f * t, w, h * 0.2f / steps + 1.0f, {shade, a});
            DrawRect(0.0f, h - h * 0.2f * (t + 1.0f / steps), w, h * 0.2f / steps + 1.0f, {shade, a});
        }
    }
}

// 그림 안의 사각형 하나: (x, y, w, h)는 그림 한 변에 대한 비율(0~1).
static void IconPart(const glm::mat4 &frame, float ox, float oy, float s, float x, float y, float w, float h, const glm::vec3 &color,
                     float alpha)
{
    DrawUiRect(frame, ox + x * s, oy + y * s, w * s, h * s, {color, alpha});
}

void DrawAnimalIcon(const glm::mat4 &frame, AnimalType type, float x, float y, float s, float alpha)
{
    const glm::vec3 body = GetAnimalInfo(type).color;
    const glm::vec3 dark = body * 0.62f;
    const glm::vec3 light(0.95f, 0.92f, 0.82f);
    switch (type)
    {
    case AnimalType::Gazelle: // 가는 몸, 긴 다리, 긴 목과 뿔 두 개.
        for (float legX : {0.2f, 0.3f, 0.56f, 0.66f}) { IconPart(frame, x, y, s, legX, 0.58f, 0.05f, 0.34f, dark, alpha); }
        IconPart(frame, x, y, s, 0.16f, 0.38f, 0.58f, 0.22f, body, alpha);
        IconPart(frame, x, y, s, 0.64f, 0.2f, 0.1f, 0.22f, body, alpha);
        IconPart(frame, x, y, s, 0.64f, 0.16f, 0.24f, 0.11f, body, alpha);
        IconPart(frame, x, y, s, 0.66f, 0.04f, 0.04f, 0.13f, dark, alpha);
        IconPart(frame, x, y, s, 0.73f, 0.04f, 0.04f, 0.13f, dark, alpha);
        IconPart(frame, x, y, s, 0.16f, 0.52f, 0.58f, 0.08f, light, alpha); // 흰 배.
        break;
    case AnimalType::Bison: // 큰 몸통과 어깨 혹, 낮은 머리, 짧은 뿔.
        for (float legX : {0.16f, 0.28f, 0.54f, 0.64f}) { IconPart(frame, x, y, s, legX, 0.68f, 0.08f, 0.24f, dark, alpha); }
        IconPart(frame, x, y, s, 0.1f, 0.34f, 0.64f, 0.36f, body, alpha);
        IconPart(frame, x, y, s, 0.44f, 0.2f, 0.3f, 0.2f, dark, alpha);
        IconPart(frame, x, y, s, 0.7f, 0.38f, 0.22f, 0.26f, dark, alpha);
        IconPart(frame, x, y, s, 0.74f, 0.3f, 0.05f, 0.09f, light, alpha);
        IconPart(frame, x, y, s, 0.84f, 0.3f, 0.05f, 0.09f, light, alpha);
        break;
    case AnimalType::Elephant: // 가장 큰 몸, 굵은 다리, 큰 귀, 늘어진 코와 상아.
        for (float legX : {0.12f, 0.26f, 0.48f, 0.6f}) { IconPart(frame, x, y, s, legX, 0.66f, 0.11f, 0.28f, dark, alpha); }
        IconPart(frame, x, y, s, 0.06f, 0.24f, 0.62f, 0.46f, body, alpha);
        IconPart(frame, x, y, s, 0.62f, 0.18f, 0.24f, 0.32f, body, alpha);
        IconPart(frame, x, y, s, 0.56f, 0.22f, 0.13f, 0.32f, dark, alpha);
        IconPart(frame, x, y, s, 0.8f, 0.42f, 0.09f, 0.46f, body, alpha);
        IconPart(frame, x, y, s, 0.7f, 0.5f, 0.12f, 0.05f, light, alpha);
        break;
    case AnimalType::Hippo: // 낮고 넓은 통 모양, 아주 짧은 다리, 넓은 주둥이.
        for (float legX : {0.12f, 0.24f, 0.5f, 0.6f}) { IconPart(frame, x, y, s, legX, 0.74f, 0.1f, 0.14f, dark, alpha); }
        IconPart(frame, x, y, s, 0.04f, 0.42f, 0.7f, 0.34f, body, alpha);
        IconPart(frame, x, y, s, 0.64f, 0.36f, 0.32f, 0.34f, body, alpha);
        IconPart(frame, x, y, s, 0.66f, 0.3f, 0.06f, 0.07f, dark, alpha);
        IconPart(frame, x, y, s, 0.66f, 0.58f, 0.3f, 0.05f, dark, alpha); // 입 선.
        IconPart(frame, x, y, s, 0.86f, 0.42f, 0.05f, 0.05f, dark, alpha); // 콧구멍.
        break;
    }
}

std::string StageNumber(int stageIndex)
{
    return stageIndex == TUTORIAL_STAGE ? "" : std::to_string(stageIndex + 1);
}

std::string StageLabel(int stageIndex)
{
    return stageIndex == TUTORIAL_STAGE ? "훈련장" : "스테이지 " + std::to_string(stageIndex + 1);
}

bool StageDefined(int stageIndex)
{
    return stageIndex >= 0 && stageIndex < STAGE_COUNT;
}

std::string StageName(int stageIndex)
{
    return StageDefined(stageIndex) ? STAGES[stageIndex].name : "";
}
