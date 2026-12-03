#include "ui/UiCommon.h"
#include "logic/Stage.h"
#include <cstdio>

const glm::vec4 UI_WHITE(1.0f, 1.0f, 1.0f, 1.0f);
const glm::vec4 UI_YELLOW(1.0f, 0.9f, 0.3f, 1.0f);
const glm::vec4 UI_GREEN(0.5f, 1.0f, 0.55f, 1.0f);
const glm::vec4 UI_RED(1.0f, 0.45f, 0.4f, 1.0f);
const glm::vec4 UI_GRAY(0.62f, 0.62f, 0.62f, 1.0f);

// 순서는 enum class AnimalType / ObstacleType과 같다.
static const AnimalInfo ANIMAL_INFOS[ANIMAL_TYPE_COUNT]{
    {"가젤", "도약", {0.86f, 0.63f, 0.36f}},
    {"들소", "돌진", {0.45f, 0.28f, 0.16f}},
    {"코끼리", "물 뿌리기", {0.62f, 0.63f, 0.66f}},
    {"하마", "헤엄", {0.58f, 0.46f, 0.64f}},
};
static const ObstacleInfo OBSTACLE_INFOS[OBSTACLE_TYPE_COUNT]{
    {"균열", "균열 앞에서 Space", "지금 Space! 도약", {0.95f, 0.78f, 0.25f}},
    {"바위", "바위 앞에서 Space", "지금 Space! 돌진", {0.72f, 0.62f, 0.55f}},
    {"불길 장벽", "가까이 가서 Space", "지금 Space! 물 뿌리기", {1.0f, 0.3f, 0.12f}},
    {"강", "하마를 타고 건너자", "그대로 헤엄쳐 건너자", {0.3f, 0.62f, 1.0f}},
};

const AnimalInfo &GetAnimalInfo(AnimalType type)
{
    return ANIMAL_INFOS[std::clamp(static_cast<int>(type), 0, ANIMAL_TYPE_COUNT - 1)];
}

const ObstacleInfo &GetObstacleInfo(ObstacleType type)
{
    return OBSTACLE_INFOS[std::clamp(static_cast<int>(type), 0, OBSTACLE_TYPE_COUNT - 1)];
}

float UiUnit(int framebufferWidth, int framebufferHeight)
{
    return std::max(1.0f, std::min(static_cast<float>(framebufferHeight), static_cast<float>(framebufferWidth) * 0.75f));
}

float Label(const std::string &text, float x, float y, float size, const glm::vec4 &color, TextAlign align)
{
    float offset = std::max(1.0f, size * 0.07f);
    DrawLabel(text, x + offset, y + offset, size, {0.0f, 0.0f, 0.0f, 0.75f * color.a}, align);
    return DrawLabel(text, x, y, size, color, align);
}

float TextWidth(const std::string &text, float size)
{
    if (text.empty()) { return 0.0f; }
    return static_cast<float>(GetTextTexture(text, static_cast<int>(std::lround(size))).width);
}

float CenterTextY(const UiRect &r, float size)
{
    return r.y + (r.h - size * 1.3f) * 0.5f;
}

void DrawFrame(const UiRect &r, float t, const glm::vec4 &color)
{
    DrawRect(r.x, r.y, r.w, t, color);
    DrawRect(r.x, r.y + r.h - t, r.w, t, color);
    DrawRect(r.x, r.y + t, t, r.h - 2.0f * t, color);
    DrawRect(r.x + r.w - t, r.y + t, t, r.h - 2.0f * t, color);
}

std::string OneDecimal(float value)
{
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(value));
    return buffer;
}

// 아이콘 안의 사각형 하나: (x, y, w, h)는 아이콘 한 변에 대한 비율(0~1).
static void IconPart(float ox, float oy, float s, float x, float y, float w, float h, const glm::vec3 &color, float alpha)
{
    DrawRect(ox + x * s, oy + y * s, w * s, h * s, {color, alpha});
}

