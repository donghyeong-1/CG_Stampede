#include "ui/Hud.h"
#include "logic/Picking.h"
#include "logic/Simulation.h"
#include "logic/Stage.h"
#include "logic/Tutorial.h"
#include "render/Texture.h"
#include <cstdio>

static constexpr float WARN_DISTANCE = 8.0f; // 맞는 동물이 아닌데 다음 장애물이 이만큼 가까우면 꼬리표가 떨린다(m).

// 장애물을 이미 지났는가(바위는 부서졌는가). 진행 길 위 그림을 옅게 한다.
static bool ObstaclePassed(const GameState &state, const Obstacle &obstacle)
{
    if (obstacle.consumed) { return true; }
    return state.player.position.z > obstacle.position.z + obstacle.halfSize.z;
}

// 긴 글자를 최대 폭에 맞춰 줄인 크기.
static float FitSize(const std::string &text, float size, float maxWidth)
{
    float width = TextWidth(text, size);
    return width > maxWidth && width > 0.0f ? size * maxWidth / width : size;
}

// 왼쪽 위: 하트(체력), 나무 틀 초상(탄 동물), 능력 게이지와 Space 키 그림. 문장은 쓰지 않는다.
static void DrawStatus(const GameState &state, float u)
{
    const PlayerState &player = state.player;
    glm::mat4 screen(1.0f);
    float x0 = u * 0.03f, y0 = u * 0.03f, heart = u * 0.052f;
    for (int i = 0; i < StartHp(state); ++i)
    {
        UiImage image = i < player.hp ? UiImage::Heart : UiImage::HeartEmpty;
        DrawIcon(screen, static_cast<int>(image), x0 + heart * 0.5f + static_cast<float>(i) * heart * 1.05f, y0 + heart * 0.5f, heart,
                 glm::vec4(1.0f), PlankTilt(i + 1, 8.0f));
    }

    // 초상: 작은 나무 틀 안에 탄 동물(점프 중이면 원숭이).
    const Animal *mount = FindAnimal(state, player.mountedAnimalId);
    float frameSize = u * 0.11f, fx = x0 + frameSize * 0.5f, fy = y0 + heart + u * 0.015f + frameSize * 0.5f;
    glm::mat4 portrait = UiPivot(fx, fy, -3.0f);
    DrawPlank(portrait, frameSize, frameSize, WoodTone::Light, 3, true, 1);
    float icon = frameSize * 0.72f;
    if (mount) { DrawAnimalIcon(portrait, mount->type, -icon * 0.5f, -icon * 0.42f, icon); }
    else { DrawIcon(portrait, CharacterImage(state.character), 0.0f, 0.0f, icon); }

    // 능력: 초상 오른쪽에 짙은 선반 하나를 대고, 그 위에 게이지(재사용 비율)와 Space 키를 나란히 놓아 한 덩어리로 보이게 한다.
    float ready = 1.0f - std::clamp(player.abilityCooldownLeft / ABILITY_COOLDOWN, 0.0f, 1.0f);
    float keyH = u * 0.056f, keyW = std::max(keyH, TextWidth("Space", keyH * 0.44f) + keyH * 0.55f);
    float gx = x0 + frameSize + u * 0.026f, gw = u * 0.13f, gh = u * 0.03f, pad = u * 0.014f;
    float shelfW = gw + keyW + pad * 3.0f, shelfH = keyH + pad * 1.2f;
    DrawPlank(UiPivot(gx - pad + shelfW * 0.5f, fy, 1.0f), shelfW, shelfH, WoodTone::Dark, 4, false, 0);
    float gy = fy - gh * 0.5f;
    DrawRect(gx, gy, gw, gh, {0.12f, 0.07f, 0.04f, 0.9f}); // 게이지 홈.
    glm::vec4 fill = ready >= 1.0f ? UI_LEAF : UI_EMBER;
    if (player.abilityActive) { fill = glm::vec4(0.98f, 0.78f, 0.36f, 1.0f); }
    DrawRect(gx + gh * 0.15f, gy + gh * 0.18f, (gw - gh * 0.3f) * ready, gh * 0.64f, fill);
    // Space 키: 능력을 쓸 수 있을 때만 밝다.
    bool lit = mount && ready >= 1.0f && !player.abilityActive;
    DrawKey(screen, "Space", gx + gw + pad, fy - keyH * 0.5f, keyH, lit);
}

