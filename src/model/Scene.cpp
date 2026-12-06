#include "model/Scene.h"
#include "fx/Particles.h"
#include "logic/Stage.h"
#include "model/Babies.h"
#include "model/Junction.h"
#include "model/Models.h"
#include "model/Props.h"
#include "model/Rabbit.h"
#include "model/Shadows.h"
#include "model/Sky.h"
#include "model/Track.h"
#include "render/Renderer.h"

// 바닥·절벽을 그리는 z 범위. 불 위치 계산도 같은 범위를 쓴다.
static constexpr float WORLD_Z_START = -30.0f;
static constexpr float WORLD_Z_MARGIN = 40.0f;                      // 출구 뒤로 더 그리는 길이.
static constexpr float FLOOR_HALF_WIDTH = CANYON_HALF_WIDTH + 0.7f; // 절벽 안쪽 면이 들쭉날쭉하므로 조금 넓게 깐다.
// 절벽·구조물을 그리는 구간(추적점 기준). 안개가 카메라에서 95m쯤에서 가장 짙어지므로 그 너머는 그리지 않는다.
static constexpr float VISIBLE_BEHIND = 30.0f, VISIBLE_AHEAD = 120.0f;
static constexpr float MINIMAP_VISIBLE_BEHIND = 12.0f, MINIMAP_VISIBLE_AHEAD = 50.0f;

static constexpr float PROP_VISIBLE_BEHIND = 12.0f, PROP_VISIBLE_AHEAD = 90.0f; // DrawProps가 그리는 구간(Props.cpp와 같다).
// 지나온 구간을 그리지 않게 되는 거리: 갈림길에서 이만큼 지나면 카메라(플레이어 뒤 약 9m)도 지나온 구간의 길 띠
// (새 길 방향으로 10m 안)보다 20m 넘게 앞에 있어, 내려다보는 시선으로도 그 구간이 화면에 들어오지 않는다.
static constexpr float PASSED_LEG_DROP = 40.0f;
static constexpr float PASSED_SINK_TIME = 0.3f; // 꺾은 순간부터 지나온 구간의 안쪽 절벽을 땅속으로 가라앉히는 시간(초).
static constexpr float PASSED_SINK_DEPTH = 14.0f; // 그동안 가라앉히는 깊이(m). 가장 높은 절벽보다 깊게.
static constexpr float CLIP_BAND_HALF_WIDTH = 10.0f; // 구간의 길 띠 반폭: 바닥 + 절벽 두 층의 바깥 면까지.

static std::vector<FireSpot> fireSpots; // 절벽 턱 위의 불타는 나무 위치(스테이지마다 다시 계산).
static int floorTextureOverride = -1;   // 0 이상이면 스테이지 값 대신 이 바닥 텍스처를 쓴다(전시 장면).
static bool showcaseActive = false;     // --showcase 전시 장면 여부.
static int showcaseViewIndex = -1;      // --showcase 카메라 번호(검증 장면 분기용).
static std::vector<float> oncomerActiveStart; // 마주 오는 동물마다 active가 켜진 state.time(경고 띠 1초 표시용).
static constexpr float ONCOMER_WARN_TIME = 1.0f;
static constexpr float ONCOMER_WARN_LENGTH = 22.0f;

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

// 바닥 묶음 번호: 구간 leg의 길은 leg, 갈림길에서 고르지 않은 쪽 길의 미리 보기는 MAX_LEGS + leg.
static int PreviewFloorGroup(int leg)
{
    return MAX_LEGS + leg;
}

void BuildStageWorld(const GameState &state)
{
    oncomerActiveStart.clear();
    // 갈림길에서 옆으로 길이 열리는 자리의 절벽을 비운다(불 위치 계산보다 먼저: 빈 자리의 나무는 타지 않는다).
    WallGap gaps[MAX_LEGS * 2];
    SetWallGaps(gaps, JunctionWallGaps(state, gaps, MAX_LEGS * 2));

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
    // 구간마다 묶음을 나눈다: 구간 leg의 바닥은 [zStart + 반폭, zEnd + 반폭). 갈림길 가운데 네모(zJ ± 반폭)는 앞 구간이 깔고,
    // 그 네모는 갈림길 지점을 중심으로 돌려도 제자리이므로 다음 구간이 어느 쪽으로 꺾여도 이어진다.
    std::vector<FloorPiece> grouped;
    const int legCount = std::max(state.legCount, 1);
    for (int leg = 0; leg < legCount; ++leg)
    {
        float lo = leg == 0 ? -1.0e9f : state.legs[leg].zStart + FLOOR_HALF_WIDTH;
        float hi = leg == legCount - 1 ? 1.0e9f : state.legs[leg].zEnd + FLOOR_HALF_WIDTH;
        for (const FloorPiece &piece : pieces)
        {
            float a = std::max(piece.zStart, lo), b = std::min(piece.zEnd, hi);
            if (a < b) { grouped.push_back({a, b, leg}); }
        }
        // 미리 보기 길: 구멍 없이 안개 판까지(BRANCH_VIEW_LENGTH).
        if (leg >= 1)
        {
            float zJ = state.legs[leg].zStart;
            grouped.push_back({zJ + FLOOR_HALF_WIDTH, zJ + BRANCH_VIEW_LENGTH, PreviewFloorGroup(leg)});
        }
    }
    BuildFloor(grouped, FLOOR_HALF_WIDTH);

    const WallStyle style = StageWallStyle(state);
    fireSpots = CanyonFireSpots(CANYON_HALF_WIDTH, WORLD_Z_START, WorldZEnd(state), style);
    BuildProps(state);
    AppendPropFireSpots(state, style, fireSpots);
    // 갈림길 모퉁이(두 구간의 절벽이 서로의 길 띠에 걸려 그려지지 않는 자리)의 길 밖 불은 뺀다.
    for (int leg = 1; leg < legCount; ++leg)
    {
        float zJ = state.legs[leg].zStart;
        fireSpots.erase(std::remove_if(fireSpots.begin(), fireSpots.end(),
                                       [zJ](const FireSpot &spot)
                                       {
                                           return std::abs(spot.position.z - zJ) < JUNCTION_CORNER &&
                                                  std::abs(spot.position.x) > CANYON_HALF_WIDTH - 0.5f;
                                       }),
                        fireSpots.end());
    }
}

static glm::mat4 AnimalEmitterToLeg(const GameState &state, const Animal &animal)
{
    int leg = LegOf(state, animal.position.z);
    // 오른쪽부터 적용: 화면에 보이는 동물의 행렬로 월드에 놓고 → 조각이 저장될 구간의 좌표로 되돌린다.
    return glm::inverse(LegMatrix(state, leg)) * AnimalDrawBase(state, animal);
}

void UpdateWorldEffects(const GameState &state, const glm::vec3 &focus, float dt)
{
    // 산불: 화면에 들어올 만한 범위의 나무와 통나무에서만 불꽃·연기를 낸다. 타이틀·결과 화면에서도 계속 탄다.
    // 효과 조각은 내는 물체의 구간에서 생기고 그 구간의 행렬로 그린다(SetParticleLeg). 갈림길이 아직 정해지지 않은 구간은 내지 않는다.
    auto visible = [&focus, &state](float z)
    {
        if (z <= focus.z - 14.0f || z >= focus.z + 48.0f) { return false; }
        int leg = LegOf(state, z);
        if (!LegDecided(state, leg)) { return false; }
        SetParticleLeg(leg);
        return true;
    };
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
    EmitEmbers(state, focus, dt);

    for (const Animal &animal : state.animals)
    {
        if (!visible(animal.position.z)) { continue; }
        // 코끼리 물 뿌리기: 코를 든 만큼 코끝에서 물줄기를 뿜는다.
        if (animal.type == AnimalType::Elephant && animal.abilityPose > 0.05f)
        {
            glm::vec3 direction;
            glm::vec3 tip = ElephantTrunkTip(animal, direction);
            EmitWater(tip, direction, AnimalEmitterToLeg(state, animal), 70.0f * animal.abilityPose, dt);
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
            glm::vec3 rear = animal.position - glm::vec3(0.0f, 0.0f, animal.halfSize.z * 0.8f);
            EmitDust(rear, AnimalEmitterToLeg(state, animal), rate, dt);
        }
    }
}