void DrawAnimalIcon(AnimalType type, float x, float y, float s, float alpha)
{
    const glm::vec3 body = GetAnimalInfo(type).color;
    const glm::vec3 dark = body * 0.62f;
    const glm::vec3 light(0.95f, 0.92f, 0.82f);
    DrawRect(x, y, s, s, {0.92f, 0.88f, 0.78f, 0.35f * alpha}); // 아이콘 바탕(어두운 동물도 보이게 밝게).
    switch (type)
    {
    case AnimalType::Gazelle: // 가는 몸, 긴 다리, 긴 목과 뿔 두 개.
        for (float legX : {0.2f, 0.3f, 0.56f, 0.66f}) { IconPart(x, y, s, legX, 0.58f, 0.05f, 0.34f, dark, alpha); }
        IconPart(x, y, s, 0.16f, 0.38f, 0.58f, 0.22f, body, alpha);
        IconPart(x, y, s, 0.64f, 0.2f, 0.1f, 0.22f, body, alpha);
        IconPart(x, y, s, 0.64f, 0.16f, 0.24f, 0.11f, body, alpha);
        IconPart(x, y, s, 0.66f, 0.04f, 0.04f, 0.13f, dark, alpha);
        IconPart(x, y, s, 0.73f, 0.04f, 0.04f, 0.13f, dark, alpha);
        IconPart(x, y, s, 0.16f, 0.52f, 0.58f, 0.08f, light, alpha); // 흰 배.
        break;
    case AnimalType::Bison: // 큰 몸통과 어깨 혹, 낮은 머리, 짧은 뿔.
        for (float legX : {0.16f, 0.28f, 0.54f, 0.64f}) { IconPart(x, y, s, legX, 0.68f, 0.08f, 0.24f, dark, alpha); }
        IconPart(x, y, s, 0.1f, 0.34f, 0.64f, 0.36f, body, alpha);
        IconPart(x, y, s, 0.44f, 0.2f, 0.3f, 0.2f, dark, alpha);
        IconPart(x, y, s, 0.7f, 0.38f, 0.22f, 0.26f, dark, alpha);
        IconPart(x, y, s, 0.74f, 0.3f, 0.05f, 0.09f, light, alpha);
        IconPart(x, y, s, 0.84f, 0.3f, 0.05f, 0.09f, light, alpha);
        break;
    case AnimalType::Elephant: // 가장 큰 몸, 굵은 다리, 큰 귀, 늘어진 코와 상아.
        for (float legX : {0.12f, 0.26f, 0.48f, 0.6f}) { IconPart(x, y, s, legX, 0.66f, 0.11f, 0.28f, dark, alpha); }
        IconPart(x, y, s, 0.06f, 0.24f, 0.62f, 0.46f, body, alpha);
        IconPart(x, y, s, 0.62f, 0.18f, 0.24f, 0.32f, body, alpha);
        IconPart(x, y, s, 0.56f, 0.22f, 0.13f, 0.32f, dark, alpha);
        IconPart(x, y, s, 0.8f, 0.42f, 0.09f, 0.46f, body, alpha);
        IconPart(x, y, s, 0.7f, 0.5f, 0.12f, 0.05f, light, alpha);
        break;
    case AnimalType::Hippo: // 낮고 넓은 통 모양, 아주 짧은 다리, 넓은 주둥이.
        for (float legX : {0.12f, 0.24f, 0.5f, 0.6f}) { IconPart(x, y, s, legX, 0.74f, 0.1f, 0.14f, dark, alpha); }
        IconPart(x, y, s, 0.04f, 0.42f, 0.7f, 0.34f, body, alpha);
        IconPart(x, y, s, 0.64f, 0.36f, 0.32f, 0.34f, body, alpha);
        IconPart(x, y, s, 0.66f, 0.3f, 0.06f, 0.07f, dark, alpha);
        IconPart(x, y, s, 0.66f, 0.58f, 0.3f, 0.05f, dark, alpha); // 입 선.
        IconPart(x, y, s, 0.86f, 0.42f, 0.05f, 0.05f, dark, alpha); // 콧구멍.
        break;
    }
}

void DrawStarRow(int count, int filled, float centerX, float y, float size)
{
    float step = size * 1.25f;
    float x = centerX - step * static_cast<float>(count - 1) * 0.5f;
    for (int i = 0; i < count; ++i)
    {
        glm::vec4 color = i < filled ? glm::vec4(1.0f, 0.85f, 0.2f, 1.0f) : glm::vec4(0.25f, 0.25f, 0.25f, 0.9f);
        Label("★", x + step * static_cast<float>(i), y, size, color, TextAlign::Center);
    }
}

std::string StageLabel(int stageIndex)
{
    if (stageIndex == TUTORIAL_STAGE) { return "튜토리얼"; }
    return "STAGE " + std::to_string(stageIndex + 1);
}

std::string StageTitle(int stageIndex)
{
    return StageLabel(stageIndex) + " · " + StageName(stageIndex);
}

bool StageDefined(int stageIndex)
{
    return stageIndex >= 0 && stageIndex < STAGE_COUNT;
}

std::string StageName(int stageIndex)
{
    return StageDefined(stageIndex) ? STAGES[stageIndex].name : "준비 중";
}
