// [김동형] 마우스 피킹: 레이-AABB 교차로 사거리 안에서 가장 가까운 동물을 고른다. 빗나가면 조준 원(화면 투영)으로 보정한다.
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

// 조준 원의 반지름(프레임버퍼 픽셀) = 창 높이 × AIM_RADIUS. 화면이 커서 둘레에 원을 그릴 때도 이 값을 쓴다.
float AimRadiusPixels(const GameState &state);

// 동물의 등 가운데(원숭이가 앉는 자리)를 지금 카메라로 화면에 투영한 점(프레임버퍼 픽셀, 좌상단 원점).
// 카메라 뒤에 있어 화면에 나타나지 않으면 false.
bool AnimalScreenPoint(const GameState &state, const Animal &animal, glm::vec2 &screen);

// 커서(프레임버퍼 픽셀, 좌상단 원점) 자리의 동물을 고른다. 조준 강조(hoveredAnimalId)와 클릭이 함께 쓴다.
// 1) 커서 레이가 동물 상자에 맞으면 PickAnimal과 같다(가장 앞의 동물).
// 2) 맞지 않으면 화면에 투영한 등 가운데가 커서에서 AimRadiusPixels 안인 동물 가운데 커서에 가장 가까운 것.
// limitRange는 PickAnimal과 같은 뜻이다(고른 동물이 사거리 밖이면 -1).
int PickAnimalAt(const GameState &state, float mouseX, float mouseY, bool limitRange = true);

// 자체 검증용: 동물의 등 가운데 바로 위에서 레이가 모든 상자를 빗나가는 원 안의 점(nearMiss)과 원 밖의 점(outside)을 찾는다.
bool FindAimTestPoints(const GameState &state, const Animal &animal, glm::vec2 &nearMiss, glm::vec2 &outside);
