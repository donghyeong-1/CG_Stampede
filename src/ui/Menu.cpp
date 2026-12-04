#include "ui/Menu.h"
#include "logic/Simulation.h"
#include "logic/Stage.h"
#include "render/Texture.h"
#include <cstdio>

// 인트로 판의 한 줄(새로 나오는 동물·장애물). 인덱스 = STAGES 인덱스(3 = 훈련장).
static const char *STAGE_INTROS[PLAY_STAGE_COUNT + 1]{
    "가젤로 넘고 들소로 부순다",
    "코끼리로 불길을 끈다",
    "하마를 타고 강을 건넌다",
    "하나씩 몸에 익힌다",
};

static const char *StageIntroText(int stageIndex)
{
    return STAGE_INTROS[std::clamp(stageIndex, 0, PLAY_STAGE_COUNT)];
}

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

bool StagePlayable(const GameState &state, int stageIndex)
{
    if (!StageDefined(stageIndex)) { return false; }
    if (stageIndex == TUTORIAL_STAGE) { return true; }
    return stageIndex < PLAY_STAGE_COUNT && stageIndex < state.save.unlockedStages;
}

// ── 메뉴 항목 ──
// 낱말은 짧게, 화면마다 같은 뜻에는 같은 낱말: 시작·계속·다시·다음·스테이지·뒤로·나가기.
static void AddItem(Menu &menu, MenuAction action, const std::string &text, WoodTone tone = WoodTone::Light, int stage = 0,
                    bool locked = false, bool card = false)
{
    if (menu.count >= MAX_MENU_ITEMS) { return; }
    MenuItem &item = menu.items[menu.count++];
    item.action = action;
    item.text = text;
    item.tone = tone;
    item.stage = stage;
    item.locked = locked;
    item.card = card;
}

static void AddCharacter(Menu &menu, Character character, const char *name, bool locked)
{
    AddItem(menu, MenuAction::SelectCharacter, name, locked ? WoodTone::Dark : WoodTone::Light, 0, locked);
    menu.items[menu.count - 1].character = character;
}

Menu CurrentMenu(const GameState &state)
{
    Menu menu;
    switch (state.mode)
    {
    case GameMode::Title:
        AddItem(menu, MenuAction::Start, "시작");
        AddItem(menu, MenuAction::OpenSelect, "스테이지");
        AddItem(menu, MenuAction::StartRecord, EXTENSION_COPY.record, WoodTone::Light, 0, !RecordModeUnlocked(state.save));
        AddItem(menu, MenuAction::Quit, "나가기", WoodTone::Dark);
        break;
    case GameMode::StageSelect:
        for (int i = 0; i < PLAY_STAGE_COUNT; ++i)
        {
            AddItem(menu, MenuAction::PlayStage, StageName(i), WoodTone::Light, i, !StagePlayable(state, i), true);
        }
        AddItem(menu, MenuAction::PlayStage, "훈련장", WoodTone::Light, TUTORIAL_STAGE, !StagePlayable(state, TUTORIAL_STAGE));
        AddCharacter(menu, Character::Monkey, EXTENSION_COPY.monkey, false);
        AddCharacter(menu, Character::Rabbit, EXTENSION_COPY.rabbit, !state.save.rabbitUnlocked);
        AddItem(menu, MenuAction::Back, "뒤로", WoodTone::Dark);
        break;
    case GameMode::Playing:
        if (!state.paused) { break; }
        AddItem(menu, MenuAction::Resume, "계속");
        AddItem(menu, MenuAction::Restart, "다시");
        if (state.stageIndex == TUTORIAL_STAGE) { AddItem(menu, MenuAction::SkipTutorial, "건너뛰기"); }
        AddItem(menu, MenuAction::OpenSelect, "스테이지");
        AddItem(menu, MenuAction::Volume, "소리"); // 글자 옆에 크기 막대 세 칸(DrawPostItem).
        AddItem(menu, MenuAction::Quit, "나가기", WoodTone::Dark);
        break;
    case GameMode::Result:
        if (state.playMode == PlayMode::Record)
        {
            AddItem(menu, MenuAction::Restart, "다시");
            AddItem(menu, MenuAction::SameRoute, EXTENSION_COPY.sameRoute);
            AddItem(menu, MenuAction::OpenSelect, "스테이지", WoodTone::Dark);
            break;
        }
        if (state.resultSuccess && state.stageIndex == TUTORIAL_STAGE)
        {
            AddItem(menu, MenuAction::PlayStage, "실전으로", WoodTone::Light, 0, !StagePlayable(state, 0));
        }
        else if (state.resultSuccess && state.stageIndex + 1 < PLAY_STAGE_COUNT && StageDefined(state.stageIndex + 1))
        {
            int next = state.stageIndex + 1;
            AddItem(menu, MenuAction::PlayStage, "다음", WoodTone::Light, next, !StagePlayable(state, next));
        }
        AddItem(menu, MenuAction::Restart, "다시");
        AddItem(menu, MenuAction::OpenSelect, "스테이지", WoodTone::Dark);
        break;
    default:
        break;
    }
    return menu;
}

// ── 배치 ──
// 말뚝 메뉴: 세로 말뚝(postX)에 널빤지를 층층이 매단다. 폭과 좌우 위치를 조금씩 달리해 손으로 박은 느낌을 낸다.
static const float POST_WIDTHS[MAX_MENU_ITEMS]{0.3f, 0.27f, 0.25f, 0.28f, 0.24f, 0.26f, 0.25f};
static const float POST_STAGGER[MAX_MENU_ITEMS]{0.0f, 0.022f, -0.01f, 0.016f, 0.004f, 0.012f, 0.006f};

// 메뉴 판 하나의 높이와 글자 크기. 모든 화면의 메뉴 판(말뚝 메뉴, 스테이지 선택의 뒤로·훈련장)이 같은 값을 쓴다.
static constexpr float MENU_PLANK_HEIGHT = 0.08f; // × UiUnit
static constexpr float MENU_TEXT_RATIO = 0.5f;    // 글자 크기 = 판 높이 × 이 값

// 낱말이 글자 크기를 줄이지 않고 들어가는 판 폭: 글자 폭 + 왼쪽 발자국 자리·양 끝 못 자리. minWidth보다 좁아지지 않는다.
static float MenuPlankWidth(const std::string &text, float u, float minWidth)
{
    float height = u * MENU_PLANK_HEIGHT;
    return std::max(minWidth, TextWidth(text, height * MENU_TEXT_RATIO) + height * 2.3f);
}

