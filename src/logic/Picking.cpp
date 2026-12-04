#include "logic/Picking.h"
#include "logic/Simulation.h"
#include "model/Track.h"

bool RayIntersectsAabb(const Ray &ray, const glm::vec3 &boxMin, const glm::vec3 &boxMax, float &t)
{
    float tMin = 0.0f;
    float tMax = 1.0e9f;
    for (int axis = 0; axis < 3; ++axis)
    {
        if (std::abs(ray.direction[axis]) < 1.0e-8f)
        {
            // 축과 평행한 레이: 시작점이 슬랩 밖이면 교차하지 않는다.
            if (ray.origin[axis] < boxMin[axis] || ray.origin[axis] > boxMax[axis]) { return false; }
            continue;
        }
        float inverse = 1.0f / ray.direction[axis];
        float t0 = (boxMin[axis] - ray.origin[axis]) * inverse;
        float t1 = (boxMax[axis] - ray.origin[axis]) * inverse;
        if (t0 > t1) { std::swap(t0, t1); }
        tMin = std::max(tMin, t0);
        tMax = std::min(tMax, t1);
        if (tMin > tMax) { return false; }
    }
    t = tMin;
    return true;
}

void AnimalAabb(const Animal &animal, glm::vec3 &boxMin, glm::vec3 &boxMax)
{
    glm::vec3 center = animal.position + glm::vec3(0.0f, animal.halfSize.y + animal.yOffset, 0.0f);
    boxMin = center - animal.halfSize;
    boxMax = center + animal.halfSize;
}

// 그리기에서 생략했거나 고를 수 없는 동물(탄 동물, 깊이 떨어진 동물).
static bool Pickable(const GameState &state, const Animal &animal)
{
    return animal.id != state.player.mountedAnimalId && animal.yOffset >= -6.0f;
}

int PickAnimal(const GameState &state, const Ray &ray, bool limitRange)
{
    const Animal *best = nullptr;
    float bestT = 1.0e9f;
    for (const Animal &animal : state.animals)
    {
        if (!Pickable(state, animal)) { continue; } // 탄 동물·그리기에서 생략한 동물은 고르지 않는다.
        glm::vec3 boxMin, boxMax;
        AnimalAabb(animal, boxMin, boxMax); // 동물 상자는 규칙 좌표(곧은 길)에 있다.
        // 꺾이는 길: 화면 레이는 월드 좌표다. 그릴 때 동물에 곱한 모델 행렬(구간 행렬 + 꺾는 연출)의 역행렬을 레이에 곱해
        // 레이를 동물 쪽 좌표(규칙 좌표)로 옮긴 뒤, 지금의 레이-상자 교차 검사를 그대로 쓴다.
        // 이 행렬은 회전·이동뿐이라(크기 변화 없음) 옮긴 방향 벡터의 길이가 1 그대로이고 t도 월드 거리 그대로다.
        glm::mat4 toTrack = glm::inverse(AnimalDrawBase(state, animal));
        Ray local;
        local.origin = glm::vec3(toTrack * glm::vec4(ray.origin, 1.0f));     // 점: w = 1(이동까지 적용).
        local.direction = glm::vec3(toTrack * glm::vec4(ray.direction, 0.0f)); // 방향: w = 0(회전만 적용).
        float t = 0.0f;
        if (RayIntersectsAabb(local, boxMin, boxMax, t) && t < bestT)
        {
            bestT = t;
            best = &animal;
        }
    }
    // 클릭과 같은 가장 앞의 동물을 찾은 뒤 사거리를 확인해야 뒤에 가려진 동물을 강조하지 않는다.
    if (!best || (limitRange && glm::distance(best->position, state.player.position) > JumpRange(state))) { return -1; }
    return best->id;
}

float AimRadiusPixels(const GameState &state)
{
    return static_cast<float>(std::max(state.framebufferHeight, 1)) * AIM_RADIUS;
}

bool AnimalScreenPoint(const GameState &state, const Animal &animal, glm::vec2 &screen)
{
    // 그릴 때와 같은 변환 파이프라인을 앞으로 간다(실습19·20): 규칙 좌표의 점 → 모델 행렬(구간 행렬) → 뷰 → 투영 → ÷w → 화면.
    glm::vec4 world = AnimalDrawBase(state, animal) * glm::vec4(RiderPosition(animal), 1.0f);
    glm::vec4 clip = ProjectionMatrix(state.framebufferWidth, state.framebufferHeight) * ViewMatrix() * world;
    if (clip.w <= 0.1f) { return false; } // 카메라 뒤(근평면보다 가까움)는 화면에 없다.
    glm::vec3 ndc = glm::vec3(clip) / clip.w; // 원근 나눗셈: -1 ~ +1.
    float width = static_cast<float>(std::max(state.framebufferWidth, 1));
    float height = static_cast<float>(std::max(state.framebufferHeight, 1));
    // NDC → 화면 픽셀(ScreenRay의 1단계를 거꾸로). 화면 y는 아래로 커지므로 뒤집는다.
    screen = {(ndc.x + 1.0f) * 0.5f * width, (1.0f - ndc.y) * 0.5f * height};
    return true;
}

int PickAnimalAt(const GameState &state, float mouseX, float mouseY, bool limitRange)
{
    Ray ray = ScreenRay(mouseX, mouseY, state.framebufferWidth, state.framebufferHeight);
    int front = PickAnimal(state, ray, false);
    const Animal *best = FindAnimal(state, front);
    if (!best)
    {
        // 레이가 모든 상자를 빗나갔다: 조준 원 안에 등 가운데가 든 동물 가운데 커서에 가장 가까운 것.
        float radius = AimRadiusPixels(state);
        float bestDistance = radius;
        for (const Animal &animal : state.animals)
        {
            glm::vec2 screen;
            if (!Pickable(state, animal) || !AnimalScreenPoint(state, animal, screen)) { continue; }
            float distance = glm::length(screen - glm::vec2(mouseX, mouseY));
            if (distance <= bestDistance)
            {
                bestDistance = distance;
                best = &animal;
            }
        }
    }
    // 클릭과 강조가 같은 동물을 고른 뒤 사거리를 확인한다(사거리 밖이면 강조하지 않고, 클릭은 "너무 멀다"를 알린다).
    if (!best || (limitRange && glm::distance(best->position, state.player.position) > JumpRange(state))) { return -1; }
    return best->id;
}

// 조준 원 검사용: 동물의 등 가운데에서 화면 위쪽으로 커서를 옮기며, 레이가 어느 상자에도 맞지 않는 첫 점과
// 원 반지름의 1.3배 떨어진 점을 찾는다. 둘 다 찾았으면 true.
bool FindAimTestPoints(const GameState &state, const Animal &animal, glm::vec2 &nearMiss, glm::vec2 &outside)
{
    glm::vec2 center;
    if (!AnimalScreenPoint(state, animal, center)) { return false; }
    float radius = AimRadiusPixels(state);
    bool foundNear = false;
    for (float up = 1.0f; up < radius * 2.0f; up += 1.0f)
    {
        glm::vec2 point = center - glm::vec2(0.0f, up);
        Ray ray = ScreenRay(point.x, point.y, state.framebufferWidth, state.framebufferHeight);
        if (PickAnimal(state, ray, false) != -1) { continue; }
        if (!foundNear && up <= radius * 0.9f)
        {
            nearMiss = point;
            foundNear = true;
        }
        if (up >= radius * 1.3f)
        {
            outside = point;
            return foundNear;
        }
    }
    return false;
}