// 이번 프레임에 그리는 구간 하나: 구간 행렬과 그릴 규칙 z 범위. preview면 갈림길에서 고르지 않은(또는 아직 고르지 않은)
// 쪽 길의 앞부분이다(바닥·절벽·낙석 더미만 그린다).
struct LegView
{
    glm::mat4 matrix;
    float zMin, zMax;
    int leg;
    bool preview;
    float xMin; // 이보다 -X 쪽은 그리지 않는다(지나온 구간의 건너편).
    float xMax; // 이 값 이상(+X 쪽)은 그리지 않는다(지나온 구간의 길 띠 밖).
};
static constexpr int MAX_LEG_VIEWS = MAX_CLIP_BANDS + 1;

// 그릴 구간을 고른다: 지금 구간 + 앞뒤 구간의 가까운 부분. 지나온 구간은 갈림길에서 PASSED_LEG_VISIBLE만,
// 정해지지 않은 갈림길 너머는 양쪽 길의 미리 보기만.
static int CollectLegViews(const GameState &state, float behind, float ahead, LegView views[MAX_LEG_VIEWS])
{
    int count = 0;
    const float focusZ = state.player.position.z;
    const int legCount = std::max(state.legCount, 1), playerLeg = LegOf(state, focusZ);
    auto add = [&](const glm::mat4 &matrix, float zMin, float zMax, int leg, bool preview, float xMin = -1.0e9f, float xMax = 1.0e9f)
    {
        if (count < MAX_LEG_VIEWS && zMin < zMax) { views[count++] = {matrix, zMin, zMax, leg, preview, xMin, xMax}; }
    };
    for (int leg = 0; leg < legCount; ++leg)
    {
        const TrackLeg &track = state.legs[leg];
        bool nearJunction = leg >= 1 && track.zStart > focusZ - behind - BRANCH_VIEW_LENGTH && track.zStart < focusZ + ahead;
        if (!LegDecided(state, leg))
        {
            // 아직 고르지 않은 갈림길: 양쪽 길을 미리 보기로만 그린다.
            for (int turn : {-1, 1})
            {
                if (nearJunction)
                {
                    add(BranchMatrix(state, leg, turn), track.zStart, track.zStart + BRANCH_VIEW_LENGTH, leg, true);
                }
            }
            break;
        }
        float zMin = leg == 0 ? -1.0e9f : track.zStart, zMax = leg == legCount - 1 ? 1.0e9f : track.zEnd;
        float lo = std::max(zMin, focusZ - behind), hi = std::min(zMax, focusZ + ahead);
        // 지나온 구간: 갈림길에서 PASSED_LEG_VISIBLE만. 왼쪽으로 꺾은 뒤에는 지나온 구간이 카메라 쪽(진행 방향의 왼쪽 뒤)에
        // 놓여, 그 구간의 건너편(-X) 절벽과 구조물이 카메라 바로 옆에서 화면 왼쪽을 덮는다. 그쪽은 길 바깥만 그리지 않는다.
        float xMin = -1.0e9f, xMax = 1.0e9f;
        if (leg < playerLeg)
        {
            // 범위는 갈림길에서 PASSED_LEG_VISIBLE로 고정하고 추적점 뒤 거리(behind)로 앞에서부터 깎지 않는다. 깎으면 꺾은 뒤
            // 옆에 보이던 지나온 절벽 덩어리가 하나씩 통째로 사라지고, 그 띠에 가려져 있던 새 구간의 덩어리가 튀어나온다.
            // 대신 플레이어가 갈림길에서 PASSED_LEG_DROP만큼 지나 이 구간이 카메라 뒤로 완전히 넘어간 뒤에 한꺼번에 그리지 않는다.
            if (focusZ > track.zEnd + PASSED_LEG_DROP) { continue; }
            lo = std::max(zMin, track.zEnd - PASSED_LEG_VISIBLE);
            hi = track.zEnd;
            // 길 띠(|x| < CLIP_BAND_HALF_WIDTH) 밖의 절벽 윗단·구조물은 꺾은 뒤 새 길 옆에 높이 솟아 새 길(통나무까지)을 가린다.
            // 그쪽은 그리지 않고 넘는 순간부터 가라앉힌다(DrawWorld).
            xMin = state.legs[leg + 1].turn < 0 ? -FLOOR_HALF_WIDTH : -CLIP_BAND_HALF_WIDTH;
            xMax = CLIP_BAND_HALF_WIDTH;
        }
        add(LegMatrix(state, leg), lo, hi, leg, false, xMin, xMax);
        if (nearJunction) // 고르지 않은 쪽 길.
        {
            add(BranchMatrix(state, leg, -track.turn), track.zStart, track.zStart + BRANCH_VIEW_LENGTH, leg, true);
        }
    }
    return count;
}

// 구간 views[index]를 그리는 동안의 거르기: 자기 z 범위 밖, 그리고 다른 구간의 길 띠 안에 들어가는 물체는 그리지 않는다.
static WorldClip MakeLegClip(const LegView views[], int count, int index)
{
    WorldClip clip;
    clip.enabled = true;
    clip.zMin = views[index].zMin;
    clip.zMax = views[index].zMax;
    clip.xMin = views[index].xMin;
    clip.xMax = views[index].xMax;
    clip.bandHalfWidth = CLIP_BAND_HALF_WIDTH;
    for (int i = 0; i < count && clip.bandCount < MAX_CLIP_BANDS; ++i)
    {
        if (i == index) { continue; }
        clip.bandInverse[clip.bandCount] = glm::inverse(views[i].matrix);
        clip.bandZMin[clip.bandCount] = views[i].zMin;
        clip.bandZMax[clip.bandCount] = views[i].zMax;
        ++clip.bandCount;
    }
    return clip;
}

int WorldLegClips(const GameState &state, bool decorations, glm::mat4 bases[], WorldClip clips[])
{
    LegView views[MAX_LEG_VIEWS];
    float behind = decorations ? VISIBLE_BEHIND : MINIMAP_VISIBLE_BEHIND, ahead = decorations ? VISIBLE_AHEAD : MINIMAP_VISIBLE_AHEAD;
    int count = CollectLegViews(state, behind, ahead, views);
    for (int i = 0; i < count; ++i)
    {
        bases[i] = views[i].matrix;
        clips[i] = MakeLegClip(views, count, i);
    }
    return count;
}

// 장애물·통나무처럼 규칙 좌표 하나로 정해지는 물체: 그 구간이 정해졌으면 그 구간의 행렬을 부모로 두고 true.
static bool UseLegOf(const GameState &state, float z)
{
    int leg = LegOf(state, z);
    if (!LegDecided(state, leg)) { return false; }
    SetWorldBase(LegMatrix(state, leg));
    return true;
}