static UiRect PostItemRect(const Menu &menu, float postX, float topY, float u, int index)
{
    float step = u * (menu.count > 4 ? 0.088f : 0.1f);
    float x = postX - u * 0.06f + POST_STAGGER[index] * u;
    float width = MenuPlankWidth(menu.items[index].text, u, POST_WIDTHS[index] * u);
    if (menu.items[index].action == MenuAction::Volume)
    {
        // 소리 판: 글자 + 크기 막대 세 칸(막대 높이 = 판 높이 × 0.5, 폭 약 0.5배)과 그 사이 틈이 들어가게 넓힌다.
        width = std::max(POST_WIDTHS[index] * u, TextWidth(menu.items[index].text, u * MENU_PLANK_HEIGHT * MENU_TEXT_RATIO) +
                                                     u * MENU_PLANK_HEIGHT * 3.0f);
    }
    return {x, topY + step * static_cast<float>(index), width, u * MENU_PLANK_HEIGHT};
}

// 결과 화면의 큰 판(왼쪽).
static UiRect ResultBoardRect(float h, float u)
{
    return {u * 0.05f, h * 0.1f, u * 0.62f, u * 0.56f};
}

static float ResultPostX(float w, float h, float u)
{
    UiRect board = ResultBoardRect(h, u);
    return std::min(w - u * 0.36f, board.x + board.w + u * 0.2f);
}

UiRect MenuItemRect(const GameState &state, const Menu &menu, int index)
{
    float w = static_cast<float>(state.framebufferWidth), h = static_cast<float>(state.framebufferHeight);
    float u = UiUnit(state.framebufferWidth, state.framebufferHeight);
    switch (state.mode)
    {
    case GameMode::Title: return PostItemRect(menu, u * 0.17f, h * 0.53f, u, index);
    case GameMode::StageSelect:
        if (index < PLAY_STAGE_COUNT)
        {
            // 밧줄에 매단 판 세 장: 가운데를 기준으로 0.45u 간격(800×600에서도 양 끝이 잘리지 않는 폭).
            // 판 사이는 언제나 0.06u 이상 띄운다. 좁은 창에서는 판을 줄여(가로:세로 비는 그대로) 양 끝 여백 0.05u를 남긴다.
            float gap = u * 0.06f;
            float cardW = std::min(u * 0.39f, (w - u * 0.1f - gap * 2.0f) / 3.0f), cardH = cardW * (0.49f / 0.39f);
            float spacing = cardW + gap;
            float cx = w * 0.5f + (static_cast<float>(index) - 1.0f) * spacing;
            return {cx - cardW * 0.5f, h * 0.24f, cardW, cardH};
        }
        if (menu.items[index].action == MenuAction::SelectCharacter)
        {
            float x = u * (menu.items[index].character == Character::Monkey ? 0.31f : 0.61f);
            return {x, h - u * 0.205f, u * 0.27f, u * 0.15f};
        }
        {
            // 뒤로(왼쪽 아래)·훈련장(오른쪽 아래): 말뚝 메뉴 판과 같은 높이·글자 크기.
            float pw = MenuPlankWidth(menu.items[index].text, u, u * 0.22f), ph = u * MENU_PLANK_HEIGHT;
            if (menu.items[index].action == MenuAction::Back) { return {u * 0.05f, h - u * 0.13f, pw, ph}; }
            return {w - u * 0.05f - pw, h - u * 0.13f, pw, ph};
        }
    case GameMode::Playing: return PostItemRect(menu, u * 0.17f, h * 0.28f, u, index);
    case GameMode::Result: return PostItemRect(menu, ResultPostX(w, h, u), h * 0.5f, u, index);
    default: return {0, 0, 0, 0};
    }
}

// ── 선택 움직임 ──
// 선택된 판이 옆으로 조금 나오고 커진다. 값은 0 → 1로 지수 보간하고, 나올 때 살짝 지나쳤다 돌아오게(오버슈트) 한다.
static float selectEase[MAX_MENU_ITEMS]{};
static float easeTime = 0.0f;
static int easeKey = -1;

static int MenuEaseKey(const GameState &state, const Menu &menu)
{
    return static_cast<int>(state.mode) * 100 + (state.paused ? 50 : 0) + menu.count;
}

static void UpdateSelectEase(const GameState &state, const Menu &menu)
{
    int key = MenuEaseKey(state, menu);
    float now = UiTime();
    float dt = std::clamp(now - easeTime, 0.0f, 0.1f);
    easeTime = now;
    if (key != easeKey) // 다른 메뉴가 떴다: 처음부터.
    {
        easeKey = key;
        for (float &e : selectEase) { e = 0.0f; }
    }
    float blend = 1.0f - std::exp(-14.0f * dt);
    for (int i = 0; i < MAX_MENU_ITEMS; ++i)
    {
        float target = (i == state.menuCursor && i < menu.count) ? 1.0f : 0.0f;
        selectEase[i] += (target - selectEase[i]) * blend;
    }
}

// 내려오는 판: 끝에서 살짝 지나쳤다가 제자리에 멈춘다(ease-out-back). t = 0 → 0, t = 1 → 1.
static float EaseOutBack(float t)
{
    t = std::clamp(t, 0.0f, 1.0f) - 1.0f;
    const float c = 1.70158f;
    return 1.0f + (c + 1.0f) * t * t * t + c * t * t;
}

// 이징 값 e(0~1)에 오버슈트를 얹은 튀어나옴 정도.
static float Pop(float e)
{
    return e + std::sin(e * 3.14159f) * 0.18f;
}

static glm::mat4 MenuItemFrame(const GameState &state, const Menu &menu, const UiRect &r, int index, float u)
{
    float ease = easeKey == MenuEaseKey(state, menu) ? selectEase[index] : 0.0f;
    float pop = Pop(ease);
    const MenuItem &item = menu.items[index];
    if (item.card)
    {
        float angle = PlankTilt(70 + index, 2.5f) * (1.0f - ease);
        return UiPivot(r.CenterX(), r.CenterY() + pop * u * 0.018f, angle, 1.0f + 0.035f * pop);
    }
    if (item.action == MenuAction::SelectCharacter)
    {
        return UiPivot(r.CenterX(), r.CenterY() - r.h * 0.04f * pop, PlankTilt(90 + index, 3.0f), 1.0f + 0.045f * pop);
    }
    int seed = static_cast<int>(state.mode) * 10 + index + 3;
    float angle = PlankTilt(seed) * (1.0f - 0.6f * ease);
    return UiPivot(r.CenterX() + pop * u * 0.03f, r.CenterY(), angle, 1.0f + 0.07f * pop);
}

