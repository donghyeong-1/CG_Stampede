// 이야기와 기록 모드가 함께 쓰는 구간 배치 검사.
#pragma once
#include "logic/Stage.h"

struct LegLayoutCheck
{
    bool positions = true; // 갈아탈 사거리, 복귀·대기 자리.
    bool gaps = true;      // 시작 직후 안전 거리와 갈림길의 동물 여유.
    bool hazards = true;   // 통나무·마주 오는 동물의 간격, 물결의 틈, 능력 장애물 앞 6m, 아기 자리(V4-규칙 2).
    std::string problem;   // 처음 걸린 규칙(검증 출력용).
};

// riderSpeedMax: 탄 동물이 가장 빠를 때의 빠르기(m/s). "옆으로 옮길 시간"을 거리로 바꿀 때 쓴다
// (이야기 = RIDER_SPEED × STORY_SPEED_MAX, 기록 모드는 바퀴 배율에 따라 더 빠르다).
LegLayoutCheck CheckLegLayout(const TrackLegDef &leg, float startZ, AnimalType startAnimal,
                              bool safeStart, bool outgoingFork, float riderSpeedMax = RIDER_SPEED * STORY_SPEED_MAX);

// 마주 오는 동물과 탄 동물의 앞끝이 만나는 z(구간 안 좌표). 켜진 뒤 ONCOMER_REACT_TIME × ONCOMER_SPEED만큼 달려온
// 자리의 뒤끝이다(켜지는 때가 남은 시간으로 정해지므로 탄 동물의 빠르기와 관계없다).
float OncomerMeetZ(const OncomerSpawn &oncomer);

// 길 한쪽의 위험 점수 = 통나무 수 + 마주 오는 동물 수 × 2 + (장애물 수 − fewestObstacles) × 2.
// fewestObstacles는 그 갈림길 양쪽 가운데 장애물이 적은 쪽의 수.
int DangerScore(const TrackLegDef &side, int fewestObstacles);

// 길 한쪽에서 마주 오는 동물이 오는 물결 수(검사와 같은 묶음 기준: 지나는 동안이 겹치는 것은 한 물결).
int OncomerWaves(const TrackLegDef &side, float riderSpeedMax = RIDER_SPEED * STORY_SPEED_MAX);
