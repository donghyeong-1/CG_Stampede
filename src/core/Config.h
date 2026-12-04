// [공통] 튜닝 상수 모음(실습의 전역 constexpr UPPER_SNAKE 방식). 수치는 제안서 5장 "정할 값"에 해당하며 플레이 테스트로 조정한다.
// 수치를 바꾸면 `Stampede.exe --selftest`로 스테이지가 여전히 클리어 가능한지 확인한다.
#pragma once

constexpr int WINDOW_WIDTH = 1280;
constexpr int WINDOW_HEIGHT = 720;

// 협곡: +Z 방향으로 진행, 폭은 x ∈ [-CANYON_HALF_WIDTH, +CANYON_HALF_WIDTH].
// 카메라가 +Z를 바라볼 때 화면 오른쪽은 월드 -X이므로 D(오른쪽 조향)는 -X로 이동한다.
constexpr float CANYON_HALF_WIDTH = 4.0f;
constexpr float STAGE_LENGTH = 100.0f; // 이 z에 도달하면 출구 도착.
constexpr float STEER_SPEED = 4.0f;
constexpr float STEER_RIGHT_SIGN = -1.0f;

constexpr int START_HP = 3;

// 점프: 조준한 동물까지 JUMP_TIME 동안 포물선 이동, 착지 순간 동물의 실제 위치로 판정한다.
constexpr float JUMP_RANGE = 5.5f;
constexpr float JUMP_TIME = 0.6f;
constexpr float JUMP_HEIGHT = 2.0f;
constexpr float JUMP_LAND_SLACK = 1.15f; // 착지 순간 대상이 닿을 수 있는 거리(사거리 × 이 값) 밖이면 실패.
// 조준 원: 레이가 동물 상자를 살짝 빗나가도, 화면에 투영한 동물의 등 가운데가 커서에서 이 반지름 안이면 고른다.
// 창 높이에 대한 비율이다(720p에서 약 34픽셀). 화면은 같은 반지름으로 커서 둘레에 원을 그린다(AimRadiusPixels).
constexpr float AIM_RADIUS = 0.047f;

// 능력: 가젤 도약(균열) / 들소 돌진(바위). 지속 시간 동안 빨라진다.
constexpr float ABILITY_COOLDOWN = 3.0f;
constexpr float ABILITY_DURATION = 1.0f;
constexpr float ABILITY_SPEED_SCALE = 2.0f;
constexpr float LEAP_HEIGHT = 1.6f; // 가젤 도약 최고 높이.

// 탑승하지 않은 동물: 넘을 수 없는 장애물 앞 이 거리에서 멈춰 기다린다.
constexpr float NPC_WAIT_GAP = 4.0f;
constexpr float NPC_HOP_MARGIN = 1.5f; // 가젤이 균열 앞뒤 이 거리부터 뛰어오른다.

// 불붙은 통나무: 협곡 폭의 일부만 막으므로 A/D 조향으로 피한다.
constexpr float LOG_CLEAR_HEIGHT = 0.6f;  // 도약으로 이 높이 이상 떠 있으면 통나무를 넘는다.
constexpr float NPC_DODGE_SPEED = 2.5f;   // 타지 않은 동물이 통나무를 피해 옆으로 움직이는 속도.
constexpr float NPC_DODGE_LOOKAHEAD = 7.0f;

// 피해와 복귀.
constexpr float RESPAWN_DELAY = 0.9f;     // 피해 연출 후 체크포인트로 복귀하기까지.
constexpr float INVINCIBLE_TIME = 1.5f;   // 복귀 직후 무적 시간.
constexpr float CHECKPOINT_MARGIN = 3.0f; // 장애물 뒤 이 거리에 복귀 지점을 둔다.

// 카메라
constexpr float CAMERA_FOV_DEG = 45.0f;
constexpr float CAMERA_FOLLOW_SPEED = 6.0f;

// 바닥 텍스처 한 장이 덮는 길이(m).
constexpr float FLOOR_TILE_METERS = 4.0f;

// 코끼리 물 뿌리기: Space를 누른 순간 앞쪽 이 거리 안의 불길 장벽이 꺼진다.
constexpr float SPRAY_RANGE = 6.0f;
// 강: 물에서는 느려지고 몸이 이만큼 잠긴다. 강의 길이(z)는 점프 사거리보다 길어야 한다.
constexpr float RIVER_SPEED_SCALE = 0.7f;
constexpr float SWIM_DEPTH = 0.5f;
constexpr float RIVER_HALF_LENGTH = 3.0f;