// 위쪽 가운데: 출구까지 밧줄 길. 장애물 그림을 줄 위에 달고, 원숭이가 진행만큼 줄을 타고 간다.
static void DrawProgressRope(const GameState &state, float w, float u)
{
    glm::mat4 screen(1.0f);
    float trackW = std::min(u * 0.55f, w - u * 0.84f), trackX = w * 0.5f - trackW * 0.5f, y = u * 0.05f;
    const TrackLeg &leg = state.legs[state.legIndex];
    float length = std::max(1.0f, leg.zEnd - leg.zStart);
    float progress = std::clamp((state.player.position.z - leg.zStart) / length, 0.0f, 1.0f);
    // 밧줄 뒤에 짙은 널빤지 띠를 받쳐 밝은 불길·하늘 앞에서도 길이 보이게 한다.
    DrawPlank(UiPivot(trackX + trackW * 0.5f, y, 0.0f), trackW + u * 0.07f, u * 0.046f, WoodTone::Dark, 9, false, 2);
    DrawRope(trackX, y, trackX + trackW, y, u * 0.016f);
    for (const Obstacle &obstacle : state.obstacles)
    {
        if (obstacle.position.z < leg.zStart || obstacle.position.z >= leg.zEnd) { continue; }
        float t = (obstacle.position.z - leg.zStart) / length;
        glm::vec4 tint = ObstaclePassed(state, obstacle) ? glm::vec4(1.0f, 1.0f, 1.0f, 0.35f) : glm::vec4(1.0f);
        DrawIcon(screen, ObstacleImage(obstacle.type), trackX + trackW * t, y, u * 0.042f, tint);
    }
    if (state.legIndex + 1 == state.legCount)
    {
        DrawIcon(screen, static_cast<int>(UiImage::Flag), trackX + trackW + u * 0.022f, y - u * 0.012f, u * 0.045f);
    }
    int runner = state.character == Character::Rabbit ? CharacterImage(state.character) : static_cast<int>(UiImage::Monkey);
    DrawIcon(screen, runner, trackX + trackW * progress, y + u * 0.004f, u * 0.046f, glm::vec4(1.0f),
             std::sin(UiTime() * 9.0f) * 6.0f);
}

static void DrawRecordHud(const GameState &state, float w, float u)
{
    float width = std::min(u * 0.53f, w - u * 0.86f);
    glm::mat4 board = UiPivot(w * 0.5f, u * 0.075f, -1.8f);
    DrawPlank(board, width, u * 0.105f, WoodTone::Dark, 13, false, 2);
    std::string distance = DistanceText(RecordDistance(state));
    float big = FitSize(distance, u * 0.068f, width * 0.47f);
    Ink(board, distance, -width * 0.40f, -big * 0.66f, big, UI_EMBER_LIGHT);
    float right = width * 0.40f;
    std::string lap = LapText(RecordLap(state));
    float best = state.save.recordDistance[static_cast<int>(state.character)];
    float lapSize = FitSize(lap, u * 0.032f, width * 0.32f);
    Ink(board, lap, right, best > 0.0f ? -u * 0.040f : -lapSize * 0.66f, lapSize, UI_CREAM, TextAlign::Right);
    if (best > 0.0f)
    {
        std::string previous = BestDistanceText(best);
        float bestSize = FitSize(previous, u * 0.024f, width * 0.33f);
        Ink(board, previous, right, u * 0.005f, bestSize, UI_CREAM, TextAlign::Right);
    }
}

// 맞는 동물을 타고 있을 때 지금이 능력을 쓸 때인가(HUD 안내용 어림 거리. 규칙 판정과는 별개).
//  균열: 탄 동물 중심이 균열 앞 2.5m 안. 바위: 탄 동물 앞끝이 바위 앞 2.5m 안.
//  불길 장벽: 코끼리 앞끝에서 불길 앞까지 SPRAY_RANGE 안(규칙의 물 뿌리기 판정과 같은 거리). 강은 Space가 필요 없다.
static bool AbilityMoment(const Animal &mount, const Obstacle &next)
{
    float front = next.position.z - next.halfSize.z;
    float nose = mount.position.z + mount.halfSize.z;
    switch (next.type)
    {
    case ObstacleType::Crack: return front - mount.position.z <= 2.5f;
    case ObstacleType::Rock: return front - nose <= 2.5f;
    case ObstacleType::FireWall: return front - nose <= SPRAY_RANGE;
    case ObstacleType::River: return false;
    }
    return false;
}

