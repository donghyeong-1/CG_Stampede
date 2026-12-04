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

int PickAnimal(const GameState &state, const Ray &ray, bool limitRange)
{
    const Animal *best = nullptr;
    float bestT = 1.0e9f;
    for (const Animal &animal : state.animals)
    {
        if (animal.id == state.player.mountedAnimalId) { continue; }
        if (animal.yOffset < -6.0f) { continue; } // 그리기에서 생략한 동물은 고르지 않는다.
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