// 마주 달려오는 동물과 바닥의 붉은 경고 띠 그리기.
// 어른 동물 모델을 구간 행렬 안에서 Y축 180° 돌려(-Z 방향) 달리는 위상으로 그리고, 머리 위에 붉은 경고 조각을 단다.
// active가 켜진 뒤 1초 동안 그 줄(x)의 바닥에 플레이어 쪽으로 뻗는 붉은 반투명 경고 띠(DrawTransparentQuad)를 그린다.
static void DrawOncomers(const GameState &state, float time, bool decorations)
{
    const size_t count = state.oncomers.size();
    if (count == 0) { return; }
    if (oncomerActiveStart.size() < count) { oncomerActiveStart.resize(count, -1.0f); }

    const float focusZ = state.player.position.z;
    const int legCount = std::max(state.legCount, 1);
    const glm::vec3 axisY(0.0f, 1.0f, 0.0f);

    for (size_t i = 0; i < count; ++i)
    {
        const Oncomer &oncomer = state.oncomers[i];
        if (oncomer.passed && !oncomer.active) { continue; }
        if (!oncomer.active) { oncomerActiveStart[i] = -1.0f; }
        else if (oncomer.activeTime >= 0.0f) { oncomerActiveStart[i] = oncomer.activeTime; }
        else if (oncomerActiveStart[i] < 0.0f || state.time < oncomerActiveStart[i]) { oncomerActiveStart[i] = state.time; }

        // 지나간 뒤에도 화면 뒤로 사라질 때까지 그린다.
        if (oncomer.position.z < focusZ - VISIBLE_BEHIND || oncomer.position.z > focusZ + VISIBLE_AHEAD) { continue; }
        int leg = std::clamp(LegOf(state, oncomer.position.z), 0, legCount - 1);
        if (!LegDecided(state, leg)) { continue; }

        const glm::mat4 legBase = LegMatrix(state, leg);
        // 오른쪽부터 적용: -Z를 보도록 Y축 180° 회전(R) → 마주 오는 동물 위치로 이동(T) → 구간 행렬(legBase).
        const glm::mat4 oncomerBase = legBase * glm::translate(glm::mat4(1.0f), oncomer.position) *
                                      glm::rotate(glm::mat4(1.0f), glm::radians(180.0f), axisY);
        SetWorldBase(oncomerBase);

        Animal proxy;
        proxy.type = oncomer.type;
        proxy.position = glm::vec3(0.0f);
        proxy.halfSize = oncomer.halfSize;
        proxy.legPhase = oncomer.legPhase;
        proxy.waiting = !oncomer.active;
        DrawAnimal(proxy, false, false);

        // 위험 표시: 머리 위 스스로 빛나는 붉은 느낌표(!), 어깨 붉은 경고 띠, 이마 붉은 빛.
        float blink = 0.75f + 0.25f * std::sin(time * 12.0f + static_cast<float>(i));
        const glm::vec3 dangerRed(1.0f, 0.10f * blink, 0.08f * blink);
        const glm::vec3 dangerCore(1.0f, 0.42f, 0.16f);
        float topY = AnimalBackHeight(oncomer.type);
        float crestY = oncomer.type == AnimalType::Bison ? topY + 0.44f : topY + 0.14f;
        float bob = 0.09f * std::sin(time * 9.0f + static_cast<float>(i));
        DrawGlowCube(glm::mat4(1.0f), {0.0f, crestY, 0.48f}, {0.62f, 0.12f, 0.36f}, dangerRed); // 등·어깨 위 붉은 경고 조각.
        DrawGlowCube(glm::mat4(1.0f), {0.0f, crestY + 0.42f + bob, 0.72f}, {0.18f, 0.18f, 0.18f}, dangerCore); // ! 점.
        DrawGlowCube(glm::mat4(1.0f), {0.0f, crestY + 0.86f + bob, 0.72f}, {0.20f, 0.54f, 0.20f}, dangerRed);  // ! 막대.

        // 경고 띠: active가 켜진 뒤 1초 동안 그 줄(x) 바닥에 플레이어(-Z) 쪽으로 뻗는 반투명 사각형.
        if (decorations && oncomer.active && !oncomer.passed && oncomerActiveStart[i] >= 0.0f)
        {
            float warnElapsed = state.time - oncomerActiveStart[i];
            if (warnElapsed >= 0.0f && warnElapsed < ONCOMER_WARN_TIME)
            {
                float fade = warnElapsed < 0.75f ? 1.0f : (1.0f - (warnElapsed - 0.75f) / 0.25f);
                float pulse = 0.78f + 0.22f * std::sin(time * 18.0f);
                float alpha = 0.96f * fade * pulse;
                float legStartZ = leg == 0 ? WORLD_Z_START : state.legs[leg].zStart;
                float zFront = oncomer.position.z - 0.3f;
                float zBack = std::max(legStartZ, oncomer.position.z - ONCOMER_WARN_LENGTH);
                if (zFront > zBack + 0.5f)
                {
                    float x = oncomer.position.x;
                    float halfW = std::max(oncomer.halfSize.x * 1.45f, 0.90f);
                    const glm::vec2 uvs[4]{{0.0f, 0.58f}, {0.0f, 0.06f}, {1.0f, 0.06f}, {1.0f, 0.58f}};
                    SetWorldBase(legBase);
                    const glm::vec3 outer[4]{{x - halfW, 0.04f, zBack}, {x - halfW, 0.04f, zFront},
                                             {x + halfW, 0.04f, zFront}, {x + halfW, 0.04f, zBack}};
                    DrawTransparentQuad(outer, uvs, SkyTexture(SkyImage::Beam), {1.0f, 0.06f, 0.05f}, alpha, false, true);
                    float innerW = halfW * 0.42f;
                    const glm::vec3 inner[4]{{x - innerW, 0.048f, zBack}, {x - innerW, 0.048f, zFront},
                                             {x + innerW, 0.048f, zFront}, {x + innerW, 0.048f, zBack}};
                    DrawTransparentQuad(inner, uvs, SkyTexture(SkyImage::Beam), {1.0f, 0.65f, 0.20f}, alpha * 0.85f, false, true);
                }
            }
        }
    }
}

// 묘기 변환 행렬: 진행도 u = 1 - trickLeft / trickDuration으로 탄 캐릭터(원숭이·토끼)를 움직인다.
// DrawPlayerCharacter를 부르는 자리의 부모 행렬(PlayerDrawBase) 뒤에 곱해 모델 안쪽은 건드리지 않는다.
static glm::mat4 PlayerTrickMatrix(const PlayerState &player)
{
    if (player.trick == Trick::None || player.trickLeft <= 0.0f || player.trickDuration <= 0.0f)
    {
        return glm::mat4(1.0f);
    }
    const float u = std::clamp(1.0f - player.trickLeft / player.trickDuration, 0.0f, 1.0f);
    const glm::vec3 axisX(1.0f, 0.0f, 0.0f), axisY(0.0f, 1.0f, 0.0f), axisZ(0.0f, 0.0f, 1.0f);

    if (player.trick == Trick::Tumble)
    {
        // 덤블링: 등 위로 0.9m 포물선으로 떠오르며 몸 중심을 피벗으로 X축 한 바퀴(360°) 회전하고 내려앉는다.
        const glm::vec3 pivot = player.position + glm::vec3(0.0f, 0.35f, 0.0f);
        const float lift = 4.0f * u * (1.0f - u) * 0.9f;
        const float angle = 360.0f * u;
        // 오른쪽부터 적용: 캐릭터 중심을 원점으로 옮기고(T) → X축 360° 회전(Rx) → 0.9m 높이를 더해 되돌린다(T).
        return glm::translate(glm::mat4(1.0f), pivot + glm::vec3(0.0f, lift, 0.0f)) *
               glm::rotate(glm::mat4(1.0f), glm::radians(angle), axisX) *
               glm::translate(glm::mat4(1.0f), -pivot);
    }

    if (player.trick == Trick::Dance)
    {
        // 춤: 앞 72%는 좌우 흔들기(Z축 ±18°, 4박자)와 두 박자마다 통통 뛰기, 끝 28%는 제자리 한 바퀴 돌기(Y축 360°).
        const float pi = 3.14159265f;
        const float swayEnvelope = u < 0.72f ? 1.0f : std::clamp((1.0f - u) / 0.28f, 0.0f, 1.0f);
        const float sway = std::sin(u * 4.0f * pi) * 18.0f * swayEnvelope;
        const float hop = u < 0.72f ? std::abs(std::sin((u / 0.72f) * 2.0f * pi)) * 0.24f
                                    : std::sin(((u - 0.72f) / 0.28f) * pi) * 0.22f;
        const float spinT = std::clamp((u - 0.72f) / 0.28f, 0.0f, 1.0f);
        const float spinEase = spinT * spinT * (3.0f - 2.0f * spinT);
        const float spin = 360.0f * spinEase;
        const glm::vec3 seat = player.position;
        // 오른쪽부터 적용: 앉은 자리를 원점으로 옮기고(T) → 좌우 흔들기(Rz) → 제자리 한 바퀴 돌기(Ry) → 뜀 높이를 더해 되돌린다(T).
        return glm::translate(glm::mat4(1.0f), seat + glm::vec3(0.0f, hop, 0.0f)) *
               glm::rotate(glm::mat4(1.0f), glm::radians(spin), axisY) *
               glm::rotate(glm::mat4(1.0f), glm::radians(sway), axisZ) *
               glm::translate(glm::mat4(1.0f), -seat);
    }

    return glm::mat4(1.0f);
}