// 오른쪽 위 나무 꼬리표: 장애물 그림 → 맞는 동물 그림, 남은 거리 숫자. 맞는 동물을 타고 있으면 동물 그림 옆에 초록 확인 표시.
// 아니고 가까우면 거리 숫자가 그을린 빨강이 되고 꼬리표가 떨린다(색 + 움직임 두 가지로 알린다).
static void DrawNextTag(const GameState &state, float w, float u)
{
    float tagW = u * 0.37f, tagH = u * 0.12f;
    float cx = w - u * 0.03f - tagW * 0.5f, cy = u * 0.03f + tagH * 0.5f;
    const Obstacle *next = NextObstacle(state);
    const Animal *mount = FindAnimal(state, state.player.mountedAnimalId);
    char text[32];
    if (!next)
    {
        glm::mat4 tag = UiPivot(cx, cy, 2.0f);
        DrawPlank(tag, tagW, tagH, WoodTone::Light, 8);
        DrawIcon(tag, static_cast<int>(UiImage::Flag), -tagW * 0.3f, 0.0f, tagH * 0.75f);
        std::snprintf(text, sizeof(text), "%dm", static_cast<int>(std::lround(std::max(0.0f, state.stageLength - state.player.position.z))));
        Ink(tag, text, tagW * 0.38f, -u * 0.032f, u * 0.048f, UI_INK, TextAlign::Right);
        return;
    }
    AnimalType counter = CounterAnimal(next->type);
    bool matched = mount && mount->type == counter;
    float distance = std::max(0.0f, next->position.z - next->halfSize.z - state.player.position.z);
    bool warn = !matched && !next->consumed && distance < WARN_DISTANCE;
    float shake = warn ? std::sin(UiTime() * 22.0f) * 2.5f : 0.0f;
    glm::mat4 tag = UiPivot(cx, cy, 2.0f + shake);
    DrawPlank(tag, tagW, tagH, WoodTone::Light, 8);
    float icon = tagH * 0.86f;
    glm::vec4 fade = next->consumed ? glm::vec4(1.0f, 1.0f, 1.0f, 0.4f) : glm::vec4(1.0f);
    DrawIcon(tag, ObstacleImage(next->type), -tagW * 0.33f, 0.0f, icon, fade);
    DrawIcon(tag, static_cast<int>(UiImage::Arrow), -tagW * 0.165f, 0.0f, icon * 0.42f, {1.0f, 1.0f, 1.0f, 0.85f});
    DrawAnimalIcon(tag, counter, -tagW * 0.11f, -icon * 0.5f, icon);
    if (matched) { DrawIcon(tag, static_cast<int>(UiImage::Check), -tagW * 0.11f + icon * 0.9f, icon * 0.26f, icon * 0.5f); } // 맞는 동물을 타고 있음.
    std::snprintf(text, sizeof(text), "%dm", static_cast<int>(std::lround(distance)));
    Ink(tag, text, tagW * 0.42f, -u * 0.032f, u * 0.048f, warn ? UI_SCORCH_INK : UI_INK, TextAlign::Right);

    // 능력 쓸 때: 꼬리표 아래에 짧게 "지금" + Space 키 그림. 재사용 대기 중이면 모래시계 그림만.
    if (matched && !next->consumed && AbilityMoment(*mount, *next))
    {
        glm::mat4 below = UiPivot(cx - tagW * 0.08f, cy + tagH * 0.95f, -6.0f, 1.0f + 0.08f * std::sin(UiTime() * 10.0f));
        if (state.player.abilityCooldownLeft > 0.0f && !state.player.abilityActive)
        {
            DrawIcon(below, static_cast<int>(UiImage::Hourglass), 0.0f, u * 0.01f, u * 0.05f, glm::vec4(1.0f), shake);
        }
        else if (!state.player.abilityActive)
        {
            // "지금" + Space 키 그림(키 이름을 문장에 쓰지 않고 키 그림으로 붙인다).
            float size = u * 0.05f, keyH = u * 0.05f;
            float textW = TextWidth("지금", size);
            OutlinedLabel(below, "지금", -u * 0.06f, -size * 0.66f, size, UI_EMBER, TextAlign::Center);
            DrawKey(below, "Space", -u * 0.06f + textW * 0.5f + u * 0.012f, -keyH * 0.5f, keyH);
        }
    }
}

