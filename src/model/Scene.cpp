#include "model/Scene.h"
#include "fx/Particles.h"
#include "logic/Stage.h"
#include "model/Models.h"
#include "model/Props.h"
#include "model/Rabbit.h"
#include "model/Shadows.h"
#include "model/Sky.h"
#include "render/Renderer.h"

// 바닥·절벽을 그리는 z 범위. 불 위치 계산도 같은 범위를 쓴다.
static constexpr float WORLD_Z_START = -30.0f;
static constexpr float WORLD_Z_MARGIN = 40.0f;                      // 출구 뒤로 더 그리는 길이.
static constexpr float FLOOR_HALF_WIDTH = CANYON_HALF_WIDTH + 0.7f; // 절벽 안쪽 면이 들쭉날쭉하므로 조금 넓게 깐다.
// 절벽·구조물을 그리는 구간(추적점 기준). 안개가 카메라에서 95m쯤에서 가장 짙어지므로 그 너머는 그리지 않는다.
static constexpr float VISIBLE_BEHIND = 30.0f, VISIBLE_AHEAD = 120.0f;
static constexpr float MINIMAP_VISIBLE_BEHIND = 12.0f, MINIMAP_VISIBLE_AHEAD = 50.0f;

static std::vector<FireSpot> fireSpots; // 절벽 턱 위의 불타는 나무 위치(스테이지마다 다시 계산).
static int floorTextureOverride = -1;   // 0 이상이면 스테이지 값 대신 이 바닥 텍스처를 쓴다(전시 장면).

// 바닥·절벽을 그리는 z 끝. 스테이지 길이에 따라 달라진다.
static float WorldZEnd(const GameState &state)
{
    return state.stageLength + WORLD_Z_MARGIN;
}

static int FloorTextureIndex(const GameState &state)
{
    return floorTextureOverride >= 0 ? floorTextureOverride : CurrentStage(state).floorTexture;
}

// 재 덮인 땅(1번) 스테이지는 절벽 대신 불탄 나무가 줄지어 선 숲으로 그린다.
static WallStyle StageWallStyle(const GameState &state)
{
    return FloorTextureIndex(state) == 1 ? WallStyle::Forest : WallStyle::Canyon;
}

glm::vec3 WorldSkyColor(const GameState &state)
{
    return StageHorizonColor(state);
}

const std::vector<FireSpot> &WorldFireSpots()
{
    return fireSpots;
}

void BuildStageWorld(const GameState &state)
{
    // 바닥: 균열·강 자리를 비우고 조각으로 나눠 정점을 만든다(강은 DrawRiver가 강바닥을 따로 그린다).
    std::vector<FloorPiece> pieces;
    float z = WORLD_Z_START;
    for (const Obstacle &obstacle : state.obstacles)
    {
        float halfLength = 0.0f;
        if (obstacle.type == ObstacleType::Crack) { halfLength = obstacle.halfSize.z; }
        if (obstacle.type == ObstacleType::River) { halfLength = RIVER_HALF_LENGTH; }
        if (halfLength <= 0.0f)
        {
            continue;
        }
        pieces.push_back({z, obstacle.position.z - halfLength});
        z = obstacle.position.z + halfLength;
    }
    pieces.push_back({z, WorldZEnd(state)});
    BuildFloor(pieces, FLOOR_HALF_WIDTH);

    fireSpots = CanyonFireSpots(CANYON_HALF_WIDTH, WORLD_Z_START, WorldZEnd(state), StageWallStyle(state));
    BuildProps(state);
    AppendPropFireSpots(state, fireSpots);
}