static bool MenuItemContains(const GameState &state, const Menu &menu, int index, const glm::vec4 &cursor, float u)
{
    UiRect r = MenuItemRect(state, menu, index);
    // 화면의 클릭점을 판의 좌표로 옮겨, 기울고 확대된 판 위에 있는지 검사한다.
    glm::vec4 local = glm::inverse(MenuItemFrame(state, menu, r, index, u)) * cursor;
    return std::abs(local.x) <= r.w * 0.5f && std::abs(local.y) <= r.h * 0.5f;
}

int HitMenuItem(const GameState &state, const Menu &menu, float x, float y)
{
    glm::vec4 cursor(x, y, 0.0f, 1.0f);
    float u = UiUnit(state.framebufferWidth, state.framebufferHeight);
    int front = state.mode == GameMode::StageSelect ? state.menuCursor : -1;
    if (front >= 0 && front < menu.count && MenuItemContains(state, menu, front, cursor, u)) { return front; }
    for (int i = menu.count - 1; i >= 0; --i)
    {
        if (i != front && MenuItemContains(state, menu, i, cursor, u)) { return i; }
    }
    return -1;
}

// ── 그리기 부품 ──
static void DrawPost(float x, float top, float bottom, float u, int seed)
{
    float length = bottom - top, thick = u * 0.05f;
    // 널빤지를 90° 돌려 세로 말뚝으로 쓴다.
    glm::mat4 frame = UiPivot(x, top + length * 0.5f, 90.0f + PlankTilt(seed, 1.2f));
    DrawPlank(frame, length, thick, WoodTone::Dark, seed, false, 0);
}

static void DrawLockPlanks(const glm::mat4 &parent, float x, float y, float width, float height, int seed, float tilt)
{
    for (float angle : {-tilt, tilt})
    {
        DrawPlank(parent * UiPivot(x, y, angle), width, height, WoodTone::Light, seed + static_cast<int>(angle));
    }
}

// 말뚝 메뉴의 널빤지 하나: 선택되면 오른쪽으로 나오고 커지며 발자국이 붙는다.
static void DrawPostItem(const GameState &state, const Menu &menu, int index, float u)
{
    const MenuItem &item = menu.items[index];
    UiRect r = MenuItemRect(state, menu, index);
    int seed = static_cast<int>(state.mode) * 10 + index + 3;
    glm::mat4 frame = MenuItemFrame(state, menu, r, index, u);
    DrawPlank(frame, r.w, r.h, item.tone, seed);
    glm::vec4 ink = item.tone == WoodTone::Light ? UI_INK : UI_CREAM;
    if (item.locked) { ink.a = 0.45f; }
    float size = r.h * MENU_TEXT_RATIO; // 모든 메뉴 판이 같은 글자 크기(판 폭이 낱말에 맞춰 넓어진다).
    float textX = 0.0f;
    if (item.action == MenuAction::Volume)
    {
        // 소리 판: 글자를 왼쪽으로 조금 옮기고 오른쪽에 지금 크기의 막대 세 칸을 그린다.
        float barsH = r.h * 0.5f, barsW = barsH * 0.96f, gap = r.h * 0.25f;
        float group = TextWidth(item.text, size) + gap + barsW;
        textX = -group * 0.5f + TextWidth(item.text, size) * 0.5f;
        DrawVolumeBars(frame, -group * 0.5f + TextWidth(item.text, size) + gap, 0.0f, barsH, state.save.volume, ink);
    }
    float textWidth = InkMid(frame, item.text, textX, 0.0f, size, ink, TextAlign::Center);
    if (item.action == MenuAction::Volume) { textWidth = r.w - r.h * 2.3f; } // 발자국은 글자·막대 묶음의 왼쪽에.
    if (selectEase[index] > 0.05f)
    {
        // 선택 표시: 판 위, 글자 왼쪽에 발자국을 찍는다(판 색과 대비되는 먹색·크림색이라 배경과 상관없이 보인다).
        float wiggle = std::sin(UiTime() * 5.0f) * 6.0f;
        float pawX = std::max(-r.w * 0.5f + r.h * 0.62f, -textWidth * 0.5f - r.h * 0.42f);
        glm::vec4 pawColor = item.tone == WoodTone::Light ? UI_SCORCH_INK : UI_EMBER_LIGHT;
        DrawIcon(frame, static_cast<int>(UiImage::Paw), pawX, 0.0f, r.h * 0.55f * selectEase[index], pawColor, 80.0f + wiggle);
    }
    if (item.locked && item.action == MenuAction::StartRecord)
    {
        DrawLockPlanks(frame, r.w * 0.34f, 0.0f, r.h * 0.8f, r.h * 0.21f, seed, 37.0f);
    }
}

static void DrawPostMenu(const GameState &state, const Menu &menu, float postX, float topY, float bottom, float u)
{
    DrawPost(postX, topY - u * 0.07f, bottom, u, static_cast<int>(state.mode) + 41);
    for (int i = 0; i < menu.count; ++i) { DrawPostItem(state, menu, i, u); }
}

