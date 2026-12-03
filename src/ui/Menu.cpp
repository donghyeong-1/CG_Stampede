#include "ui/Menu.h"
#include "logic/Stage.h"
#include <cstdio>

// 스테이지 카드의 강조 색과 한 줄 소개(인트로 카드에 쓴다). 인덱스 = STAGES 인덱스(3 = 훈련장).
static const glm::vec3 STAGE_ACCENTS[PLAY_STAGE_COUNT + 1]{
    {1.0f, 0.55f, 0.15f}, {0.85f, 0.35f, 0.25f}, {0.3f, 0.72f, 0.85f}, {0.45f, 0.85f, 0.45f}};
static const char *STAGE_INTROS[PLAY_STAGE_COUNT + 1]{
    "가젤로 균열을 넘고, 들소로 바위를 부수자",
    "새 동물: 코끼리    새 장애물: 불길 장벽 (물을 뿌려 끈다)",
    "새 동물: 하마    새 장애물: 강 (하마를 타고 건넌다)",
    "조향 · 피하기 · 갈아타기 · 도약 · 돌진을 차례로 익힌다",
};
// 그 스테이지에 실제로 나오는 동물 종류(시작 동물 + 동물 떼). STAGES 정의에서 읽으므로 배치가 바뀌어도 맞는다.
static int StageAnimalTypes(int stageIndex, AnimalType types[ANIMAL_TYPE_COUNT])
{
    bool present[ANIMAL_TYPE_COUNT]{};
    if (StageDefined(stageIndex))
    {
        const StageDef &stage = STAGES[stageIndex];
        present[static_cast<int>(stage.startAnimal)] = true;
        for (const AnimalSpawn &spawn : stage.animals) { present[static_cast<int>(spawn.type)] = true; }
    }
    int count = 0;
    for (int i = 0; i < ANIMAL_TYPE_COUNT; ++i)
    {
        if (present[i]) { types[count++] = static_cast<AnimalType>(i); }
    }
    return count;
}

// 그 스테이지에 나오는 동물·장애물 목록 한 줄(인트로 카드 둘째 줄). 예: "동물 가젤 · 들소   장애물 균열 · 바위 · 통나무"
static std::string StageContentsText(int stageIndex)
{
    if (!StageDefined(stageIndex)) { return ""; }
    const StageDef &stage = STAGES[stageIndex];
    AnimalType types[ANIMAL_TYPE_COUNT];
    int animalCount = StageAnimalTypes(stageIndex, types);
    std::string text = "동물 ";
    for (int i = 0; i < animalCount; ++i) { text += (i > 0 ? " · " : "") + std::string(GetAnimalInfo(types[i]).name); }
    bool seen[OBSTACLE_TYPE_COUNT]{};
    text += "    장애물 ";
    bool first = true;
    for (const ObstacleSpawn &spawn : stage.obstacles) // 처음 나오는 순서대로.
    {
        int kind = static_cast<int>(spawn.type);
        if (seen[kind]) { continue; }
        seen[kind] = true;
        text += (first ? "" : " · ") + std::string(GetObstacleInfo(spawn.type).name);
        first = false;
    }
    if (!stage.logs.empty()) { text += first ? "불붙은 통나무" : " · 불붙은 통나무"; }
    return text;
}

static glm::vec3 StageAccent(int stageIndex)
{
    return STAGE_ACCENTS[std::clamp(stageIndex, 0, PLAY_STAGE_COUNT)];
}

static const char *StageIntroText(int stageIndex)
{
    return STAGE_INTROS[std::clamp(stageIndex, 0, PLAY_STAGE_COUNT)];
}

bool StagePlayable(const GameState &state, int stageIndex)
{
    if (!StageDefined(stageIndex)) { return false; }
    if (stageIndex == TUTORIAL_STAGE) { return true; }
    return stageIndex < PLAY_STAGE_COUNT && stageIndex < state.save.unlockedStages;
}

