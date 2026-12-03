#include "ui/Hud.h"
#include "core/Game.h"

static constexpr float GUIDE_TIME = 6.0f; // 플레이 시작 후 조작 안내를 보여 주는 시간(초).
static constexpr float GUIDE_FADE = 1.5f; // 그중 마지막 이만큼 동안 옅어진다.

// 장애물을 이미 지났는가(바위는 부서졌는가). 진행 막대 표시 색을 회색으로 바꾼다.
static bool ObstaclePassed(const GameState &state, const Obstacle &obstacle)
{
    if (obstacle.consumed) { return true; }
    return state.player.position.z > obstacle.position.z + obstacle.halfSize.z;
}

// 왼쪽 위: 체력 칸, 탑승 동물 아이콘과 이름, 능력 게이지.
static void DrawStatusPanel(const GameState &state, float u)
{
    const PlayerState &player = state.player;
    float x0 = u * 0.03f, y0 = u * 0.03f, text = u * 0.03f, cell = u * 0.045f, gap = u * 0.01f;

    float labelWidth = Label("체력", x0, y0 + (cell - text * 1.3f) * 0.5f, text, UI_WHITE) + gap;
    for (int i = 0; i < START_HP; ++i)
    {
        glm::vec4 color = i < player.hp ? glm::vec4(0.9f, 0.15f, 0.2f, 0.95f) : glm::vec4(0.3f, 0.3f, 0.3f, 0.6f);
        DrawRect(x0 + labelWidth + static_cast<float>(i) * (cell + gap), y0, cell, cell, color);
    }

    // 탑승 동물: 아이콘 + 이름·능력. 점프 중이면 빈 칸.
    const Animal *mount = FindAnimal(state, player.mountedAnimalId);
    float icon = u * 0.08f, y = y0 + cell + gap * 1.5f, textX = x0 + icon + gap;
    if (mount)
    {
        const AnimalInfo &info = GetAnimalInfo(mount->type);
        DrawAnimalIcon(mount->type, x0, y, icon);
        float nameW = Label(info.name, textX, y, text * 1.15f, UI_WHITE);
        Label(std::string("능력: ") + info.ability, textX + nameW + gap, y + text * 0.2f, text * 0.9f, {0.9f, 0.9f, 0.9f, 1.0f});
    }
    else
    {
        DrawRect(x0, y, icon, icon, {0.05f, 0.05f, 0.05f, 0.4f});
        Label("?", x0 + icon * 0.5f, y + (icon - text * 1.6f) * 0.5f, text * 1.2f, UI_GRAY, TextAlign::Center);
        Label("점프 중", textX, y, text * 1.15f, UI_YELLOW);
    }

    // 능력 게이지: 재사용 대기시간 비율로 채운다. 다 차면 초록.
    float ready = 1.0f - std::clamp(player.abilityCooldownLeft / ABILITY_COOLDOWN, 0.0f, 1.0f);
    float barX = textX, barY = y + icon * 0.7f, barW = u * 0.24f, barH = u * 0.016f;
    DrawRect(barX, barY, barW, barH, {0.1f, 0.1f, 0.1f, 0.6f});
    DrawRect(barX, barY, barW * ready, barH,
             ready >= 1.0f ? glm::vec4(0.2f, 0.85f, 0.3f, 0.95f) : glm::vec4(0.9f, 0.7f, 0.1f, 0.95f));
    float statusY = y + icon + gap * 0.6f;
    if (player.abilityActive) { Label("능력 사용 중!", x0, statusY, text, UI_YELLOW); }
    else if (ready >= 1.0f) { Label("능력 준비 완료 [Space]", x0, statusY, text, UI_GREEN); }
    else { Label("재사용 대기 " + OneDecimal(player.abilityCooldownLeft) + "초", x0, statusY, text, {1.0f, 0.8f, 0.3f, 1.0f}); }
}

