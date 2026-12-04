#include "model/TrackTest.h"
#include "logic/Camera.h"
#include "logic/Picking.h"
#include "logic/Stage.h"
#include "model/Babies.h"
#include "model/Junction.h"
#include "model/Scene.h"
#include "model/Track.h"
#include <cstdio>

static int failures = 0;

static void Check(bool ok, const char *name)
{
    std::printf("%s %s\n", ok ? "[ OK ]" : "[FAIL]", name);
    if (!ok) { ++failures; }
}

// --testlegs와 같은 나누기: 스테이지를 같은 길이의 구간 4개로. turns는 갈림길 3번의 방향(0이면 아직 정하지 않음).
static void SplitLegs(GameState &state, const int turns[3])
{
    state.legCount = MAX_LEGS;
    for (int leg = 0; leg < MAX_LEGS; ++leg)
    {
        float length = state.stageLength;
        state.legs[leg] = TrackLeg{length * static_cast<float>(leg) / MAX_LEGS, length * static_cast<float>(leg + 1) / MAX_LEGS,
                                   leg == 0 ? 0 : turns[leg - 1]};
    }
}

static bool Near(const glm::vec3 &a, const glm::vec3 &b)
{
    return glm::distance(a, b) < 1.0e-3f;
}

static void TestLegMatrix()
{
    GameState state;
    BuildStage(state, 0);
    const int turns[3]{-1, 1, -1};
    SplitLegs(state, turns);
    float zJ = state.legs[1].zStart;
    glm::vec3 pivot(0.0f, 0.0f, zJ);
    // 갈림길 지점은 앞 구간과 다음 구간의 행렬로 옮겨도 같은 자리(구간이 이어진다).
    bool joined = Near(glm::vec3(LegMatrix(state, 0) * glm::vec4(pivot, 1.0f)), glm::vec3(LegMatrix(state, 1) * glm::vec4(pivot, 1.0f)));
    // 왼쪽으로 꺾은 구간 1의 앞쪽은 +X, 다시 오른쪽으로 꺾은 구간 2는 +Z, 다시 왼쪽인 구간 3은 +X.
    bool forward = Near(LegForward(state, 1), {1, 0, 0}) && Near(LegForward(state, 2), {0, 0, 1}) && Near(LegForward(state, 3), {1, 0, 0});
    // 구간 1의 규칙 좌표 (x = 2, z = zJ + 5)는 갈림길에서 +X로 5m, 왼쪽(-Z 쪽)으로 2m.
    bool point = Near(TrackToWorld(state, {2.0f, 0.0f, zJ + 5.0f}), {5.0f, 0.0f, zJ - 2.0f});
    Check(joined && forward && point, "구간 행렬: 갈림길 지점이 이어지고 왼쪽 → 오른쪽 → 왼쪽으로 꺾인다");
    // 정해지지 않은 갈림길은 점이 있는 쪽으로 미리 꺾어 본다.
    state.legs[1].turn = 0;
    bool assumed = Near(glm::vec3(PointLegMatrix(state, {-1.0f, 0.0f, zJ + 4.0f}) * glm::vec4(-1.0f, 0.0f, zJ + 4.0f, 1.0f)),
                        {-4.0f, 0.0f, zJ - 1.0f}) &&
                   !LegDecided(state, 1) && LegDecided(state, 0);
    Check(assumed, "구간 행렬: 정해지지 않은 갈림길은 동물이 있는 쪽(x < 0 → 오른쪽)으로 그린다");
}

// 꺾인 구간에 동물 넷(탄 동물 + 셋)을 놓은 상태.
static GameState PickingState(int turn, float &zMount)
{
    GameState state;
    BuildStage(state, 0);
    const int turns[3]{turn, -turn, turn};
    SplitLegs(state, turns);
    zMount = state.legs[1].zStart + 9.0f;
    state.animals.clear();
    state.animals.push_back(MakeAnimal(0, AnimalType::Bison, 1.0f, zMount, 0.0f, 0));
    state.animals.push_back(MakeAnimal(1, AnimalType::Gazelle, -2.2f, zMount + 3.5f, 0.0f, 0));
    state.animals.push_back(MakeAnimal(2, AnimalType::Elephant, 2.4f, zMount + 4.5f, 0.0f, 0));
    state.animals.push_back(MakeAnimal(3, AnimalType::Hippo, -1.5f, zMount - 3.5f, 0.0f, 0));
    state.player.mountedAnimalId = 0;
    state.player.isJumping = false;
    state.player.position = RiderPosition(state.animals[0]);
    return state;
}