// ── 메뉴 항목 ──
static void AddItem(Menu &menu, MenuAction action, const std::string &text, const glm::vec3 &color, int stage = 0,
                    bool locked = false, bool card = false)
{
    if (menu.count >= MAX_MENU_ITEMS) { return; }
    MenuItem &item = menu.items[menu.count++];
    item.action = action;
    item.text = text;
    item.color = color;
    item.stage = stage;
    item.locked = locked;
    item.card = card;
}

static const glm::vec3 BUTTON_GREEN(0.2f, 0.6f, 0.3f);
static const glm::vec3 BUTTON_BLUE(0.2f, 0.45f, 0.75f);
static const glm::vec3 BUTTON_RED(0.6f, 0.2f, 0.2f);
static const glm::vec3 BUTTON_GRAY(0.35f, 0.35f, 0.38f);

Menu CurrentMenu(const GameState &state)
{
    Menu menu;
    switch (state.mode)
    {
    case GameMode::Title:
        AddItem(menu, MenuAction::Start, "게임 시작", BUTTON_GREEN);
        AddItem(menu, MenuAction::OpenSelect, "스테이지 선택", BUTTON_BLUE);
        AddItem(menu, MenuAction::Quit, "종료", BUTTON_RED);
        break;
    case GameMode::StageSelect:
        for (int i = 0; i < PLAY_STAGE_COUNT; ++i)
        {
            AddItem(menu, MenuAction::PlayStage, StageName(i), StageAccent(i), i, !StagePlayable(state, i), true);
        }
        AddItem(menu, MenuAction::PlayStage, StageDefined(TUTORIAL_STAGE) ? "훈련장" : "훈련장 (준비 중)", BUTTON_GREEN,
                TUTORIAL_STAGE, !StagePlayable(state, TUTORIAL_STAGE));
        AddItem(menu, MenuAction::Back, "뒤로", BUTTON_GRAY);
        break;
    case GameMode::Playing:
        if (!state.paused) { break; }
        AddItem(menu, MenuAction::Resume, "계속", BUTTON_GREEN);
        AddItem(menu, MenuAction::Restart, "다시 시작", BUTTON_BLUE);
        if (state.stageIndex == TUTORIAL_STAGE) { AddItem(menu, MenuAction::SkipTutorial, "튜토리얼 건너뛰기", BUTTON_GREEN * 0.8f); }
        AddItem(menu, MenuAction::OpenSelect, "스테이지 선택", BUTTON_GRAY);
        AddItem(menu, MenuAction::Quit, "종료", BUTTON_RED);
        break;
    case GameMode::Result:
        if (state.resultSuccess && state.stageIndex == TUTORIAL_STAGE)
        {
            AddItem(menu, MenuAction::PlayStage, "스테이지 1 시작", BUTTON_GREEN, 0, !StagePlayable(state, 0));
        }
        else if (state.resultSuccess && state.stageIndex + 1 < PLAY_STAGE_COUNT && StageDefined(state.stageIndex + 1))
        {
            int next = state.stageIndex + 1;
            AddItem(menu, MenuAction::PlayStage, "다음 스테이지", BUTTON_GREEN, next, !StagePlayable(state, next));
        }
        AddItem(menu, MenuAction::Restart, "다시 시작", BUTTON_BLUE);
        AddItem(menu, MenuAction::OpenSelect, "스테이지 선택", BUTTON_GRAY);
        break;
    default:
        break;
    }
    return menu;
}

// 가로 한 줄로 n개를 가운데 정렬했을 때 index번째 사각형.
static UiRect RowRect(float centerX, float y, float w, float h, float gap, int n, int index)
{
    float total = w * static_cast<float>(n) + gap * static_cast<float>(n - 1);
    return {centerX - total * 0.5f + (w + gap) * static_cast<float>(index), y, w, h};
}

// 일시정지 메뉴 버튼 간격: 항목이 5개(훈련장의 건너뛰기 포함)면 조금 좁힌다.
static float PauseStep(const Menu &menu, float u)
{
    return u * (menu.count > 4 ? 0.088f : 0.095f);
}