// 위쪽 가운데: 출구까지 진행 막대. 장애물은 종류별 색, 지난 장애물은 회색, 플레이어는 흰 표시.
static void DrawProgressTrack(const GameState &state, float w, float u)
{
    float trackW = std::min(u * 0.6f, w - u * 0.74f), trackH = u * 0.012f;
    float trackX = w * 0.5f - trackW * 0.5f, trackY = u * 0.04f;
    float progress = std::clamp(state.player.position.z / std::max(state.stageLength, 1.0f), 0.0f, 1.0f);
    DrawRect(trackX, trackY, trackW, trackH, {0.1f, 0.1f, 0.1f, 0.6f});
    DrawRect(trackX, trackY, trackW * progress, trackH, {0.3f, 0.9f, 0.4f, 0.9f});
    for (const Obstacle &obstacle : state.obstacles)
    {
        glm::vec3 kind = GetObstacleInfo(obstacle.type).color;
        glm::vec4 color = ObstaclePassed(state, obstacle) ? glm::vec4(0.5f, 0.5f, 0.5f, 0.8f) : glm::vec4(kind, 1.0f);
        float markX = trackX + trackW * std::clamp(obstacle.position.z / state.stageLength, 0.0f, 1.0f);
        DrawRect(markX - u * 0.005f, trackY - u * 0.009f, u * 0.01f, trackH + u * 0.018f, color);
    }
    float playerX = trackX + trackW * progress;
    DrawRect(playerX - u * 0.004f, trackY + trackH + u * 0.004f, u * 0.008f, u * 0.014f, UI_WHITE); // 지금 위치.
    Label("출구", trackX + trackW + u * 0.012f, trackY - u * 0.012f, u * 0.026f, UI_GREEN);
}

// 오른쪽 위: 다음 장애물 종류와 남은 거리, 맞는 동물 아이콘과 안내. 맞는 동물을 타고 있으면 초록, 아니면 노랑.
static void DrawNextObstaclePanel(const GameState &state, float w, float u)
{
    float panelW = u * 0.44f, panelH = u * 0.135f, x0 = u * 0.03f;
    UiRect panel{w - x0 - panelW, u * 0.085f, panelW, panelH};
    float pad = u * 0.012f, text = u * 0.03f;
    DrawRect(panel.x, panel.y, panel.w, panel.h, {0.05f, 0.04f, 0.03f, 0.5f});

    const Obstacle *next = NextObstacle(state);
    const Animal *mount = FindAnimal(state, state.player.mountedAnimalId);
    if (!next)
    {
        float left = std::max(0.0f, state.stageLength - state.player.position.z);
        Label("출구까지 달려라!", panel.x + pad, panel.y + pad, text * 1.1f, UI_GREEN);
        Label("남은 거리 " + std::to_string(static_cast<int>(std::lround(left))) + "m", panel.x + pad,
              panel.y + pad + text * 1.7f, text, UI_WHITE);
        return;
    }
    const ObstacleInfo &obstacle = GetObstacleInfo(next->type);
    AnimalType counter = CounterAnimal(next->type);
    bool matched = mount && mount->type == counter;
    float distance = std::max(0.0f, next->position.z - next->halfSize.z - state.player.position.z);

    // 1줄: 종류 칩 + "다음: 바위" + 오른쪽에 남은 거리.
    float chip = text * 0.9f;
    DrawRect(panel.x + pad, panel.y + pad + text * 0.15f, chip, chip, {obstacle.color, 1.0f});
    Label(std::string("다음: ") + obstacle.name, panel.x + pad + chip + pad * 0.7f, panel.y + pad, text, UI_WHITE);
    glm::vec4 distanceColor = distance < 8.0f && !matched ? UI_RED : UI_WHITE;
    Label(std::to_string(static_cast<int>(std::lround(distance))) + "m", panel.x + panel.w - pad, panel.y + pad, text * 1.15f,
          distanceColor, TextAlign::Right);

    // 2줄: 맞는 동물 아이콘 + 안내.
    float icon = u * 0.06f, rowY = panel.y + panel.h - pad - icon;
    DrawAnimalIcon(counter, panel.x + pad, rowY, icon);
    if (matched) { DrawFrame({panel.x + pad, rowY, icon, icon}, std::max(2.0f, u * 0.004f), UI_GREEN); }
    std::string advice = matched ? obstacle.matchedHint : std::string(GetAnimalInfo(counter).name) + "로 갈아타자";
    Label(advice, panel.x + pad * 2.0f + icon, rowY + (icon - text * 1.3f) * 0.5f, text, matched ? UI_GREEN : UI_YELLOW);
}

