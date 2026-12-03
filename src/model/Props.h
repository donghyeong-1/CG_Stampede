// 맵 구조물(장식): 길가·절벽 위·길 위쪽의 구조물을 놓고 그린다. 충돌이 없고 규칙(src/logic)과 무관하다.
// 놓는 규칙은 plan_visual.md 3.4: 길 안(|x| < PROP_LANE_HALF_WIDTH)에는 놓지 않고, 길 위를 가로지르는 것은 가장 낮은 곳이
// PROP_OVERHEAD_MIN_HEIGHT 이상, 카메라 쪽(+X) 절벽 위는 PROP_CAMERA_SIDE_MAX_HEIGHT 이하.
#pragma once
#include "core/GameState.h"
#include "model/Models.h"

constexpr float PROP_LANE_HALF_WIDTH = 3.2f;        // 이 안쪽(길)에는 장식을 놓지 않는다.
constexpr float PROP_OVERHEAD_MIN_HEIGHT = 11.0f;   // 길 위를 가로지르는 구조물의 가장 낮은 높이(카메라 눈높이 약 9.3m 위).
constexpr float PROP_CAMERA_SIDE_MAX_HEIGHT = 7.0f; // 카메라 쪽(+X) 절벽 위 구조물의 최대 높이.

// 스테이지를 새로 만든 직후 한 번: 그 스테이지의 구조물 배치를 다시 만든다.
void BuildProps(const GameState &state);

// 불투명 월드 그리기(DrawWorld) 중에 한 번 부른다. time은 실행 후 지난 시간(초)으로 깃발·풀의 흔들림에 쓴다.
void DrawProps(const GameState &state, float time);

// 불이 붙은 구조물(타는 덤불 등)의 위치를 spots에 더한다. BuildProps 뒤에 부른다.
// 여기 넣은 자리에서 불꽃 조각이 나고, 가까우면 불빛 광원으로도 쓰인다.
void AppendPropFireSpots(const GameState &state, std::vector<FireSpot> &spots);