UiRect MenuItemRect(const GameState &state, const Menu &menu, int index)
{
    float w = static_cast<float>(state.framebufferWidth), h = static_cast<float>(state.framebufferHeight);
    float u = UiUnit(state.framebufferWidth, state.framebufferHeight);
    float cx = w * 0.5f;
    switch (state.mode)
    {
    case GameMode::Title:
        return {cx - u * 0.19f, h * 0.49f + u * 0.088f * static_cast<float>(index), u * 0.38f, u * 0.072f};
    case GameMode::StageSelect:
        if (index < PLAY_STAGE_COUNT) { return RowRect(cx, h * 0.25f, u * 0.33f, u * 0.4f, u * 0.035f, PLAY_STAGE_COUNT, index); }
        return RowRect(cx, h * 0.25f + u * 0.46f, u * 0.3f, u * 0.075f, u * 0.04f, menu.count - PLAY_STAGE_COUNT,
                       index - PLAY_STAGE_COUNT);
    case GameMode::Playing:
        return {cx - u * 0.2f, h * 0.31f + PauseStep(menu, u) * static_cast<float>(index), u * 0.4f, u * 0.072f};
    case GameMode::Result:
        return RowRect(cx, h * 0.7f, u * 0.34f, u * 0.08f, u * 0.03f, menu.count, index);
    default:
        return {0, 0, 0, 0};
    }
}

int HitMenuItem(const GameState &state, const Menu &menu, float x, float y)
{
    for (int i = 0; i < menu.count; ++i)
    {
        if (MenuItemRect(state, menu, i).Contains(x, y)) { return i; }
    }
    return -1;
}

// ── 그리기 ──
// 버튼 하나. 선택된 항목(menuCursor)은 밝게 + 노란 테두리, 잠긴 항목은 회색.
static void DrawMenuButton(const GameState &state, const Menu &menu, int index)
{
    const MenuItem &item = menu.items[index];
    UiRect r = MenuItemRect(state, menu, index);
    bool selected = index == state.menuCursor;
    float u = UiUnit(state.framebufferWidth, state.framebufferHeight);
    glm::vec3 color = item.locked ? BUTTON_GRAY * 0.6f : item.color;
    if (selected) { color = glm::min(color * 1.35f + glm::vec3(0.05f), glm::vec3(1.0f)); }
    DrawRect(r.x, r.y, r.w, r.h, {color, item.locked ? 0.7f : 0.92f});
    if (selected) { DrawFrame(r, std::max(2.0f, u * 0.006f), UI_YELLOW); }
    // 글자가 길면 ▶ 자리(양쪽 r.h × 0.5)를 남기고 버튼 폭에 맞게 줄인다. ▶는 글자 바로 왼쪽에 둔다.
    float size = r.h * 0.42f;
    float maxWidth = r.w - r.h * 0.9f, textWidth = TextWidth(item.text, size);
    if (textWidth > maxWidth && textWidth > 0.0f)
    {
        size *= maxWidth / textWidth;
        textWidth = TextWidth(item.text, size);
    }
    glm::vec4 textColor = item.locked ? UI_GRAY : UI_WHITE;
    Label(item.text, r.x + r.w * 0.5f, CenterTextY(r, size), size, textColor, TextAlign::Center);
    if (selected)
    {
        float marker = r.h * 0.34f;
        float markerX = std::max(r.x + r.h * 0.12f, r.x + r.w * 0.5f - textWidth * 0.5f - marker * 1.4f);
        Label("▶", markerX, CenterTextY(r, marker), marker, UI_YELLOW);
    }
}

// 자물쇠: 몸통 사각형 + 고리(사각형 3개).
static void DrawPadlock(float cx, float y, float s, const glm::vec4 &color)
{
    float t = s * 0.14f;
    DrawRect(cx - s * 0.3f, y, t, s * 0.45f, color);
    DrawRect(cx + s * 0.3f - t, y, t, s * 0.45f, color);
    DrawRect(cx - s * 0.3f, y, s * 0.6f, t, color);
    DrawRect(cx - s * 0.5f, y + s * 0.4f, s, s * 0.6f, color);
    DrawRect(cx - t * 0.5f, y + s * 0.58f, t, s * 0.22f, {0.1f, 0.1f, 0.1f, color.a}); // 열쇠 구멍.
}