// ── 타이틀 ──
void DrawTitleScreen(const GameState &state)
{
    float w = static_cast<float>(state.framebufferWidth), h = static_cast<float>(state.framebufferHeight);
    float u = UiUnit(state.framebufferWidth, state.framebufferHeight);
    Menu menu = CurrentMenu(state);
    UpdateSelectEase(state, menu);
    DrawWarmShade(w, h, true, false, 0.9f);

    // 왼쪽 위 간판: 밧줄 두 가닥으로 매단 짙은 판에 불씨색 제목.
    float signW = u * 0.66f, signH = u * 0.27f, signX = u * 0.05f + signW * 0.5f, signY = h * 0.07f + signH * 0.5f;
    float swing = std::sin(UiTime() * 0.8f) * 0.8f; // 바람에 아주 조금 흔들린다.
    glm::mat4 sign = UiPivot(signX, signY, -2.5f + swing);
    for (float side : {-0.36f, 0.36f})
    {
        glm::vec4 top = sign * glm::vec4(side * signW, -signH * 0.5f, 0.0f, 1.0f);
        DrawRope(top.x, -4.0f, top.x, top.y + 4.0f, u * 0.014f);
    }
    DrawPlank(sign, signW, signH, WoodTone::Dark, 5, true);
    float signLeft = -signW * 0.5f + PlankTextInset(signW, signH, true);
    InkMid(sign, "STAMPEDE", signLeft, -signH * 0.13f, u * 0.115f, UI_EMBER_LIGHT);
    InkMid(sign, "협곡 탈출", signLeft, signH * 0.26f, u * 0.055f, UI_CREAM);

    // 왼쪽 아래 말뚝에 매단 메뉴 판.
    DrawPostMenu(state, menu, u * 0.17f, h * 0.53f, h + u * 0.05f, u);
}

// ── 스테이지 선택 ──
static float RopeYAt(float x, float w, float h)
{
    // 화면 양 끝에서 가운데로 조금 처진 밧줄(꺾은선 두 개).
    float t = std::abs(x - w * 0.5f) / (w * 0.5f);
    return h * 0.21f - h * 0.035f * t;
}

static void DrawStageCard(const GameState &state, const Menu &menu, int index, float w, float h, float u)
{
    const MenuItem &item = menu.items[index];
    UiRect r = MenuItemRect(state, menu, index);
    int stage = item.stage;
    int seed = 70 + index;
    // 선택된 판은 밧줄에 매달린 채 앞으로 당겨진다: 바로 서고(기울기 0), 조금 커지고, 무게로 아래로 살짝 처진다.
    // 옆으로는 나오지 않고, 맨 나중에 그려 이웃 판 위에 놓인다(DrawStageSelect).
    glm::mat4 card = MenuItemFrame(state, menu, r, index, u);
    // 판을 매단 밧줄 두 가닥(판의 위 모서리 → 가로 밧줄).
    for (float side : {-0.32f, 0.32f})
    {
        glm::vec4 top = card * glm::vec4(side * r.w, -r.h * 0.5f, 0.0f, 1.0f);
        DrawRope(top.x, RopeYAt(top.x, w, h), top.x, top.y + 3.0f, u * 0.012f);
    }
    DrawPlank(card, r.w, r.h, item.locked ? WoodTone::Dark : WoodTone::Light, seed, true);
    // 판은 널빤지 네 장을 이은 그림이라, 한 줄에 한 가지씩 널빤지 안에 놓는다(이음선에 걸치지 않게).
    float hw = r.w * 0.5f, hh = r.h * 0.5f, row = r.h * 0.25f, inset = PlankTextInset(r.w, r.h, true), left = -hw + inset;
    glm::vec4 ink = item.locked ? glm::vec4(glm::vec3(UI_CREAM), 0.7f) : UI_INK;
    // 1줄: 큰 번호. 선택되면 번호 옆에 발자국.
    float numberSize = row * 0.78f;
    float numberWidth = InkMid(card, StageNumber(stage), left, -hh + row * 0.5f, numberSize, item.locked ? ink : UI_SCORCH_INK);
    if (selectEase[index] > 0.05f)
    {
        DrawIcon(card, static_cast<int>(UiImage::Paw), left + numberWidth + row * 0.45f, -hh + row * 0.5f, row * 0.55f * selectEase[index],
                 UI_INK, 20.0f);
    }
    // 2줄: 이름(판 폭에 맞춘다). 잠긴 판도 이름은 온전히 보인다.
    float nameSize = row * 0.42f, nameWidth = TextWidth(item.text, nameSize), maxWidth = r.w - inset * 2.0f;
    if (nameWidth > maxWidth) { nameSize *= maxWidth / nameWidth; }
    InkMid(card, item.text, left, -hh + row * 1.5f, nameSize, ink, TextAlign::Left);

    if (item.locked)
    {
        // 잠긴 판: 아래쪽 두 줄에만 널빤지 두 장을 X자로 덧대 못을 박는다(문장 없이 "막혔다"를 보여 준다).
        DrawLockPlanks(card, 0.0f, hh * 0.5f, r.w * 0.95f, row * 0.36f, seed, 22.0f);
        return;
    }
    // 3줄: 등장 동물 그림.
    AnimalType types[ANIMAL_TYPE_COUNT];
    int count = StageAnimalTypes(stage, types);
    float icon = std::min(row * 0.9f, (r.w - inset * 2.0f) / static_cast<float>(std::max(count, 1)) * 0.92f), gap = icon * 0.08f;
    float x0 = -(icon * static_cast<float>(count) + gap * static_cast<float>(count - 1)) * 0.5f;
    for (int i = 0; i < count; ++i) { DrawAnimalIcon(card, types[i], x0 + (icon + gap) * static_cast<float>(i), row * 0.5f - icon * 0.5f, icon); }
    // 4줄: 이 스테이지의 아기 세 마리(갈림길 순서. 저장에 구해 둔 아기는 웃는 얼굴, 아직이면 우는 얼굴). 최고 기록은 1줄 오른쪽.
    int rescued = stage < PLAY_STAGE_COUNT ? state.save.rescued[stage] : 0;
    float face = row * 0.66f;
    for (int i = 0; i < BABIES_PER_STAGE; ++i)
    {
        BabyKind baby;
        if (!StageBabyKind(stage, i, baby)) { continue; }
        DrawIcon(card, BabyFaceImage(baby, (rescued >> i) & 1), left + face * 0.5f + static_cast<float>(i) * face * 1.04f, row * 1.5f, face,
                 glm::vec4(1.0f), PlankTilt(seed * 3 + i, 8.0f));
    }
    float best = stage < PLAY_STAGE_COUNT ? state.save.bestTime[stage] : 0.0f;
    if (best > 0.0f)
    {
        char text[32];
        std::snprintf(text, sizeof(text), "%.1f초", static_cast<double>(best));
        float size = row * 0.3f; // 1줄 오른쪽(큰 번호 옆): 아래 줄의 아기 얼굴과 겹치지 않게.
        InkMid(card, text, hw - inset, -hh + row * 0.5f, size, UI_INK, TextAlign::Right);
    }
}