// 규칙이 넣는 짧은 알림(state.notice): 작은 천 띠 위에 먹색 글자. 마지막 0.4초 동안 흐려진다.
static void DrawNotice(const GameState &state, float w, float h, float u)
{
    if (state.noticeLeft <= 0.0f || state.notice.empty()) { return; }
    float alpha = std::clamp(state.noticeLeft / 0.4f, 0.0f, 1.0f);
    float size = u * 0.048f, width = TextWidth(state.notice, size) + u * 0.08f, height = u * 0.08f;
    glm::mat4 strip = UiPivot(w * 0.5f, h * 0.2f, -1.5f);
    DrawUiRect(strip, -width * 0.5f, -height * 0.5f, width, height, {1.0f, 1.0f, 1.0f, alpha}, UiTexture(UiImage::Paper));
    Ink(strip, state.notice, 0.0f, -size * 0.66f, size, {glm::vec3(UI_INK), alpha}, TextAlign::Center);
}

// 피해를 받은 순간: 화면 가장자리만 그을린 빨강으로 번졌다가 복귀할 때까지 옅어진다(가운데 길은 가리지 않는다).
static void DrawHurtEdges(const GameState &state, float w, float h, float u)
{
    if (state.player.respawnTimer <= 0.0f) { return; }
    float strength = std::clamp(state.player.respawnTimer / RESPAWN_DELAY, 0.0f, 1.0f);
    const int steps = 8;
    float band = u * 0.12f;
    for (int i = 0; i < steps; ++i)
    {
        float t = static_cast<float>(i) / steps;
        glm::vec4 color(glm::vec3(UI_SCORCH), 0.5f * strength * (1.0f - t));
        float o = band * t, s = band / steps + 1.0f;
        DrawRect(0.0f, o, w, s, color);
        DrawRect(0.0f, h - o - s, w, s, color);
        DrawRect(o, 0.0f, s, h, color);
        DrawRect(w - o - s, 0.0f, s, h, color);
    }
}

// 조준 원: 마우스 커서 둘레에 클릭이 잡히는 범위(AimRadiusPixels)만 한 고리. 고리 그림의 가운데 선은 그림 폭의 0.44배 반지름이다.
//  사거리 안의 대상이 잡혔으면(hoveredAnimalId) 굵은 크림색 고리가 또렷하고 살짝 숨 쉬듯 커졌다 작아진다.
//  사거리 밖의 동물을 가리키면 굵은 고리를 흐리게, 아무것도 없으면 가는 고리를 흐리게.
//  점프 중·피해 연출 중·묘기 중·안내 종이가 떠 있을 때는 그리지 않는다(그때는 클릭이 먹지 않는다).
static void DrawAimRing(const GameState &state)
{
    const PlayerState &player = state.player;
    if (player.isJumping || player.respawnTimer > 0.0f || player.trick != Trick::None || state.tutorial.panelOpen) { return; }
    float size = AimRadiusPixels(state) / 0.44f;
    glm::mat4 screen(1.0f);
    if (state.hoveredAnimalId >= 0)
    {
        float pulse = 1.0f + 0.04f * std::sin(UiTime() * 7.0f);
        DrawIcon(screen, static_cast<int>(UiImage::AimRing), state.mouseX, state.mouseY, size * pulse, UI_CREAM);
        return;
    }
    bool farAnimal = PickAnimalAt(state, state.mouseX, state.mouseY, false) >= 0;
    UiImage ring = farAnimal ? UiImage::AimRing : UiImage::AimRingThin;
    DrawIcon(screen, static_cast<int>(ring), state.mouseX, state.mouseY, size, {glm::vec3(UI_CREAM), farAnimal ? 0.42f : 0.32f});
}

void DrawPlayingHud(const GameState &state)
{
    float w = static_cast<float>(state.framebufferWidth), h = static_cast<float>(state.framebufferHeight);
    float u = UiUnit(state.framebufferWidth, state.framebufferHeight);
    DrawHurtEdges(state, w, h, u);
    DrawStatus(state, u);
    if (state.playMode == PlayMode::Record) { DrawRecordHud(state, w, u); }
    else { DrawProgressRope(state, w, u); }
    DrawNextTag(state, w, u);
    DrawNotice(state, w, h, u);

    DrawAimRing(state);
}