static void DrawStageCard(const GameState &state, const Menu &menu, int index)
{
    const MenuItem &item = menu.items[index];
    UiRect r = MenuItemRect(state, menu, index);
    bool selected = index == state.menuCursor;
    float u = UiUnit(state.framebufferWidth, state.framebufferHeight);
    int stage = item.stage;
    float cx = r.x + r.w * 0.5f;

    glm::vec4 back = item.locked ? glm::vec4(0.1f, 0.1f, 0.1f, 0.85f) : glm::vec4(0.16f, 0.1f, 0.08f, 0.9f);
    if (selected && !item.locked) { back = glm::vec4(0.26f, 0.17f, 0.12f, 0.95f); }
    DrawRect(r.x, r.y, r.w, r.h, back);
    glm::vec3 accent = item.locked ? glm::vec3(0.35f) : item.color;
    DrawRect(r.x, r.y, r.w, r.h * 0.035f, {accent, 1.0f}); // 위쪽 색 띠.

    Label(StageLabel(stage), cx, r.y + r.h * 0.07f, r.h * 0.075f, {accent, 1.0f}, TextAlign::Center);
    Label(item.text, cx, r.y + r.h * 0.17f, r.h * 0.1f, item.locked ? UI_GRAY : UI_WHITE, TextAlign::Center);

    if (item.locked)
    {
        DrawPadlock(cx, r.y + r.h * 0.38f, r.h * 0.18f, {0.6f, 0.6f, 0.6f, 0.9f});
        const char *why = StageDefined(stage) ? "앞 스테이지를 클리어하면 열린다" : "아직 만들고 있는 스테이지";
        Label(why, cx, r.y + r.h * 0.76f, r.h * 0.052f, UI_GRAY, TextAlign::Center);
    }
    else
    {
        // 대표 동물 아이콘, 별, 최고 기록.
        AnimalType types[ANIMAL_TYPE_COUNT];
        int animalCount = StageAnimalTypes(stage, types);
        float icon = r.h * (animalCount > 2 ? 0.16f : 0.2f), gap = icon * 0.15f;
        float iconX = cx - (icon * static_cast<float>(animalCount) + gap * static_cast<float>(animalCount - 1)) * 0.5f;
        for (int i = 0; i < animalCount; ++i)
        {
            DrawAnimalIcon(types[i], iconX + (icon + gap) * static_cast<float>(i), r.y + r.h * 0.38f, icon);
        }
        int stars = stage < PLAY_STAGE_COUNT ? state.save.bestStars[stage] : 0;
        DrawStarRow(3, stars, cx, r.y + r.h * 0.6f, r.h * 0.11f);
        float best = stage < PLAY_STAGE_COUNT ? state.save.bestTime[stage] : 0.0f;
        std::string record = best > 0.0f ? "최고 기록 " + OneDecimal(best) + "초" : "기록 없음";
        Label(record, cx, r.y + r.h * 0.8f, r.h * 0.065f, best > 0.0f ? UI_WHITE : UI_GRAY, TextAlign::Center);
    }
    if (selected) { DrawFrame(r, std::max(2.0f, u * 0.007f), item.locked ? UI_GRAY : UI_YELLOW); }
}

static void DrawMenuItems(const GameState &state, const Menu &menu)
{
    for (int i = 0; i < menu.count; ++i)
    {
        if (menu.items[i].card) { DrawStageCard(state, menu, i); }
        else { DrawMenuButton(state, menu, i); }
    }
}

