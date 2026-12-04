// 이야기와 기록 모드가 함께 쓰는 구간 배치 검사.
#pragma once
#include "logic/Stage.h"

struct LegLayoutCheck
{
    bool positions = true; // 갈아탈 사거리, 복귀·대기 자리.
    bool gaps = true;      // 시작 직후 안전 거리와 갈림길의 동물 여유.
};

LegLayoutCheck CheckLegLayout(const TrackLegDef &leg, float startZ, AnimalType startAnimal,
                              bool safeStart, bool outgoingFork);
