// 기본 도형(상자) 조합 모델: 원숭이·가젤·들소·장애물·협곡과 달리기 모션.
// 실습19의 TankModel() → MiddleModel() → …처럼 부모 행렬을 돌려주는 함수를 이어 붙이고,
// 실습23 DrawRobot처럼 다리는 T(pivot) * R(angle) 뒤에 DrawCube로 그린다.
#pragma once
#include "core/GameState.h"
#include "render/Renderer.h"

// hovered: 마우스 조준 강조. boosted: 능력(도약·돌진) 사용 중.
void DrawAnimal(const Animal &animal, bool hovered, bool boosted);
// position은 앉은 자리(동물 등 위). jumping이면 팔을 들고 다리를 편다.
void DrawMonkey(const glm::vec3 &position, float time, bool jumping);
// 바위 장벽. 부서진 뒤에는 time 기준으로 파편이 튀고 사라진다.
void DrawRockWall(const Obstacle &obstacle, float time);
// 균열: 바닥이 끊긴 자리의 절벽 면과 아래쪽 불빛.
void DrawCrackPit(const Obstacle &obstacle, float halfWidth);
// 불붙은 통나무(조향으로 피하는 장애물). time으로 숯불이 일렁인다.
void DrawBurningLog(const Hazard &hazard, float time);
void DrawExitMarker(float z, float halfWidth);
void DrawCanyonWalls(float halfWidth, float zStart, float zEnd);

// 절벽 턱 위의 불타는 나무 위치. DrawCanyonWalls가 그리는 그을린 나무와 같은 자리이며, 불꽃 조각을 여기서 낸다.
struct FireSpot
{
    glm::vec3 position{0}; // 불꽃이 시작되는 높이(나무 중간).
    float scale = 1.0f;
};
std::vector<FireSpot> CanyonFireSpots(float halfWidth, float zStart, float zEnd);