// 타이틀 3D 장면(V6, V7에서 배치를 다시 함): 원숭이와 아기 아홉 마리(토끼는 열렸을 때만)를 계단 위에 세운다.
// 타이틀 카메라(눈 = (2.5, 0.4, 출발점 - 5.5), 조금 왼쪽(-X)을 보며 23° 올려다봄)에서 왼쪽 메뉴 판·위 제목 판·오른쪽 표지판
// 사이(1280×720에서 화면 x 540~890, 800×600에서 320~610)에 무리가 들어오게 놓는다.
//  - 아기: 세 줄 계단(앞 3 · 가운데 3 · 뒤 3). 뒤로 갈수록 한 단씩(TITLE_STEP) 높고, 화면에서 가운데 줄 얼굴이 앞·뒷줄 얼굴
//    사이(반 칸)에 오도록 엇갈린다. 카메라가 비스듬해 같은 x라도 뒤에 있을수록 화면 왼쪽으로 밀리고 멀수록 좁아 보이므로,
//    줄마다 x를 따로 정했다(화면에서 앞·뒷줄은 같은 세로 줄, 가운데 줄은 그 사이. 간격 약 137px@720).
//  - 아기마다 저장(save.rescued[스테이지]의 비트)을 본다: 못 구한 아기는 주저앉아 울고, 구한 아기는 웃으며 춤춘다
//    (통통 뛰기 / 제자리 돌기 / 좌우로 몸 흔들기 / 앞발 들고 까딱이기 네 가지를 아기마다 다르게, 박자도 어긋나게).
//  - 원숭이: 맨 앞 낮은 턱(TITLE_LEDGE_Y)에 서서 키가 앞줄 얼굴 아래에 머문다. 다 못 구했으면 가장 가까운(앞줄 먼저) 우는 아기의
//    앞 아래로 옮겨 올려다보며 쓰다듬고, 아홉 마리를 다 구했으면 맨 앞 가운데에서 두 팔을 들고 환호한다.
//  - 토끼: 뒷단 뒤 한 단 더 높은 곳, 뒷줄 두 아기 사이.
// 인물 앞에 타이틀에서만 켜는 불빛(TitleFillLight)을 둔다.
static constexpr float TITLE_LEDGE_Y = 0.62f;  // 원숭이가 서는 맨 앞 낮은 턱의 윗면 높이(더 낮으면 화면 아래로 몸이 잘린다).
static constexpr float TITLE_DECK_Y = 1.15f;   // 앞줄 바위 턱 윗면 높이.
static constexpr float TITLE_STEP = 0.8f;      // 한 줄 뒤로 갈 때마다 높아지는 단(가운데 줄 +0.8, 뒷줄 +1.6, 토끼 +2.4).
static constexpr float TITLE_DECK_Z = 1.5f;    // 앞줄 바위 턱이 시작하는 z(그 앞은 낮은 턱).
static constexpr float TITLE_ROW_Z[3]{1.9f, 2.7f, 3.5f}; // 앞·가운데·뒷줄의 z.
static constexpr float TITLE_STEP_Z[3]{2.3f, 3.1f, 3.9f}; // 가운데 단·뒷단·토끼 단이 시작하는 z.
static constexpr float TITLE_BACK_Z = 4.5f;    // 계단의 뒤 끝 z.
static constexpr float TITLE_MONKEY_Z = 1.1f;  // 원숭이가 서는 낮은 턱의 z.
static constexpr float TITLE_SHIFT_X = 0.3f;   // 무리 전체를 +X(화면 왼쪽)로 옮기는 거리.

glm::vec3 TitleFillLight()
{
    return glm::vec3(TITLE_SHIFT_X, TITLE_DECK_Y + 1.8f, 0.6f); // 인물들 앞, 머리 위 높이(Sky.cpp가 불빛 후보로 넣는다).
}

// z 자리의 바닥 높이(낮은 턱 → 앞줄 턱 → 가운데 단 → 뒷단 → 토끼 단).
static float TitleFloorY(float z)
{
    if (z < TITLE_DECK_Z) { return TITLE_LEDGE_Y; }
    int steps = 0;
    for (float stepZ : TITLE_STEP_Z) { steps += z >= stepZ ? 1 : 0; }
    return TITLE_DECK_Y + TITLE_STEP * static_cast<float>(steps);
}

// 아기 자리(스테이지 s의 갈림길 i = 번호 s × 3 + i). x는 무리 좌표(+X가 화면 왼쪽). 춤 종류는 아기마다 다르게 정해 둔다.
struct TitleSpot
{
    float x, z, scale;
    int dance; // 0 통통 뛰기, 1 제자리 돌기, 2 좌우로 몸 흔들기, 3 앞발 들고 까딱이기.
};
// 스테이지 1의 셋은 앞줄, 2는 가운데 줄, 3은 뒷줄. 뒤로 갈수록 조금 크게 그려 멀어져도 얼굴 크기가 비슷하다.
// 앞줄은 뛰거나 앞발을 드는 춤(머리가 올라가 뒷줄 얼굴을 가린다) 대신 돌기·흔들기만 한다.
static const TitleSpot TITLE_BABY_SPOTS[BABY_KIND_COUNT]{
    {1.15f, TITLE_ROW_Z[0], 1.2f, 2}, {0.2f, TITLE_ROW_Z[0], 1.2f, 1}, {-0.82f, TITLE_ROW_Z[0], 1.2f, 2},    // 앞줄(뛰지 않는 춤)
    {1.53f, TITLE_ROW_Z[1], 1.28f, 3}, {0.45f, TITLE_ROW_Z[1], 1.28f, 1}, {-0.71f, TITLE_ROW_Z[1], 1.28f, 0}, // 가운데 줄
    {0.85f, TITLE_ROW_Z[2], 1.36f, 2}, {-0.44f, TITLE_ROW_Z[2], 1.36f, 0}, {-1.82f, TITLE_ROW_Z[2], 1.36f, 3}, // 뒷줄
};
static const glm::vec3 TITLE_MONKEY_HOME(0.94f, 0.0f, TITLE_MONKEY_Z); // 맨 앞 가운데 낮은 자리(화면에서 앞줄 첫째·둘째 아기 사이).
static const glm::vec3 TITLE_RABBIT_SPOT(-1.4f, 0.0f, 4.2f);

// 아기 자리 i에서 카메라 쪽을 보는 방향각(도). 모델은 +Z를 보므로 카메라까지의 (dx, dz)의 atan2.
static float TitleFaceCamera(const glm::vec3 &camera, float x, float z)
{
    return glm::degrees(std::atan2(camera.x - x, camera.z - z));
}