// ── 튜토리얼·첫 만남 안내 ──
// 규칙 쪽 문단(PanelText)을 문장 끝(". ", "! ")에서 잘라 최대 3줄로 나눈다. 남는 문장은 마지막 줄에 이어 붙인다.
struct PanelLines
{
    std::string lines[3];
    int count = 0;
};

static PanelLines SplitSentences(const std::string &text)
{
    PanelLines result;
    size_t start = 0;
    while (start < text.size() && result.count < 3)
    {
        size_t end = std::string::npos;
        if (result.count < 2)
        {
            size_t dot = text.find(". ", start), bang = text.find("! ", start);
            end = std::min(dot, bang);
        }
        if (end == std::string::npos)
        {
            result.lines[result.count++] = text.substr(start);
            break;
        }
        result.lines[result.count++] = text.substr(start, end - start + 1);
        start = end + 2;
    }
    return result;
}

void DrawTutorialPanel(const GameState &state)
{
    if (!state.tutorial.panelOpen) { return; }
    float w = static_cast<float>(state.framebufferWidth), h = static_cast<float>(state.framebufferHeight);
    float u = UiUnit(state.framebufferWidth, state.framebufferHeight);
    PanelLines content = SplitSentences(PanelText(state));
    bool showKeys = state.tutorial.hint < 0 && state.tutorial.step == TutorialStep::Steer; // 첫 만남 안내에는 키 그림이 없다.

    DrawWarmShade(w, h, false, true, 0.9f);
    // 토끼가 원숭이에게 말해 준다: 왼쪽에 토끼 얼굴, 오른쪽에 못 박은 종이 말풍선(가운데 길과 탄 동물은 가리지 않게 위로).
    float pw = u * 0.62f, ph = u * (showKeys ? 0.36f : 0.29f), face = u * 0.15f;
    float paperX = std::min(w * 0.58f, w - pw * 0.5f - u * 0.03f), cy = h * 0.36f;
    float faceX = paperX - pw * 0.5f - face * 0.32f - face * 0.42f;
    glm::mat4 paper = DrawGuideBubble(state.character, faceX, cy, face, pw, ph, false, 1.5f);
    float left = -pw * 0.42f, maxW = pw * 0.84f, y = -ph * 0.5f + u * 0.045f;
    float titleWidth = Ink(paper, PanelTitle(state), left, y, u * 0.034f, UI_SCORCH_INK);
    if (state.tutorial.active && state.tutorial.hint < 0)
    {
        // 훈련 단계: 지난 단계와 지금 단계는 채운 점, 남은 단계는 빈 고리(종이 모서리의 못과 헷갈리지 않게).
        int step = static_cast<int>(state.tutorial.step); // Steer = 1 … Done = 6
        for (int i = 0; i < 6; ++i)
        {
            UiImage mark = i < step ? UiImage::Dot : UiImage::Ring;
            DrawIcon(paper, static_cast<int>(mark), left + titleWidth + u * 0.03f + static_cast<float>(i) * u * 0.026f, y + u * 0.024f, u * 0.024f);
        }
    }
    y += u * 0.055f;
    for (int i = 0; i < content.count; ++i)
    {
        float size = FitSize(content.lines[i], u * (i == 0 ? 0.046f : 0.03f), maxW);
        Ink(paper, content.lines[i], left, y, size, i == 0 ? UI_INK : glm::vec4(glm::vec3(UI_INK), 0.8f));
        y += i == 0 ? u * 0.07f : u * 0.045f;
    }
    if (showKeys)
    {
        float key = u * 0.07f;
        float kx = DrawKey(paper, "A", left, y + u * 0.005f, key);
        DrawKey(paper, "D", left + kx + u * 0.02f, y + u * 0.005f, key);
    }
    // 오른쪽 아래: 계속하려면 Enter 키 또는 마우스 왼쪽 버튼.
    float key = u * 0.045f, keyY = ph * 0.5f - key - u * 0.03f;
    float kx = pw * 0.42f - u * 0.12f;
    float kw = DrawKey(paper, "Enter", kx, keyY, key);
    DrawMouseIcon(paper, kx + kw + u * 0.015f, keyY, key);
}