void DrawPlayingHud(const GameState &state)
{
    const PlayerState &player = state.player;
    float w = static_cast<float>(state.framebufferWidth), h = static_cast<float>(state.framebufferHeight);
    float u = UiUnit(state.framebufferWidth, state.framebufferHeight);

    // 피해를 받은 순간 화면 전체가 붉게 번쩍였다가 복귀할 때까지 옅어진다.
    if (player.respawnTimer > 0.0f)
    {
        float strength = std::clamp(player.respawnTimer / RESPAWN_DELAY, 0.0f, 1.0f);
        DrawRect(0, 0, w, h, {0.9f, 0.05f, 0.05f, 0.45f * strength});
    }

    DrawStatusPanel(state, u);
    DrawProgressTrack(state, w, u);
    DrawNextObstaclePanel(state, w, u);

    // 가운데: 규칙 쪽이 넣는 짧은 알림(state.notice). 마지막 0.4초 동안 흐려진다.
    if (state.noticeLeft > 0.0f && !state.notice.empty())
    {
        float alpha = std::clamp(state.noticeLeft / 0.4f, 0.0f, 1.0f);
        Label(state.notice, w * 0.5f, h * 0.2f, u * 0.055f, {1.0f, 0.95f, 0.6f, alpha}, TextAlign::Center);
    }

    // 아래: 조작 안내. 플레이 시작 후 GUIDE_TIME초만 보이고 옅어진다(튜토리얼에서는 계속).
    float guideAlpha = state.tutorial.active ? 1.0f : std::clamp((GUIDE_TIME - state.time) / GUIDE_FADE, 0.0f, 1.0f);
    if (guideAlpha > 0.0f)
    {
        Label("좌클릭: 점프   A/D: 조향(통나무 피하기)   Space: 능력   P/Esc: 일시정지   M: 미니맵", u * 0.03f, h - u * 0.065f,
              u * 0.026f, {1.0f, 1.0f, 1.0f, 0.85f * guideAlpha});
    }

    // 조준 표시: 마우스 위치의 반투명 십자. 조준한 동물이 있으면 노란색.
    float m = u * 0.035f, t = std::max(2.0f, u * 0.005f), text = u * 0.03f;
    glm::vec4 aim = state.hoveredAnimalId >= 0 ? glm::vec4(1.0f, 0.9f, 0.2f, 0.8f) : glm::vec4(1.0f, 1.0f, 1.0f, 0.4f);
    DrawRect(state.mouseX - m * 0.5f, state.mouseY - t * 0.5f, m, t, aim);
    DrawRect(state.mouseX - t * 0.5f, state.mouseY - m * 0.5f, t, m, aim);
    if (state.hoveredAnimalId >= 0 && !player.isJumping)
    {
        const Animal *target = FindAnimal(state, state.hoveredAnimalId);
        std::string hint = target ? std::string("클릭: ") + GetAnimalInfo(target->type).name + "로 점프" : "클릭: 점프";
        Label(hint, state.mouseX + m * 0.6f, state.mouseY - text * 1.5f, text * 0.9f, UI_YELLOW);
    }
}

// ── 튜토리얼 안내 패널 ──
struct PanelText
{
    const char *title;
    const char *lines[3];
};

// [임시] 단계별 안내 문구(plan_final.md 6장 표). 병합 때 규칙 쪽(logic/Tutorial)이 주는 문구로 교체한다.
static PanelText TutorialPanelText(TutorialStep step)
{
    switch (step)
    {
    case TutorialStep::Steer: return {"훈련 1/5 · 조향", {"A / D로 좌우로 움직인다", "왼쪽·오른쪽으로 각각 1m 이상 움직여 보자", nullptr}};
    case TutorialStep::Dodge: return {"훈련 2/5 · 피하기", {"불붙은 통나무는 피한다", "A / D로 통나무가 없는 쪽으로 비켜 가자", nullptr}};
    case TutorialStep::Mount:
        return {"훈련 3/5 · 갈아타기", {"마우스로 가젤을 가리키고 클릭", "발밑 원(점프 사거리) 안의 동물에게만 뛸 수 있다", nullptr}};
    case TutorialStep::Leap: return {"훈련 4/5 · 도약", {"균열 앞에서 Space", "가젤이 뛰어올라 균열을 건넌다", nullptr}};
    case TutorialStep::Charge:
        return {"훈련 5/5 · 돌진", {"들소로 갈아타고 바위에 닿기 직전 Space", "돌진하는 들소는 바위를 부순다", nullptr}};
    case TutorialStep::Done:
        return {"훈련 완료", {"준비 끝!", "장애물에 맞는 동물을 미리 골라 타자", "출구까지 달려가면 훈련이 끝난다"}};
    default: return {"안내", {"Enter를 누르면 계속한다", nullptr, nullptr}};
    }
}

