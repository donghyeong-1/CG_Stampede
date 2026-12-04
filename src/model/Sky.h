// 하늘과 빛: 스테이지·진행도에 따른 주 광원(해·달)의 위치와 색, 주변광, 안개, 가까운 불의 불빛(보조 광원),
// 하늘 배경(그라데이션·해·달·연기 띠), 출구의 빛기둥, 타이틀 카메라. 값은 StageDef의 화면 전용 필드에서 읽는다.
#pragma once
#include "core/GameState.h"
#include "render/Light.h"

// 지금 진행도의 조명 묶음. focus는 월드 좌표(꺾이는 길에서는 구간 행렬로 옮긴 추적점). 해(달)는 sunAzimuth/Elevation Start → End를 따라 하늘에서 호를 그리며 옮겨 가고,
// lightPos는 focus(카메라가 따라가는 지점)에서 그 방향으로 LIGHT_DISTANCE만큼 떨어진 곳에 둔다.
// 불빛은 focus에서 가까운 불 MAX_FIRE_LIGHTS개를 고르고, 목록이 바뀌는 불은 0.25초 동안 부드럽게 켜고 끈다.
// time은 실행 후 지난 시간(초)으로 불빛 일렁임과 켜고 끄는 빠르기에 쓴다.
Light StageLight(const GameState &state, const glm::vec3 &focus, float time);

// 지금 해(달)의 방향(바닥에서 하늘 쪽, 정규화). 그림자를 해 반대쪽으로 미는 데도 쓴다.
glm::vec3 SunDirection(const GameState &state);

// 지평선(안개·화면 지우는) 색: skyColor → horizonEnd(진행도), 출구에 가까우면 exitGlowColor 쪽으로 밝아진다.
glm::vec3 StageHorizonColor(const GameState &state);

// 하늘 배경(실습31 배경 평면): 그라데이션 → 해·달 원반 → 연기·구름 띠 순으로 깊이 쓰기 없이 그린다.
// BeginScene 직후, 월드 물체보다 먼저 부른다. view·projection·eye는 이번 장면의 카메라.
void DrawSky(const GameState &state, const glm::mat4 &view, const glm::mat4 &projection, const glm::vec3 &eye, float time);

// 출구(z = stageLength) 뒤 2~12m의 세로 빛기둥 네 겹(규칙 좌표. 부르는 쪽이 마지막 구간의 구간 행렬을 SetWorldBase로 둔다). 반투명 목록에 넣고, 조명·안개 없이 그린다.
void DrawExitLight(const GameState &state, float time);

// 타이틀 화면 카메라: 출발점에서 해(달)가 있는 쪽 하늘을 올려다본다.
void TitleCamera(const GameState &state, const glm::vec3 &focus, glm::vec3 &eye, glm::vec3 &target);