static void DrawTitleDiorama(const GameState &state, float time)
{
    const glm::vec3 axisX(1.0f, 0.0f, 0.0f), axisY(0.0f, 1.0f, 0.0f), axisZ(0.0f, 0.0f, 1.0f);
    const glm::vec3 rock(0.62f, 0.40f, 0.27f), rockTop(0.74f, 0.52f, 0.36f), rockShade(0.50f, 0.30f, 0.20f);
    const float deckY = TITLE_DECK_Y;
    // 무리 좌표계: 아래 자리 값은 모두 무리 좌표이고, 그릴 때 group(+X로 TITLE_SHIFT_X)을 맨 왼쪽에 곱한다.
    const glm::mat4 group = glm::translate(glm::mat4(1.0f), glm::vec3(TITLE_SHIFT_X, 0.0f, 0.0f));
    const glm::vec3 camera(2.5f - TITLE_SHIFT_X, 1.5f, state.player.position.z - 5.5f); // Sky.cpp TitleCamera의 눈(무리 좌표, 높이는 대략).

    // 1) 계단(바닥 y=0부터 쌓아 떠 보이지 않게 한다): 맨 앞 낮은 턱(원숭이) → 앞줄 턱 → 가운데 단 → 뒷단 → 토끼 단.
    //    단마다 몸통(rock)과 조금 넓은 윗면 판(rockTop)을 놓는다. 뒤 단일수록 조금 어둡게 해 층이 구별된다.
    SetWorldBase(glm::mat4(1.0f));
    const float width = 4.6f, ledgeZ0 = 0.5f;
    DrawCube(group, {0.0f, TITLE_LEDGE_Y * 0.5f, (ledgeZ0 + TITLE_DECK_Z) * 0.5f}, {width, TITLE_LEDGE_Y, TITLE_DECK_Z - ledgeZ0}, rockShade);
    DrawCube(group, {0.0f, TITLE_LEDGE_Y - 0.05f, (ledgeZ0 + TITLE_DECK_Z) * 0.5f}, {width + 0.1f, 0.1f, TITLE_DECK_Z - ledgeZ0 + 0.05f},
             rockTop * 0.92f);
    const float stepFrontZ[4]{TITLE_DECK_Z, TITLE_STEP_Z[0], TITLE_STEP_Z[1], TITLE_STEP_Z[2]};
    for (int row = 0; row < 4; ++row)
    {
        float top = deckY + TITLE_STEP * static_cast<float>(row);
        float z0 = stepFrontZ[row], depth = TITLE_BACK_Z - z0;
        float shade = 1.0f - 0.05f * static_cast<float>(row);
        DrawCube(group, {0.0f, top * 0.5f, z0 + depth * 0.5f}, {width - 0.1f * static_cast<float>(row), top, depth}, rock * shade);
        DrawCube(group, {0.0f, top - 0.06f, z0 + depth * 0.5f}, {width + 0.1f - 0.1f * static_cast<float>(row), 0.12f, depth + 0.1f},
                 rockTop * shade); // 단 윗면
    }

    // 2) 아기 아홉 마리: 저장에 구해 둔 아기는 웃으며 춤추고, 아직 못 구한 아기는 운다.
    bool rescued[BABY_KIND_COUNT]{};
    BabyKind kinds[BABY_KIND_COUNT]{};
    bool allRescued = true;
    for (int i = 0; i < BABY_KIND_COUNT; ++i)
    {
        int stage = i / BABIES_PER_STAGE, fork = i % BABIES_PER_STAGE;
        StageBabyKind(stage, fork, kinds[i]);
        rescued[i] = ((state.save.rescued[stage] >> fork) & 1) != 0;
        allRescued = allRescued && rescued[i];
    }
    for (int i = 0; i < BABY_KIND_COUNT; ++i)
    {
        const TitleSpot &spot = TITLE_BABY_SPOTS[i];
        const float phase = static_cast<float>(i) * 0.83f; // 아기마다 박자를 어긋나게.
        const float t = time * (0.92f + 0.03f * static_cast<float>(i % 3)) + phase;
        float yaw = TitleFaceCamera(camera, spot.x, spot.z);
        glm::vec3 position(spot.x, TitleFloorY(spot.z), spot.z);
        glm::mat4 dance(1.0f); // 춤 동작(아기 좌표계, 발바닥 가운데 기준).
        if (rescued[i])
        {
            switch (spot.dance)
            {
            case 0: position.y += 0.22f * std::abs(std::sin(t * 4.6f)); break; // 통통 뛰기.
            case 1:
            {
                // 제자리 돌기: 2초마다 0.6초 동안 한 바퀴(부드럽게 시작·멈춤).
                float u = std::fmod(t * 0.5f, 1.0f);
                float k = std::clamp(u / 0.3f, 0.0f, 1.0f);
                yaw += 360.0f * k * k * (3.0f - 2.0f * k);
                break;
            }
            case 2: // 좌우로 몸 흔들기: Z축으로 기울이며 옆으로 조금 옮긴다.
                position.x += 0.04f * std::sin(t * 3.6f);
                dance = glm::rotate(glm::mat4(1.0f), glm::radians(16.0f * std::sin(t * 3.6f)), axisZ);
                break;
            default:
                // 앞발 들고 까딱이기: 뒷발(z = -0.15) 둘레로 앞을 들어 올리고(Rx 음수 = 앞이 위로) 박자에 맞춰 까딱인다.
                // 오른쪽부터 적용: 뒷발이 원점에 오게 옮기고(T) → 들어 올리고(R) → 제자리로(T).
                dance = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, -0.15f)) *
                        glm::rotate(glm::mat4(1.0f), glm::radians(-26.0f - 8.0f * std::sin(t * 6.0f)), axisX) *
                        glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, 0.15f));
                break;
            }
        }
        // 오른쪽부터 적용: 크기(S) → 춤 동작(dance) → 카메라 쪽(+ 돌기) Y축 회전(R) → 자리로 이동(T) → 무리 옮기기(group).
        glm::mat4 model = group * glm::translate(glm::mat4(1.0f), position) * glm::rotate(glm::mat4(1.0f), glm::radians(yaw), axisY) *
                          dance * glm::scale(glm::mat4(1.0f), glm::vec3(spot.scale));
        DrawBaby(model, kinds[i], rescued[i], time + phase);
    }

    // 3) 원숭이: 다 못 구했으면 우는 아기를 달래고, 다 구했으면 환호한다.
    {
        glm::vec3 monkey = TITLE_MONKEY_HOME;
        float yaw = TitleFaceCamera(camera, monkey.x, monkey.z);
        if (!allRescued)
        {
            // 달랠 아기: 맨 앞 가운데(원숭이 자리)에서 가까울수록, 앞줄일수록(원숭이가 손이 닿는다) 먼저.
            int target = -1;
            float best = 1.0e9f;
            for (int i = 0; i < BABY_KIND_COUNT; ++i)
            {
                if (rescued[i]) { continue; }
                const TitleSpot &spot = TITLE_BABY_SPOTS[i];
                float cost = std::abs(spot.x - monkey.x) + 1.5f * (spot.z - TITLE_ROW_Z[0]);
                if (cost < best)
                {
                    best = cost;
                    target = i;
                }
            }
            const TitleSpot &spot = TITLE_BABY_SPOTS[target];
            // 원숭이는 언제나 맨 앞 낮은 턱에 남아(키가 앞줄 얼굴 아래라 얼굴을 가리지 않는다) 그 아기의 앞 아래로 옮긴다:
            // 카메라 눈에서 아기로 가는 선이 낮은 턱(z = TITLE_MONKEY_Z)을 지나는 x(화면에서 아기와 같은 세로 줄)에서
            // 0.42m(화면에서 반 칸) 카메라 반대쪽(-X). 그 자리에서 아기 쪽(+X)을 보면 얼굴이 카메라 쪽으로 향한다.
            float along = (TITLE_MONKEY_Z - camera.z) / (spot.z - camera.z);
            float sameColumnX = camera.x + (spot.x - camera.x) * along;
            monkey = glm::vec3(sameColumnX - 0.42f, 0.0f, TITLE_MONKEY_Z);
            // 카메라 쪽에서 아기 쪽으로 3분의 1만 돈다(아기는 위·뒤에 있어 다 돌면 등이 보인다. 걱정하는 얼굴이 카메라에 보이게).
            float towardBaby = glm::degrees(std::atan2(spot.x - monkey.x, spot.z - monkey.z));
            float towardCamera = TitleFaceCamera(camera, monkey.x, monkey.z);
            float diff = std::remainder(towardCamera - towardBaby, 360.0f);
            yaw = towardBaby + diff * 0.8f; // 거의 카메라를 보고 서서 아기 쪽으로 조금만 몸을 튼다.
        }
        // 오른쪽부터 적용: 크기(S) → 아기(또는 카메라) 쪽 Y축 회전(R) → 바닥 높이의 자리로 이동(T).
        glm::mat4 monkeyBase = group * glm::translate(glm::mat4(1.0f), glm::vec3(monkey.x, TitleFloorY(monkey.z) + 0.02f, monkey.z)) *
                               glm::rotate(glm::mat4(1.0f), glm::radians(yaw), axisY) *
                               glm::scale(glm::mat4(1.0f), glm::vec3(1.2f));
        SetWorldBase(monkeyBase);
        DrawMonkeyTitle(glm::vec3(0.0f), time, !allRescued);
    }

    // 4) 토끼(열렸을 때만): 뒷줄 오른쪽(-X) 끝에서 함께 뛴다.
    if (state.save.rabbitUnlocked)
    {
        const glm::vec3 &spot = TITLE_RABBIT_SPOT;
        // 오른쪽부터 적용: 크기(S) → 카메라 쪽 Y축 회전(R) → 뒷줄 단 위 자리(T).
        glm::mat4 rabbitBase = group * glm::translate(glm::mat4(1.0f), glm::vec3(spot.x, TitleFloorY(spot.z), spot.z)) *
                               glm::rotate(glm::mat4(1.0f), glm::radians(TitleFaceCamera(camera, spot.x, spot.z)), axisY) *
                               glm::scale(glm::mat4(1.0f), glm::vec3(1.15f));
        SetWorldBase(rabbitBase);
        DrawRabbitBuddy(glm::vec3(0.0f), time * 0.85f);
    }
    SetWorldBase(glm::mat4(1.0f));
}