void UpdateWorldEffects(const GameState &state, const glm::vec3 &focus, float dt)
{
    // 산불: 화면에 들어올 만한 범위의 나무와 통나무에서만 불꽃·연기를 낸다. 타이틀·결과 화면에서도 계속 탄다.
    auto visible = [&focus](float z) { return z > focus.z - 14.0f && z < focus.z + 48.0f; };
    for (const FireSpot &spot : fireSpots)
    {
        if (visible(spot.position.z)) { EmitFire(spot.position, spot.scale, dt); }
    }
    for (const Hazard &hazard : state.hazards)
    {
        if (hazard.broken || !visible(hazard.position.z)) { continue; }
        for (float offset : {-0.6f, 0.6f}) // 통나무 양쪽에서 탄다.
        {
            EmitFire(hazard.position + glm::vec3(offset * hazard.halfSize.x, hazard.halfSize.y * 2.0f, 0.0f), 0.55f, dt);
        }
    }
    // 불길 장벽: 타는 동안은 폭 전체에서 불꽃, 꺼진 뒤에는 연기만.
    for (const Obstacle &obstacle : state.obstacles)
    {
        if (obstacle.type != ObstacleType::FireWall || !visible(obstacle.position.z)) { continue; }
        for (int i = 0; i < 5; ++i)
        {
            float x = obstacle.position.x + (static_cast<float>(i) - 2.0f) * obstacle.halfSize.x * 0.42f;
            glm::vec3 position(x, 0.6f, obstacle.position.z);
            if (!obstacle.consumed) { EmitFire(position, 0.8f, dt); }
            else if (i % 2 == 0) { EmitSmoke(position, 1.0f, dt); }
        }
    }
    EmitEmbers(focus, dt);

    for (const Animal &animal : state.animals)
    {
        if (!visible(animal.position.z)) { continue; }
        // 코끼리 물 뿌리기: 코를 든 만큼 코끝에서 물줄기를 뿜는다.
        if (animal.type == AnimalType::Elephant && animal.abilityPose > 0.05f)
        {
            glm::vec3 direction;
            glm::vec3 tip = ElephantTrunkTip(animal, direction);
            EmitWater(tip, direction, 70.0f * animal.abilityPose, dt);
        }
        // 물보라: 물에 잠긴(헤엄치는) 동물 주위. 움직이는 동안 더 많이.
        if (animal.yOffset < -0.1f)
        {
            glm::vec3 surface(animal.position.x, WATER_LEVEL, animal.position.z);
            EmitSplash(surface, animal.waiting ? 4.0f : 16.0f, dt);
        }
    }

    // 흙먼지: 땅을 딛고 달리는 동물의 뒷발 쪽에서 흙 조각이 튄다. 능력으로 빨라진 동물은 더 많이.
    if (state.mode == GameMode::Playing)
    {
        for (const Animal &animal : state.animals)
        {
            if (animal.waiting || std::abs(animal.yOffset) > 0.05f || !visible(animal.position.z)) { continue; }
            bool boosted = state.player.abilityActive && animal.id == state.player.mountedAnimalId;
            float rate = (animal.type == AnimalType::Bison ? 12.0f : 8.0f) * (boosted ? 3.5f : 1.0f);
            EmitDust(animal.position - glm::vec3(0.0f, 0.0f, animal.halfSize.z * 0.8f), rate, dt);
        }
    }
}

