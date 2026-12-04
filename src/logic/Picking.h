// [김동형] 마우스 피킹: 레이-AABB 교차로 사거리 안에서 가장 가까운 동물을 고른다.
#pragma once
#include "core/GameState.h"
#include "logic/Camera.h"

// slab 방법. 교차하면 true, 레이 시작점부터의 거리를 t에 반환한다.
bool RayIntersectsAabb(const Ray &ray, const glm::vec3 &boxMin, const glm::vec3 &boxMax, float &t);

// 동물의 충돌/피킹 AABB (발바닥 y=0 기준으로 halfSize만큼 위로 올린다).
void AnimalAabb(const Animal &animal, glm::vec3 &boxMin, glm::vec3 &boxMax);

// 레이는 월드 좌표. 동물마다 그 동물을 그리는 구간 행렬의 역행렬로 레이를 옮겨 규칙 좌표의 상자와 비교한다(꺾이는 길).
// 탑승 중인 동물을 제외하고, 플레이어 기준 JUMP_RANGE 안에서 레이에 맞는 가장 가까운 동물 id. 없으면 -1.
// limitRange = false면 사거리 밖 동물도 고른다(클릭했을 때 StartJump가 "너무 멀다"를 알리게 하려면 이것으로 고른다).
int PickAnimal(const GameState &state, const Ray &ray, bool limitRange = true);
