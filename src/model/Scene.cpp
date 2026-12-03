#include "model/Scene.h"
#include "fx/Particles.h"
#include "model/Models.h"
#include "render/Renderer.h"

// 바닥·절벽을 그리는 z 범위. 불 위치 계산도 같은 범위를 쓴다.
static constexpr float WORLD_Z_START = -30.0f;
static constexpr float WORLD_Z_MARGIN = 40.0f;                      // 출구 뒤로 더 그리는 길이.
static constexpr float FLOOR_HALF_WIDTH = CANYON_HALF_WIDTH + 0.7f; // 절벽 안쪽 면이 들쭉날쭉하므로 조금 넓게 깐다.

static std::vector<FireSpot> fireSpots; // 절벽 턱 위의 불타는 나무 위치(스테이지마다 다시 계산).

// 바닥·절벽을 그리는 z 끝. 스테이지 길이에 따라 달라진다.
static float WorldZEnd(const GameState &state)
{
    return state.stageLength + WORLD_Z_MARGIN;
}

void BuildStageWorld(const GameState &state)
{
    // 바닥: 균열 자리를 비우고 조각으로 나눠 정점을 만든다.
    std::vector<FloorPiece> pieces;
    float z = WORLD_Z_START;
    for (const Obstacle &obstacle : state.obstacles)
    {
        if (obstacle.type != ObstacleType::Crack)
        {
            continue;
        }
        pieces.push_back({z, obstacle.position.z - obstacle.halfSize.z});
        z = obstacle.position.z + obstacle.halfSize.z;
    }
    pieces.push_back({z, WorldZEnd(state)});
    BuildFloor(pieces, FLOOR_HALF_WIDTH);

    fireSpots = CanyonFireSpots(CANYON_HALF_WIDTH, WORLD_Z_START, WorldZEnd(state));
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
    EmitEmbers(focus, dt);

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

void DrawWorld(const GameState &state, float time)
{
    const PlayerState &player = state.player;
    DrawFloor(); // 균열 자리는 비어 있다.
    for (const Obstacle &obstacle : state.obstacles)
    {
        if (obstacle.type == ObstacleType::Crack) { DrawCrackPit(obstacle, FLOOR_HALF_WIDTH); }
    }
    DrawCanyonWalls(CANYON_HALF_WIDTH, WORLD_Z_START, WorldZEnd(state));
    DrawExitMarker(state.stageLength, CANYON_HALF_WIDTH);
    for (const Obstacle &obstacle : state.obstacles)
    {
        if (obstacle.type == ObstacleType::Rock) { DrawRockWall(obstacle, state.time); }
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
        DrawMonkey(player.position, time, player.isJumping);
    }
}
