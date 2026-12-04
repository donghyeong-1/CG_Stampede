# STAMPEDE 3차 확장 코드 리뷰

검토 기준은 `c2e7fcd..4976019`의 `src/`, `shaders/` 변경이다. `4976019`를 `donghyeong-1/v3-rules`에 병합한 뒤 확인했다. 검증용 창과 입력 메시지로 확인한 범위는 아래에 적었다. 손으로 직접 플레이하거나 소리를 듣는 확인은 남아 있다.

## 고친 버그 7건

| 증상과 재현 경로 | 수정 위치 | 검증 |
|---|---|---|
| 복귀 직후 무적 시간에 사거리 끝의 뒤쪽 동물로 뛰어 착지에 실패하면 진행이 멈췄다. `UpdateJump`에서 점프를 끝낸 뒤 `ApplyHurt`가 무적을 이유로 돌아가 탑승 동물과 복귀 타이머가 모두 없는 상태에 남았다. | [Simulation.cpp](../../src/logic/Simulation.cpp#L401)의 `ApplyHurt`에서 탑승하지 않은 착지 실패도 복귀시키고 무적 중 체력을 보존한다. | `--selftest`에 무적 → 뒤쪽 점프 실패 → 체력 보존·재탑승 검사 추가. |
| 인트로를 건너뛴 뒤 같은 이벤트 묶음에서 Space·점프 클릭·K가 오면 첫 효과음이나 피해 연출을 놓칠 수 있었다. 첫 `Watch()`가 이미 콜백 처리 후의 상태를 저장했다. | [Game.cpp](../../src/core/Game.cpp#L194)의 `StartPlaying`에서 플레이 진입 즉시 비교 기준을 저장한다. | 호출 순서로 확인. 실제 음량과 소리는 수동 점검 항목에 포함했다. |
| 창 크기나 픽셀 밀도(DPI)가 바뀌고 마우스가 움직이지 않은 채 클릭하면 마지막 커서 콜백의 프레임버퍼 좌표가 남을 수 있었다. | [Game.cpp](../../src/core/Game.cpp#L422)의 `UpdateMousePosition`과 `RefreshMousePosition`을 초기화·클릭·크기 변경에 사용한다. | `--selftest` 창 크기 4종과 `--tracktest` 좌우 곡선 피킹 통과. 실제 DPI 변경 직후 클릭은 수동 점검 대상이다. |
| 뛰거나 잠긴 동물의 보이는 높이와 조준 상자가 어긋났다. 앞 동물이 사거리 밖이고 뒤 동물이 사거리 안이면 조준은 뒤 동물에 불을 켜지만 클릭은 앞 동물을 골랐다. 화면 흔들림도 강조 계산 뒤에 적용돼 그 한 프레임 동안 강조와 화면 위치가 어긋날 수 있었다. | [Picking.cpp](../../src/logic/Picking.cpp#L29)의 `AnimalAabb`·`PickAnimal`에 높이를 반영하고 가장 앞의 후보를 찾은 뒤 사거리를 확인한다. [Game.cpp](../../src/core/Game.cpp#L852)는 화면 흔들림을 적용한 뒤 강조를 갱신한다. | `--selftest`에 겹친 두 동물에서 앞 동물이 사거리 밖인 경우와 앞 동물이 뛰어 레이(ray)에서 벗어나는 경우를 추가했다. |
| 선택해 확대되거나 기울어진 토끼 판과 결과 버튼은 보이는 가장자리의 일부가 클릭되지 않았다. 히트 테스트(hit test)는 움직이기 전의 사각형을 사용했다. | [Menu.cpp](../../src/ui/Menu.cpp#L236)의 `MenuItemFrame`을 그리기와 클릭에서 함께 쓰고, 화면 점을 판 좌표로 돌려 판정한다. 스테이지 선택 화면에서 포개진 판은 맨 위 판을 먼저 본다. | 그리기·판정 행렬 공유를 코드로 확인했다. 검증 창에 키보드 메시지를 보내 기록 시작·일시정지·메뉴 이동·종료도 확인했다. 판 가장자리 클릭은 수동 점검에 포함했다. |
| `--savetest`에 기존 파일을 주면 검사가 덮어쓰고 삭제했다. 인수가 없는 `--savetest`·`--screen`은 일반 실행으로 흘러 저장을 읽을 수도 있었다. | [Save.cpp](../../src/core/Save.cpp#L216)의 `RunSaveTest`는 새 임시 파일에서 검사한다. [main.cpp](../../src/main.cpp#L85)는 빠진 인수에 종료 코드 2를 반환한다. | 격리한 `save.txt`를 `--savetest`에 직접 지정하고 해시와 수정 시각이 그대로인지 확인했다. 인수 누락 두 경우에도 같은 파일을 확인했다. |
| 잘린 2판 저장에서 빠진 줄이 기본값으로 채워지고, 중복 기록 줄에서는 마지막 값이 이전 값을 지웠다. | [Save.cpp](../../src/core/Save.cpp#L53)의 `ReadSaveFile`은 2판의 필수 줄·고유 인덱스를 확인한 뒤 반영한다. 정상 1판 읽기와 모르는 줄 건너뛰기는 유지한다. | `--savetest`에 마지막 기록 줄이 없는 2판, 중복 스테이지, 판 번호 없는 2판 데이터와 빈 파일을 추가했다. 손상 시 호출자가 준 기존 상태 보존도 확인했다. |

## 고치지 않은 발견

| 심각도 | 파일·줄 | 재현 경로와 수정 방법 |
|---|---|---|
| 높음 | [Game.cpp:217](../../src/core/Game.cpp#L217), [Game.cpp:248](../../src/core/Game.cpp#L248), [Save.cpp:174](../../src/core/Save.cpp#L174) | 같은 설치에서 일반 게임 두 창을 연다. 첫 창이 새 기록이나 해금을 저장한 뒤 두 번째 창에서 캐릭터를 고르면, 두 번째 창이 시작 때 읽어 둔 `SaveData` 전체로 첫 창의 진행을 되돌릴 수 있다. 파일 교체와 별개로 쓰기 잠금 안에서 최신 파일을 읽고 이번 조작에서 바뀐 필드만 반영해야 한다. |
| 중간 | [Game.cpp:217](../../src/core/Game.cpp#L217), [Game.cpp:248](../../src/core/Game.cpp#L248) | 실행 폴더가 쓰기 금지이거나 다른 프로세스가 파일 교체를 막고 있으면 `WriteSaveFile`이 실패한다. 결과·캐릭터 메뉴가 반환값을 버리므로 화면에는 반영되지만 재실행하면 사라진다. 교체 실패 시 기존 파일이 보존되는 것은 `--savetest`로 재현했다. 호출부에서 실패를 표시하고 재시도할 수 있게 해야 한다. |

### 모델·장면에서 남은 발견

| 심각도 | 파일·줄 | 재현 경로와 수정 방법 |
|---|---|---|
| 중간 | [Scene.cpp:158](../../src/model/Scene.cpp#L158), [Scene.cpp:169](../../src/model/Scene.cpp#L169), [Scene.cpp:187](../../src/model/Scene.cpp#L187), [Track.cpp:146](../../src/model/Track.cpp#L146) | 갈림길을 크게 옆으로 붙어서 꺾을 때 0.3초 동안 동물은 `AnimalDrawBase`로 이전 위치·방향을 섞는다. 코끼리 물줄기와 뒷발 먼지의 새 조각은 꺾은 뒤의 구간 행렬로 즉시 나와 동물에서 떨어질 수 있다. 생성점·방향에 동물의 그리기 행렬을 적용한 뒤 저장하는 구간의 좌표로 되돌리면 이미 나온 조각도 각자 제자리에 남는다. 같은 함수의 불티는 추적점의 구간을 공통으로 쓰면서 z에 −6~+34m를 더하므로 갈림길 양옆에서는 생성점의 구간을 따로 고르는 편이 정확하다. |
| 중간 | [Scene.cpp:105](../../src/model/Scene.cpp#L105), [Props.cpp:1282](../../src/model/Props.cpp#L1282) | `--showcase 0 1`에서는 실제 벽과 첫 불 위치 계산에 전시 바닥 번호가 적용된다. 구조물 배치 후 불 위치를 다시 구할 때는 `CurrentStage().floorTexture`를 사용해 전시 환경과 다른 절벽의 불 위치를 추가할 수 있다. 벽을 그릴 때 사용한 `WallStyle` 하나를 구조물과 불 위치 계산에도 전달한다. |
| 낮음 | [Track.cpp:96](../../src/model/Track.cpp#L96), [Track.cpp:115](../../src/model/Track.cpp#L115), [Stage.cpp:479](../../src/logic/Stage.cpp#L479) | 기록 모드는 같은 판에서 동물 번호를 계속 늘린다. 매 바퀴 `ResetTurnBlend`로 배열 원소를 비운 뒤 더 큰 번호까지 다시 채우고, 이전 용량도 보유한다. 오랫동안 달릴수록 실제 화면의 동물 수와 무관하게 갱신용 배열이 늘어난다. 현재 동물과 살아 있는 꺾기 연출의 번호만 보관한다. |

## 의심과 확인 범위

- 갈림길의 바위 시선 검사는 20,412프레임에서 통과했다. 실제로 그려지는 구조물·나무와 규칙의 조향이 겹치는 장면은 `--proptest`의 직선 경로 검사와 다르다. 모든 좌우 조합과 기록 모드 시드에서 가림이 없는지 보려면 선택한 구간 행렬을 적용한 구조물로 카메라→플레이어 선분을 검사해야 한다. [Props.cpp:1335](../../src/model/Props.cpp#L1335), [TrackTest.cpp:167](../../src/model/TrackTest.cpp#L167)
- 본 화면과 미니맵은 불투명 → 반투명 순서이고 각 뷰포트(viewport)에서 깊이 쓰기(depth write)를 끈 뒤 월드 중심 거리로 정렬한다. 꺾은 구간의 물·안개판·그림자가 겹칠 때 중심 거리로 충분한지는 회전 중 캡처로 확인해야 한다. 화면에 실제로 잘못 섞인 사례는 확인하지 못했다. [Game.cpp:888](../../src/core/Game.cpp#L888), [Renderer.cpp:406](../../src/render/Renderer.cpp#L406), [WorldGuides.cpp:219](../../src/ui/WorldGuides.cpp#L219)
- `MAX_LEGS=4`에서 바닥 최대 묶음 번호는 7이고, 그리기 후보 7개 중 자기 구간을 뺀 길 띠 6개를 `MAX_CLIP_BANDS`에 넣는다. 현재 생성의 최대 장애물 9개에서 벽 불 구역은 최대 23개, 절벽 굴곡 구역은 최대 40개라 64·96칸 안에 들어간다. 현재 호출은 `CurrentStage(state)`의 내부 데이터를 바퀴가 넘어간 뒤까지 들고 있지 않는다. 두 기록 상태를 한 프로세스에서 번갈아 구동하면 정적 `recordStage`가 공유되지만 현재 게임 창은 한 상태를 사용한다. [Scene.cpp:56](../../src/model/Scene.cpp#L56), [Props.cpp:1096](../../src/model/Props.cpp#L1096), [Stage.cpp:174](../../src/logic/Stage.cpp#L174)
- 입력 순서는 `glfwPollEvents` → 놓거나 누른 상태를 읽는 `InputProcess` → `Update`다. 카운트다운 중 Space·좌클릭은 시작을 앞당기고, 일시정지 메뉴는 먼저 입력을 소비한다. 일시정지 전환에서 예약 입력을 지운다. 갈림길은 A/D를 누른 사건을 따로 받지 않고 서브스텝(substep)에서 전진한 직후의 x로 고른다. 가운데는 20m 앞 체크포인트로 되돌아오고, 구간이 바뀌면 `BuildStageWorld`가 새 배치를 받는다. 일반 구간 끝의 6m 이내는 갈아타기 점프가 제한되며, 마지막 구간에서는 착지 뒤 바퀴를 넘길 수 있다. 바퀴는 탑승 동물·체력·쿨다운·누적 거리를 보존한다. [main.cpp:229](../../src/main.cpp#L229), [Simulation.cpp:318](../../src/logic/Simulation.cpp#L318), [Simulation.cpp:450](../../src/logic/Simulation.cpp#L450), [Stage.cpp:492](../../src/logic/Stage.cpp#L492)

## 수업 방식에서 벗어난 곳

`plan_final.md` 2장을 기준으로 봤다. 변경 범위는 사용자 정의 클래스·네임스페이스 없이 구조체와 전역 함수를 쓰고, 셰이더는 `vertex.glsl`과 `fragment.glsl` 한 쌍이다. `Track.cpp`, `Particles.cpp`, `Renderer.cpp`의 핵심 변환은 오른쪽부터 적용하는 순서를 한국어로 설명한다.

| 위치 | 무엇 | `docs/IMPLEMENTATION_NOTES.md` 설명 여부 |
|---|---|---|
| [Game.h:18](../../src/core/Game.h#L18), [main.cpp:102](../../src/main.cpp#L102), [Game.cpp:175](../../src/core/Game.cpp#L175) | 선택값 `std::optional`, 정수 파싱 `std::from_chars`, 시간에서 새 시드를 얻는 `std::chrono` | 일부. 검증 옵션과 새 시드 동작을 설명한다. 자료형·변환의 오류 검사와 시간 값 혼합은 설명이 없다. |
| [Save.cpp:53](../../src/core/Save.cpp#L53), [Save.cpp:174](../../src/core/Save.cpp#L174), [Save.cpp:216](../../src/core/Save.cpp#L216) | 파일 경로·이름 바꾸기 `std::filesystem`, 임시 파일 순번 `std::atomic`, 로캘(locale) 고정, Windows `CreateFileW`, 검사 람다(lambda) | 일부. 저장 2판·임시 파일 교체·프로세스별 이름과 고정 소수점 표기는 설명한다. 원자 순번과 잠금 재현 방식은 간단히만 다룬다. |
| [AutoPlay.cpp:126](../../src/logic/AutoPlay.cpp#L126), [AutoPlay.cpp:201](../../src/logic/AutoPlay.cpp#L201), [RecordTests.cpp:63](../../src/logic/RecordTests.cpp#L63) | 조건 함수 템플릿(template), 람다, `std::remove_if`, 시드 별 결과 비교용 `std::set` | 일부. 자동 플레이와 자체 검증 방식은 설명한다. 템플릿·람다와 집합 비교는 설명이 없다. |
| [Record.cpp:15](../../src/logic/Record.cpp#L15), [Record.cpp:92](../../src/logic/Record.cpp#L92), [Simulation.cpp:334](../../src/logic/Simulation.cpp#L334) | 시드 섞기용 정수 비트 연산, `std::reverse`, 경계를 넘지 않는 인접 실수 `std::nextafter` | 일부. 시드 섞기와 갈림길 판정은 설명한다. 통나무 목록 뒤집기와 경계 바로 앞의 실수 선택은 설명이 없다. |
| [Renderer.cpp:413](../../src/render/Renderer.cpp#L413), [Sky.cpp:76](../../src/model/Sky.cpp#L76), [main.cpp:258](../../src/main.cpp#L258) | 람다 비교 함수, `std::sort`·`std::partial_sort`를 사용한 투명 항목·점광원·성능 수치 정렬 | 일부. 투명 항목과 불 점광원은 정렬 기준·함수까지 설명한다. 프레임 시간 백분위 계산은 설명이 없다. |
| [Scene.cpp:112](../../src/model/Scene.cpp#L112), [Scene.cpp:126](../../src/model/Scene.cpp#L126), [Scene.cpp:211](../../src/model/Scene.cpp#L211), [Models.cpp:465](../../src/model/Models.cpp#L465), [Props.cpp:1100](../../src/model/Props.cpp#L1100), [Props.cpp:1134](../../src/model/Props.cpp#L1134), [Props.cpp:1197](../../src/model/Props.cpp#L1197), [Props.cpp:1288](../../src/model/Props.cpp#L1288), [Props.cpp:1424](../../src/model/Props.cpp#L1424), [Shadows.cpp:70](../../src/model/Shadows.cpp#L70), [TrackTest.cpp:184](../../src/model/TrackTest.cpp#L184), [Menu.cpp:661](../../src/ui/Menu.cpp#L661) | 지역 람다와 `std::remove_if`로 불 위치·보이는 구간·그림자·모델·결과 화면·검사 처리 | 일부. 각 기능의 흐름은 설명한다. 무엇을 값 또는 참조로 캡처하는지와 삭제 관용구의 동작은 설명이 없다. |
| [Track.cpp:96](../../src/model/Track.cpp#L96), [Stage.h:15](../../src/logic/Stage.h#L15), [Renderer.cpp:133](../../src/render/Renderer.cpp#L133) | 동적 배열 `std::vector`를 사용한 동물별 꺾기 연출·가변 길 정의·바닥 정점 묶음 | 일부. 구간별 그리기·탑승 동물 연출·기록 생성은 설명한다. 동물 번호와 배열 크기의 수명은 설명이 없다. |
| [Rabbit.cpp:15](../../src/model/Rabbit.cpp#L15), [Rabbit.cpp:29](../../src/model/Rabbit.cpp#L29), [Rabbit.cpp:64](../../src/model/Rabbit.cpp#L64), [Models.cpp:1148](../../src/model/Models.cpp#L1148), [Models.cpp:1161](../../src/model/Models.cpp#L1161), [Models.cpp:1169](../../src/model/Models.cpp#L1169), [Models.cpp:1243](../../src/model/Models.cpp#L1243) | 모델의 이동·회전·크기 변경은 실습의 곱 순서를 따르지만 그 자리의 주석에 오른쪽부터 적용한다는 설명이 없다. | 일부. 구간 행렬·절벽 생성·토끼의 규칙은 설명한다. 이 모델 변환의 적용 순서는 설명이 없다. |
| [main.cpp:153](../../src/main.cpp#L153) | 검증 옵션 오류 문구는 한국어다. 기존 GLFW/GLEW 초기화 로그만 영어이며 새 코드의 주석은 한국어다. | 해당 없음. 주석·문서 규칙에 저촉되는 새 영어 문장형 주석은 확인하지 못했다. |

## 검증

- Visual Studio 2022 x64 Release·Debug 빌드 모두 경고 0개, 오류 0개. 두 구성에서 `--selftest` 98개(기준 96개 + 2개), 실패 0개.
- Release에서 `--savetest build\savetest.txt` 실패 0개, `--proptest` 위반 0개, `--tracktest` 실패 0개.
- 격리한 실행 폴더에 2판 저장을 두고 `--autoplay`, `--screen result-full`, `--record 7`, `--character monkey`, `--fps`, `--showcase`, `--selftest`, `--savetest`, `--proptest`, `--tracktest` 실행 뒤 해시·수정 시각이 그대로인 것을 확인했다. 읽기 경로는 `InitGame` 이전에 반환하거나 `saveEnabled`가 거짓임을 코드로 확인했다. 사용자 실행 폴더의 저장 파일은 테스트 대상으로 사용하지 않았다.
- 키보드 메시지를 검증 창에 보내 타이틀 → 기록 시작 → 일시정지 → 스테이지 선택 → 열린 토끼 선택 → 타이틀 순서를 캡처로 확인했다. 시드 7의 기록 결과에서는 ‘같은 길’·‘다시’·R을 별도 창에서 각각 눌렀다. 다음 실패 결과의 로그는 ‘같은 길’에서만 시드 7을 유지했고 세 판 모두 체력 0에 결과로 전환했다.

| 자동 플레이 | 기준 `4976019` | 수정 후 | 결과 |
|---|---:|---:|---|
| 스테이지 1 | 73.2초 | 73.2초 | 왼쪽 세 번, 체력 3 |
| 스테이지 1 `--path LRL` | 69.5초 | 69.5초 | 왼쪽 → 오른쪽 → 왼쪽, 체력 3 |
| 스테이지 2 | 83.4초 | 83.4초 | 왼쪽 세 번, 체력 3 |
| 스테이지 3 | 91.1초 | 91.1초 | 왼쪽 → 오른쪽 → 왼쪽, 체력 3 |
| 훈련장 | 16.3초 | 16.3초 | 클리어, 체력 3 |
| 기록 `7 --exit-after 100` | 87.0초에 첫 바퀴 완료 | 87.0초에 첫 바퀴 완료 | 오른쪽 → 왼쪽 → 왼쪽, 전환 시 268m·체력 3 |

## 직접 눌러 볼 순서

1. 스테이지 선택으로 가서 잠긴 토끼의 판 가운데와 가장자리를 클릭하고 Enter도 눌러 본다. 잠김 소리와 선택 유지 상태를 확인한다.
2. 스테이지 1을 열고 소개·카운트다운 중 조향·Space·클릭을 누른다. 건너뛴 직후 Space 또는 조준 클릭을 빠르게 눌러 첫 능력·점프 효과음을 듣는다.
3. 첫 갈림길에서 가운데로 들어가 피해 연출과 20m 복귀를 본다. 다시 갈 때 A를 길게 눌러 왼쪽을 탄다. 이후 갈림길에서는 D로 오른쪽을 탄다.
4. 꺾은 직후 미니맵이 도는 동안 동물을 조준해 클릭한다. 창 폭을 바꾸고 가능하면 DPI가 다른 모니터로 옮긴 뒤 마우스를 곧바로 눌러 본다.
5. 착지 직전 클릭이나 Space를 누른 뒤 P를 눌러 일시정지한다. 메뉴에서 계속을 고르고 예약 입력이 남지 않는지, 플레이 중 R로 카운트다운부터 다시 시작하는지 본다.
6. 별 9개를 모은 저장에서 토끼 판을 선택해 탑승·사거리·체력을 확인한다. 이야기 결과 또는 캐릭터 선택 뒤 게임을 다시 켜 기록과 선택이 유지되는지 확인한다.
7. 기록 모드로 첫 바퀴를 넘어간 뒤 체력이 0이 될 때까지 진행한다. 결과에서 ‘같은 길’은 같은 길 번호, ‘다시’와 R은 새 길 번호로 시작하는지 확인한다.