// 꺾은 순간부터 지난 시간(초). 플레이어의 구간 번호가 하나 늘어난 순간의 state.time을 기억한다(복귀·재시작으로 줄면 지운다).
// 본 화면과 미니맵이 한 프레임에 두 번 불러도 같은 값을 돌려준다.
static float SecondsSinceTurn(const GameState &state)
{
    static int lastLegIndex = -1;
    static float turnTime = -1.0e9f;
    if (state.legIndex != lastLegIndex)
    {
        turnTime = (lastLegIndex >= 0 && state.legIndex == lastLegIndex + 1) ? state.time : -1.0e9f;
        lastLegIndex = state.legIndex;
    }
    return state.time - turnTime;
}

// ── 훈련장 안내자(사용자 지시 V6) ──
// 안내자는 플레이어가 탄 동물의 등, 마름모 대형의 뒤 꼭짓점(BackSeatOffset 2번, 훈련장에는 아기가 없다)에 작게 탄다.
// 플레이어가 점프하는 동안은 앞 동물에 남아 있다가, 플레이어가 새 동물에 내려앉으면 GUIDE_HOP_TIME 동안 포물선으로 폴짝 옮겨 탄다.
// 안내 종이가 떠 있거나 새 단계가 시작된 뒤 GUIDE_POINT_TIME 동안은 한 팔(앞발)을 들어 앞을 가리킨다.
static constexpr float GUIDE_HOP_TIME = 0.3f;
static constexpr float GUIDE_HOP_HEIGHT = 0.6f;
static constexpr float GUIDE_POINT_TIME = 1.6f;

// 안내자 크기: 등이 짧은 가젤에서는 작게 해 등 밖으로 나가지 않게 한다(원숭이·토끼 모델 크기의 배율).
static float GuideScale(AnimalType type)
{
    return type == AnimalType::Gazelle ? 0.52f : 0.66f;
}

// 안내자가 앉는 자리(동물 좌표 = 규칙 좌표): 원숭이 자리 + 뒤 꼭짓점. 가젤은 등이 짧아 조금 앞으로 당긴다.
static glm::vec3 GuideSeat(const Animal &mount)
{
    glm::vec3 seat = RiderPosition(mount) + BackSeatOffset(BackSeatsFor(mount.type), 2);
    if (mount.type == AnimalType::Gazelle) { seat.z += 0.06f; }
    return seat;
}

static void DrawGuideRider(const GameState &state, float time)
{
    // 본 화면과 미니맵이 한 프레임에 두 번 불러도 같은 결과가 되도록 상태는 state.time이 바뀔 때만 고친다.
    static int guideMount = -1;
    static glm::vec3 lastSeatWorld(0.0f), hopFromWorld(0.0f);
    static float hopStart = -1.0e9f, stepTime = -1.0e9f, lastTime = -1.0f;
    static TutorialStep lastStep = TutorialStep::None;
    const PlayerState &player = state.player;
    if (state.time < lastTime) // 다시 시작·복귀로 시간이 되돌아갔다.
    {
        guideMount = -1;
        hopStart = -1.0e9f;
        lastStep = TutorialStep::None;
    }
    if (state.time != lastTime)
    {
        if (state.tutorial.step != lastStep)
        {
            stepTime = state.time;
            lastStep = state.tutorial.step;
        }
        int current = player.isJumping ? -1 : player.mountedAnimalId;
        if (current >= 0 && current != guideMount)
        {
            // 앞 동물이 아직 있으면(점프로 갈아탔다) 옮겨 타며 뛰고, 없으면(피해 뒤 복귀로 무리가 새로 놓였다) 바로 앉힌다.
            bool hop = guideMount >= 0 && FindAnimal(state, guideMount) != nullptr;
            hopStart = hop ? state.time : -1.0e9f;
            hopFromWorld = lastSeatWorld;
            guideMount = current;
        }
        lastTime = state.time;
    }
    const Animal *mount = FindAnimal(state, guideMount);
    if (!mount || mount->yOffset < -3.0f) { return; }
    const glm::mat4 base = AnimalDrawBase(state, *mount);
    glm::vec3 seat = GuideSeat(*mount);
    lastSeatWorld = glm::vec3(base * glm::vec4(seat, 1.0f));
    float t = (state.time - hopStart) / GUIDE_HOP_TIME;
    bool hopping = t >= 0.0f && t < 1.0f;
    if (hopping)
    {
        // 앞 동물의 자리(월드)를 새 동물 좌표로 되돌려, 새 자리까지 포물선으로 옮긴다.
        glm::vec3 from = glm::vec3(glm::inverse(base) * glm::vec4(hopFromWorld, 1.0f));
        seat = glm::mix(from, seat, t);
        seat.y += 4.0f * t * (1.0f - t) * GUIDE_HOP_HEIGHT;
    }
    float pointing = 0.0f;
    if (state.tutorial.panelOpen) { pointing = 1.0f; }
    else if (state.time - stepTime < GUIDE_POINT_TIME) { pointing = std::clamp((GUIDE_POINT_TIME - (state.time - stepTime)) / 0.3f, 0.0f, 1.0f); }
    // 오른쪽부터 적용: 안내자 크기(S) → 등 위 자리로 이동(T) → 탄 동물의 구간 행렬(base).
    SetWorldBase(base * glm::translate(glm::mat4(1.0f), seat) * glm::scale(glm::mat4(1.0f), glm::vec3(GuideScale(mount->type))));
    DrawTutorialGuide(state.character, time, pointing, hopping);
}