// 화면 흐름.
constexpr float INTRO_TIME = 2.0f;      // 스테이지 소개 카드 시간. 뒤이어 3·2·1 카운트다운.
constexpr float COUNTDOWN_TIME = 3.0f;

// 아기 동물 구조(plan_v4 2.1).
constexpr float BABY_RESCUE_RADIUS = 1.6f; // 탄 동물 중심이 아기에게 이 거리(xz) 안으로 지나가면 구한다.
constexpr float BABY_SIDE_X = 2.4f;        // 아기가 서 있는 길가(벽 쪽)의 |x|.
constexpr int BABY_SCORE = 50;             // 기록 모드에서 아기 한 마리를 구하면 받는 점수.
// 근거(V4-규칙 2): 험한 쪽은 위험 점수가 쉬운 쪽보다 5 이상 높고(물결·통나무), 피해 한 번은 체력 1과 속도 0.05를 잃는다.
// 30점(30m 달리기)으로는 위험을 무릅쓸 값이 작아 50점(구간 하나의 2/3쯤)으로 올렸다.

// 마주 달려오는 동물(plan_v4 2.3).
// 달리기 시작하는 때(V4-규칙 2): 부딪히기까지 남은 시간이 ONCOMER_REACT_TIME이 되는 순간. 빨리 달릴수록 멀리서 켜진다.
// 단, ONCOMER_TRIGGER보다 멀리서는 켜지지 않는다. 켜진 뒤 마주 오는 동물이 달려오는 거리는 늘 REACT × SPEED(9m)라서
// 배치 검사가 "어디서 만나는가"를 빠르기와 관계없이 정할 수 있다.
constexpr float ONCOMER_TRIGGER = 22.0f;    // 이 거리 밖에서는 켜지지 않는다.
constexpr float ONCOMER_REACT_TIME = 1.8f;  // 근거: 켜진 직후 능력(2배)을 써도 이야기 1.2배·기록 1.5배에서 1.2초 이상 남는다.
constexpr float ONCOMER_SPEED = 5.0f;       // -Z 방향 속도(m/s). 무리의 시간 배율(speedScale)은 곱하지 않는다.
constexpr float ONCOMER_LINE_X = 0.6f;      // (V4-규칙 2부터 규칙은 쓰지 않는다. 줄은 스테이지 표·기록 생성이 물결마다 정한다.)
constexpr float ONCOMER_LEAVE_BEHIND = 25.0f; // 플레이어보다 이만큼 뒤로 가면 사라진다(active = false).
constexpr float ONCOMER_DODGE_SCALE = 2.0f; // 피하기를 내다보는 거리 배율(마주 오므로 통나무보다 빨리 가까워진다).
constexpr int ONCOMER_RECORD_LAP = 0;       // 기록 모드에서 이 바퀴(0부터)부터 험한 길에 나온다(1바퀴째부터).

// 시간이 지날수록 빨라짐(plan_v4 2.4). state.speedScale이 무리 전체의 달리는 속도에 곱해진다.
constexpr float SPEED_RAMP = 0.0025f;             // 플레이 1초마다 오르는 배율(이야기 80초 ≈ +0.2).
constexpr float STORY_SPEED_MAX = 1.2f;           // 이야기 모드의 상한.
constexpr float RECORD_TOTAL_SPEED_MAX = 1.5f;    // 기록 모드: 바퀴 배율(RecordSpeedScale) × speedScale의 상한.
// 묘기(plan_v4 2.5): Q 덤블링, E 춤. 끝까지 해내면 기록 모드에서 점수를 받는다.
constexpr float TUMBLE_TIME = 0.8f;
constexpr int TUMBLE_SCORE = 10;
constexpr float DANCE_TIME = 1.6f;
constexpr int DANCE_SCORE = 25;
constexpr float HURT_SPEED_DROP = 0.05f;          // 피해를 받으면 이만큼 낮춰 숨을 돌리게 한다(톱니 모양, 1 아래로는 내려가지 않음).
// 근거: 능력 쿨다운도 같은 배율로 줄어 장애물 사이의 "거리"로는 1배와 같다. 봇은 배율 2배로 고정해도 모든 경로를 무피해로 지난다
// (--selftest의 속도 항목). 갈림길 안내(FORK_LOOKAHEAD 20m)는 1.2배(3.1m/s)에서 6.4초, 기록 1.5배(3.9m/s)에서 5.1초 앞이라
// 옆으로 붙는 데(0.3초 안팎) 충분하고, 입력 버퍼(INPUT_BUFFER_TIME)는 시간 기준이라 그대로 둔다.