void DrawTitleScreen(const GameState &state)
{
    float w = static_cast<float>(state.framebufferWidth), h = static_cast<float>(state.framebufferHeight);
    float u = UiUnit(state.framebufferWidth, state.framebufferHeight);
    float cx = w * 0.5f;
    DrawRect(0, 0, w, h, {0.05f, 0.03f, 0.03f, 0.6f}); // 화면 어둡게(반투명).
    Label("STAMPEDE", cx, h * 0.06f, u * 0.14f, {1.0f, 0.55f, 0.15f, 1.0f}, TextAlign::Center);
    Label("협곡 탈출", cx, h * 0.225f, u * 0.055f, UI_WHITE, TextAlign::Center);
    Label("산불을 피해 달리는 동물 떼의 등을 건너뛰어 협곡 출구까지 가자!", cx, h * 0.315f, u * 0.03f,
          {1.0f, 0.92f, 0.8f, 1.0f}, TextAlign::Center);

    // 장애물마다 맞는 동물: [아이콘] 가젤 → 균열. 글자 폭을 먼저 재서 한 줄을 가운데 정렬한다.
    float icon = u * 0.055f, text = u * 0.026f, gap = u * 0.01f, pairGap = u * 0.035f;
    float rowY = h * 0.375f, textY = rowY + (icon - text * 1.3f) * 0.5f;
    std::string names[OBSTACLE_TYPE_COUNT];
    float pairWidths[OBSTACLE_TYPE_COUNT], total = -pairGap;
    for (int i = 0; i < OBSTACLE_TYPE_COUNT; ++i)
    {
        // 표의 순서가 같다(가젤-균열, 들소-바위, 코끼리-불길 장벽, 하마-강).
        names[i] = std::string(GetAnimalInfo(static_cast<AnimalType>(i)).name) + " → ";
        pairWidths[i] = icon + gap + TextWidth(names[i], text) + TextWidth(GetObstacleInfo(static_cast<ObstacleType>(i)).name, text);
        total += pairWidths[i] + pairGap;
    }
    float x = cx - total * 0.5f;
    for (int i = 0; i < OBSTACLE_TYPE_COUNT; ++i)
    {
        const ObstacleInfo &obstacle = GetObstacleInfo(static_cast<ObstacleType>(i));
        DrawAnimalIcon(static_cast<AnimalType>(i), x, rowY, icon);
        float nameW = Label(names[i], x + icon + gap, textY, text, UI_WHITE);
        Label(obstacle.name, x + icon + gap + nameW, textY, text, {obstacle.color, 1.0f});
        x += pairWidths[i] + pairGap;
    }

    DrawMenuItems(state, CurrentMenu(state));

    const char *controls[]{"마우스 이동: 조준    좌클릭: 조준한 동물로 점프",
                           "A / D: 좌우 조향    Space: 탑승 동물의 능력    M: 미니맵",
                           "P / Esc: 일시정지    R: 다시 시작    ↑↓ · 마우스: 메뉴 고르기    Enter · 클릭: 결정"};
    float y = h * 0.8f;
    for (const char *line : controls)
    {
        Label(line, cx, y, u * 0.027f, {0.9f, 0.9f, 0.9f, 1.0f}, TextAlign::Center);
        y += u * 0.045f;
    }
}

void DrawStageSelect(const GameState &state)
{
    float w = static_cast<float>(state.framebufferWidth), h = static_cast<float>(state.framebufferHeight);
    float u = UiUnit(state.framebufferWidth, state.framebufferHeight);
    float cx = w * 0.5f;
    DrawRect(0, 0, w, h, {0.04f, 0.03f, 0.03f, 0.68f});
    Label("스테이지 선택", cx, h * 0.07f, u * 0.075f, UI_WHITE, TextAlign::Center);
    Label("협곡을 하나씩 탈출하면 다음 스테이지가 열린다", cx, h * 0.175f, u * 0.028f, {1.0f, 0.92f, 0.8f, 1.0f},
          TextAlign::Center);
    Menu menu = CurrentMenu(state);
    DrawMenuItems(state, menu);
    float hintY = h * 0.25f + u * 0.46f + u * 0.075f + u * 0.05f;
    Label("← → · 마우스: 고르기    Enter · 클릭: 들어가기    Esc: 뒤로", cx, hintY, u * 0.026f, {0.9f, 0.9f, 0.9f, 0.9f},
          TextAlign::Center);
}