static void DrawCharacterCard(const GameState &state, const Menu &menu, int index, float u)
{
    const MenuItem &item = menu.items[index];
    UiRect r = MenuItemRect(state, menu, index);
    int seed = 90 + index;
    glm::mat4 card = MenuItemFrame(state, menu, r, index, u);
    DrawPlank(card, r.w, r.h, item.tone, seed, true);
    float faceX = -r.w * 0.29f, face = r.h * 0.75f;
    glm::vec4 tint = item.locked ? glm::vec4(1.0f, 1.0f, 1.0f, 0.48f) : glm::vec4(1.0f);
    DrawIcon(card, CharacterImage(item.character), faceX, 0.0f, face, tint);
    if (item.locked) { DrawLockPlanks(card, faceX, r.h * 0.09f, face * 0.72f, r.h * 0.12f, seed, 33.0f); }

    float size = r.h * 0.27f, labelX = -r.w * 0.04f;
    glm::vec4 ink = item.locked ? UI_CREAM : UI_INK;
    InkMid(card, item.text, labelX, item.locked ? -r.h * 0.15f : 0.0f, size, ink);
    if (item.locked)
    {
        // 구한 수: 웃는 아기 얼굴 작은 그림 + "n / 9".
        float baby = r.h * 0.26f;
        DrawIcon(card, BabyFaceImage(BabyKind::Gazelle, true), labelX + baby * 0.5f, r.h * 0.2f, baby);
        InkMid(card, RabbitRescueText(state.save), labelX + baby * 1.15f, r.h * 0.2f, r.h * 0.18f, UI_CREAM);
    }
    if (state.character == item.character)
    {
        DrawIcon(card, static_cast<int>(UiImage::Check), r.w * 0.35f, r.h * 0.26f, r.h * 0.23f);
    }
    if (selectEase[index] > 0.05f)
    {
        DrawIcon(card, static_cast<int>(UiImage::Paw), r.w * 0.35f, -r.h * 0.19f,
                 r.h * 0.32f * selectEase[index], item.locked ? UI_EMBER_LIGHT : UI_SCORCH_INK, 22.0f);
    }
}

void DrawStageSelect(const GameState &state)
{
    float w = static_cast<float>(state.framebufferWidth), h = static_cast<float>(state.framebufferHeight);
    float u = UiUnit(state.framebufferWidth, state.framebufferHeight);
    Menu menu = CurrentMenu(state);
    UpdateSelectEase(state, menu);
    DrawWarmShade(w, h, false, true, 1.0f);

    // 가로 밧줄(양 끝에서 가운데로 처진다).
    DrawRope(-10.0f, RopeYAt(0.0f, w, h), w * 0.5f, RopeYAt(w * 0.5f, w, h), u * 0.018f);
    DrawRope(w * 0.5f, RopeYAt(w * 0.5f, w, h), w + 10.0f, RopeYAt(w, w, h), u * 0.018f);
    // 왼쪽 위 작은 판.
    // 왼쪽 위: 토끼가 묻는다.
    const char *question = "어디로 달릴래?";
    float face = u * 0.1f, size = u * 0.042f;
    glm::mat4 bubble = DrawGuideBubble(state.character, u * 0.03f + face * 0.5f, h * 0.085f, face,
                                      TextWidth(question, size) + u * 0.07f, u * 0.085f, false, -1.5f);
    InkMid(bubble, question, 0.0f, 0.0f, size, UI_INK, TextAlign::Center);

    // 선택되지 않은 판을 먼저, 선택된 판을 맨 나중에 그려 앞으로 당겨진 판이 이웃 판 위에 놓이게 한다.
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int i = 0; i < menu.count; ++i)
        {
            if ((i == state.menuCursor) != (pass == 1)) { continue; }
            if (menu.items[i].card) { DrawStageCard(state, menu, i, w, h, u); }
            else if (menu.items[i].action == MenuAction::SelectCharacter) { DrawCharacterCard(state, menu, i, u); }
            else { DrawPostItem(state, menu, i, u); }
        }
    }
}

// ── 인트로 ──
void DrawIntro(const GameState &state)
{
    float w = static_cast<float>(state.framebufferWidth), h = static_cast<float>(state.framebufferHeight);
    float u = UiUnit(state.framebufferWidth, state.framebufferHeight);
    int stage = state.stageIndex;
    bool tutorial = stage == TUTORIAL_STAGE;
    bool record = state.playMode == PlayMode::Record;

    if (state.introLeft > COUNTDOWN_TIME)
    {
        // 왼쪽에 매단 짙은 판이 위에서 내려온다(처음 0.35초).
        float shown = INTRO_TIME + COUNTDOWN_TIME - state.introLeft;
        float drop = EaseOutBack(shown / 0.45f);
        DrawWarmShade(w, h, true, false, 0.7f * std::min(drop, 1.0f));
        float bw = u * 0.62f, bh = u * 0.28f;
        float cx = u * 0.05f + bw * 0.5f, cy = h * 0.32f + bh * 0.5f - (1.0f - drop) * h * 0.5f;
        glm::mat4 board = UiPivot(cx, cy, -2.0f + std::sin(UiTime() * 1.3f) * 0.6f);
        for (float side : {-0.34f, 0.34f})
        {
            glm::vec4 top = board * glm::vec4(side * bw, -bh * 0.5f, 0.0f, 1.0f);
            DrawRope(top.x, -4.0f, top.x, top.y + 4.0f, u * 0.014f);
        }
        DrawPlank(board, bw, bh, WoodTone::Dark, 60 + stage, true);
        if (record)
        {
            DrawIcon(board, static_cast<int>(UiImage::Flag), -bw * 0.36f, 0.0f, u * 0.13f, glm::vec4(1.0f), -10.0f);
        }
        else if (tutorial) { DrawIcon(board, static_cast<int>(UiImage::Paw), -bw * 0.36f, 0.0f, u * 0.15f, glm::vec4(0.95f, 0.85f, 0.7f, 1.0f), -15.0f); }
        else { InkMid(board, StageNumber(stage), -bw * 0.5f + PlankTextInset(bw, bh, true), 0.0f, u * 0.2f, UI_EMBER_LIGHT); }
        float textX = -bw * 0.17f, maxW = bw * 0.5f - PlankTextInset(bw, bh, true) - textX;
        std::string name = record ? EXTENSION_COPY.record : StageName(stage);
        std::string line = record ? RouteText(state.runSeed) : StageIntroText(stage);
        float nameSize = std::min(u * 0.075f, u * 0.075f * maxW / std::max(1.0f, TextWidth(name, u * 0.075f)));
        float lineSize = std::min(u * 0.032f, u * 0.032f * maxW / std::max(1.0f, TextWidth(line, u * 0.032f)));
        InkMid(board, name, textX, -bh * 0.12f, nameSize, UI_CREAM);
        InkMid(board, line, textX, bh * 0.2f, lineSize, UI_CREAM);
    }
    else
    {
        // 3·2·1: 숫자가 바뀔 때 크게 나타났다가 작아진다. 왼쪽 위 작은 판에 스테이지 이름.
        DrawWarmShade(w, h, true, false, 0.4f);
        glm::mat4 tag = UiPivot(u * 0.05f + u * 0.2f, h * 0.08f, -2.0f);
        DrawPlank(tag, u * 0.4f, u * 0.085f, WoodTone::Dark, 80);
        std::string label = record ? EXTENSION_COPY.record : (tutorial ? StageName(stage) : StageNumber(stage) + "  " + StageName(stage));
        InkMid(tag, label, 0.0f, 0.0f, u * 0.042f, UI_CREAM, TextAlign::Center);
        int number = std::max(1, static_cast<int>(std::ceil(state.introLeft)));
        float phase = state.introLeft - static_cast<float>(number - 1); // 1 → 0
        float size = u * 0.26f * (0.8f + 0.4f * phase * phase);
        float alpha = std::clamp(phase * 3.0f, 0.0f, 1.0f);
        glm::mat4 frame = UiPivot(w * 0.62f, h * 0.42f, (phase - 0.5f) * 12.0f);
        OutlinedLabel(frame, std::to_string(number), 0.0f, TextTopForCenter(0.0f, size), size, {glm::vec3(UI_EMBER), alpha});
    }
}

