#include "ui/UiCommon.h"
#include "logic/Stage.h"
#include "render/Texture.h"
#include <cstdio>

const glm::vec4 UI_INK(0.24f, 0.14f, 0.08f, 1.0f);
const glm::vec4 UI_CREAM(0.95f, 0.87f, 0.72f, 1.0f); // 짙은 판의 나무색 쪽으로 조금 물들인 크림색(칠한 글자처럼).
const glm::vec4 UI_EMBER(0.93f, 0.52f, 0.16f, 1.0f);
const glm::vec4 UI_LEAF(0.52f, 0.66f, 0.3f, 1.0f);
const glm::vec4 UI_SCORCH(0.7f, 0.22f, 0.13f, 1.0f);
const glm::vec4 UI_EMBER_LIGHT(0.99f, 0.68f, 0.32f, 1.0f);
const glm::vec4 UI_SCORCH_INK(0.55f, 0.14f, 0.08f, 1.0f);
const glm::vec4 UI_LEAF_INK(0.2f, 0.33f, 0.09f, 1.0f);

const ExtensionCopy EXTENSION_COPY{
    "기록", "기록 끝", "같은 길", "새 바퀴", "새 기록!", "토끼 등장!", "갈림길에선 옆으로 붙었어야지!", "원숭이", "토끼",
};

std::string DistanceText(float distance)
{
    char text[48];
    std::snprintf(text, sizeof(text), "%.0fm", static_cast<double>(distance));
    return text;
}

std::string LapText(int lap) { return std::to_string(lap) + "바퀴"; }
std::string BestDistanceText(float distance) { return "최고 " + DistanceText(distance); }
std::string RouteText(unsigned int seed) { return "길 번호 " + std::to_string(seed); }
std::string ScoreText(int score) { return std::to_string(score) + "점"; }

std::string RabbitRescueText(const SaveData &save)
{
    return std::to_string(SavedRescueTotal(save)) + " / " + std::to_string(PLAY_STAGE_COUNT * BABIES_PER_STAGE);
}

int CharacterImage(Character character, bool oops)
{
    if (character == Character::Rabbit) { return static_cast<int>(oops ? UiImage::RabbitOops : UiImage::Rabbit); }
    return static_cast<int>(oops ? UiImage::MonkeyOops : UiImage::MonkeyGuide);
}

static const glm::vec4 EDGE_LIGHT(0.27f, 0.16f, 0.08f, 1.0f); // 밝은 판의 두께(옆면) 색.
static const glm::vec4 EDGE_DARK(0.15f, 0.09f, 0.05f, 1.0f);  // 짙은 판의 두께 색.
static const glm::vec4 OUTLINE(0.17f, 0.1f, 0.05f, 1.0f);     // 월드 위 글자의 외곽선.

static float uiTime = 0.0f;

