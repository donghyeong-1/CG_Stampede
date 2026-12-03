# 수업 근거 대조표 (COURSE_MAP)

> 기능마다 "어느 강의자료·실습의 방식으로 구현했는가"를 적는다. 틀과 규칙은 `plan_final.md` 9.1.
> 강의자료 쪽 번호는 PDF 쪽 번호(= 슬라이드 하단 번호), 실습 번호는 `C:\code\study\2-2\CG\실습3-9\실습NN`.
> 기능을 넣거나 고친 작업자가 자기 구역에 줄을 추가한다. 다른 구역은 건드리지 않는다.

열: `기능 | 코드 위치(파일:함수) | 강의자료 쪽 | 실습 | 한 줄 원리 | 수업 코드와 다른 점`

## 1. 창·메인 루프·입력 (`src/main.cpp`, `src/core/`)

| 기능 | 코드 위치 | 강의자료 | 실습 | 한 줄 원리 | 수업 코드와 다른 점 |
|---|---|---|---|---|---|

## 2. 셰이더·버퍼·텍스처·조명 (`shaders/`, `src/render/`)

| 기능 | 코드 위치 | 강의자료 | 실습 | 한 줄 원리 | 수업 코드와 다른 점 |
|---|---|---|---|---|---|

## 3. 모델·모션·효과 (`src/model/`, `src/fx/`)

| 기능 | 코드 위치 | 강의자료 | 실습 | 한 줄 원리 | 수업 코드와 다른 점 |
|---|---|---|---|---|---|

## 4. HUD·화면 전환 (`src/ui/`)

| 기능 | 코드 위치 | 강의자료 | 실습 | 한 줄 원리 | 수업 코드와 다른 점 |
|---|---|---|---|---|---|

## 5. 카메라·대상 선택·규칙 (`src/logic/`)

