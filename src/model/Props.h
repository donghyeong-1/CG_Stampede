// 맵 구조물(장식): 길가·절벽 위·길 위쪽의 구조물을 놓고 그린다. 충돌이 없고 규칙(src/logic)과 무관하다.
// 놓는 규칙은 plan_visual.md 3.4: 길 안(|x| < PROP_LANE_HALF_WIDTH)에는 놓지 않고, 길 위를 가로지르는 것은 가장 낮은 곳이
// PROP_OVERHEAD_MIN_HEIGHT 이상, 카메라 쪽(+X) 절벽 위는 PROP_CAMERA_SIDE_MAX_HEIGHT 이하.
// 배치는 BuildProps가 한 번 계산해 구조체 고정 배열에 담고(OpenGL 없음), DrawProps는 그 배열을 돌며 그린다.
#pragma once
#include "core/GameState.h"
#include "model/Models.h"

constexpr float PROP_LANE_HALF_WIDTH = 3.2f;        // 이 안쪽(길)에는 장식을 놓지 않는다.
constexpr float PROP_OVERHEAD_MIN_HEIGHT = 11.0f;   // 길 위를 가로지르는 구조물의 가장 낮은 높이(카메라 눈높이 약 9.3m 위).
constexpr float PROP_CAMERA_SIDE_MAX_HEIGHT = 7.0f; // 카메라 쪽(+X) 절벽 위 구조물의 최대 높이.
// 카메라는 추적점 x + 4m에 있고 플레이어는 |x| < 4m 안에 있으므로 카메라의 x는 8m를 넘지 않는다. 이보다 바깥(+X)은
// 카메라와 플레이어 사이에 끼지 않아 높이 제한을 두지 않는다(지금은 여기 서는 구조물이 없다).
constexpr float PROP_CAMERA_SIDE_FAR_X = 12.0f;
constexpr float PROP_OBSTACLE_CLEARANCE = 2.0f; // 장애물 앞뒤 이 거리 안의 길가(|x| < CANYON_HALF_WIDTH)에는 놓지 않는다.

// 스테이지를 새로 만든 직후 한 번: 그 스테이지의 구조물 배치를 다시 만든다. 벽 나무의 불 구간(SetWallFireZones)도 정한다.
// BuildStageWorld가 CanyonFireSpots 다음에 부르므로 절벽 덩어리 모양(CanyonWallBlockShape)을 쓸 수 있다.
void BuildProps(const GameState &state);

// 불투명 월드 그리기(DrawWorld) 중에 한 번 부른다. time은 실행 후 지난 시간(초)으로 깃발·풀의 흔들림에 쓴다.
// 추적점(플레이어) 뒤 12m ~ 앞 50m(작은 구조물), 앞 90m(랜드마크·원경 같은 큰 구조물)만 그린다.
void DrawProps(const GameState &state, float time);

// 불이 붙은 구조물(타는 덤불 등)의 위치를 spots에 더한다. BuildProps 뒤에 부른다.
// 여기 넣은 자리에서 불꽃 조각이 나고, 가까우면 불빛 광원으로도 쓰인다.
// 먼저 spots 안의 벽 나무 불(|x| > CANYON_HALF_WIDTH) 가운데 구간의 강약 표가 끈 것을 뺀다.
void AppendPropFireSpots(const GameState &state, WallStyle style, std::vector<FireSpot> &spots);

// 검증(--proptest): 스테이지 4개의 구조물을 만들어 모든 상자가 놓는 규칙을 지키는지 창 없이 검사한다.
// 종류별 개수와 위반을 출력하고 위반 수를 돌려준다(종료 코드).
int RunPropTest();