void DrawWorld(const GameState &state, float time, bool decorations)
{
    const PlayerState &player = state.player;
    const StageDef &stage = CurrentStage(state);
    const int legCount = std::max(state.legCount, 1);
    // 1) 구간마다: 구간 행렬을 부모로 두고(SetWorldBase) 그 구간의 바닥 → 절벽 → 구조물을 그린다.
    //    절벽은 보이는 구간만 그린다. 본 화면은 추적점 뒤 30m ~ 앞 120m(그 너머는 안개), 미니맵은 뒤 12m ~ 앞 50m.
    float focusZ = player.position.z;
    float behind = decorations ? VISIBLE_BEHIND : MINIMAP_VISIBLE_BEHIND, ahead = decorations ? VISIBLE_AHEAD : MINIMAP_VISIBLE_AHEAD;
    LegView views[MAX_LEG_VIEWS];
    int viewCount = CollectLegViews(state, behind, ahead, views);
    for (int i = 0; i < viewCount; ++i)
    {
        const LegView &view = views[i];
        SetWorldBase(view.matrix);
        DrawFloor(FloorTextureIndex(state), view.preview ? PreviewFloorGroup(view.leg) : view.leg); // 균열·강 자리는 비어 있다.
        SetWorldClip(MakeLegClip(views, viewCount, i));
        DrawCanyonWalls(CANYON_HALF_WIDTH, WORLD_Z_START, WorldZEnd(state), stage.wallColor, StageWallStyle(state), view.zMin, view.zMax);
        if (view.preview)
        {
            SetWorldBase(view.matrix); // 거르기 끔: 낙석 더미는 길 끝을 덮어야 한다.
            DrawBranchBlock(state, view.leg);
            continue;
        }
        // 길가·절벽 위의 구조물(규칙과 무관한 장식). DrawProps는 추적점 기준 범위를 그리므로 이 구간과 겹칠 때만 부른다.
        bool propsInView = decorations && view.zMax > focusZ - PROP_VISIBLE_BEHIND && view.zMin < focusZ + PROP_VISIBLE_AHEAD;
        if (propsInView) { DrawProps(state, time); }
        // 지나온 구간에서 그리지 않는 쪽(왼쪽으로 꺾은 뒤 카메라를 가리는 건너편(-X)과 길 띠 밖의 절벽 윗단·구조물)이 넘는 순간
        // 한꺼번에 없어지지 않도록, 처음 0.3초 동안은 그쪽만 따로 땅속으로 가라앉히며 그린다(smoothstep으로 0 → 14m).
        float sinceTurn = SecondsSinceTurn(state);
        if ((view.xMin > -1.0e8f || view.xMax < 1.0e8f) && sinceTurn >= 0.0f && sinceTurn < PASSED_SINK_TIME)
        {
            float u = sinceTurn / PASSED_SINK_TIME;
            float drop = u * u * (3.0f - 2.0f * u) * PASSED_SINK_DEPTH;
            for (int part = 0; part < 2; ++part)
            {
                WorldClip sinking = MakeLegClip(views, viewCount, i);
                if (part == 0) { sinking.xMin = -1.0e9f; sinking.xMax = view.xMin; } // -X 쪽 바깥.
                else { sinking.xMin = view.xMax; sinking.xMax = 1.0e9f; }           // +X 쪽 바깥.
                if (sinking.xMin >= sinking.xMax) { continue; }
                // 오른쪽부터 적용: 아래로 내리고(T) → 구간 행렬.
                SetWorldBase(view.matrix * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -drop, 0.0f)));
                SetWorldClip(sinking);
                DrawCanyonWalls(CANYON_HALF_WIDTH, WORLD_Z_START, WorldZEnd(state), stage.wallColor, StageWallStyle(state), view.zMin, view.zMax);
                if (propsInView) { DrawProps(state, time); }
            }
        }
    }
    // 2) 갈림길의 바위(정면 절벽·쐐기·모퉁이)와 표지판: 들어오는 구간의 행렬로 그린다.
    for (int leg = 1; leg < legCount; ++leg)
    {
        float zJ = state.legs[leg].zStart;
        if (zJ < focusZ - behind - JUNCTION_CORNER || zJ > focusZ + ahead + JUNCTION_CORNER || !LegDecided(state, leg - 1)) { continue; }
        SetWorldBase(LegMatrix(state, leg - 1));
        DrawJunction(state, leg);
        if (!decorations) { continue; }
        // 표지판: 다가가는 갈림길은 제자리, 방금 꺾은 갈림길은 지나온 구간의 바깥 절벽과 같이 0.3초 동안 가라앉히고 뺀다.
        if (leg == state.legIndex + 1) { DrawForkSigns(state, leg, 0.0f); }
        else if (leg == state.legIndex)
        {
            float sinceTurn = SecondsSinceTurn(state);
            if (sinceTurn >= 0.0f && sinceTurn < PASSED_SINK_TIME)
            {
                float u = sinceTurn / PASSED_SINK_TIME;
                DrawForkSigns(state, leg, u * u * (3.0f - 2.0f * u) * PASSED_SINK_DEPTH);
            }
        }
    }
    if (LegDecided(state, legCount - 1))
    {
        SetWorldBase(LegMatrix(state, legCount - 1));
        DrawExitMarker(state.stageLength, CANYON_HALF_WIDTH);
    }
    // 3) 규칙의 물체: 물체마다 그 물체가 있는 구간의 행렬을 부모로 둔다(한 물체를 두 행렬로 나눠 그리지 않게).
    const bool titleDiorama = state.mode == GameMode::Title && !showcaseActive;
    for (const Obstacle &obstacle : state.obstacles)
    {
        if (!UseLegOf(state, obstacle.position.z)) { continue; }
        if (obstacle.type == ObstacleType::Crack) { DrawCrackPit(obstacle, FLOOR_HALF_WIDTH); }
        if (obstacle.type == ObstacleType::River) { DrawRiver(obstacle, FLOOR_HALF_WIDTH, time); }
        if (obstacle.type == ObstacleType::Rock) { DrawRockWall(obstacle, state.time); }
        if (obstacle.type == ObstacleType::FireWall) { DrawFireWall(obstacle, time, state.time); }
    }
    for (const Hazard &hazard : state.hazards)
    {
        if (!hazard.broken && UseLegOf(state, hazard.position.z)) { DrawBurningLog(hazard, time); }
    }
    if (titleDiorama)
    {
        DrawTitleDiorama(state, time);
    }
    else
    {
        for (const Animal &animal : state.animals)
        {
            bool boosted = player.abilityActive && animal.id == player.mountedAnimalId;
            SetWorldBase(AnimalDrawBase(state, animal)); // 구간 행렬 + 갈림길을 지난 순간의 꺾는 연출.
            DrawAnimal(animal, animal.id == state.hoveredAnimalId, boosted);
        }
        if (showcaseActive && showcaseViewIndex == 10)
        {
            GameState preview = state;
            preview.oncomers.clear();
            Oncomer o;
            o.type = AnimalType::Bison;
            o.position = glm::vec3(-1.1f, 0.0f, 14.0f);
            o.halfSize = glm::vec3(0.6f, 0.75f, 1.1f);
            o.legPhase = time * 11.0f;
            o.active = true;
            o.passed = false;
            preview.oncomers.push_back(o);
            DrawOncomers(preview, time, decorations);
        }
        else
        {
            DrawOncomers(state, time, decorations);
        }
        // 복귀 직후 무적 시간에는 원숭이를 깜빡여 알린다.
        bool blinkHidden = player.invincibleLeft > 0.0f && std::fmod(player.invincibleLeft * 10.0f, 2.0f) < 1.0f;
        if (!blinkHidden && player.position.y > -6.0f)
        {
            PlayerState trickPlayer = player;
            if (showcaseActive && showcaseViewIndex == 11)
            {
                trickPlayer.trick = Trick::Tumble;
                trickPlayer.trickDuration = 0.8f;
                trickPlayer.trickLeft = 0.8f - std::fmod(time, 0.8f);
            }
            else if (showcaseActive && showcaseViewIndex == 12)
            {
                trickPlayer.trick = Trick::Dance;
                trickPlayer.trickDuration = 1.6f;
                trickPlayer.trickLeft = 1.6f - std::fmod(time, 1.6f);
            }
            // 오른쪽부터 적용: 묘기 변환(PlayerTrickMatrix) → 탄 동물·구간 행렬(PlayerDrawBase).
            SetWorldBase(PlayerDrawBase(state) * PlayerTrickMatrix(trickPlayer));
            DrawPlayerCharacter(state, time); // 원숭이 또는 토끼(규칙 좌표로 그린다).
        }
        if (showcaseActive && (showcaseViewIndex == 7 || showcaseViewIndex == 8 || showcaseViewIndex == 9))
        {
            // 전시 검증용 아기 배치: 7 = 길가 우는 아기, 8 = 등에 1마리, 9 = 등에 3마리.
            GameState preview = state;
            preview.babyCount = 0;
            if (showcaseViewIndex == 7)
            {
                preview.babyCount = 2;
                preview.babies[0] = {BabyKind::Gazelle, 0, 0, {-2.4f, 0.0f, 10.2f}, false, -1.0f};
                preview.babies[1] = {BabyKind::Elephant, 0, 0, {2.4f, 0.0f, 9.6f}, false, -1.0f};
            }
            else if (showcaseViewIndex == 8)
            {
                preview.babyCount = 1;
                preview.babies[0] = {BabyKind::Gazelle, 0, 0, {-2.4f, 0.0f, 9.0f}, true, 1.0f};
            }
            else
            {
                preview.babyCount = 3;
                preview.babies[0] = {BabyKind::Lion, 0, 0, {-2.4f, 0.0f, 9.0f}, true, 1.0f};
                preview.babies[1] = {BabyKind::Zebra, 0, 0, {-2.4f, 0.0f, 9.5f}, true, 2.0f};
                preview.babies[2] = {BabyKind::Meerkat, 0, 0, {-2.4f, 0.0f, 10.0f}, true, 3.0f};
            }
            DrawBabies(preview, time);
        }
        else
        {
            DrawBabies(state, time);
        }
        // 길가 아기의 말풍선: 플레이 카메라를 향하는 판이라 플레이 중의 본 화면에서만(미니맵·전시·타이틀 제외) 그린다.
        if (decorations && !showcaseActive && state.mode == GameMode::Playing)
        {
            SetWorldBase(glm::mat4(1.0f));
            DrawBabyBubbles(state, time);
        }
        // 전시 장면 13: 원숭이 자세·표정 4가지(탑승·점프·피해·묘기)와 탄 토끼를 동물 등 높이의 받침 위에 나란히 놓는다.
        if (showcaseActive && showcaseViewIndex == 13)
        {
            SetWorldBase(glm::mat4(1.0f));
            const float xs[5]{1.6f, 0.6f, -0.4f, -1.4f, 2.7f};
            const MonkeyFace faces[4]{MonkeyFace::Normal, MonkeyFace::Normal, MonkeyFace::Hurt, MonkeyFace::Joy};
            for (int i = 0; i < 5; ++i)
            {
                DrawCube(glm::mat4(1.0f), {xs[i], 0.2f, 5.0f}, {0.8f, 0.4f, 0.9f}, glm::vec3(0.42f, 0.36f, 0.30f)); // 동물 등 대신 받침.
                glm::vec3 seat(xs[i], 0.4f, 5.0f);
                if (i < 4) { DrawMonkey(seat + glm::vec3(0.0f, i == 1 ? 0.25f : 0.0f, 0.0f), time, i == 1, faces[i]); }
                else { DrawRabbitRider(seat, time, false); }
            }
        }
        // 전시 장면 14·16(옆)·15(위): 네 동물(가젤·들소·코끼리·하마)을 z = 44부터 4.5m 간격으로(첫 갈림길 앞) 앞뒤로 세우고, 각 등에 원숭이 + 구한 아기 셋을
        // 마름모로 태운다(V5 마름모 대형 확인용). 동물은 다리를 멈춘 자세로 그린다.
        if (showcaseActive && showcaseViewIndex >= 14 && showcaseViewIndex <= 16)
        {
            GameState preview = state;
            preview.animals.clear();
            for (int i = 0; i < ANIMAL_TYPE_COUNT; ++i)
            {
                Animal animal = MakeAnimal(100 + i, static_cast<AnimalType>(i), -1.2f, 44.0f + 4.5f * static_cast<float>(i), 0.0f, 0);
                animal.waiting = false;
                preview.animals.push_back(animal);
            }
            const BabyKind babyTypes[3]{BabyKind::Giraffe, BabyKind::Rhino, BabyKind::Meerkat};
            for (const Animal &animal : preview.animals)
            {
                SetWorldBase(AnimalDrawBase(preview, animal)); // DrawBabies와 같은 구간 행렬.
                DrawAnimal(animal, false, false);
                DrawMonkey(RiderPosition(animal), time, false, MonkeyFace::Joy);
                preview.player = PlayerState{};
                preview.player.mountedAnimalId = animal.id;
                preview.player.position = RiderPosition(animal);
                preview.babyCount = 3;
                for (int k = 0; k < 3; ++k)
                {
                    preview.babies[k] = {babyTypes[k], 0, 0, animal.position, true, -10.0f + static_cast<float>(k)};
                }
                DrawBabies(preview, time);
            }
        }
        // 전시 장면(--showcase): 아기 9종의 우는 모습(z=5.0)과 웃는 모습(z=1.5)을 앞줄·뒷줄로 늘어놓는다(0.62m 간격).
        if (showcaseActive && (showcaseViewIndex == 5 || showcaseViewIndex == 6))
        {
            SetWorldBase(glm::mat4(1.0f));
            for (int i = 0; i < BABY_KIND_COUNT; ++i)
            {
                BabyKind kind = static_cast<BabyKind>(i);
                float x = 2.48f - 0.62f * static_cast<float>(i);
                DrawBaby(glm::translate(glm::mat4(1.0f), glm::vec3(x, 0.0f, 5.0f)), kind, false, time);
                DrawBaby(glm::translate(glm::mat4(1.0f), glm::vec3(x, 0.0f, 1.5f)), kind, true, time);
            }
        }
    }
    // 훈련장: 안내자(토끼, 토끼로 플레이하면 원숭이)가 플레이어 바로 뒤, 같은 동물의 등에 타고 간다. 규칙·조준과는 관계없는 연출이다.
    if (state.stageIndex == TUTORIAL_STAGE && state.mode != GameMode::Title) { DrawGuideRider(state, time); }
    // 바닥 그림자와 출구의 빛(반투명 목록에 넣는다). 미니맵(decorations = false)에서는 그리지 않는다.
    if (decorations)
    {
        if (!titleDiorama) { DrawShadows(state, time); } // 그림자마다 구간 행렬을 정한다.
        if (UseLegOf(state, state.stageLength)) { DrawExitLight(state, time); }
    }
    SetWorldBase(glm::mat4(1.0f));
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
    showcaseActive = true;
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
    showcaseViewIndex = view;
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
    case 5: // 아기 동물 9종 우는 모습(앞줄 z=5.0, +Z를 향함) 정면.
        eye = glm::vec3(0.0f, 1.3f, 9.4f);
        target = glm::vec3(0.0f, 0.4f, 5.0f);
        break;
    case 6: // 아기 동물 9종 웃는 모습(뒷줄 z=1.5, +Z를 향함) 정면.
        eye = glm::vec3(0.0f, 1.4f, 5.9f);
        target = glm::vec3(0.0f, 0.45f, 1.5f);
        break;
    case 7: // 길가에서 우는 아기(눈물방울 발광 표시 포함) 플레이어 접근 시점.
        eye = glm::vec3(0.8f, 3.2f, 4.5f);
        target = glm::vec3(-1.4f, 0.8f, 10.2f);
        break;
    case 8: // 구한 아기 1마리가 코끼리 등(원숭이 뒤)에 탄 모습.
    case 9: // 구한 아기 3마리가 코끼리 등(원숭이 뒤)에 한 줄로 탄 모습.
        eye = glm::vec3(0.8f, 3.8f, 9.6f);
        target = glm::vec3(-2.3f, 2.2f, 11.7f);
        break;
    case 10: // 마주 달려오는 동물과 바닥의 붉은 경고 띠.
        eye = glm::vec3(2.4f, 4.4f, 2.0f);
        target = glm::vec3(-1.1f, 1.0f, 13.0f);
        break;
    case 13: // 원숭이 자세·표정 4가지와 탄 토끼를 정면 조금 위에서 가까이.
        eye = glm::vec3(0.6f, 1.7f, 9.8f);
        target = glm::vec3(0.6f, 0.75f, 5.0f);
        break;
    case 14: // 가젤·들소 등의 마름모 대형을 옆(+X)에서 낮게: 아기 발이 등 윗면에 닿는지.
    case 16: // 코끼리·하마 등의 마름모 대형을 옆(+X)에서 낮게.
        eye = glm::vec3(3.9f, view == 14 ? 2.0f : 2.6f, view == 14 ? 46.25f : 55.25f);
        target = glm::vec3(-1.2f, view == 14 ? 1.3f : 1.7f, view == 14 ? 46.25f : 55.25f);
        break;
    case 15: // 네 동물 등의 마름모 대형을 바로 위에서: 네 자리가 등 안에 들어오는지.
        eye = glm::vec3(-1.2f, 24.0f, 50.65f);
        target = glm::vec3(-1.2f, 0.0f, 50.75f);
        break;
    case 11: // 묘기: 덤블링 중간 장면(코끼리 등 위 원숭이 가까이).
    case 12: // 묘기: 춤 중간 장면(코끼리 등 위 원숭이 가까이).
        eye = glm::vec3(0.4f, 3.3f, 9.8f);
        target = glm::vec3(-2.3f, 2.7f, 12.0f);
        break;
    default: // 뒤쪽 위에서 전체.
        eye = glm::vec3(1.5f, 12.5f, -4.0f);
        target = glm::vec3(0.0f, 0.0f, 25.0f);
        break;
    }
}
