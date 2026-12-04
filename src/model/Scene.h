// 월드 한 장면 구성: 스테이지 바닥·불 위치 준비, 월드 효과 방출, 월드 물체 그리기.
// core/Game.cpp의 DrawScene()이 BeginScene() 뒤에 DrawWorld()를 한 번 부른다(실습의 DrawBox() 역할).
#pragma once
#include "core/GameState.h"
#include "model/Models.h"

// 스테이지를 새로 만든 직후 한 번 부른다: 균열·강 자리를 비운 바닥 정점을 다시 올리고, 불타는 나무 위치를 다시 계산한다.
void BuildStageWorld(const GameState &state);

// 산불(나무·통나무·불길 장벽의 불꽃, 꺼진 불길의 연기, 불티), 달리는 동물의 흙먼지, 코끼리 물줄기,
// 헤엄치는 동물의 물보라 조각을 dt만큼 만든다. focus는 카메라가 따라가는 지점.
void UpdateWorldEffects(const GameState &state, const glm::vec3 &focus, float dt);

// 불투명 월드 물체를 모두 그린다(바닥 → 균열 구덩이·강바닥 → 협곡 → 장애물 → 통나무 → 동물 → 원숭이).
// 반투명 물체(불길 판, 물 평면)는 DrawTransparentCube / DrawTransparentQuad로 목록에 넣어 두고,
// 실제 그리기는 DrawScene()의 DrawTransparentObjects()가 한다. time은 실행 후 지난 시간(초)으로 일렁임·모션에 쓴다.
// decorations가 false면 장식(구조물)을 그리지 않는다(미니맵은 위에서 내려다보므로 길 위 구조물이 길을 가린다).
void DrawWorld(const GameState &state, float time, bool decorations = true);

// 지금 지평선(하늘 아래쪽·안개·화면 지우는) 색. 진행도에 따라 바뀌고 출구 근처에서 밝아진다(Sky.cpp StageHorizonColor).
glm::vec3 WorldSkyColor(const GameState &state);

// 검증(--tracktest)용: 지금 상태에서 DrawWorld가 그리는 구간들의 구간 행렬(bases)과 거르기(clips)를 돌려준다(OpenGL 없음).
// 배열은 MAX_CLIP_BANDS + 1칸 이상. 돌려준 개수만큼 채운다.
int WorldLegClips(const GameState &state, bool decorations, glm::mat4 bases[], WorldClip clips[]);

// 불 위치 목록: 절벽의 불타는 나무 + 구조물(AppendPropFireSpots)의 불. 불꽃 조각을 내는 자리이며 불빛 광원 후보이기도 하다.
const std::vector<FireSpot> &WorldFireSpots();

// 타이틀 장면에서만 켜는 약한 불빛의 자리(월드 좌표). 인물들 앞에 두어 어두운 절벽 턱 앞의 인물을 밝힌다(Sky.cpp).
glm::vec3 TitleFillLight();

// ── 전시 장면(--showcase) ──
// 동물 4종(코끼리는 코를 든 것·내린 것, 하마는 물속 하나·땅 위 하나)과 장애물 4종 + 통나무를 한 화면에 늘어놓는다.
// 규칙 없이 state에 직접 채우며, 불길 하나는 꺼지는 중(절반쯤 옅어진 상태)으로 멈춰 둔다.
// floorTexture: 바닥 텍스처 번호(0~2). 1이면 절벽도 숲 모양으로 그린다.
void BuildShowcase(GameState &state, int floorTexture);
// 전시 장면 카메라: view 0 = 뒤쪽 위에서 전체, 1 = 앞쪽에서 거꾸로, 2 = 불길·강을 낮게 가까이,
// 3 = 코를 든 코끼리를 옆에서, 4 = 입 벌린 하마를 앞쪽 옆에서.
void ShowcaseCamera(int view, glm::vec3 &eye, glm::vec3 &target);