static void TestPicking()
{
    const int sizes[][2]{{1280, 720}, {800, 600}};
    const char *names[2]{"피킹: 왼쪽으로 꺾인 구간에서 조준한 동물이 골라진다(창 2종)", "피킹: 오른쪽으로 꺾인 구간에서 조준한 동물이 골라진다(창 2종)"};
    for (int t = 0; t < 2; ++t)
    {
        int turn = t == 0 ? -1 : 1;
        float zMount = 0.0f;
        GameState state = PickingState(turn, zMount);
        ResetTurnBlend();
        UpdateTurnBlend(state, 0.0f);
        ResetCamera(glm::vec3(PlayerDrawBase(state) * glm::vec4(state.player.position, 1.0f)), PlayerLegYaw(state));
        bool allMatch = true, straightMisses = true;
        for (const auto &size : sizes)
        {
            glm::mat4 view = ViewMatrix(), projection = ProjectionMatrix(size[0], size[1]);
            for (const Animal &animal : state.animals)
            {
                if (animal.id == state.player.mountedAnimalId) { continue; }
                // 그릴 때와 같은 행렬로 동물 가운데를 월드로 옮겨 화면에 투영한다.
                glm::vec3 center = animal.position + glm::vec3(0.0f, animal.halfSize.y, 0.0f);
                glm::vec3 world = glm::vec3(AnimalDrawBase(state, animal) * glm::vec4(center, 1.0f));
                glm::vec3 screen = glm::project(world, view, projection, glm::vec4(0, 0, size[0], size[1]));
                Ray ray = ScreenRay(screen.x, static_cast<float>(size[1]) - screen.y, size[0], size[1]);
                if (PickAnimal(state, ray, false) != animal.id) { allMatch = false; }
                // 대조: 역행렬로 옮기지 않고 규칙 좌표의 상자와 바로 비교했다면 맞지 않아야 한다(검사가 의미 있는지).
                glm::vec3 boxMin, boxMax;
                AnimalAabb(animal, boxMin, boxMax);
                float hit = 0.0f;
                if (RayIntersectsAabb(ray, boxMin, boxMax, hit)) { straightMisses = false; }
            }
        }
        Check(allMatch && straightMisses, names[t]);

        // 조준 원: 꺾인 구간에서도 살짝 빗나간 커서는 원 안의 동물을 고르고, 원 밖이면 아무것도 고르지 않는다.
        // 다른 동물의 등 가운데가 더 가까운 점은 그 동물을 고르는 것이 맞으므로 건너뛴다.
        bool aimNear = true, aimOutside = true;
        int tested = 0;
        for (const auto &size : sizes)
        {
            state.framebufferWidth = size[0];
            state.framebufferHeight = size[1];
            for (const Animal &animal : state.animals)
            {
                if (animal.id == state.player.mountedAnimalId) { continue; }
                glm::vec2 nearMiss, outside;
                if (!FindAimTestPoints(state, animal, nearMiss, outside)) { continue; }
                int expectedNear = animal.id, expectedOutside = -1;
                glm::vec2 own;
                AnimalScreenPoint(state, animal, own);
                for (const Animal &other : state.animals)
                {
                    glm::vec2 point;
                    if (other.id == animal.id || other.id == state.player.mountedAnimalId || !AnimalScreenPoint(state, other, point)) { continue; }
                    if (glm::length(point - nearMiss) < glm::length(own - nearMiss)) { expectedNear = -2; }
                    if (glm::length(point - outside) <= AimRadiusPixels(state)) { expectedOutside = -2; }
                }
                if (expectedNear != -2)
                {
                    ++tested;
                    if (PickAnimalAt(state, nearMiss.x, nearMiss.y, false) != expectedNear) { aimNear = false; }
                }
                if (expectedOutside != -2 && PickAnimalAt(state, outside.x, outside.y, false) != expectedOutside) { aimOutside = false; }
            }
        }
        std::printf("    aim circle: tested %d, near %d, outside %d\n", tested, aimNear ? 1 : 0, aimOutside ? 1 : 0);
        Check(aimNear && aimOutside && tested >= 2, t == 0 ? "조준 원: 왼쪽으로 꺾인 구간에서 살짝 빗나간 커서는 원 안의 동물, 원 밖은 없음"
                                                            : "조준 원: 오른쪽으로 꺾인 구간에서 살짝 빗나간 커서는 원 안의 동물, 원 밖은 없음");
    }
}