// ── 일시정지 ──
// 조작법 판 한 장: 키 그림 + 짧은 낱말.
static void DrawControlsBoard(float x, float y, float u)
{
    float bw = u * 0.42f, bh = u * 0.46f;
    glm::mat4 board = UiPivot(x + bw * 0.5f, y + bh * 0.5f, 2.0f);
    DrawPlank(board, bw, bh, WoodTone::Light, 55, true);
    float key = u * 0.055f, rowH = u * 0.072f, left = -bw * 0.5f + PlankTextInset(bw, bh, true), top = -bh * 0.5f + u * 0.05f;
    float wordX = left + TextWidth("Space", key * 0.44f) + key * 0.55f + u * 0.025f; // 가장 넓은 키(Space) 뒤에 낱말 열을 맞춘다.
    struct Row
    {
        const char *keys[2]; // 첫 키가 nullptr이면 마우스 그림.
        const char *word;
    };
    const Row rows[]{{{nullptr, nullptr}, "갈아타기"}, {{"A", "D"}, "좌우 이동"}, {{"Space", nullptr}, "능력"},
                     {{"P", nullptr}, "일시정지"},   {{"R", nullptr}, "다시"},       {{"M", nullptr}, "지도"}};
    for (int i = 0; i < 6; ++i)
    {
        float y0 = top + rowH * static_cast<float>(i), x0 = left;
        if (!rows[i].keys[0]) { DrawMouseIcon(board, x0, y0, key); }
        for (const char *k : rows[i].keys)
        {
            if (k) { x0 += DrawKey(board, k, x0, y0, key) + u * 0.008f; }
        }
        InkMid(board, rows[i].word, wordX, y0 + key * 0.46f, u * 0.04f, UI_INK);
    }
}

void DrawPauseMenu(const GameState &state)
{
    float w = static_cast<float>(state.framebufferWidth), h = static_cast<float>(state.framebufferHeight);
    float u = UiUnit(state.framebufferWidth, state.framebufferHeight);
    Menu menu = CurrentMenu(state);
    UpdateSelectEase(state, menu);
    DrawWarmShade(w, h, true, true, 1.1f);

    glm::mat4 title = UiPivot(u * 0.05f + u * 0.17f, h * 0.09f, -2.5f);
    DrawPlank(title, u * 0.34f, u * 0.095f, WoodTone::Dark, 33);
    InkMid(title, "일시정지", 0.0f, 0.0f, u * 0.05f, UI_CREAM, TextAlign::Center);

    DrawPostMenu(state, menu, u * 0.17f, h * 0.28f, h + u * 0.05f, u);
    DrawControlsBoard(std::max(w * 0.5f, u * 0.52f), h * 0.24f, u);
}

// ── 결과 ──
// 실패한 판의 마지막 피해 원인에 맞춘 토끼의 한마디. 원인이 없으면(디버그 등) nullptr.
static const char *FailLine(HurtCause cause)
{
    switch (cause)
    {
    // 착지 실패는 사거리(노란 원) 가장자리의 동물이나 뒤처지는 동물로 뛰어, 날아가는 동안 멀어졌을 때 난다.
    case HurtCause::MissedJump: return "더 가까운 애한테 뛰었어야지!";
    case HurtCause::Crack: return "균열은 가젤로 뛰어넘었어야지!";
    case HurtCause::Rock: return "바위는 들소로 부수고 갔어야지!";
    case HurtCause::Log: return "통나무는 옆으로 피했어야지!";
    case HurtCause::Fire: return "불길은 코끼리로 껐어야지!";
    case HurtCause::Water: return "강에선 하마를 탔어야지!";
    case HurtCause::Fork: return EXTENSION_COPY.forkFail;
    case HurtCause::Oncoming: return "마주 오는 애는 옆으로 피했어야지!";
    default: return nullptr;
    }
}