| 기능 | 코드 위치 | 강의자료 | 실습 | 한 줄 원리 | 수업 코드와 다른 점 |
|---|---|---|---|---|---|
| 쿼터뷰 카메라 | `src/logic/Camera.cpp:ResetCamera`, `FollowCamera`, `ViewMatrix` | 좌표계2 8·13쪽 | 실습20:440-445, 실습19:420 | 추적점에 고정 오프셋 `(4, 8, -9)`를 더한 곳이 `cameraPos`, 추적점보다 3m 앞이 `cameraTarget`, `glm::lookAt(cameraPos, cameraTarget, cameraUp)`으로 뷰 행렬을 만든다 | 실습20은 고정된 원점을 보지만 여기서는 움직이는 탑승 동물을 지수 보간으로 따라간다(범위 밖, `IMPLEMENTATION_NOTES.md` 3구역). 화면 흔들림 오프셋을 눈과 바라보는 점에 함께 더한다 |
| 원근 투영·창 크기 대응 | `src/logic/Camera.cpp:ProjectionMatrix` | 좌표계2 14·19쪽 | 실습20:438-448 | `aspect = 프레임버퍼 폭 / 높이`, `glm::perspective(glm::radians(45), aspect, 0.1, 200)`. 창을 늘리면 aspect가 바뀌어 상이 찌그러지지 않는다 | 실습과 같다. 원평면만 협곡 길이에 맞춰 200m로 길다 |
| 마우스 → NDC | `src/logic/Camera.cpp:ScreenRay` 1단계 | 지엘1 36~42쪽(마우스 콜백) | 실습14:273-285 `MousePosition` | `x = mouseX / width * 2 - 1`, `y = 1 - mouseY / height * 2`. 픽셀(좌상단 원점, y 아래로 증가)을 -1~1(y 위로 증가)로 옮긴다 | 실습14는 창 크기로 나누지만 여기서는 프레임버퍼 픽셀로 나눈다. 커서 좌표는 `Game.cpp:OnCursorPos`가 미리 프레임버퍼 비율로 바꿔 둔다(DPI가 달라도 조준이 맞도록) |
| 마우스 피킹(역변환 레이) | `src/logic/Camera.cpp:ScreenRay` 2~4단계, `src/logic/Picking.cpp:PickAnimal` | 좌표계1 14~16쪽(좌표 변환 파이프라인) | 실습14(NDC 식만) | `Vclip = P·V·M·v`를 거꾸로: NDC 점 `(x, y, ±1, 1)`에 `inverse(P·V)`를 곱하고 w로 나눠 근·원평면의 월드 점을 얻고, 둘을 잇는 레이를 동물 상자와 교차시킨다 | 수업에 없다(범위 밖, `IMPLEMENTATION_NOTES.md` "마우스 피킹", "레이-AABB 슬랩 교차") |
| 점프 보간 | `src/logic/Simulation.cpp:StartJump`, `UpdateJump` | — | 실습17:494(`glm::mix` 구간 보간), 실습23:412-419·466(점프·중력) | 진행 비율 `s = jumpTime / JUMP_TIME`로 `glm::mix(jumpStart, jumpEnd, s)`에 높이 `4·JUMP_HEIGHT·s·(1-s)`(포물선)를 더한다 | 실습23은 속도에 중력을 매 프레임 더하는 적분이고, 여기서는 0.6초 고정 비행의 닫힌 식이다. 끝점 `jumpEnd`가 움직이는 대상의 현재 등 위치를 매 프레임 따라간다(착지 규칙은 `IMPLEMENTATION_NOTES.md`) |
| 능력·쿨다운 | `src/logic/Simulation.cpp:UseAbility`, `UpdateSimulation`(타이머), `UpdateMounted`(도약 높이) | — | 실습24:81(상태 값), 실습23:496(`sin` 모션) | 지속·쿨다운을 "남은 시간" 변수로 두고 매 스텝 dt만큼 빼서 0이 되면 끝낸다. 가젤 도약 높이는 `LEAP_HEIGHT · sin(π·u)`, `u`는 지속 시간 중 진행 비율 | 실습은 위상을 계속 돌리는 반복 모션이고, 여기서는 0~π 반 주기만 써서 한 번 떠올랐다 내려온다 |
| AABB 충돌 | `src/logic/Simulation.cpp:OverlapXZ`, `CheckObstacles`, `CheckHazards` | — | 실습23:344-348 `OverlapXZ` | 축마다 `abs(중심 차) ≤ 반크기 합`이면 겹친다. 바위·통나무는 동물 상자와 겹침, 균열은 동물 쪽 z 반크기를 0으로 넣어 "동물 중심이 균열 구간 안"을 묻는다 | 실습23은 한쪽이 반지름(정사각형)이고 `<`, 여기서는 두 상자의 반크기를 받고 경계를 포함(`≤`)한다. y축은 쓰지 않고 높이는 `yOffset`(도약)으로 따로 본다 |
| 서브스텝 | `src/logic/Simulation.cpp:StepSimulation` | — | 실습21:516-518, 실습23:515-518 | `steps = max(1, ceil(dt · 120))`, `dt / steps`씩 `UpdateSimulation`을 반복한다. 프레임이 느려도 한 번에 1/120초보다 많이 움직이지 않아 얇은 균열·통나무를 건너뛰지 않는다 | 성공·실패가 정해지면 남은 서브스텝을 버린다. selftest가 dt 1/120과 1/20의 결과가 같은지 확인한다 |
| 상태 전환 | `src/core/GameState.h`(`enum class GameMode`, `HurtCause`), `src/logic/Simulation.cpp:StepSimulation`, `UpdateHurt`, `ApplyHurt` | — | 실습24:81·405-420 | `enum class` 값 하나로 지금 할 일을 나눈다. `Playing`에서 출구 도달 또는 체력 0이면 `Result`로 바꾸고, 피해 원인(`HurtCause`)에 따라 추락 연출이 다르다 | 상태 값이 `GameState` 구조체 안에 있다(전역 하나 대신 검증에서 여러 판을 동시에 만들기 위해) |
| 스테이지 데이터 | `src/logic/Stage.cpp:STAGES`, `BuildStage`, `CurrentStage` | — | 실습23:353 `SetBox`(구조체 값으로 장면 구성), 실습29:65-72(구조체 배열) | 스테이지 한 판(불타는 협곡·잿빛 숲·강기슭 탈출·훈련장)을 `StageDef` 구조체(길이, 시작 동물, 장애물·동물·통나무 목록, 조명 시작·끝 색, 하늘·벽 색, 바닥 텍스처 번호, 별 기준 시간) 하나로 적고, `BuildStage(state, stageIndex)`가 그 값을 그대로 상태로 옮긴다 | 실습은 고정 크기 배열이지만 스테이지마다 목록 길이가 달라 목록 필드는 `std::vector`로 둔다 |
| 동물 대기·자동 달리기 | `src/logic/Simulation.cpp:UpdateNpc` | — | 실습23:466(dt 곱 이동), 실습15:552(`Approach`의 상한 고정) | 매 스텝 `z += speed · dt`, 넘을 수 없는 장애물 앞 `NPC_WAIT_GAP` 지점을 넘지 않게 `min`으로 막는다 | 플레이어가 오기 전 구간(`segment > checkpoint`)의 동물은 움직이지 않는다 |
| 장애물 규칙표(통과 방식 4가지) | `src/logic/Simulation.cpp:CheckObstacles`, `CheckLeap`, `CheckCharge`, `CheckSpray`, `CheckSwim`, `CounterAnimal` | — | 실습23:344-348 `OverlapXZ`, 실습24:81(`enum class` 분기) | 장애물 종류(`enum class ObstacleType`)마다 `switch`로 통과 방식 하나를 고른다. 균열 = 동물 중심이 구간 안이면 도약 중 가젤만 무사, 바위 = 상자 겹침 때 돌진 중 들소면 부서짐, 불길 = 꺼지지 않았으면 닿는 순간 화상, 강 = 하마가 아니면 닿는 순간 빠짐. 맞는 동물은 `CounterAnimal` 하나로 정한다 | 판정은 모두 같은 `OverlapXZ`를 거친다. 부서진 바위·꺼진 불길(`consumed`)은 건너뛴다 |
| 물 뿌리기 사거리 판정 | `src/logic/Simulation.cpp:SprayWater`, `UseAbility` | — | 실습23:344-348(축별 거리 비교) | Space를 누른 순간, 불길 앞면 z − 코끼리 앞쪽 끝 z ≤ `SPRAY_RANGE`(6m)이고 아직 지나지 않은(불길 뒷면 ≥ 코끼리 중심) 불길을 끈다(`consumed = true`, `breakTime`) | 닿을 때가 아니라 누른 순간 한 번만 본다. 사거리 밖이어도 능력은 나가고 쿨다운이 돈다(오사용). 코끼리는 능력 중 빨라지지 않는다 |
| 헤엄(강) | `src/logic/Simulation.cpp:InRiver`, `MountSpeed`, `UpdateMounted`, `UpdateNpc` | — | 실습23:466(dt 곱 이동) | 동물 중심이 강 구간 안이면 속도 × `RIVER_SPEED_SCALE`(0.7), `yOffset = -SWIM_DEPTH`(0.5m 잠김). 타지 않은 동물 중 하마만 강 앞에서 멈추지 않고 건넌다 | 강 길이 6m(`RIVER_HALF_LENGTH` 3m × 2)는 점프 사거리 5.5m보다 길고, `StartJump`가 강을 사이에 둔 점프를 거절한다 |
| 능력 동작 값(abilityPose) | `src/logic/Simulation.cpp:Approach`, `UpdateSimulation` | — | 실습15:552 `Approach` | 코끼리 물 뿌리기·하마 가속 중에는 1, 아니면 0을 목표로 매 스텝 `ABILITY_POSE_SPEED · dt`씩 다가간다. 화면 쪽이 코 들기·입 벌리기 각도에 곱한다 | 실습15와 같은 식(목표를 넘지 않게 `min`/`max`) |
| 맞는 동물로 복귀 | `src/logic/Stage.cpp:SpawnHerd` | — | 실습24:81 | 복귀할 때 탈 동물 = 지나온 장애물의 `CounterAnimal`, 위치 = 그 장애물 뒷면 + 3m | 스테이지 1의 "균열 뒤 가젤, 바위 뒤 들소"를 장애물 4종으로 일반화 |
| 튜토리얼 상태 머신 | `src/logic/Tutorial.cpp:UpdateTutorial`, `StepCleared`, `EnterStep`, `RestartTutorialStep` | — | 실습24:81·405-420 | `enum class TutorialStep` 값 하나로 지금 단계를 나누고, 단계마다 통과 조건을 `switch`로 본다. 조건을 채우면 다음 값으로 바꾸고 패널을 연다 | 패널이 열린 동안 규칙 진행이 멈추고, 실패하면 체력 대신 단계 시작 지점으로 되돌린다(범위 밖, `IMPLEMENTATION_NOTES.md` "튜토리얼 안내 패널") |
| 첫 만남 안내 | `src/logic/Tutorial.cpp:CheckFirstMeeting` | — | — | 다음 장애물이 불길·강이고 처음이면 `hintsShown` 비트를 켜고 패널을 한 번 띄운다 | 비트 연산(`1u << 종류 번호`)으로 본 종류를 기억한다 |
| 별 계산 | `src/logic/Stage.cpp:ComputeStars`, `ApplyClearToSave` | — | — | 클리어 1 + 남은 체력 ≥ 2이면 1 + 기록 ≤ `starTime`이면 1. 저장은 더 좋은 값으로만 갱신 | 수업 범위 밖(`IMPLEMENTATION_NOTES.md` "별 계산과 저장 갱신 규칙") |
| 배치 규칙 검사 | `src/logic/AutoPlay.cpp:TestLayoutRules` | — | — | 스테이지 정의에서 바로 거리를 계산해 "복귀 지점에서 맞는 동물이 사거리 안", "장애물 앞에서 너머 동물은 사거리 밖", "복귀 지점·동물 자리에 통나무 없음"을 확인한다 | 개발 도구(selftest) |
