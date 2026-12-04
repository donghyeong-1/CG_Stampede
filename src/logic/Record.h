// 기록 모드의 길 정의 생성. 각 구간은 자체 시드로 계산한다.
#pragma once
#include "logic/Stage.h"
#include <random>

struct RecordGenerationStats
{
    int legs = 0;
    int attempts = 0;
    int retried = 0;
    int fallbacks = 0;
};

// mt19937 출력에서 양 끝을 포함하는 정수 범위로 옮긴다.
int RecordRandomInt(std::mt19937 &random, int lower, int upper);

// 시드·바퀴·이야기 해금 상태로 한 바퀴의 스테이지 정의를 만든다.
StageDef GenerateRecordStage(unsigned int seed, int lap, const SaveData &save, RecordGenerationStats *stats = nullptr);

// 기록 바퀴에 적용하는 동물 속도 배율.
float RecordSpeedScale(int lap);
