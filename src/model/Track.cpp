#include "model/Track.h"

static constexpr float TELEPORT_DISTANCE = 2.0f; // 한 프레임에 z가 이보다 많이 바뀌면 순간 이동(꺾는 연출 없음).

int LegOf(const GameState &state, float z)
{
    for (int leg = 0; leg < state.legCount; ++leg)
    {
        if (z < state.legs[leg].zEnd) { return leg; }
    }
    return std::max(state.legCount - 1, 0);
}

// 갈림길 하나의 회전: 갈림길 지점 pivotZ를 중심으로 y축으로 돈다.
static glm::mat4 PivotTurn(float pivotZ, int turn)
{
    // 화면 오른쪽이 -X이므로, 오른쪽(turn = +1)으로 꺾으면 +Z가 -X를 향하게 y축으로 -90° 돈다.
    float angle = glm::radians(-90.0f * static_cast<float>(turn));
    glm::vec3 pivot(0.0f, 0.0f, pivotZ); // 갈림길 지점(규칙 좌표).
    // 오른쪽부터 적용: 갈림길을 원점으로 옮기고(T(-p)) → 돌리고(R) → 되돌린다(T(p)) (실습14 Around).
    return glm::translate(glm::mat4(1.0f), pivot) * glm::rotate(glm::mat4(1.0f), angle, glm::vec3(0.0f, 1.0f, 0.0f)) *
           glm::translate(glm::mat4(1.0f), -pivot);
}

glm::mat4 LegMatrix(const GameState &state, int leg)
{
    glm::mat4 matrix(1.0f);
    int last = std::clamp(leg, 0, std::max(state.legCount - 1, 0));
    for (int k = 1; k <= last; ++k)
    {
        // 앞 구간들의 행렬(부모)에 이 갈림길의 회전을 오른쪽에 붙인다: 구간 k의 물체에는 갈림길 k의 회전이 먼저 적용된다.
        matrix = matrix * PivotTurn(state.legs[k].zStart, state.legs[k].turn);
    }
    return matrix;
}

glm::vec3 TrackToWorld(const GameState &state, const glm::vec3 &trackPosition)
{
    return glm::vec3(LegMatrix(state, LegOf(state, trackPosition.z)) * glm::vec4(trackPosition, 1.0f));
}

glm::vec3 LegForward(const GameState &state, int leg)
{
    return glm::normalize(glm::vec3(LegMatrix(state, leg) * glm::vec4(0.0f, 0.0f, 1.0f, 0.0f)));
}

bool LegDecided(const GameState &state, int leg)
{
    int last = std::clamp(leg, 0, std::max(state.legCount - 1, 0));
    for (int k = 1; k <= last; ++k)
    {
        if (state.legs[k].turn == 0) { return false; }
    }
    return true;
}

glm::mat4 BranchMatrix(const GameState &state, int leg, int turn)
{
    int k = std::clamp(leg, 1, std::max(state.legCount - 1, 1));
    return LegMatrix(state, k - 1) * PivotTurn(state.legs[k].zStart, turn);
}

glm::mat4 PointLegMatrix(const GameState &state, const glm::vec3 &trackPosition)
{
    int leg = LegOf(state, trackPosition.z);
    if (LegDecided(state, leg)) { return LegMatrix(state, leg); }
    // 정해지지 않은 갈림길부터는 점이 있는 쪽으로 꺾는다고 친다(왼쪽 = +X 절반).
    int side = trackPosition.x >= 0.0f ? -1 : 1;
    glm::mat4 matrix(1.0f);
    for (int k = 1; k <= leg; ++k)
    {
        int turn = state.legs[k].turn != 0 ? state.legs[k].turn : side;
        matrix = matrix * PivotTurn(state.legs[k].zStart, turn);
    }
    return matrix;
}

float MatrixYaw(const glm::mat4 &matrix)
{
    // matrix의 셋째 열 = 규칙 좌표의 +Z(진행 방향)가 월드에서 가리키는 방향.
    return std::atan2(matrix[2][0], matrix[2][2]);
}

// ── 꺾는 연출 ──
struct TurnBlend
{
    int animalId = -1;
    bool valid = false;
    int leg = 0;
    float z = 0.0f;
    glm::vec3 visualWorld{0}; // 지난 프레임에 보인 월드 자리(연출 포함).
    float visualYaw = 0.0f;   // 지난 프레임에 보인 방향각(연출 포함).
    glm::vec3 offset{0};      // 구간이 바뀐 순간의 (옛 자리 - 새 자리). 남은 시간에 따라 0으로 줄어든다.
    float yawDelta = 0.0f;    // 구간이 바뀐 순간의 (옛 방향 - 새 방향).
    float left = 0.0f;        // 남은 연출 시간(초).
};
static std::vector<TurnBlend> turnBlends; // 현재 장면의 동물마다 한 칸.