// 키보드 키 그림: 사각형 + 글자. lit이면 밝게.
static void DrawKeyCap(const char *key, float x, float y, float s, bool lit)
{
    DrawRect(x, y + s * 0.08f, s, s, {0.1f, 0.1f, 0.1f, 0.9f}); // 그림자(키 옆면).
    DrawRect(x, y, s, s, lit ? glm::vec4(0.95f, 0.9f, 0.6f, 1.0f) : glm::vec4(0.85f, 0.85f, 0.85f, 1.0f));
    DrawFrame({x, y, s, s}, std::max(1.0f, s * 0.05f), {0.3f, 0.3f, 0.3f, 1.0f});
    DrawLabel(key, x + s * 0.5f, y + (s - s * 0.55f * 1.3f) * 0.5f, s * 0.55f, {0.1f, 0.1f, 0.1f, 1.0f}, TextAlign::Center);
}

void DrawTutorialPanel(const GameState &state)
{
    if (!state.tutorial.panelOpen) { return; }
    float w = static_cast<float>(state.framebufferWidth), h = static_cast<float>(state.framebufferHeight);
    float u = UiUnit(state.framebufferWidth, state.framebufferHeight);
    float cx = w * 0.5f;
    PanelText content = TutorialPanelText(state.tutorial.step);
    bool showKeys = state.tutorial.step == TutorialStep::Steer;

    DrawRect(0, 0, w, h, {0.0f, 0.0f, 0.0f, 0.35f});
    float panelW = u * 0.8f, panelH = u * (showKeys ? 0.46f : 0.36f);
    UiRect panel{cx - panelW * 0.5f, h * 0.5f - panelH * 0.55f, panelW, panelH};
    DrawRect(panel.x, panel.y, panel.w, panel.h, {0.09f, 0.08f, 0.06f, 0.93f});
    DrawRect(panel.x, panel.y, panel.w, u * 0.012f, {0.45f, 0.85f, 0.45f, 1.0f});
    DrawFrame(panel, std::max(1.0f, u * 0.003f), {0.45f, 0.85f, 0.45f, 0.8f});

    float y = panel.y + u * 0.035f;
    Label(content.title, cx, y, u * 0.05f, UI_GREEN, TextAlign::Center);
    y += u * 0.09f;
    for (int i = 0; i < 3; ++i)
    {
        if (!content.lines[i]) { continue; }
        Label(content.lines[i], cx, y, u * (i == 0 ? 0.038f : 0.03f), i == 0 ? UI_WHITE : glm::vec4(0.9f, 0.9f, 0.85f, 1.0f),
              TextAlign::Center);
        y += u * (i == 0 ? 0.062f : 0.05f);
    }
    if (showKeys)
    {
        // A·D 키 그림과 방향. 사각형 + 글자.
        float key = u * 0.085f, keyY = y + u * 0.01f, gap = u * 0.16f;
        DrawKeyCap("A", cx - gap * 0.5f - key, keyY, key, true);
        DrawKeyCap("D", cx + gap * 0.5f, keyY, key, true);
        Label("← 왼쪽", cx - gap * 0.5f - key - u * 0.015f, keyY + key * 0.25f, u * 0.03f, UI_WHITE, TextAlign::Right);
        Label("오른쪽 →", cx + gap * 0.5f + key + u * 0.015f, keyY + key * 0.25f, u * 0.03f, UI_WHITE);
    }
    Label("Enter · 클릭: 계속", cx, panel.y + panel.h - u * 0.06f, u * 0.03f, UI_YELLOW, TextAlign::Center);
}