// 결과 판(board) 바로 아래에 토끼와 말풍선 한 줄. 판이 떨어진 뒤(0.5초부터) 나타난다.
static void DrawGuideLine(Character player, const UiRect &board, float u, const char *line, bool oops, float screenTime)
{
    if (screenTime < 0.5f) { return; }
    // 말풍선은 판보다 조금 넓게(오른쪽 말뚝 메뉴 앞까지) 둔다. 한 줄에 다 들어가지 않으면 가운데에 가까운 띄어쓰기에서 두 줄로 나눈다.
    float face = u * 0.13f, size = u * 0.038f, pad = u * 0.07f;
    float maxBubble = board.w + u * 0.08f - face * 1.06f;
    std::string first = line, second;
    if (TextWidth(first, size) + pad > maxBubble)
    {
        size_t best = std::string::npos, middle = first.size() / 2;
        for (size_t k = first.find(' '); k != std::string::npos; k = first.find(' ', k + 1))
        {
            if (best == std::string::npos || (k > middle ? k - middle : middle - k) < (best > middle ? best - middle : middle - best)) { best = k; }
        }
        if (best != std::string::npos)
        {
            second = first.substr(best + 1);
            first = first.substr(0, best);
        }
    }
    float textW = std::max(TextWidth(first, size), TextWidth(second, size));
    if (textW + pad > maxBubble) { size *= (maxBubble - pad) / textW; textW = maxBubble - pad; }
    bool twoLines = !second.empty();
    float bubbleH = twoLines ? u * 0.13f : u * 0.095f;
    float y = board.y + board.h + face * 0.62f + (twoLines ? u * 0.015f : 0.0f);
    glm::mat4 bubble = DrawGuideBubble(player, board.x + face * 0.5f, y, face, textW + pad, bubbleH, oops, -1.0f);
    if (!twoLines) { InkMid(bubble, first, 0.0f, 0.0f, size, UI_INK, TextAlign::Center); return; }
    InkMid(bubble, first, -textW * 0.5f, -size * 0.62f, size, UI_INK, TextAlign::Left);
    InkMid(bubble, second, -textW * 0.5f, size * 0.62f, size, UI_INK, TextAlign::Left);
}

static void DrawResultStamp(const glm::mat4 &board, const char *text, float x, float y, float u, float elapsed, const glm::vec4 &color)
{
    float k = std::clamp(elapsed / 0.18f, 0.0f, 1.0f);
    if (k <= 0.0f) { return; }
    glm::mat4 stamp = board * UiPivot(x, y, -8.0f, 1.32f - k * 0.32f);
    float size = u * 0.035f;
    InkMid(stamp, text, 0.0f, 0.0f, size, {glm::vec3(color), k}, TextAlign::Right);
}