// 조명(실습26의 Phong 식에 쓰는 계수. 셰이더 uniform ambientStrength, shininess, lightColor로 넘긴다)
constexpr float AMBIENT_STRENGTH = 0.33f;      // 주변광 세기(실습 셰이더는 0.3. 기준 화면 밝기에 맞춰 올렸다).
constexpr float SHININESS = 64.0f;             // 거울 반사 지수(클수록 하이라이트가 작고 날카롭다).
// 거울 반사 세기. 1이면 해(달)의 반사광이 바닥에 크게 맺혀 원숭이 둘레만 유난히 밝아 보였다(사용자 지적).
// 흙·재·풀 바닥은 광택이 거의 없는 재질이라 낮게 둔다.
constexpr float SPECULAR_STRENGTH = 0.18f;
constexpr float LIGHT_DISTANCE = 300.0f;       // 광원을 카메라 초점에서 이만큼 멀리 둔다(멀수록 방향광에 가깝다).
constexpr float LIGHT_INTENSITY_START = 0.96f; // 시작 지점의 lightColor 세기.
constexpr float LIGHT_INTENSITY_END = 0.82f;   // 출구 지점의 lightColor 세기.

// 튜토리얼·첫 만남 안내.
constexpr float HINT_DISTANCE = 18.0f;         // 처음 보는 장애물이 이 거리 안에 들어오면 안내 패널을 띄운다.
constexpr float RESCUE_HINT_DISTANCE = 22.0f;  // 처음으로 구할 수 있는 아기가 이 거리 안에 들어오면 아기 구조 안내를 띄운다.
constexpr float TRICK_HINT_CLEAR = 20.0f;      // 묘기 안내: 앞쪽 이 거리 안에 장애물·통나무·갈림길이 없을 때만 띄운다.
constexpr float TUTORIAL_RESPAWN_GAP = 7.0f;   // 튜토리얼 복귀 지점은 다음 장애물 앞 이 거리보다 가깝지 않게 둔다.
constexpr float ABILITY_POSE_SPEED = 5.0f;     // 능력 동작(abilityPose)이 0↔1로 바뀌는 빠르기(초당).

// 꺾이는 길(화면 전용, plan_v3.md 3장). 규칙은 곧은 길 그대로이고 그릴 때만 구간 행렬로 돌린다.
constexpr float CAMERA_TURN_RATE = 7.5f;        // 카메라 방향이 새 구간 쪽으로 도는 빠르기(1 - exp(-rate × dt)). 0.4초에 95%.
constexpr float TURN_BLEND_TIME = 0.3f;         // 구간이 바뀐 동물이 옛 자리·방향에서 새 자리·방향으로 호를 그리듯 옮겨 가는 시간(초).
constexpr float BRANCH_PREVIEW_LENGTH = 15.0f;  // 갈림길에서 고르지 않은 쪽 길을 그리는 길이(m). 그 끝은 낙석 더미와 안개로 막는다.
constexpr float PASSED_LEG_VISIBLE = 20.0f;     // 꺾은 뒤 지나온 구간을 갈림길에서 이만큼만 그린다(m).
// 갈림길과 입력 버퍼.
constexpr float FORK_CENTER_HALF = 0.6f;   // 가운데 쐐기 바위의 반폭(m).
constexpr float FORK_ANIMAL_GAP = 6.0f;    // 갈림길 양쪽에서 탑승하지 않은 동물을 비우는 거리(m).
constexpr float FORK_SAFE_LENGTH = 10.0f;  // 갈림길 직후 위험이 없는 길이(m).
constexpr float FORK_LOOKAHEAD = 20.0f;    // 안내를 띄우고, 충돌 시 복귀하는 거리(m).
constexpr float FORK_ENTRY_MARGIN = 3.0f; // 새 구간 첫 복귀 지점의 거리(m).
constexpr float INPUT_BUFFER_TIME = 0.15f; // 조금 이른 한 번 누르기를 기억하는 게임 시간(초).

