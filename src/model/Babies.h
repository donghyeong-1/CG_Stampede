// 아기 동물 4종(가젤·들소·코끼리·하마) 상자 조합 모델과 길가·탑승 아기 그리기.
// 어른 모델을 축소하지 않고 큰 머리·짧은 다리의 아기 비율(높이 0.6~0.8m, 마리당 25상자 이하)로 쌓는다.
// 계층: 몸통 → 다리 4개 / 머리 → 귀·코·눈·눈물(또는 웃는 표정). 실습19·23의 부모 행렬 체인 방식.
#pragma once
#include "core/GameState.h"

// 아기 동물 한 마리를 parent 좌표계(발바닥 가운데 = 원점, +Z가 앞)에 그린다.
// happy == false: 주저앉아 고개를 들고 울며 눈 아래로 파란 눈물 상자가 번갈아 떨어진다.
// happy == true: 웃는 눈(가로 띠)으로 고개를 까딱이며 제자리에서 통통 뛴다.
void DrawBaby(const glm::mat4 &parent, AnimalType type, bool happy, float time);

// 스테이지 안의 아기 동물(길가에서 우는 아기 + 구해서 탄 동물·플레이어 뒤에 탄 아기)을 모두 그린다.
// Scene.cpp의 DrawWorld에서 호출한다.
void DrawBabies(const GameState &state, float time);

// 길가 아기의 말풍선(우는 얼굴, 구한 직후 0.4초는 웃는 얼굴로 사라짐)을 반투명 목록에 넣는다. 본 화면에서만 부른다
// (말풍선은 플레이 카메라를 향하므로 미니맵에서는 그리지 않는다). 부르기 전에 SetWorldBase(단위행렬)로 거르기를 끈다.
void DrawBabyBubbles(const GameState &state, float time);

// 말풍선 하나: tipWorld(꼬리 끝, 월드 좌표)에서 위로 꼬리 → 둥근 네모 몸통 → 아기 얼굴 그림을 카메라를 향하는 판으로 그린다.
// size는 몸통 한 변(m). 지금 구간 행렬이 무엇이든 그 역행렬로 되돌려 넣으므로 호출하는 쪽의 구간 행렬을 바꾸지 않는다.
void DrawBabyBubble(const glm::vec3 &tipWorld, AnimalType type, bool happy, float size, float alpha);

// 탄 동물 등 위의 마름모 대형(원숭이·토끼 = 앞 꼭짓점, 지금 자리). 거리는 원숭이 자리(RiderPosition) 기준, 단위 m.
struct BackSeats
{
    float sideX;     // 가운데 두 자리의 좌우 거리.
    float midBack;   // 가운데 두 자리가 원숭이보다 뒤로 물러선 거리.
    float rearBack;  // 뒤 꼭짓점이 원숭이보다 뒤로 물러선 거리.
    float scale;     // 등에 앉은 아기의 크기(모델 배율).
    float halfWidth; // 등 윗면의 반폭(검증용).
    float backEnd;   // 등 윗면의 뒤 끝 z(동물 중심 기준, 음수. 검증용).
};
BackSeats BackSeatsFor(AnimalType type);
// slot 0 = 가운데 왼쪽(+X), 1 = 가운데 오른쪽(-X), 2 = 뒤 꼭짓점. 원숭이 자리에서의 상대 위치(y = 0, 등 윗면 높이).
glm::vec3 BackSeatOffset(const BackSeats &seats, int slot);

// 검증(--proptest)용: nullptr이 아니면 DrawBaby가 OpenGL로 그리지 않고 각 상자의 모델 행렬을 boxes에 기록한다.
void SetBabyBoxRecorder(std::vector<glm::mat4> *boxes);