// 순서는 enum class AnimalType과 같다.
static const AnimalInfo ANIMAL_INFOS[ANIMAL_TYPE_COUNT]{
    {"가젤", "도약", {0.86f, 0.63f, 0.36f}},
    {"들소", "돌진", {0.45f, 0.28f, 0.16f}},
    {"코끼리", "물 뿌리기", {0.62f, 0.63f, 0.66f}},
    {"하마", "가속", {0.58f, 0.46f, 0.64f}}, // Space 능력은 가속(강을 건너는 것은 타고 있기만 하면 된다).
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
    // 새긴 자국: 같은 색을 0.45배로 짙게, 조금 덜 불투명하게 해서 아래로 depth만큼 내려 먼저 그린다.
    float depth = std::max(1.0f, std::round(size * 0.03f));
    DrawUiLabel(frame, text, x, y + depth, size, {glm::vec3(color) * 0.45f, color.a * 0.8f}, align);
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

// 글자 상자 윗변에서 "눈에 보이는 세로 가운데"까지의 거리를 글자 크기로 나눈 값. 처음 쓸 때 한 번 잰다:
// 한글 몇 글자를 글자 텍스처로 만들어(render/Text) 그 알파를 읽어 와 잉크가 있는 첫 줄과 마지막 줄의 가운데를 찾는다.
// 글꼴의 어센트·디센트와 한글 글자 모양에 따른 위아래 여백 차이가 이 값 하나에 들어 있다(글꼴이 바뀌어도 맞는다).
static float inkCenterRatio = 0.0f;

static float InkCenterRatio()
{
    if (inkCenterRatio > 0.0f) { return inkCenterRatio; }
    inkCenterRatio = 0.66f; // 재지 못하면 쓰던 어림값.
    const int probe = 100;
    const TextTexture &text = GetTextTexture("가나다한글판", probe);
    if (!text.texture || text.width <= 0 || text.height <= 0) { return inkCenterRatio; }
    std::vector<unsigned char> pixels(static_cast<size_t>(text.width) * static_cast<size_t>(text.height) * 4);
    glBindTexture(GL_TEXTURE_2D, text.texture);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    int top = -1, bottom = -1;
    for (int y = 0; y < text.height; ++y)
    {
        for (int x = 0; x < text.width; ++x)
        {
            if (pixels[(static_cast<size_t>(y) * text.width + x) * 4 + 3] < 128) { continue; }
            if (top < 0) { top = y; }
            bottom = y;
            break;
        }
    }
    if (top >= 0) { inkCenterRatio = (static_cast<float>(top + bottom) + 1.0f) * 0.5f / static_cast<float>(probe); }
    return inkCenterRatio;
}

float TextTopForCenter(float cy, float size)
{
    return cy - size * InkCenterRatio();
}

float InkMid(const glm::mat4 &frame, const std::string &text, float x, float cy, float size, const glm::vec4 &color, TextAlign align)
{
    return Ink(frame, text, x, TextTopForCenter(cy, size), size, color, align);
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

float DrawVolumeBars(const glm::mat4 &frame, float x, float cy, float height, int volume, const glm::vec4 &ink)
{
    // 크게(0) = 세 칸, 보통(1) = 두 칸, 작게(2) = 한 칸, 끔(3) = 빈 칸 셋. 오른쪽 칸일수록 높다(계단).
    int lit = VOLUME_STEP_COUNT - 1 - std::clamp(volume, 0, VOLUME_STEP_COUNT - 1);
    float barW = height * 0.24f, gap = height * 0.12f;
    for (int i = 0; i < 3; ++i)
    {
        float barH = height * (0.45f + 0.275f * static_cast<float>(i));
        float bx = x + static_cast<float>(i) * (barW + gap), top = cy + height * 0.5f - barH;
        DrawUiRect(frame, bx, top, barW, barH, ink); // 바깥 테(먹색)
        if (i < lit) { DrawUiRect(frame, bx + barW * 0.2f, top + barW * 0.2f, barW * 0.6f, barH - barW * 0.4f, UI_EMBER); }
        else { DrawUiRect(frame, bx + barW * 0.2f, top + barW * 0.2f, barW * 0.6f, barH - barW * 0.4f, glm::vec4(0.96f, 0.9f, 0.77f, 0.9f)); }
    }
    return 3.0f * barW + 2.0f * gap;
}

// 못 머리 크기: 널빤지는 높이의 0.22배(폭이 좁으면 폭의 0.08배), 큰 판은 짧은 변의 0.06배.
static float NailSize(float width, float height, bool board)
{
    return board ? std::min(width, height) * 0.06f : std::min(height * 0.22f, width * 0.08f);
}

float PlankTextInset(float width, float height, bool board)
{
    // 널빤지 못은 가장자리에서 1.2배, 큰 판 못은 1.1배 안쪽에 박는다(DrawPlank). + 반지름 0.5배 + 틈 0.8배.
    return NailSize(width, height, board) * (board ? 2.4f : 2.5f);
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
    if (!board && UiHash(seed * 23) > 0.45f) // 큰 판은 글자가 여러 줄이라 갈라진 틈이 제목을 가로지르지 않게 뺀다.
    {
        float cx = -hw + width * (0.2f + 0.6f * UiHash(seed * 29));
        glm::mat4 crack = frame * UiPivot(cx, -hh, 18.0f + 20.0f * UiHash(seed * 31));
        DrawUiRect(crack, 0.0f, 0.0f, std::max(1.5f, height * 0.025f), height * (board ? 0.08f : 0.3f), {glm::vec3(grain), 0.55f});
    }
    // 4) 못: 널빤지는 양 끝, 큰 판은 네 귀퉁이.
    float nail = NailSize(width, height, board);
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
    // 키 글자는 작아서 새긴 자국 없이 그린다. 키 그림의 윗면 가운데(높이의 0.46배)에 글자의 세로 가운데를 맞춘다.
    DrawUiLabel(frame, key, x + width * 0.5f, TextTopForCenter(y + height * 0.46f, size), size,
                lit ? UI_INK : glm::vec4(glm::vec3(UI_INK), 0.5f), TextAlign::Center);
    return width;
}

glm::mat4 DrawGuideBubble(Character player, float faceX, float faceY, float face, float bubbleW, float bubbleH, bool oops, float tilt)
{
    float tail = face * 0.32f;
    float paperX = faceX + face * 0.42f + tail + bubbleW * 0.5f;
    glm::mat4 bubble = UiPivot(paperX, faceY, tilt);
    DrawPaper(bubble, bubbleW, bubbleH);
    // 꼬리는 종이 왼쪽 끝에서 안내하는 얼굴을 가리킨다.
    DrawUiRect(bubble, -bubbleW * 0.5f - tail + 1.0f, -tail * 0.45f, tail, tail * 0.9f, glm::vec4(1.0f), UiTexture(UiImage::SpeechTail));
    Character guide = player == Character::Rabbit ? Character::Monkey : Character::Rabbit;
    DrawIcon(glm::mat4(1.0f), CharacterImage(guide, oops), faceX, faceY, face, glm::vec4(1.0f),
             oops ? -6.0f : 4.0f * std::sin(UiTime() * 2.0f));
    return bubble;
}

float DrawMouseIcon(const glm::mat4 &frame, float x, float y, float height)
{
    DrawUiRect(frame, x - height * 0.18f, y, height, height, glm::vec4(1.0f), UiTexture(UiImage::Mouse));
    return height * 0.64f; // 그림 칸 안에서 마우스가 차지하는 폭.
}

void DrawWarmShade(float w, float h, bool left, bool topBottom, float strength)
{
    // 부드러운 띠 그림(알파 = (1 − t)², 256단계)을 늘여 그린다. 얇은 사각형을 쌓던 때와 달리 계단 줄이 생기지 않는다.
    glm::mat4 screen(1.0f);
    glm::vec4 tint(1.0f, 1.0f, 1.0f, std::clamp(strength * 0.5f, 0.0f, 1.0f));
    if (left) { DrawUiRect(screen, 0.0f, 0.0f, w * 0.6f, h, tint, UiTexture(UiImage::ShadeH)); }
    if (topBottom)
    {
        DrawUiRect(screen, 0.0f, 0.0f, w, h * 0.22f, tint, UiTexture(UiImage::ShadeV));
        DrawUiRect(screen, 0.0f, h, w, -h * 0.22f, tint, UiTexture(UiImage::ShadeV)); // 높이를 음수로 주면 위아래가 뒤집혀 아래가 진하다.
    }
}

// 동물 4종의 옆모습 그림(텍스처). 순서는 enum class AnimalType과 같다.
static const UiImage ANIMAL_IMAGES[ANIMAL_TYPE_COUNT]{UiImage::AnimalGazelle, UiImage::AnimalBison, UiImage::AnimalElephant,
                                                      UiImage::AnimalHippo};

void DrawAnimalIcon(const glm::mat4 &frame, AnimalType type, float x, float y, float s, float alpha)
{
    UiImage image = ANIMAL_IMAGES[std::clamp(static_cast<int>(type), 0, ANIMAL_TYPE_COUNT - 1)];
    DrawUiRect(frame, x, y, s, s, {1.0f, 1.0f, 1.0f, alpha}, UiTexture(image));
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