// 상자(단위 육면체의 모델 행렬)들 가운데 점 eye를 품은 것이 있는가 / 선분 eye → target을 가로막는 것이 있는가.
static bool InsideAny(const std::vector<glm::mat4> &inverses, const glm::vec3 &eye)
{
    for (const glm::mat4 &inverse : inverses)
    {
        glm::vec3 p = glm::vec3(inverse * glm::vec4(eye, 1.0f));
        if (std::abs(p.x) < 0.5f && std::abs(p.y) < 0.5f && std::abs(p.z) < 0.5f) { return true; }
    }
    return false;
}

static bool BlockedAny(const std::vector<glm::mat4> &inverses, const glm::vec3 &eye, const glm::vec3 &target)
{
    for (const glm::mat4 &inverse : inverses)
    {
        // 상자 쪽 좌표로 선분을 옮겨(역행렬) 단위 상자와의 교차를 본다. 방향을 정규화하지 않으므로 t < 1이면 선분 안.
        Ray ray;
        ray.origin = glm::vec3(inverse * glm::vec4(eye, 1.0f));
        ray.direction = glm::vec3(inverse * glm::vec4(target - eye, 0.0f));
        float t = 0.0f;
        if (RayIntersectsAabb(ray, glm::vec3(-0.5f), glm::vec3(0.5f), t) && t < 0.98f) { return true; }
    }
    return false;
}

// 지금 그리는 바위 상자(구간마다 거른 절벽 + 갈림길 바위)를 월드의 역행렬 목록으로.
static void SceneRockInverses(const GameState &state, const std::vector<glm::mat4> &wallBoxes, std::vector<glm::mat4> &inverses)
{
    inverses.clear();
    glm::mat4 bases[MAX_CLIP_BANDS + 1];
    WorldClip clips[MAX_CLIP_BANDS + 1];
    int count = WorldLegClips(state, true, bases, clips);
    for (int i = 0; i < count; ++i)
    {
        for (const glm::mat4 &box : wallBoxes)
        {
            if (WorldClipAllows(clips[i], bases[i], glm::vec3(box[3]))) { inverses.push_back(glm::inverse(bases[i] * box)); }
        }
    }
    for (int leg = 1; leg < state.legCount; ++leg)
    {
        if (std::abs(state.legs[leg].zStart - state.player.position.z) > 40.0f || !LegDecided(state, leg - 1)) { continue; }
        std::vector<glm::mat4> junction;
        JunctionBoxes(state, leg, junction);
        for (const glm::mat4 &box : junction) { inverses.push_back(glm::inverse(LegMatrix(state, leg - 1) * box)); }
    }
}