void DrawResult(const GameState &state, float screenTime)
{
    float w = static_cast<float>(state.framebufferWidth), h = static_cast<float>(state.framebufferHeight);
    float u = UiUnit(state.framebufferWidth, state.framebufferHeight);
    bool success = state.resultSuccess;
    bool tutorial = state.stageIndex == TUTORIAL_STAGE;
    bool record = state.playMode == PlayMode::Record;
    Menu menu = CurrentMenu(state);
    UpdateSelectEase(state, menu);
    DrawWarmShade(w, h, true, false, 1.0f);

    // 왼쪽 큰 판: 위에서 툭 떨어져 매달린다.
    UiRect r = ResultBoardRect(h, u);
    float drop = EaseOutBack(screenTime / 0.4f);
    glm::mat4 board = UiPivot(r.CenterX(), r.CenterY() - (1.0f - drop) * h * 0.6f, -1.5f);
    for (float side : {-0.36f, 0.36f})
    {
        glm::vec4 top = board * glm::vec4(side * r.w, -r.h * 0.5f, 0.0f, 1.0f);
        DrawRope(top.x, -4.0f, top.x, top.y + 4.0f, u * 0.014f);
    }
    WoodTone tone = success ? WoodTone::Light : WoodTone::Dark;
    DrawPlank(board, r.w, r.h, tone, 7, true);
    glm::vec4 ink = success ? UI_INK : UI_CREAM;
    // 큰 판은 널빤지 네 장을 이은 그림이다. 한 줄에 한 가지씩, 줄 가운데(이음선 사이)에 놓는다.
    float hw = r.w * 0.5f, hh = r.h * 0.5f, row = r.h * 0.25f, inset = PlankTextInset(r.w, r.h, true), left = -hw + inset, right = hw - inset;
    auto rowCenter = [hh, row](int n) { return -hh + row * (static_cast<float>(n) + 0.5f); };
    auto inkCentered = [&board](const std::string &text, float x, float cy, float size, const glm::vec4 &color, TextAlign align)
    { return InkMid(board, text, x, cy, size, color, align); };

    std::string title = record ? EXTENSION_COPY.recordResult : (success ? (tutorial ? "훈련 끝" : "탈출 성공") : "탈출 실패");
    inkCentered(title, left, rowCenter(0), u * 0.085f, success ? UI_INK : UI_EMBER_LIGHT, TextAlign::Left);
    std::string place = tutorial ? StageName(state.stageIndex) : StageNumber(state.stageIndex) + "  " + StageName(state.stageIndex);

    char text[48];
    if (record)
    {
        // 2줄: 점수(크게). 3줄: 거리와 바퀴(왼쪽), 새 기록 도장 또는 최고 점수(오른쪽). 4줄: 길 번호.
        std::string score = ScoreText(state.score);
        float size = u * 0.115f;
        size *= std::min(1.0f, (right - left) / std::max(1.0f, TextWidth(score, size)));
        inkCentered(score, left, rowCenter(1), size, UI_EMBER_LIGHT, TextAlign::Left);
        float lineSize = u * 0.042f;
        float distanceWidth = inkCentered(DistanceText(RecordDistance(state)), left, rowCenter(2), lineSize, UI_CREAM, TextAlign::Left);
        inkCentered(LapText(RecordLap(state)), left + distanceWidth + lineSize * 0.6f, rowCenter(2), lineSize, UI_CREAM, TextAlign::Left);
        int best = state.save.recordScore[static_cast<int>(state.character)];
        if (IsNewRecord(state)) { DrawResultStamp(board, EXTENSION_COPY.newRecord, right, rowCenter(2), u, screenTime - 0.5f, UI_EMBER_LIGHT); }
        else if (best > 0)
        {
            std::string bestText = "최고 " + ScoreText(best);
            float bestSize = u * 0.034f;
            bestSize *= std::min(1.0f, (right - left) * 0.4f / std::max(1.0f, TextWidth(bestText, bestSize)));
            inkCentered(bestText, right, rowCenter(2), bestSize, UI_CREAM, TextAlign::Right);
        }
        inkCentered(RouteText(state.runSeed), left, rowCenter(3), u * 0.032f, UI_CREAM, TextAlign::Left);
        if (const char *line = FailLine(state.player.hurtCause)) { DrawGuideLine(state.character, r, u, line, true, screenTime); }
    }
    else if (success && !tutorial)
    {
        // 1줄: 제목, 오른쪽에 토끼 등장 도장.
        // 2줄: 이 스테이지의 아기 세 마리(갈림길 순서). 이번 판에 구한 아기는 우는 얼굴 위에 웃는 얼굴이 도장처럼 찍히고
        //      (0.3초 뒤부터 0.35초 간격), 지난 판에 구해 둔 아기는 조금 작은 웃는 얼굴, 못 구한 아기는 우는 얼굴 그대로.
        // 3줄: 클리어 시간(왼쪽)과 새 기록 도장 또는 최고 기록(오른쪽). 4줄: 스테이지 이름과 남은 하트.
        int saved = state.stageIndex < PLAY_STAGE_COUNT ? state.save.rescued[state.stageIndex] : 0;
        float face = row * 0.86f, step = face * 1.14f;
        int stamped = 0; // 지금까지 찍은 아기 수. 구한 아기끼리 차례로 찍히게 한다.
        for (int i = 0; i < state.babyCount; ++i)
        {
            const Baby &baby = state.babies[i];
            int fork = std::clamp(baby.leg - 1, 0, BABIES_PER_STAGE - 1);
            float cx = left + face * 0.5f + static_cast<float>(fork) * step, cy = rowCenter(1);
            float tilt = PlankTilt(fork * 5 + 1, 8.0f);
            if (baby.rescued)
            {
                float appear = 0.3f + 0.35f * static_cast<float>(stamped++);
                float k = std::clamp((screenTime - appear) / 0.18f, 0.0f, 1.0f);
                k = 1.0f - (1.0f - k) * (1.0f - k); // 도장: 빠르게 내려와 부드럽게 멈춘다(ease-out).
                if (k < 1.0f) { DrawIcon(board, BabyFaceImage(baby.kind, false), cx, cy, face, {1.0f, 1.0f, 1.0f, 1.0f - k}, tilt); }
                if (k > 0.0f)
                {
                    DrawIcon(board, BabyFaceImage(baby.kind, true), cx, cy, face * (1.7f - 0.7f * k), {1.0f, 1.0f, 1.0f, k},
                             tilt - 25.0f * (1.0f - k));
                }
            }
            else if ((saved >> fork) & 1) { DrawIcon(board, BabyFaceImage(baby.kind, true), cx, cy + face * 0.08f, face * 0.78f, glm::vec4(1.0f), tilt); }
            else { DrawIcon(board, BabyFaceImage(baby.kind, false), cx, cy, face, glm::vec4(1.0f), tilt); }
        }
        std::snprintf(text, sizeof(text), "%.1f초", static_cast<double>(state.time));
        inkCentered(text, left, rowCenter(2), u * 0.07f, UI_INK, TextAlign::Left);
        if (state.newRabbitUnlock)
        {
            DrawResultStamp(board, EXTENSION_COPY.rabbitUnlock, right, rowCenter(0), u, screenTime - 0.5f - 0.35f * static_cast<float>(stamped), UI_SCORCH_INK);
        }
        if (state.newRecord && screenTime > 1.4f)
        {
            // 새 기록: 불씨색 도장이 크게 찍혔다가 제자리로.
            float k = std::clamp((screenTime - 1.4f) / 0.15f, 0.0f, 1.0f);
            glm::mat4 stamp = board * UiPivot(right - u * 0.08f, rowCenter(2), -10.0f, 1.6f - 0.6f * k);
            OutlinedLabel(stamp, EXTENSION_COPY.newRecord, 0.0f, TextTopForCenter(0.0f, u * 0.04f), u * 0.04f, {glm::vec3(UI_EMBER), k});
        }
        else if (!state.newRecord && state.bestTime > 0.0f)
        {
            std::snprintf(text, sizeof(text), "최고 %.1f초", static_cast<double>(state.bestTime));
            inkCentered(text, right, rowCenter(2), u * 0.032f, UI_INK, TextAlign::Right);
        }
        int hearts = StartHp(state);
        for (int i = 0; i < hearts; ++i)
        {
            UiImage heart = i < state.player.hp ? UiImage::Heart : UiImage::HeartEmpty;
            DrawIcon(board, static_cast<int>(heart), right - u * 0.025f - static_cast<float>(hearts - 1 - i) * u * 0.055f, rowCenter(3), u * 0.05f);
        }
        inkCentered(place, left, rowCenter(3), u * 0.034f, ink, TextAlign::Left);
    }
    else if (success)
    {
        std::snprintf(text, sizeof(text), "%.1f초", static_cast<double>(state.time));
        inkCentered(text, left, rowCenter(1), u * 0.06f, UI_INK, TextAlign::Left);
        inkCentered(place, left, rowCenter(2), u * 0.034f, ink, TextAlign::Left);
        DrawGuideLine(state.character, r, u, "이제 실전이야!", false, screenTime);
    }
    else
    {
        float remain = std::max(0.0f, state.stageLength - state.player.position.z);
        float labelWidth = inkCentered("출구까지", left, rowCenter(1), u * 0.036f, UI_CREAM, TextAlign::Left);
        std::snprintf(text, sizeof(text), "%dm", static_cast<int>(std::lround(remain)));
        inkCentered(text, left + labelWidth + u * 0.025f, rowCenter(1), u * 0.085f, UI_CREAM, TextAlign::Left);
        for (int i = 0; i < StartHp(state); ++i)
        {
            DrawIcon(board, static_cast<int>(UiImage::HeartEmpty), left + u * 0.025f + static_cast<float>(i) * u * 0.06f, rowCenter(2), u * 0.05f);
        }
        inkCentered(place, left, rowCenter(3), u * 0.034f, ink, TextAlign::Left);
        // 큰 판 아래: 마지막 피해 원인을 토끼가 "아이고" 표정으로 짚어 준다.
        if (const char *line = FailLine(state.player.hurtCause)) { DrawGuideLine(state.character, r, u, line, true, screenTime); }
    }

    DrawPostMenu(state, menu, ResultPostX(w, h, u), h * 0.5f, h + u * 0.05f, u);
}
