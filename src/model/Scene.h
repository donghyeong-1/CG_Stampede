// 월드 한 장면 구성: 스테이지 바닥·불 위치 준비, 월드 효과 방출, 월드 물체 그리기.
// core/Game.cpp의 DrawScene()이 BeginScene() 뒤에 DrawWorld()를 한 번 부른다(실습의 DrawBox() 역할).
#pragma once
#include "core/GameState.h"

// 스테이지를 새로 만든 직후 한 번 부른다: 균열 자리를 비운 바닥 정점을 다시 올리고, 불타는 나무 위치를 다시 계산한다.
void BuildStageWorld(const GameState &state);

// 산불(나무·통나무의 불꽃, 불티)과 달리는 동물의 흙먼지 조각을 dt만큼 만든다. focus는 카메라가 따라가는 지점.
void UpdateWorldEffects(const GameState &state, const glm::vec3 &focus, float dt);

// 불투명 월드 물체를 모두 그린다(바닥 → 균열 구덩이 → 협곡 → 장애물 → 통나무 → 동물 → 원숭이).
// 반투명 물체는 DrawTransparentCube로 목록에 넣어 두고, 실제 그리기는 DrawScene()의 DrawTransparentObjects()가 한다.
// time은 실행 후 지난 시간(초)으로 일렁임·팔다리 모션에 쓴다.
void DrawWorld(const GameState &state, float time);