static TurnBlend *FindTurnBlend(int animalId)
{
    for (TurnBlend &blend : turnBlends)
    {
        if (blend.animalId == animalId) { return &blend; }
    }
    return nullptr;
}

static float WrapAngle(float angle)
{
    const float pi = glm::pi<float>();
    while (angle > pi) { angle -= 2.0f * pi; }
    while (angle < -pi) { angle += 2.0f * pi; }
    return angle;
}

// 남은 비율(1 → 0)을 부드럽게: 처음과 끝이 느린 곡선(smoothstep).
static float BlendWeight(const TurnBlend &blend)
{
    float w = std::clamp(blend.left / TURN_BLEND_TIME, 0.0f, 1.0f);
    return w * w * (3.0f - 2.0f * w);
}

void ResetTurnBlend()
{
    turnBlends.clear();
}

void UpdateTurnBlend(const GameState &state, float dt)
{
    turnBlends.erase(std::remove_if(turnBlends.begin(), turnBlends.end(),
                                    [&state](const TurnBlend &blend) { return !FindAnimal(state, blend.animalId); }),
                     turnBlends.end());
    for (const Animal &animal : state.animals)
    {
        if (animal.id < 0) { continue; }
        TurnBlend *entry = FindTurnBlend(animal.id);
        if (!entry)
        {
            turnBlends.push_back(TurnBlend{animal.id});
            entry = &turnBlends.back();
        }
        TurnBlend &blend = *entry;
        glm::mat4 matrix = PointLegMatrix(state, animal.position);
        glm::vec3 world = glm::vec3(matrix * glm::vec4(animal.position, 1.0f));
        float yaw = MatrixYaw(matrix);
        int leg = LegOf(state, animal.position.z);
        bool teleport = std::abs(animal.position.z - blend.z) >= TELEPORT_DISTANCE;
        if (blend.valid && leg != blend.leg && !teleport)
        {
            // 구간이 바뀐 순간: 지난 프레임에 보인 자리·방향에서 시작해 새 자리·방향으로 옮겨 간다.
            blend.offset = blend.visualWorld - world;
            blend.yawDelta = WrapAngle(blend.visualYaw - yaw);
            blend.left = TURN_BLEND_TIME;
        }
        else if (!blend.valid || teleport) { blend.left = 0.0f; }
        else { blend.left = std::max(0.0f, blend.left - dt); }
        float e = BlendWeight(blend);
        blend.visualWorld = world + blend.offset * e;
        blend.visualYaw = yaw + blend.yawDelta * e;
        blend.leg = leg;
        blend.z = animal.position.z;
        blend.valid = true;
    }
}

glm::mat4 AnimalDrawBase(const GameState &state, const Animal &animal)
{
    glm::mat4 matrix = PointLegMatrix(state, animal.position);
    const TurnBlend *entry = FindTurnBlend(animal.id);
    if (!entry) { return matrix; }
    const TurnBlend &blend = *entry;
    float e = BlendWeight(blend);
    if (e <= 0.0f) { return matrix; }
    glm::vec3 pivot = glm::vec3(matrix * glm::vec4(animal.position, 1.0f)); // 동물의 새 월드 자리.
    // 오른쪽부터 적용: 구간 행렬로 새 자리에 놓고(matrix) → 동물 자리를 중심으로 남은 각도만큼 되돌리고(T(p)·R·T(-p))
    // → 남은 거리만큼 옛 자리 쪽으로 민다(T). 남은 비율 e가 0이 되면 구간 행렬만 남는다.
    return glm::translate(glm::mat4(1.0f), blend.offset * e) * glm::translate(glm::mat4(1.0f), pivot) *
           glm::rotate(glm::mat4(1.0f), blend.yawDelta * e, glm::vec3(0.0f, 1.0f, 0.0f)) * glm::translate(glm::mat4(1.0f), -pivot) *
           matrix;
}

glm::mat4 PlayerDrawBase(const GameState &state)
{
    const PlayerState &player = state.player;
    if (player.mountedAnimalId >= 0)
    {
        if (const Animal *mount = FindAnimal(state, player.mountedAnimalId)) { return AnimalDrawBase(state, *mount); }
    }
    return PointLegMatrix(state, player.position);
}

float PlayerLegYaw(const GameState &state)
{
    return MatrixYaw(PointLegMatrix(state, state.player.position));
}