void DrawWorld(const GameState &state, float time, bool decorations)
{
    const PlayerState &player = state.player;
    const StageDef &stage = CurrentStage(state);
    DrawFloor(FloorTextureIndex(state)); // 균열·강 자리는 비어 있다.
    for (const Obstacle &obstacle : state.obstacles)
    {
        if (obstacle.type == ObstacleType::Crack) { DrawCrackPit(obstacle, FLOOR_HALF_WIDTH); }
        if (obstacle.type == ObstacleType::River) { DrawRiver(obstacle, FLOOR_HALF_WIDTH, time); }
    }
    // 절벽은 보이는 구간만 그린다. 본 화면은 추적점 뒤 30m ~ 앞 120m(그 너머는 안개), 미니맵은 뒤 12m ~ 앞 50m.
    float focusZ = player.position.z;
    float visibleStart = focusZ - (decorations ? VISIBLE_BEHIND : MINIMAP_VISIBLE_BEHIND);
    float visibleEnd = focusZ + (decorations ? VISIBLE_AHEAD : MINIMAP_VISIBLE_AHEAD);
    DrawCanyonWalls(CANYON_HALF_WIDTH, WORLD_Z_START, WorldZEnd(state), stage.wallColor, StageWallStyle(state), visibleStart,
                    visibleEnd);
    DrawExitMarker(state.stageLength, CANYON_HALF_WIDTH);
    if (decorations) { DrawProps(state, time); } // 길가·절벽 위의 구조물(규칙과 무관한 장식).
    for (const Obstacle &obstacle : state.obstacles)
    {
        if (obstacle.type == ObstacleType::Rock) { DrawRockWall(obstacle, state.time); }
        if (obstacle.type == ObstacleType::FireWall) { DrawFireWall(obstacle, time, state.time); }
    }
    for (const Hazard &hazard : state.hazards)
    {
        if (!hazard.broken) { DrawBurningLog(hazard, time); }
    }
    for (const Animal &animal : state.animals)
    {
        bool boosted = player.abilityActive && animal.id == player.mountedAnimalId;
        DrawAnimal(animal, animal.id == state.hoveredAnimalId, boosted);
    }
    // 복귀 직후 무적 시간에는 원숭이를 깜빡여 알린다.
    bool blinkHidden = player.invincibleLeft > 0.0f && std::fmod(player.invincibleLeft * 10.0f, 2.0f) < 1.0f;
    if (!blinkHidden && player.position.y > -6.0f)
    {
        DrawPlayerCharacter(state, time);
    }
    // 훈련장: 안내하는 토끼가 원숭이 옆(화면 왼쪽 절벽 가장자리)을 함께 뛴다. 규칙·조준과는 관계없는 연출이다.
    if (state.stageIndex == TUTORIAL_STAGE)
    {
        DrawTutorialGuide(state.character, glm::vec3(CANYON_HALF_WIDTH - 0.7f, 0.0f, player.position.z + 1.2f), time);
    }
    // 바닥 그림자와 출구의 빛(반투명 목록에 넣는다). 미니맵(decorations = false)에서는 그리지 않는다.
    if (decorations)
    {
        DrawShadows(state, time);
        DrawExitLight(state, time);
    }
}

// ── 전시 장면 ──
static void AddShowcaseAnimal(GameState &state, AnimalType type, float x, float z, float pose, float legPhase, float yOffset)
{
    Animal animal;
    animal.id = static_cast<int>(state.animals.size());
    animal.type = type;
    animal.position = glm::vec3(x, 0.0f, z);
    const glm::vec3 halfSizes[ANIMAL_TYPE_COUNT]{{0.4f, 0.7f, 0.8f}, {0.55f, 0.85f, 1.1f}, {0.7f, 1.0f, 1.3f}, {0.65f, 0.6f, 1.2f}};
    animal.halfSize = halfSizes[static_cast<int>(type)];
    animal.abilityPose = pose;
    animal.legPhase = legPhase;
    animal.yOffset = yOffset;
    animal.waiting = false;
    state.animals.push_back(animal);
}

static void AddShowcaseObstacle(GameState &state, ObstacleType type, float z, const glm::vec3 &halfSize, bool consumed, float breakTime)
{
    Obstacle obstacle;
    obstacle.type = type;
    obstacle.position = glm::vec3(0.0f, 0.0f, z);
    obstacle.halfSize = halfSize;
    obstacle.consumed = consumed;
    obstacle.breakTime = breakTime;
    state.obstacles.push_back(obstacle);
}