void DrawIntro(const GameState &state)
{
    float w = static_cast<float>(state.framebufferWidth), h = static_cast<float>(state.framebufferHeight);
    float u = UiUnit(state.framebufferWidth, state.framebufferHeight);
    float cx = w * 0.5f;
    int stage = state.stageIndex;
    std::string title = StageTitle(stage);
    glm::vec3 accent = StageAccent(stage);

    if (state.introLeft > COUNTDOWN_TIME)
    {
        // 소개 카드: 처음 0.3초 동안 나타나고 끝나기 전 0.3초 동안 사라진다.
        float shown = INTRO_TIME + COUNTDOWN_TIME - state.introLeft;
        float alpha = std::clamp(std::min(shown, state.introLeft - COUNTDOWN_TIME) / 0.3f, 0.0f, 1.0f);
        float bandY = h * 0.5f - u * 0.18f, bandH = u * 0.32f;
        DrawRect(0, bandY, w, bandH, {0.0f, 0.0f, 0.0f, 0.62f * alpha});
        DrawRect(0, bandY, w, u * 0.006f, {accent, alpha});
        DrawRect(0, bandY + bandH - u * 0.006f, w, u * 0.006f, {accent, alpha});
        Label(StageLabel(stage), cx, bandY + u * 0.035f, u * 0.05f, {accent, alpha}, TextAlign::Center);
        Label(StageName(stage), cx, bandY + u * 0.095f, u * 0.09f, {1.0f, 1.0f, 1.0f, alpha}, TextAlign::Center);
        Label(StageIntroText(stage), cx, bandY + u * 0.2f, u * 0.032f, {1.0f, 0.92f, 0.75f, alpha}, TextAlign::Center);
        Label(StageContentsText(stage), cx, bandY + u * 0.25f, u * 0.024f, {0.9f, 0.9f, 0.9f, 0.9f * alpha}, TextAlign::Center);
    }
    else
    {
        // 3·2·1: 숫자가 바뀔 때 크게 나타났다가 작아진다.
        int number = std::max(1, static_cast<int>(std::ceil(state.introLeft)));
        float phase = state.introLeft - static_cast<float>(number - 1); // 1 → 0
        float size = u * 0.24f * (0.75f + 0.45f * phase);
        float alpha = std::clamp(phase * 3.0f, 0.0f, 1.0f);
        Label(title, cx, h * 0.12f, u * 0.04f, UI_WHITE, TextAlign::Center);
        Label(std::to_string(number), cx, h * 0.45f - size * 0.65f, size, {1.0f, 0.6f, 0.2f, alpha}, TextAlign::Center);
    }
    Label("Enter · 클릭: 건너뛰기", cx, h * 0.9f, u * 0.026f, {1.0f, 1.0f, 1.0f, 0.75f}, TextAlign::Center);
}

void DrawPauseMenu(const GameState &state)
{
    float w = static_cast<float>(state.framebufferWidth), h = static_cast<float>(state.framebufferHeight);
    float u = UiUnit(state.framebufferWidth, state.framebufferHeight);
    float cx = w * 0.5f;
    DrawRect(0, 0, w, h, {0.0f, 0.0f, 0.0f, 0.6f});
    Label("일시정지", cx, h * 0.12f, u * 0.1f, UI_WHITE, TextAlign::Center);
    Label(StageTitle(state.stageIndex), cx, h * 0.25f, u * 0.032f, UI_YELLOW,
          TextAlign::Center);
    Menu menu = CurrentMenu(state);
    DrawMenuItems(state, menu);
    float hintY = h * 0.31f + PauseStep(menu, u) * static_cast<float>(menu.count) + u * 0.02f;
    Label("↑↓ · 마우스: 고르기    Enter · 클릭: 결정    P / Esc: 계속", cx, hintY, u * 0.026f, {0.9f, 0.9f, 0.9f, 0.9f},
          TextAlign::Center);
}