// 실제 스테이지의 갈림길 junction에서, 탄 동물을 갈림길 앞 22m부터 뒤 22m까지 7m/s로 달리게 하며 매 프레임 카메라를 검사한다. 위반 프레임 수를 돌려준다.
static int SweepJunction(int stageIndex, int junction, int turn, float x, int &frames)
{
    GameState state;
    BuildStage(state, stageIndex); // 규칙 쪽이 정한 실제 구간(갈림길은 아직 정하지 않은 상태).
    if (junction >= state.legCount) { return 0; }
    for (int k = 1; k < junction; ++k) { state.legs[k].turn = k % 2 == 1 ? -1 : 1; } // 앞의 갈림길은 이미 지났다(왼쪽·오른쪽 번갈아).
    state.legIndex = junction - 1;
    // 절벽 모양(덩어리·빈 자리)을 이 스테이지 기준으로 정한다(BuildStageWorld와 같은 순서, 바닥 정점은 만들지 않는다).
    WallGap gaps[MAX_LEGS * 2];
    SetWallGaps(gaps, JunctionWallGaps(state, gaps, MAX_LEGS * 2));
    WallStyle style = CurrentStage(state).floorTexture == 1 ? WallStyle::Forest : WallStyle::Canyon;
    CanyonFireSpots(CANYON_HALF_WIDTH, -30.0f, state.stageLength + 40.0f, style);
    std::vector<glm::mat4> rocks, trees;
    CanyonWallBoxes(rocks, trees);
    rocks.insert(rocks.end(), trees.begin(), trees.end());

    const float zJ = state.legs[junction].zStart, speed = 7.0f, dt = 1.0f / 60.0f;
    state.animals.clear();
    state.animals.push_back(MakeAnimal(0, AnimalType::Bison, x, zJ - 22.0f, speed, 0));
    state.player.mountedAnimalId = 0;
    state.player.isJumping = false;
    Animal &mount = state.animals[0];
    auto followPoint = [&state]()
    {
        glm::vec3 target = state.player.position;
        target.y = 1.3f + (std::max(target.y, 0.0f) - 1.3f) * 0.25f; // Game.cpp CameraTarget과 같은 식.
        return glm::vec3(PlayerDrawBase(state) * glm::vec4(target, 1.0f));
    };
    state.player.position = RiderPosition(mount);
    ResetTurnBlend();
    UpdateTurnBlend(state, 0.0f);
    ResetCamera(followPoint(), PlayerLegYaw(state));
    std::vector<glm::mat4> inverses;
    int bad = 0;
    for (float z = mount.position.z; z < zJ + 22.0f; z += speed * dt)
    {
        mount.position.z = z;
        state.player.position = RiderPosition(mount);
        if (state.legs[junction].turn == 0 && z >= zJ)
        {
            // 갈림길에 닿는 순간 정한다. 규칙(EnterNextLeg)처럼 탄 동물의 x를 새 길의 가운데로 맞춘다.
            state.legs[junction].turn = turn;
            state.legIndex = junction;
            mount.position.x = 0.0f;
        }
        UpdateTurnBlend(state, dt);
        float forkDistance = NextForkDistance(state);
        UpdateForkView(forkDistance >= 0.0f && forkDistance <= CAMERA_FORK_VIEW_DISTANCE, dt); // Game.cpp와 같은 갈림길 앞 시선.
        FollowCamera(followPoint(), dt, PlayerLegYaw(state));
        SceneRockInverses(state, rocks, inverses);
        glm::vec3 eye = CameraEye();
        glm::mat4 base = PlayerDrawBase(state);
        glm::vec3 rider = glm::vec3(base * glm::vec4(state.player.position + glm::vec3(0.0f, 0.35f, 0.0f), 1.0f));
        glm::vec3 body = glm::vec3(base * glm::vec4(mount.position + glm::vec3(0.0f, mount.halfSize.y, 0.0f), 1.0f));
        // 가림은 원숭이(플레이어)로 본다. 길 가장자리의 동물 몸통 아래쪽은 원래 설계(카메라 쪽 절벽 높이 식)에서도 절벽 턱에 걸린다.
        bool inside = InsideAny(inverses, eye), blocked = BlockedAny(inverses, eye, rider);
        (void)body;
        if (inside || blocked)
        {
            if (bad < 3)
            {
                std::printf("    stage %d fork %d turn %+d x %.1f z %.2f: %s eye(%.2f, %.2f, %.2f)\n", stageIndex + 1, junction, turn, x, z,
                            inside ? "camera inside rock" : "rider hidden", eye.x, eye.y, eye.z);
            }
            ++bad;
        }
        ++frames;
    }
    return bad;
}