void BuildShowcase(GameState &state, int floorTexture)
{
    floorTextureOverride = std::clamp(floorTexture, 0, FLOOR_TEXTURE_COUNT - 1);
    state.animals.clear();
    state.obstacles.clear();
    state.hazards.clear();
    state.time = 10.0f; // 장면이 멈춰 있으므로 꺼지는 불길은 이 시각 기준으로 절반쯤 옅어진 채 남는다.
    state.hoveredAnimalId = -1;

    // 앞에서부터: 통나무 → 동물 줄(가젤·들소·코끼리) → 균열 → 코를 든 코끼리·입을 벌린 하마 → 타는 불길
    //            → 강(헤엄치는 하마) → 꺼지는 불길 → 바위. 장애물은 z 오름차순이어야 바닥이 맞게 비워진다.
    Hazard log;
    log.position = glm::vec3(-1.4f, 0.0f, 8.0f);
    state.hazards.push_back(log);

    AddShowcaseAnimal(state, AnimalType::Gazelle, 2.6f, 12.0f, 0.0f, 0.8f, 0.0f);
    AddShowcaseAnimal(state, AnimalType::Bison, 0.4f, 12.0f, 0.0f, 2.0f, 0.0f);
    AddShowcaseAnimal(state, AnimalType::Elephant, -2.3f, 12.0f, 0.0f, 1.2f, 0.0f);
    AddShowcaseAnimal(state, AnimalType::Elephant, 0.3f, 21.0f, 1.0f, 0.4f, 0.0f);
    AddShowcaseAnimal(state, AnimalType::Hippo, 2.8f, 20.5f, 0.8f, 1.0f, 0.0f);
    AddShowcaseAnimal(state, AnimalType::Hippo, 0.8f, 31.0f, 0.0f, 2.4f, -SWIM_DEPTH);

    AddShowcaseObstacle(state, ObstacleType::Crack, 16.5f, {CANYON_HALF_WIDTH, 0.1f, 1.0f}, false, -1.0f);
    AddShowcaseObstacle(state, ObstacleType::FireWall, 25.5f, {CANYON_HALF_WIDTH, 1.2f, 0.5f}, false, -1.0f);
    AddShowcaseObstacle(state, ObstacleType::River, 31.0f, {CANYON_HALF_WIDTH, 0.5f, RIVER_HALF_LENGTH}, false, -1.0f);
    AddShowcaseObstacle(state, ObstacleType::FireWall, 37.5f, {CANYON_HALF_WIDTH, 1.2f, 0.5f}, true, state.time - FIRE_FADE_TIME * 0.5f);
    AddShowcaseObstacle(state, ObstacleType::Rock, 42.0f, {CANYON_HALF_WIDTH, 1.2f, 0.8f}, false, -1.0f);

    // 원숭이는 코를 내린 코끼리 등(높이 2.0) 위에 앉힌다.
    state.player = PlayerState{};
    state.player.mountedAnimalId = 2;
    state.player.position = state.animals[2].position + glm::vec3(0.0f, 2.0f, 0.0f);
    state.player.progress = 0.3f;
    BuildStageWorld(state);
}

void ShowcaseCamera(int view, glm::vec3 &eye, glm::vec3 &target)
{
    switch (view)
    {
    case 1: // 앞쪽(출구 쪽) 위에서 거꾸로: 동물의 얼굴과 물줄기, 불길 너머가 보인다.
        eye = glm::vec3(-3.0f, 8.0f, 50.0f);
        target = glm::vec3(0.0f, 0.5f, 22.0f);
        break;
    case 2: // 불길과 강을 낮은 각도로 가까이: 반투명 겹침과 물속 하마.
        eye = glm::vec3(-2.8f, 3.6f, 18.0f);
        target = glm::vec3(0.6f, 0.6f, 31.0f);
        break;
    case 3: // 코를 든 코끼리를 빛을 받는 앞쪽 왼편에서 가까이: 머리 → 코 3마디가 이어져 들리고 물줄기를 뿜는다.
        eye = glm::vec3(-3.5f, 2.7f, 18.0f);
        target = glm::vec3(0.4f, 1.8f, 22.0f);
        break;
    case 4: // 입을 벌린 하마를 앞쪽 옆에서 가까이: 아래턱·이빨·콧구멍.
        eye = glm::vec3(1.2f, 2.0f, 24.0f);
        target = glm::vec3(3.0f, 0.8f, 20.8f);
        break;
    default: // 뒤쪽 위에서 전체.
        eye = glm::vec3(1.5f, 12.5f, -4.0f);
        target = glm::vec3(0.0f, 0.0f, 25.0f);
        break;
    }
}