// 기록 모드와 토끼.
constexpr int RECORD_LEG_MIN = 55;
constexpr int RECORD_LEG_MAX = 80;
constexpr int RECORD_ATTEMPTS = 20;
constexpr int RECORD_EXTRA_OBSTACLE_LAP = 3; // 0부터 세는 바퀴 번호.
constexpr int RECORD_SPARE_UNTIL_LAP = 3;
constexpr int RECORD_SPACING_START = 20;
constexpr int RECORD_SPACING_SHRINK = 3;
constexpr int RECORD_LOG_STEP_LAPS = 2;
constexpr int RECORD_LOG_MAX = 3;
constexpr float RECORD_SPEED_STEP = 0.04f;
constexpr float RECORD_SPEED_MAX = 1.16f;
constexpr float RABBIT_RANGE_BONUS = 1.0f;
constexpr int RABBIT_START_HP = 2;

// 절벽·동물·장애물 텍스처 스위치(false로 두면 기존처럼 단색 상자로 그린다).
constexpr bool USE_WALL_TEXTURES = true;
constexpr bool USE_MODEL_TEXTURES = true;

// 험한 길·쉬운 길의 배치 규칙(V4-규칙 2). LegLayout.cpp의 검사와 기록 모드 생성이 함께 쓴다.
constexpr float RIDER_SPEED = 3.0f;          // 복귀할 때 타는 동물의 기본 빠르기(m/s). 갈아탄 무리는 2.6.
constexpr float LANE_SHIFT_TIME = CANYON_HALF_WIDTH / STEER_SPEED + 0.4f; // 옆으로 옮길 시간: 길 폭의 절반 + 0.4초 = 1.4초.
constexpr float LOG_SHIFT_TIME = 1.0f;       // 통나무 다음 통나무(지그재그)까지의 최소 시간.
constexpr float TOGETHER_TIME = 0.5f;        // 이 시간 안에 차례로 닿는 통나무·마주 오는 동물은 한 물결(한 벽)로 본다.
constexpr float ABILITY_CLEAR_LENGTH = 6.0f; // 능력을 써야 하는 장애물 앞 이 거리 안에는 통나무·마주 오는 동물을 두지 않는다.
constexpr float WAVE_GAP_MARGIN = 0.8f;      // 물결이 남기는 틈 = 가장 넓은 탄 동물 폭(코끼리 1.4m) + 이 값.
constexpr float WAVE_CLOSED_GAP = 1.0f;      // 물결의 나머지 틈은 이보다 좁다(들소 폭 1.1m가 못 지나간다).
constexpr int EASY_DANGER_MAX = 1;           // 쉬운 길의 위험 점수 상한.
constexpr int HARD_DANGER_MARGIN = 5;        // 험한 길은 쉬운 길보다 위험 점수가 이만큼 높다(스테이지 1의 첫 갈림길은 2).
constexpr int FIRST_FORK_DANGER_MARGIN = 2;
constexpr int RECORD_WAVE_MAX = 3;           // 기록 모드 험한 쪽 물결 수: 1바퀴째 1번, 2바퀴째 2번, 3바퀴째부터 3번(자리가 없으면 하나 적게).
constexpr int RECORD_HAZARD_TRIES = 25;      // 기록 모드에서 물결·통나무 하나를 놓을 자리를 뽑아 보는 횟수.
constexpr int RECORD_HARD_LEG_MIN = 66;      // 기록 모드 갈림길 뒤 구간의 최소 길이(험한 쪽 물결·통나무·아기를 놓을 자리).

// 소리 크기(V7): 네 단계(크게 / 보통 / 작게 / 끔). 섞개의 마지막 단계에 곱한다. 저장 파일의 volume 줄은 이 번호.
constexpr int VOLUME_STEP_COUNT = 4;
constexpr float VOLUME_LEVELS[VOLUME_STEP_COUNT]{1.0f, 0.6f, 0.3f, 0.0f};
constexpr float VOLUME_BADGE_TIME = 1.5f;    // 크기를 바꾸면 화면 위쪽에 스피커 판을 보여 주는 시간(초).
constexpr float CAMERA_FORK_VIEW_DISTANCE = 40.0f; // 다음 갈림길이 이 거리(m) 안이면 카메라가 조금 더 멀리 본다(V7).
constexpr float CAMERA_FORK_VIEW_TIME = 0.6f;      // 그 시선 옮김에 걸리는 시간(초).