void DrawResult(const GameState &state, float screenTime)
{
    float w = static_cast<float>(state.framebufferWidth), h = static_cast<float>(state.framebufferHeight);
    float u = UiUnit(state.framebufferWidth, state.framebufferHeight);
    float cx = w * 0.5f;
    bool success = state.resultSuccess;
    bool tutorial = state.stageIndex == TUTORIAL_STAGE;
    glm::vec4 tint = success ? glm::vec4(0.05f, 0.25f, 0.08f, 0.62f) : glm::vec4(0.3f, 0.04f, 0.04f, 0.62f);
    DrawRect(0, 0, w, h, tint);

    std::string title = success ? (tutorial ? "훈련 완료!" : "탈출 성공!") : "탈출 실패";
    Label(title, cx, h * 0.07f, u * 0.12f, success ? UI_GREEN : UI_RED, TextAlign::Center);
    Label(StageTitle(state.stageIndex), cx, h * 0.235f, u * 0.032f, UI_WHITE,
          TextAlign::Center);

    if (success && !tutorial)
    {
        // 별: 0.25초 뒤부터 0.35초 간격으로 하나씩 커졌다 작아지며 나타난다.
        float base = u * 0.11f, step = base * 1.3f;
        for (int i = 0; i < 3; ++i)
        {
            float appear = 0.25f + 0.35f * static_cast<float>(i);
            bool earned = i < state.stars && screenTime >= appear;
            float k = earned ? std::clamp((screenTime - appear) / 0.2f, 0.0f, 1.0f) : 1.0f;
            float size = base * (earned ? 1.45f - 0.45f * k : 1.0f);
            glm::vec4 color = earned ? glm::vec4(1.0f, 0.85f, 0.2f, 1.0f) : glm::vec4(0.2f, 0.2f, 0.2f, 0.85f);
            float starX = cx + step * static_cast<float>(i - 1);
            Label("★", starX, h * 0.36f - size * 0.65f, size, color, TextAlign::Center);
        }
        char starTime[32];
        std::snprintf(starTime, sizeof(starTime), "%.0f", static_cast<double>(CurrentStage(state).starTime));
        Label("★ 탈출 성공    ★ 남은 체력 " + std::to_string(STAR_HP_REQUIRED) + "칸 이상    ★ " + starTime + "초 이내", cx, h * 0.44f,
              u * 0.024f, {0.85f, 0.85f, 0.85f, 0.9f}, TextAlign::Center);
        Label("기록 " + OneDecimal(state.time) + "초    남은 체력 " + std::to_string(state.player.hp), cx, h * 0.5f, u * 0.042f,
              UI_WHITE, TextAlign::Center);
        if (state.newRecord)
        {
            float pulse = 0.75f + 0.25f * std::sin(screenTime * 6.0f);
            Label("신기록!  최고 기록 " + OneDecimal(state.bestTime) + "초", cx, h * 0.575f, u * 0.036f,
                  {1.0f, 0.9f, 0.3f, pulse}, TextAlign::Center);
        }
        else if (state.bestTime > 0.0f)
        {
            Label("최고 기록 " + OneDecimal(state.bestTime) + "초", cx, h * 0.575f, u * 0.036f, UI_WHITE, TextAlign::Center);
        }
    }
    else if (success)
    {
        Label("조작을 모두 익혔다! 이제 스테이지 1에 도전하자", cx, h * 0.38f, u * 0.04f, UI_WHITE, TextAlign::Center);
        Label("기록 " + OneDecimal(state.time) + "초", cx, h * 0.47f, u * 0.034f, UI_WHITE, TextAlign::Center);
    }
    else
    {
        float left = std::max(0.0f, state.stageLength - state.player.position.z);
        Label("체력이 모두 떨어졌다", cx, h * 0.36f, u * 0.045f, UI_WHITE, TextAlign::Center);
        Label("출구까지 " + std::to_string(static_cast<int>(std::lround(left))) + "m 남았다", cx, h * 0.45f, u * 0.034f,
              UI_YELLOW, TextAlign::Center);
        Label("오른쪽 위 안내를 보고 장애물에 맞는 동물로 미리 갈아타자", cx, h * 0.53f, u * 0.03f, {1.0f, 0.9f, 0.85f, 1.0f},
              TextAlign::Center);
    }

    Menu menu = CurrentMenu(state);
    DrawMenuItems(state, menu);
    Label("← → · 마우스: 고르기    Enter · 클릭: 결정    R: 다시 시작", cx, h * 0.7f + u * 0.13f, u * 0.026f,
          {0.9f, 0.9f, 0.9f, 0.9f}, TextAlign::Center);
}
