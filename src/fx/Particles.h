// 블록 효과: 산불의 불꽃·연기·불티와 달리는 동물의 흙먼지를 작은 정육면체 조각으로 표현한다.
// 조각 하나는 큐브 한 개이며, 날아가면서 돌고 색이 바뀌고 작아지다가 사라진다(반투명·빌보드는 쓰지 않는다).
// 실습29의 눈(Snow snow[420])처럼 구조체 고정 배열에 담고, 수명이 0 이하인 칸은 빈 칸으로 다시 쓴다.
// 화면 연출 전용이다. 게임 규칙(logic/Simulation)에는 영향을 주지 않는다.
#pragma once
#include "core/Platform.h"
#include "core/GameState.h"
#include "render/Renderer.h"

struct Particle
{
    glm::vec3 position{0};
    glm::vec3 velocity{0};
    float life = 0.0f, maxLife = 1.0f;      // 남은 수명 / 전체 수명(초). life <= 0이면 빈 칸.
    float sizeStart = 0.2f, sizeEnd = 0.2f; // 한 변 길이. 수명 끝에는 0으로 줄어들며 사라진다.
    glm::vec3 colorStart{1}, colorEnd{1};   // 수명에 따라 보간한다.
    float lift = 0.0f;                      // 위쪽 가속도(+면 떠오르고 -면 가라앉는다).
    float drag = 0.0f;                      // 속도 감쇠.
    glm::vec3 spinAxis{0, 1, 0};
    float spinSpeed = 0.0f;                 // 초당 회전 각도(도).
    bool glow = false;                      // true: 조명과 무관하게 스스로 빛난다(불꽃·불티).
    int leg = 0;                            // 조각이 생긴 구간. 그 구간의 구간 행렬로 그린다(위치·속도는 그 구간의 규칙 좌표).
};

constexpr int MAX_PARTICLES = 1500;

void UpdateParticles(float dt);
// 월드 그리기(BeginScene 이후) 중에 호출한다. 조각마다 생긴 구간의 구간 행렬로 그린다(갈림길이 아직 정해지지 않은 구간은 그리지 않는다).
void DrawParticles(const GameState &state);
// 이후 Emit*·BurstDust가 만드는 조각의 구간 번호. 내는 물체의 구간(LegOf)을 먼저 정해 두고 부른다.
void SetParticleLeg(int leg);
void ClearParticles();

// dt 동안 나올 만큼의 조각을 만든다(초당 개수 × dt, 소수 부분은 확률로 처리).
void EmitFire(const glm::vec3 &position, float scale, float dt);     // 불꽃과 연기.
void EmitEmbers(const GameState &state, const glm::vec3 &center, float dt); // 바람에 날리는 불티. 생성점으로 구간을 고른다.
// 흙먼지와 물줄기의 emitterToLeg는 동물을 그리는 위치·방향을 조각의 저장 구간 좌표로 옮기는 행렬이다.
void EmitDust(const glm::vec3 &position, const glm::mat4 &emitterToLeg, float perSecond, float dt);
void BurstDust(const glm::vec3 &position, int count, float power);   // 착지·파괴 때 한꺼번에.
void EmitSmoke(const glm::vec3 &position, float scale, float dt);    // 꺼진 불길의 연기만.
// 코끼리 물 뿌리기: position(코끝)에서 direction 쪽으로 파란 물 조각을 뿜는다.
void EmitWater(const glm::vec3 &position, const glm::vec3 &direction, const glm::mat4 &emitterToLeg, float perSecond, float dt);
void EmitSplash(const glm::vec3 &position, float perSecond, float dt); // 헤엄치는 동물 주위의 물보라(파란·흰 조각).