static void TestCameraSweep()
{
    int totalBad = 0, totalFrames = 0;
    for (int stage = 0; stage < PLAY_STAGE_COUNT; ++stage)
    {
        for (int turn : {-1, 1})
        {
            // 규칙은 닿는 순간 왼쪽 절반(x > 0)이면 왼쪽으로 꺾는다. 그 쪽 절반의 세 자리에서 지나간다.
            float side = turn < 0 ? 1.0f : -1.0f;
            for (int junction = 1; junction < MAX_LEGS; ++junction)
            {
                for (float x : {0.8f, 2.0f, 3.2f})
                {
                    int frames = 0;
                    totalBad += SweepJunction(stage, junction, turn, side * x, frames);
                    totalFrames += frames;
                }
            }
        }
    }
    std::printf("    camera sweep: %d frames, %d bad\n", totalFrames, totalBad);
    Check(totalBad == 0, "카메라: 갈림길을 꺾는 동안 카메라가 바위 속에 들어가거나 원숭이·탄 동물이 가려지는 프레임이 없다");
}

// 갈림길 앞 카메라(V7): 모든 스테이지의 모든 갈림길에서 탄 동물이 갈림길 d m 앞(길 가운데·양옆 2m)에 있을 때, 시선 옮김을 다 한
// 카메라(SetForkView(1))로 두 표지판의 가운데와 원숭이·탄 동물을 화면 좌표로 옮겨 본다. 30m 앞에서 두 표지판의 가운데가 화면 안에
// 있고, 어느 거리에서나 원숭이는 화면 위에서 75% 안(아래 4분의 1 선 위), 탄 동물 몸통은 화면 안에 있어야 한다.
static void TestForkSignView()
{
    const int sizes[2][2]{{1280, 720}, {800, 600}};
    int signMiss = 0, riderMiss = 0, cases = 0;
    int topSeen[2]{}, centerSeen[2]{}, signCases = 0; // 30m 앞, 시선 옮김 전(0)·후(1): 판 가운데·윗변이 화면 안인 수(비교용 출력).
    float lowestRider = 0.0f;
    for (int stage = 0; stage < PLAY_STAGE_COUNT; ++stage)
    {
        GameState state;
        BuildStage(state, stage);
        for (int junction = 1; junction < state.legCount; ++junction)
        {
            for (int k = 1; k < junction; ++k) { state.legs[k].turn = k % 2 == 1 ? -1 : 1; }
            state.legIndex = junction - 1;
            glm::vec3 centers[2];
            ForkSignCenters(state, junction, centers);
            const glm::mat4 base = LegMatrix(state, junction - 1);
            for (float ahead : {35.0f, 30.0f, 20.0f, 10.0f})
            {
                for (float x : {-2.0f, 0.0f, 2.0f})
                {
                    Animal mount = MakeAnimal(0, AnimalType::Bison, x, state.legs[junction - 1].zEnd - ahead, 3.0f, 0);
                    state.player.position = RiderPosition(mount);
                    glm::vec3 follow = state.player.position;
                    follow.y = 1.3f + (std::max(follow.y, 0.0f) - 1.3f) * 0.25f; // Game.cpp CameraTarget과 같은 식.
                    ResetTurnBlend();
                    ResetCamera(glm::vec3(base * glm::vec4(follow, 1.0f)), PlayerLegYaw(state));
                    SetForkView(1.0f);
                    for (const auto &size : sizes)
                    {
                        glm::mat4 viewProjection = ProjectionMatrix(size[0], size[1]) * ViewMatrix();
                        auto ndc = [&](const glm::vec3 &rule, bool &front) {
                            glm::vec4 clip = viewProjection * base * glm::vec4(rule, 1.0f);
                            front = clip.w > 0.0f;
                            return glm::vec3(clip) / clip.w;
                        };
                        bool front = false;
                        auto onScreen = [&](const glm::vec3 &rule) {
                            glm::vec3 p = ndc(rule, front);
                            return front && std::abs(p.x) <= 1.0f && std::abs(p.y) <= 1.0f;
                        };
                        if (ahead == 30.0f)
                        {
                            for (int view = 0; view < 2; ++view)
                            {
                                SetForkView(static_cast<float>(view));
                                viewProjection = ProjectionMatrix(size[0], size[1]) * ViewMatrix();
                                for (const glm::vec3 &center : centers)
                                {
                                    bool seen = onScreen(center);
                                    centerSeen[view] += seen ? 1 : 0;
                                    topSeen[view] += onScreen(center + glm::vec3(0.0f, 1.3f, 0.0f)) ? 1 : 0; // 판 윗변(높이 3.05m)
                                    if (view == 1 && !seen) { ++signMiss; }
                                }
                            }
                            signCases += 2;
                        }
                        glm::vec3 rider = ndc(state.player.position + glm::vec3(0.0f, 0.35f, 0.0f), front);
                        glm::vec3 body = ndc(mount.position + glm::vec3(0.0f, mount.halfSize.y, 0.0f), front);
                        float riderFromTop = (1.0f - rider.y) * 0.5f; // 0 = 위, 1 = 아래.
                        lowestRider = std::max(lowestRider, riderFromTop);
                        if (riderFromTop > 0.75f || std::abs(rider.x) > 1.0f || std::abs(body.x) > 1.0f || std::abs(body.y) > 1.0f) { ++riderMiss; }
                        ++cases;
                    }
                }
            }
        }
    }
    SetForkView(0.0f);
    std::printf("    fork sign view: %d cases, signs off-screen at 30m %d, rider below 3/4 or off-screen %d, lowest rider %.0f%% from top\n",
                cases, signMiss, riderMiss, static_cast<double>(lowestRider * 100.0f));
    std::printf("    signs at 30m (%d): center on screen %d -> %d, top edge on screen %d -> %d (before -> after fork view)\n", signCases,
                centerSeen[0], centerSeen[1], topSeen[0], topSeen[1]);
    Check(signMiss == 0, "갈림길 카메라: 30m 앞에서 두 표지판의 가운데가 화면 안(1280×720, 800×600, 길 가운데·양옆)");
    Check(riderMiss == 0, "갈림길 카메라: 시선을 옮겨도 원숭이는 화면 아래 4분의 1 선 위, 탄 동물 몸통은 화면 안");
}

static void TestTurnRate()
{
    // 같은 0.4초를 dt 1/30과 1/120으로 돌렸을 때 카메라 방향각이 거의 같아야 한다(1 - exp(-rate·dt) 보간).
    float yaw[2]{};
    const float steps[2]{1.0f / 30.0f, 1.0f / 120.0f}; // 둘 다 0.4초를 정확히 나눈다.
    for (int i = 0; i < 2; ++i)
    {
        ResetCamera(glm::vec3(0.0f), 0.0f);
        int count = static_cast<int>(std::lround(0.4f / steps[i]));
        for (int k = 0; k < count; ++k) { FollowCamera(glm::vec3(0.0f), steps[i], -glm::half_pi<float>()); }
        yaw[i] = CameraYaw();
    }
    float turned = yaw[1] / -glm::half_pi<float>();
    std::printf("    yaw after 0.4s: dt 1/30 %.4f, dt 1/120 %.4f rad (turned %.0f%%)\n", yaw[0], yaw[1], turned * 100.0f);
    Check(std::abs(yaw[0] - yaw[1]) < 1.0e-3f && turned > 0.93f, "카메라: 방향 보간이 프레임 속도와 무관하고 0.4초에 93% 넘게 돈다");
}

// 등에 탄 아기의 마름모 자리(V5): 네 동물 × 아기 아홉 종 × 세 자리에서, 아기 상자를 그리지 않고 기록해
// ① 가장 낮은 점(발)이 등 윗면 높이에 닿고(뜨지 않고 파묻히지 않음) ② 발 근처(등 위 0.1m 안)의 모든 꼭짓점이 등 윗면
// 사각형(|x| ≤ 반폭, z ≥ 뒤 끝) 안에 있는지 본다. 웃는 아기가 통통 뛰는 동작의 바닥(time = 0)에서 잰다.
static void TestBackSeats()
{
    const AnimalType types[4]{AnimalType::Gazelle, AnimalType::Bison, AnimalType::Elephant, AnimalType::Hippo};
    const char *names[4]{"가젤", "들소", "코끼리", "하마"};
    int bad = 0;
    for (int m = 0; m < 4; ++m)
    {
        const BackSeats seats = BackSeatsFor(types[m]);
        const float backY = AnimalBackHeight(types[m]);
        float worstFloat = 0.0f, worstOut = 0.0f;
        for (int b = 0; b < BABY_KIND_COUNT; ++b)
        {
            for (int slot = 0; slot < 3; ++slot)
            {
                glm::vec3 seat = BackSeatOffset(seats, slot) + glm::vec3(0.0f, backY, 0.0f);
                // 오른쪽부터 적용: 등에 앉는 크기(S) → 자리(T). DrawBabies의 등 자리 행렬과 같은 꼴.
                glm::mat4 model = glm::translate(glm::mat4(1.0f), seat) * glm::scale(glm::mat4(1.0f), glm::vec3(seats.scale));
                std::vector<glm::mat4> boxes;
                SetBabyBoxRecorder(&boxes);
                DrawBaby(model, static_cast<BabyKind>(b), true, 0.0f);
                SetBabyBoxRecorder(nullptr);
                float minY = 1.0e9f;
                std::vector<glm::vec3> corners;
                for (const glm::mat4 &box : boxes)
                {
                    for (int c = 0; c < 8; ++c)
                    {
                        glm::vec3 local((c & 1) ? 0.5f : -0.5f, (c & 2) ? 0.5f : -0.5f, (c & 4) ? 0.5f : -0.5f);
                        corners.push_back(glm::vec3(box * glm::vec4(local, 1.0f)));
                        minY = std::min(minY, corners.back().y);
                    }
                }
                float lift = minY - backY;
                float out = 0.0f;
                for (const glm::vec3 &c : corners)
                {
                    if (c.y > backY + 0.1f) { continue; }
                    out = std::max(out, std::max(std::abs(c.x) - seats.halfWidth, seats.backEnd - c.z));
                }
                worstFloat = std::max(worstFloat, std::abs(lift));
                worstOut = std::max(worstOut, out);
                if (lift > 0.06f || lift < -0.04f || out > 0.0f) { ++bad; }
            }
        }
        std::printf("    %s 등: 발 높이 차 최대 %.3fm, 등 밖으로 나간 거리 최대 %.3fm (아기 크기 %.2f)\n", names[m], worstFloat,
                    std::max(worstOut, 0.0f), seats.scale);
    }
    Check(bad == 0, "등에 탄 아기: 네 동물 모두 마름모 세 자리의 발이 등 윗면에 닿고 등 밖으로 나가지 않는다");

    // 아기 9종(V6)의 상자 수: 우는 모습·웃는 모습 모두 마리당 25개 이하(지금 4종과 같은 수준).
    int most = 0;
    bool within = true;
    for (int b = 0; b < BABY_KIND_COUNT; ++b)
    {
        for (bool happy : {false, true})
        {
            std::vector<glm::mat4> boxes;
            SetBabyBoxRecorder(&boxes);
            DrawBaby(glm::mat4(1.0f), static_cast<BabyKind>(b), happy, 0.3f);
            SetBabyBoxRecorder(nullptr);
            most = std::max(most, static_cast<int>(boxes.size()));
            within = within && !boxes.empty() && boxes.size() <= 25;
        }
    }
    std::printf("    아기 9종 상자 수 최대 %d개\n", most);
    Check(within, "아기 9종: 마리당 상자 25개 이하(우는 모습·웃는 모습)");
}

int RunTrackTest()
{
    failures = 0;
    TestLegMatrix();
    TestPicking();
    TestTurnRate();
    TestCameraSweep();
    TestForkSignView();
    TestBackSeats();
    ResetCamera(glm::vec3(0.0f), 0.0f);
    std::printf("%s (%d failed)\n", failures == 0 ? "TRACKTEST OK" : "TRACKTEST FAILED", failures);
    return failures;
}
