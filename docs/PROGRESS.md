# 진행상황 (PROGRESS)

> Claude / Codex / Gemini 공용 인수인계 문서. 규칙은 `AGENTS.md`의 "에이전트 협업 규칙" 참고.

## 현재 상태

- 단계: 2단계 핵심 기능 구현 완료(한 판이 끝까지 이어짐). **최종 확장 계획 `plan_final.md` 확정(사용자 확인), 구현은 아직 시작 전.** 마감 2026-12-06
- 진행: `plan_final.md`의 P0·A·B·C 단계 완료, 브랜치 `refactor/course-style`(푸시됨). 동물 4종·장애물 4종, 스테이지 3개 + 훈련장, 메뉴·별점·미니맵·저장·튜토리얼까지 한 번에 이어진다. **`main`에는 아직 병합하지 않았다(사람 손 플레이 확인 뒤 병합)**
- 다음 작업: D 단계 — 사람 손 플레이 점검(아래 목록), 코드 리뷰, `main` 병합, 깨끗한 폴더 빌드 확인, 제출 묶음. 보고서·발표자료는 사용자가 양식과 함께 따로 지시할 때 시작
- 마지막 갱신: 2026-12-04 (Claude)

## 진행 중

| 에이전트 | 작업 | 건드리는 파일 | 시작일 |
|---|---|---|---|
| - | - | - | - |

## 다음 할 일

- [x] 제안서 내용 기반으로 기술 스택 및 구조 확정 (plan.md)
- [x] 프로젝트 뼈대 생성
- [x] 실행 방법을 `AGENTS.md`에 기록
- [x] 점프·탑승 판정, 능력 2종, 충돌·피해 1회, 체크포인트 복귀 (`src/logic/Simulation.cpp`)
- [x] 글자 출력(한글), 바닥 텍스처 이미지, 모델·모션 다듬기, 균열·바위 표현
- [x] 조향으로 피하는 장애물(불붙은 통나무), 점프 난이도, 피해 연출, 효과음, 일시정지·최고 기록
- [x] 최종 확장(`plan_final.md`) P0, A(수업 방식 정렬), B0, B(동물·장애물·스테이지·UI) — `refactor/course-style`
- [x] 최종 확장 C(통합 마무리: 튜토리얼 강조, 건너뛰기, 소리 연결, 문서 정리)
- [ ] 최종 확장 D: 코드 리뷰, `main` 병합, 새 폴더에 받아 빌드 확인, 제출 묶음
- [ ] **사람 손 플레이 점검(자동 검증이 못 한 것)**: ① 효과음 전부(새 파형 `Spray`·`Splash` 포함) ② 훈련장 단계별 화살표·"여기서 Space" 띠, 건너뛰기 뒤 다시 실행하면 훈련장을 건너뛰는지 ③ 스테이지 2 코끼리 "지금 Space!" 시점에 눌러 불이 꺼지는지 ④ 스테이지 3 강 첫 만남 안내, 강 출입 물소리 ⑤ 실제 클리어 뒤 `save.txt`와 스테이지 선택 카드 ⑥ 마우스 클릭 점프·메뉴 클릭, 조준 강조 색 ⑦ 창 크기를 바꾼 상태의 UI·조준·미니맵 ⑧ 타이틀 카메라 움직임이 어지럽지 않은지 ⑨ 난이도
- [ ] `docs/COURSE_MAP.md`, `docs/IMPLEMENTATION_NOTES.md` 작성(`plan_final.md` 9장. 기능을 넣는 작업자가 함께 쓴다)
- [x] 사용자 확인(`plan_final.md` 13장): 코끼리 + 불길·하마 + 강, A 단계 전부, 장수현 담당 폴더도 함께 수정
- [ ] 보고서·발표자료: **사용자가 양식과 함께 따로 지시할 때까지 시작하지 않는다**
- [x] (위 '사람 손 플레이 점검'으로 대체) 사람이 직접 플레이 테스트
- [ ] (보류, 사용자 결정) 동물 아래 그림자, 불빛 점광원
- [ ] 팀 검토: 이번에 정한 `GameState.h` 필드와 `Config.h` 수치(점프 0.6초·사거리 7m, 능력 지속 1초·쿨다운 3초 등), 스테이지 배치(`Stage.cpp`의 `HERD`)
- [ ] 난이도·연출 조정: 속도, 장애물 간격, 카메라 오프셋, 조명 색 (plan.md 11장)
- [x] 산불 효과(불타는 나무·불꽃·연기·불티)와 달리는 동물의 흙먼지 (`src/fx/Particles.cpp`)
- [ ] (선택) OBJ 모델
- [ ] 다른 PC 실행용 VC++ 재배포 패키지 대응 (glfw3.lib가 /MD)
- [ ] 개발 기록(AI 활용 사례) 정리 — `docs/AI_LOG.md` (plan.md 10장)

## 결정 사항

| 날짜 | 결정 | 이유 |
|---|---|---|
| 2026-11-11 | Windows PC용으로 C++과 OpenGL을 사용한다. | 모바일 게임 Rodeo Stampede의 갈아타기 방식을 수업 과제의 키보드·마우스 상호작용으로 구현하기 위해서다. |
| 2026-11-11 | 협곡 1개와 탑승 동물·장애물 각 2종을 기본 범위로 잡는다. OBJ 모델과 먼지는 선택 기능으로 둔다. | 두 사람이 먼저 핵심 플레이를 완성하고 일정에 따라 연출을 추가할 수 있다. |
| 2026-11-11 | `AGENTS.md`를 공통 규칙 원본으로, `docs/PROGRESS.md`를 공유 진행 문서로 사용 | 세 에이전트가 동일한 컨텍스트로 작업하기 위함 |
| 2026-11-12 | 빌드는 CMake가 아니라 수업 실습 틀의 Visual Studio 솔루션(`Stampede.sln`) + GLEW/GLFW/GLM 동봉(`third_party/`) 사용 | 사용자 요청: 실습 14~24 틀 활용. 두 팀원이 수업과 같은 환경에서 바로 빌드 |
| 2026-11-12 | 런타임은 `/MD`(정적 `/MT` 불가) | 동봉 glfw3.lib가 /MD로 빌드됨. 다른 PC에는 VC++ 재배포 패키지 필요할 수 있음 |
| 2026-11-12 | 화면 오른쪽 = 월드 -X (D 조향은 -X) | 진행 방향 +Z를 보는 카메라에서는 오른쪽이 -X. `cfg::STEER_RIGHT_SIGN` |
| 2026-11-12 | 피킹은 프레임버퍼 픽셀 기준(창 좌표를 비율로 변환) | 창 크기·DPI가 달라도 조준이 맞도록 |
| 2026-11-16 | 게임 규칙은 `src/logic/Simulation.cpp`에 모으고 OpenGL을 호출하지 않는다. `Stampede.exe --selftest`로 창 없이 검증 | 규칙을 바꿀 때마다 "클리어 가능한가, 피해가 1회만 들어가는가"를 자동으로 확인하기 위해 |
| 2026-11-16 | 점프는 날아가는 동안 대상의 현재 위치를 따라가고, 착지 순간 대상이 없거나·추락 중이거나·너무 멀면 실패(체력 -1). 빈 곳 클릭은 무시 | 동물이 계속 움직이므로 예측 착지는 거의 항상 빗나간다. 실수 클릭으로 체력을 잃지 않게 함 |
| 2026-11-16 | 타지 않은 동물은 넘을 수 없는 장애물 4m 앞에서 멈춰 기다린다. 가젤은 균열을 스스로 뛰어넘는다. 다음 구간 동물은 플레이어가 장애물을 넘은 뒤 달리기 시작 | 장애물 앞에서 필요한 동물이 항상 사거리 안에 있게 하고, 장애물 너머로 점프해 건너뛰는 것을 막기 위해 |
| 2026-11-16 | 바위는 협곡 폭 전체를 막는 장벽. 스테이지는 길이 100m, 균열 → 바위 → 균열 → 바위 | 옆으로 피해 갈 수 없어야 "맞는 동물로 갈아타기"가 의미 있다. 장애물 2개로는 한 판이 15초라 너무 짧았다 |
| 2026-11-16 | 피해를 받으면 0.9초 연출 후 마지막으로 지난 장애물 뒤(체크포인트)에서 탑승 상태로 복귀, 1.5초 무적 | 제안서의 "안전 구간 복귀"와 "피해 1회 적용" |
| 2026-11-16 | 불·연기·먼지는 반투명 빌보드 입자가 아니라 **작은 큐브 조각**으로 표현한다. 사라질 때는 투명해지는 대신 크기가 0으로 줄어든다 | 사용자 요청. 상자 조합 모델과 같은 블록 느낌으로 통일 |
| 2026-11-16 | 조향용 장애물로 불붙은 통나무(`Hazard`)를 추가. 폭 일부만 막고, 부딪히면 체력 -1. 가젤 도약으로 넘고 들소 돌진으로 부술 수 있다. 타지 않은 동물은 스스로 비켜 간다 | 균열·바위가 폭 전체를 막아 A/D 조향을 쓸 일이 없었다 |
| 2026-11-16 | 점프 사거리 7m → 5.5m. 착지 판정은 "뛰어내린 동물의 속도만큼 앞으로 실려 간 지점"에서 대상까지 거리로 잰다(사거리의 1.15배 이내) | 점프가 거의 실패하지 않던 문제. 앞서 달리는 동물은 닿기 쉽고 뒤에 멈춘 먼 동물은 닿지 못한다 |
| 2026-11-16 | 효과음은 파일 없이 코드로 파형을 만들어 `PlaySound`(winmm)로 재생. 한 번에 한 소리만 나고 배경음은 없다 | 외부 라이브러리·소리 파일 없이 구현. 동시 재생이 필요하면 `waveOut` 혼합으로 바꿔야 한다 |
| 2026-11-16 | 최고 기록은 실행 파일 옆 `best_record.txt`에 저장(자동 플레이 기록은 저장하지 않음) | 다시 실행해도 기록 유지. `bin/`은 git에서 제외되므로 PC마다 따로 남는다 |
| 2026-11-16 | 글자는 Windows GDI로 그려 텍스처로 올린다(`render/Text.cpp`, 맑은 고딕) | 폰트 파일·외부 라이브러리 없이 한글 표시. Windows 전용 과제라 문제없음 |
| 2026-11-16 | 바닥 텍스처는 `assets/textures/ground.bmp`를 자체 BMP 로더로 읽는다. 그림은 `tools/make_ground_texture.py`로 생성 | stb_image 등을 내려받지 않고 이미지 텍스처 매핑을 구현. 같은 이름의 24비트 BMP로 바꿔 넣을 수 있다 |
| 2026-11-16 | `.gitignore`의 `bin/`을 `/bin/`으로 변경하고 `third_party/bin/x64/glew32.dll`을 커밋 | 기존 규칙이 `third_party/bin/`까지 무시해 DLL이 저장소에 없었고, 새로 받은 PC에서 빌드 후 복사 단계가 실패했다 |
| 2026-12-04 | 코드는 수업 강의자료·실습 14~31 방식으로 정렬한다(셰이더 1벌, `model/view/projection`, `lightPos` 조명, stb_image, 구조체 + 전역 함수). 수업에 없는 구현은 `docs/IMPLEMENTATION_NOTES.md`에 설명을 남긴다 | 사용자 요청. 과제 평가 기준이 수업 내용이고, 담당자가 질문을 받았을 때 설명할 수 있어야 한다 |
| 2026-12-04 | 제안서의 "방향광"은 수업의 점광원 식(`lightPos`)을 그대로 쓰되 광원을 플레이어 기준 높고 먼 곳에 두어 구현한다 | 수업은 점광원 Phong만 다룬다. 식을 바꾸지 않고 방향광처럼 보이게 할 수 있다 |
| 2026-12-04 | 추가 범위: 코끼리 + 불길 장벽, 하마 + 강, 스테이지 2·3, 튜토리얼 스테이지, 스테이지 선택·인트로·일시정지 메뉴·별점·미니맵 (사용자 확정) | 사용자 요청(동물·장애물 2개씩, 스테이지 2개, UI/UX, 튜토리얼). 조합은 블렌딩·계층 변환·뷰포트 분할 등 수업 기법을 보여 주는 쪽으로 골랐다 |
| 2026-12-04 | 오케스트레이션 작업자 모델은 Opus 5.5, 추론 강도 높음 | 사용자 지정 |
| 2026-12-04 | 최고 기록 파일 `best_record.txt`를 없애고 `save.txt`(튜토리얼 완료, 열린 스테이지 수, 스테이지별 최고 기록·별)로 바꿨다. 자동 플레이와 `--screen` 실행은 저장하지 않는다 | 스테이지가 여러 개가 되어 진행 상황을 저장해야 한다. 검증 실행이 사용자 기록을 덮어쓰지 않게 |
| 2026-12-04 | `STAGES[0~2]` = 본 스테이지 1~3, `STAGES[3]` = 훈련장(`TUTORIAL_STAGE`). 별은 클리어 1 + 남은 체력 2 이상 1 + `StageDef::starTime` 이내 1 | 기존 스테이지 번호 0의 뜻을 유지. 별 기준 시간은 봇 기록보다 넉넉하게(35/50/65초) |
| 2026-12-04 | 코끼리는 능력 중에 빨라지지 않는다. 강 건너편으로의 점프는 "강 전체가 사이에 있으면" 금지한다. 첫 만남 안내는 불길·강에만 띄운다 | 물 뿌리기는 서서 하는 동작. 사거리만으로는 강 안에서의 점프를 구분할 수 없다. 스테이지 1 동작을 바꾸지 않기 위해 |
| 2026-12-04 | UI 겉모습을 "나무 표지판·손으로 만든 느낌"으로 다시 만든다. 글꼴은 배민 주아(`assets/fonts/Jua-Regular.ttf`, OFL 1.1). 설명 문구·조작 힌트 줄·색 버튼·검은 패널·글자 그림자·기호(★ ▶ ·)를 없앤다 | 사용자 지적: 기존 UI가 AI가 만든 느낌이 강하다(문구 과다, 색 상자, 맑은 고딕 + 그림자, 전부 가운데 정렬) |
| 2026-12-04 | Esc는 플레이 중 일시정지 메뉴, 선택·결과 화면에서는 뒤로, 타이틀에서만 종료 | 메뉴가 생겨 실수로 종료되는 것을 막는다 |
| 2026-12-04 | 텍스처 mipmap은 유지한다(수업은 `GL_LINEAR`만 다룸). 범위 밖 항목으로 설명을 남긴다 | 사용자 확정: `GL_LINEAR`만 쓰지 않아도 된다 |
| 2026-12-04 | 수업 방식 정렬은 클래스·네임스페이스 전환까지 전부 한다. 장수현 담당 폴더(`render/`, `model/`, `ui/`)도 함께 고친다. 보고서·발표자료는 사용자가 따로 지시할 때 시작한다 | 사용자 확정 |

## 작업 로그 (최신순)

### 2026-12-04 · Claude (오케스트레이터) — UI 재디자인 병합
- 한 일: 사용자 지적("UI가 AI가 만든 느낌")에 따라 UI 겉모습을 "나무 표지판·손으로 만든 느낌"으로 다시 만들었다. 작업자 1명(Opus 5.5, 높음, 작업 트리 `course-ui`)이 두 차례에 걸쳐 작업했고(cd473d0, c8ec734·bf74e0f), 설치된 스킬 `game-ui-ux`, `design:design-critique`, `design:ux-copy`, `design:accessibility-review`, `game-feel`을 불러 검토하며 고쳤다. 기능·화면 흐름·조작·저장·규칙은 그대로다.
  - 글꼴: 배민 주아(`assets/fonts/Jua-Regular.ttf`, OFL 1.1)를 `AddFontResourceExW`로 올려 쓴다. 글꼴에 없는 글자가 있으면 그 문자열만 맑은 고딕으로 그리고 `std::cerr`에 알린다(모든 화면에서 0건 확인).
  - 그리기: 렌더러에 `T·R·S` 부모 행렬 UI 그리기(`UiPivot`, `DrawUiRect`, `DrawUiLabel`)와 텍스처 사각형을 넣어 판을 기울인다. UI 그림(나무판·종이·밧줄·별·하트·발자국·못·키·장애물·동물)은 `tools/make_ui_textures.py`로 만든 `assets/textures/ui/*.png`다.
  - 화면: 타이틀(매단 간판 + 말뚝의 널빤지 메뉴), 스테이지 선택(밧줄에 매단 판, 잠긴 판은 X자 널빤지), 인트로(떨어지는 판), HUD(하트·나무 틀 초상·게이지·Space 키 그림·장애물 → 동물 꼬리표·밧줄 진행 표시), 미니맵 나무 틀, 튜토리얼 종이, 일시정지(조작법 판은 여기에만), 결과 판(별이 하나씩 찍힘).
  - 없앤 것: 화면마다 있던 조작 힌트 줄, 타이틀의 조작법 세 줄, 색 버튼, 노란 테두리, 검은 덮개, 글자 그림자, 글꼴 기호(★ ▶ ·), "STAGE n · 이름" 표기.
  - 문구: 메뉴 낱말을 짧게 통일(시작·계속·다시·다음·스테이지·뒤로·나가기). `src/logic/Tutorial.cpp`·`Simulation.cpp`의 안내·알림 문자열을 짧게 고쳤다(문자열만, 로직 변경 없음. selftest는 문구를 비교하지 않는다).
  - 오케스트레이터가 병합본을 직접 찍어 `design:design-critique` 틀로 검토해 2차 수정 8건을 보냈다: 잠긴 판 이름 가림, 위아래 띠의 가로줄 무늬, 판 크기, HUD 그림 가독성, 동물 그림, 결과 판 줄 배치, 선택 표시, 문구 길이.
- 검증: Release 전체 재빌드·Debug 빌드 경고 0, `--selftest` 57개, `--savetest` 통과. 병합본에서 타이틀·스테이지 선택·스테이지 2·3 HUD·결과·튜토리얼 화면을 새로 찍어 8건이 모두 반영된 것을 직접 확인했다. 작업자는 네 스테이지 자동 플레이, 800×600·1920×1080, 창 메시지 방식의 키보드·마우스 메뉴 조작을 확인했다. `docs/ui/` 그림 24장을 새로 바꿨다.
- **검증하지 못한 것**: 실제 하드웨어 입력, 효과음. 남은 아쉬운 점: 선택한 스테이지 판이 튀어나올 때 옆 판과 조금 겹친다, 작은 크기에서 하마의 입 모양이 약하다, "뒤로"·결과의 "스테이지" 판 글자가 작다.
- 다음 에이전트 참고: UI 그림을 바꾸려면 `tools/make_ui_textures.py`를 고쳐 다시 만든다(외부 그림을 넣지 않는다). 글꼴·그림 방식의 설명은 `docs/IMPLEMENTATION_NOTES.md`, 수업 근거는 `docs/COURSE_MAP.md` 4구역.

### 2026-12-04 · Claude (오케스트레이터) — C 단계 병합
- 한 일: 작업자 C-3(`course-ui`, 8061512)의 통합 마무리를 `refactor/course-style`에 병합했다(충돌 없음).
  - 훈련장 강조: 갈아탈 동물 위 노란 화살표, 통나무 위 주황 화살표, 균열·바위 앞 "여기서 Space" 띠와 글자(`ui/WorldGuides`, `TutorialHighlight` 사용).
  - 훈련장 일시정지 메뉴에 "튜토리얼 건너뛰기"(`save.tutorialDone` 저장 후 스테이지 선택).
  - 소리·연출: 네 동물 능력 소리(코끼리 `Sfx::Spray` 신규, 하마는 `Charge` 재사용), 강 출입 `Sfx::Splash` 신규, 불길 꺼짐 소리 + 짧은 흔들림, 새 피해 원인 처리.
  - HUD: 능력 쓸 시점 안내("지금 Space!" 등), 스테이지 카드·인트로 내용을 `STAGES`에서 읽음, 별 기준 문구를 `STAR_HP_REQUIRED`·`starTime`에서 읽음, 결과 화면 글자 겹침 수정. 타이틀·선택 화면에서 카메라가 천천히 움직인다.
  - 설명 문서 두 개를 병합 뒤 코드에 맞게 정리했다.
- **이번에 고쳐진 기존 버그**: 사람이 클릭·Space로 시작한 점프·능력의 소리가 나지 않던 문제(상태를 갱신 시작 때 찍어 비교했는데 입력 콜백이 그 전에 상태를 바꿨다. 지난 갱신 끝 상태와 비교하도록 변경). 불길이 꺼질 때 바위 파괴 연출이 나오던 문제(종류별로 셈). 튜토리얼에서 피해음·흔들림이 없던 문제.
- 검증: Release 전체 재빌드·Debug 빌드 경고 0, `--selftest` 57개 통과, `--savetest` 통과. `--autoplay --stage 1 / 2 / 3 / t`를 다시 돌려 네 가지 모두 성공 결과 화면까지 가는 것을 스크린샷으로 확인(24.6 / 39.6 / 48.9 / 16.3초, 본 스테이지는 별 3개), 실행 뒤 `save.txt`가 생기지 않음. 훈련장 강조 화면과 스테이지 2 HUD는 `docs/ui/`의 그림으로 확인.
- **검증하지 못한 것**: "다음 할 일"의 사람 손 플레이 점검 목록 전부. 소리는 연결 경로만 코드로 확인했고 귀로 들어 보지 못했다.
- 다음 에이전트 참고(작업자가 남긴 규칙 쪽 개선점, 고치지 않음): ① 봇의 능력 시점(균열 1.2m, 바위 2.0m, 불길 `SPRAY_RANGE` - 2)과 HUD의 "지금" 거리(균열·바위 2.5m, 불길 `SPRAY_RANGE`)가 다르다. 규칙 쪽에 판정 함수 하나를 두면 같이 쓸 수 있다. ② `Game.cpp:PlayerInRiver`가 규칙의 static `InRiver`와 같은 계산을 따로 한다. ③ `TutorialHighlight`의 도약·돌진 단계는 다음 장애물 번호를 그대로 쓴다(정상 진행에서는 맞음). 화면 그림은 `docs/ui/`(21장), `docs/showcase/`(7장), `docs/aligned/`(6장)에 있다.

### 2026-12-04 · Claude (오케스트레이터) — B 단계 병합
- 한 일: 작업자 3명(Opus 5.5, 높음)의 결과를 `refactor/course-style`에 병합하고 서로 연결했다.
  - B-1(`course-logic`, 8aacd2d): 장애물 규칙표 4종(`CounterAnimal`), 코끼리 물 뿌리기(`SPRAY_RANGE` 안의 불길을 끔), 하마 헤엄(물에서 감속·잠김), `STAGES[1]` 잿빛 숲(130m)·`STAGES[2]` 강기슭 탈출(160m)·`STAGES[3]` 훈련장(60m), `logic/Tutorial`(6단계 상태 머신, 패널 동안 정지, 실패 시 단계 시작 복귀, 첫 만남 안내), `ComputeStars`, `ApplyClearToSave`.
  - B-2(`course-render`, 23214d3): 코끼리(코 3마디 부모 행렬 체인)·하마(아래턱) 모델, 불길 장벽(발광 반투명 판)·강(강바닥 + 흐르는 반투명 물 평면), 물줄기·물보라·연기 조각, 스테이지별 조명·하늘·절벽·바닥 텍스처, 숲 모양 벽, 텍스처 3종 추가, `--showcase`.
  - B-3(`course-ui`, d3366d5): `Title → StageSelect → Intro → Playing → Result` 흐름, 일시정지 메뉴, 키보드·마우스 공용 메뉴(`ui/Menu`), HUD 아이콘·다음 장애물 안내, 사거리 원·맞는 동물 화살표·미니맵(`ui/WorldGuides`, 실습22 뷰포트 분할), `save.txt`, 실행 옵션 `--stage / --screen / --window / --savetest`.
  - 병합 때 한 일: `Game.cpp`·`main.cpp` 충돌 해소(전시 장면 + 새 화면 흐름을 함께 살림), B-3의 임시 함수(`CounterAnimal`, `ComputeStars`, `ApplyClearToSave`, `CloseTutorialPanel` 등)를 logic 쪽 구현으로 교체, 튜토리얼 패널이 `PanelTitle / PanelText`를 쓰도록 연결, 클릭을 `PickAnimal(..., false)`로 바꿔 "너무 멀다" 알림이 뜨게 함, 미니맵의 `BeginScene` 호출에 배경색 인자 추가, 월드 그리기·효과 방출을 `src/model/Scene.cpp`로 분리, `Config.h`에 `merge=union` 설정.
- 검증: Release·Debug 빌드 경고 0, `--selftest` 57개 통과(기존 31 + 새 26), `--savetest` 통과. `--autoplay --stage 2 / 3 / t`를 돌려 세 스테이지 모두 성공 결과 화면까지 가는 것을 스크린샷으로 확인했다(스테이지 3은 48.9초, 별 3개). `--showcase`, `--screen tutorial`, `--screen select` 화면도 직접 확인했다. 자동 플레이 뒤 `save.txt`가 생기지 않는 것도 확인했다.
- **검증하지 못한 것**: 사람 손 조작 전부(마우스 클릭 점프, 메뉴 클릭, 실제 클리어 시 `save.txt` 기록), 효과음, 창 크기를 바꾼 상태의 조준. 메뉴는 작업자가 창 메시지를 직접 보내는 방식으로만 확인했다.
- 알려진 아쉬운 점: 조명이 뒤에서 와서 동물 앞면이 어둡다. 불길 판이 멀리서 주황 벽처럼 보인다. 반투명 정렬이 중심 거리 기준이라 강과 불길이 2m 안으로 붙으면 순서가 틀릴 수 있다(지금 배치는 떨어져 있다). 숲 모양 벽은 `floorTexture == 1`로 정한다(`StageDef`에 따로 필드를 두지 않았다).
- 다음 에이전트 참고: 새 스테이지를 넣으려면 `src/logic/Stage.cpp`의 `STAGES[]`에 정의를 추가하고 selftest의 배치 규칙 항목을 통과시킨다. 화면 확인 명령은 `AGENTS.md`의 "검증" 줄에 모았다.

### 2026-12-04 · Claude (오케스트레이터) — A 단계 병합
- 한 일: 작업자 2명(Opus 5.5, 높음)이 각자 작업 트리에서 한 수업 방식 정렬을 `refactor/course-style`에 병합했다.
  - A-L(`donghyeong-1/course-logic`, b2d768b): `Camera` 클래스 → 전역 `cameraPos / cameraTarget / cameraUp` + 함수(`ResetCamera`, `FollowCamera`, `ViewMatrix`, `ProjectionMatrix`, `ScreenRay` 등), 피킹 레이를 NDC → `inverse(P·V)` → w 나눗셈으로 풀어 씀, `OverlapXZ` 충돌과 `ceil(dt·120)` 서브스텝, `StageDef STAGES[]`와 `BuildStage(state, stageIndex)`, `state.stageIndex / stageLength`.
  - A-R(`donghyeong-1/course-render`, 264a951): 셰이더 1벌(`shaders/vertex.glsl`, `fragment.glsl`, 실습26 조명 식 + 텍스처·알파·안개), `Shader / Mesh / Renderer / ParticleSystem / TextCache / Game` 클래스 → 구조체 + 전역 함수, 한 VBO를 범위로 나눠 그림, 바닥 UV를 정점에 굽기, 멀리 둔 점광원, stb_image(mipmap 유지), RGBA 글자, 실습14 뼈대의 main·콜백 4개, 부모 행렬 체인 모델, `Particle` 고정 배열, 반투명 그리기 단계(`DrawTransparentCube`, `DrawTransparentObjects`).
  - 병합 충돌(`Game.cpp`, `Game.h`, `Config.h`)은 화면 쪽 버전을 받고 카메라·`BuildStage` 호출부를 새 이름으로 맞췄다. 월드 끝 z는 `gameState.stageLength` 기준 함수(`WorldZEnd`)로 바꿨다.
  - B0: `GameState.h`에 `AnimalType::Elephant / Hippo`, `ObstacleType::FireWall / River`, `HurtCause::Fire / Water`, `GameMode::StageSelect / Intro`, `TutorialStep`, `TutorialState`, `SaveData`, `PLAY_STAGE_COUNT`, `TUTORIAL_STAGE` 추가. `Config.h`에 `SPRAY_RANGE`, `RIVER_*`, `INTRO_TIME` 등 추가.
- 검증: 병합 후 Release 전체 재빌드·Debug 빌드 경고 0, `--selftest` 31개 통과(기존 27 + 서브스텝 2, 레이 일치 1, 스테이지 정의 1). 자동 플레이 화면 4장을 `docs/baseline/`과 직접 비교해 구도·모델·UI·글자가 같음을 확인했다.
- **기준 화면과 달라진 점**: 실습26 식은 주변광에도 `lightColor`를 곱하므로 그림자 쪽이 약간 더 붉다. `AMBIENT_STRENGTH 0.33`, 조명 세기 0.96 → 0.82, 끝 색 (1, 0.55, 0.35)로 맞췄다. 조준 강조는 이제 조명 전에 `objectColor`에 섞는다.
- **검증하지 못한 것**: 조준 강조 색, 창 크기를 바꿨을 때의 UI(뷰포트를 `FramebufferSizeCallback`에서만 설정), 효과음. 사람 손 플레이로 확인해야 한다.
- 다음 에이전트 참고: 그리기 함수 목록은 `src/render/Renderer.h`, 수업 근거는 `docs/COURSE_MAP.md`, 범위 밖 구현 설명은 `docs/IMPLEMENTATION_NOTES.md`. `Config.h`의 `STAGE_LENGTH`는 `GameState::stageLength`의 기본값으로만 남아 있다. `Game.cpp`의 `fireSpots`는 아직 시작할 때 한 번만 계산한다(스테이지가 바뀌면 다시 계산해야 함).

### 2026-12-04 · Claude
- 한 일: 최종 확장 계획 `plan_final.md` 작성. 강의자료 PDF 7개(전 쪽)와 실습 14~31(전 파일)을 읽어 "수업 방식 기준표"를 만들고, 현재 코드와의 차이 15건(A1~A15), 제안서 3장 기능별 수업 근거 대조표, 새 동물·장애물·스테이지 설계, UI/UX, 튜토리얼, 단계별 작업 순서와 통과 조건을 정리했다. 코드는 바꾸지 않았다.
- 검증: 작성 전 `bin/Release/Stampede.exe --selftest` 27개 통과(종료 코드 0)를 확인했다. 계획 문서 자체는 검증 대상이 아니다.
- 변경 파일: `plan_final.md`(신규), `plan.md`(머리말 한 줄), `AGENTS.md`(코딩 규칙 한 줄), `docs/PROGRESS.md`
- 다음 에이전트 참고:
  - 강의자료 PDF는 Read 도구로 렌더링되지 않는다(pdftoppm 없음). PyMuPDF로 텍스트를 뽑아 읽는다. 기준은 `plan_final.md` 2장에 정리돼 있으므로 다시 읽을 필요는 거의 없다.
  - 강의 슬라이드에 남은 옛 코드(`glutSwapBuffers`, `glColor3f`, `gluSphere`, `Keyboard(unsigned char, int, int)`)와 조명 19쪽의 오류(`float diffuse`, uniform 선언 누락)는 따라 하지 않는다. 실습26의 셰이더가 올바른 기준이다.
  - `stb_image.h`는 `C:/code/study/2-2/CG/실습3-9/third_party/include/`에 있다. 이 저장소의 `third_party/include`에는 아직 없다.
  - `plan_final.md` 13장의 네 가지는 같은 날 사용자가 확정했다(기본안 그대로, 보고서·발표자료만 별도 지시 대기).


### 2026-11-16 · Claude (3)
- 한 일:
  - 불꽃·연기·불티·흙먼지를 빌보드 입자에서 작은 큐브 조각으로 교체(`src/fx/Particles.cpp`). 입자용 셰이더(`shaders/particle.*`)와 렌더러의 입자 함수는 삭제.
  - 불붙은 통나무 6개 추가(`Stage.cpp`의 `logs`), 충돌·회피 규칙(`Simulation.cpp`의 `CheckHazards`, `DodgeDirection`).
  - 점프 사거리·착지 판정 조정(`PlayerState::jumpCarry` 추가).
  - 피해 시 붉은 번쩍임(HUD)과 화면 흔들림(`Camera::SetShake`), 바위·통나무 파괴 때도 흔들림.
  - 효과음 11종(`src/audio/Sound.cpp`), 일시정지(P), 최고 기록 저장·표시.
- 검증: Debug/Release 빌드 경고 없음. `--selftest` 27개 항목 통과(통나무 4개, 뒤쪽 동물 착지 실패 2개 추가). `--autoplay` 캡처로 블록 효과·통나무·결과 화면의 신기록 표시 확인.
- **검증하지 못한 것**: 효과음(자동 플레이는 소리를 끄며, 귀로 확인할 수 없음), 일시정지 화면, 피해 시 번쩍임·흔들림(자동 플레이가 피해를 입지 않아 화면으로 보지 못함), 실제 마우스·키보드 조작.
- 공용 상태 변경(`core/GameState.h`): `Hazard` 구조체와 `GameState::hazards`, `HurtCause::Log`, `PlayerState::jumpCarry`, `GameState::paused`·`bestTime`·`newRecord`.
- 다음 에이전트 참고: 통나무 위치를 바꿀 때는 기다리는 동물 자리와 복귀 지점(x=0, 장애물 뒤 3m)을 피하고 selftest를 돌린다. `PlaySound`는 소리를 하나만 내므로 한 프레임에 겹치는 소리는 `Game::UpdatePlaying`에서 하나만 고른다.

### 2026-11-16 · Claude (2)
- 한 일: 입자 효과 추가. 절벽 턱 위에 그을린 나무를 세우고 불꽃·연기를 내며, 협곡 안에 불티가 날린다. 달리는 동물 뒷발에서 흙먼지가 피어오르고, 점프 착지·가젤 도약 착지·바위 파괴 때 먼지가 터진다.
- 방식: 입자 하나 = 카메라를 향하는 사각형(빌보드) 한 장. 텍스처 없이 셰이더에서 둥글게 옅어지는 점을 만든다. 불꽃·불티는 가산 혼합(`GL_ONE`), 연기·먼지는 알파 혼합. 깊이 검사는 하되 기록하지 않는다(`glDepthMask(GL_FALSE)`).
- 검증: Debug/Release 빌드 경고 없음, `--selftest` 통과(효과는 규칙에 영향 없음), `--autoplay` 캡처로 불꽃·먼지·바위 파괴 먼지 확인.
- 변경 파일: `src/fx/Particles.*`(신규), `shaders/particle.vert|frag`(신규), `src/render/Renderer.*`, `src/model/Models.*`, `src/core/Game.*`
- 다음 에이전트 참고: 입자 수 상한은 3000개(`Particles.cpp`의 `MAX_PARTICLES`). 불 위치는 `CanyonFireSpots`가 절벽 그리기와 같은 계산(`MakeWallBlock`)으로 만든다. 저사양 PC에서 느리면 방출량(`CountFor`의 초당 개수)을 줄인다.

### 2026-11-16 · Claude
- 한 일: 사용자 요청으로 담당 구분 없이 2단계 전체 구현.
  - 로직: 점프·탑승 판정, 가젤 도약·들소 돌진, 균열·바위 충돌, 피해 1회·무적, 체크포인트 복귀, 성공/실패 판정, 스테이지 배치(장애물 4개), 자동 플레이 봇과 자체 검증.
  - 화면: 한글 글자 출력, 타이틀·HUD(체력·탑승 동물·능력 게이지·진행 막대·다음 장애물 안내·안내 문구)·결과 화면, 바닥 텍스처 이미지, 가젤·들소·원숭이 모델 세부(뿔·목·혹·꼬리·팔), 균열 구덩이, 바위 장벽과 파편, 절벽, 안개.
- 검증: Debug/Release x64 경고 없이 빌드. `--selftest` 21개 항목 통과(Debug·Release). `--autoplay`로 실행해 타이틀·플레이·균열 통과·바위 돌파·결과 화면을 캡처해 눈으로 확인.
- **검증하지 못한 것**: 실제 마우스 클릭 점프와 키보드 조향(로직 함수는 검증했지만 입력 장치로는 안 해 봄), 창 크기를 바꾼 상태의 화면, 사람이 느끼는 난이도.
- 변경 파일: `src/core/*`, `src/logic/{Simulation,AutoPlay,Stage}.*`(신규 포함), `src/render/{Text,Texture,Renderer}.*`, `src/model/Models.*`, `src/ui/Hud.*`, `src/main.cpp`, `shaders/*`, `assets/textures/ground.bmp`, `tools/make_ground_texture.py`, `third_party/bin/x64/glew32.dll`, `.gitignore`, `AGENTS.md`, `plan.md`
- 공용 상태 변경(`core/GameState.h`): `Animal`에 `segment`·`yOffset`·`waiting`, `Obstacle`에 `breakTime`, `PlayerState`에 `jumpStart`·`jumpEnd`·`invincibleLeft`·`respawnTimer`·`hurtCause`·`checkpoint`, `GameState`에 `notice`·`noticeLeft` 추가.
- 다음 에이전트 참고: 수치나 배치를 바꾸면 반드시 `bin/Release/Stampede.exe --selftest`를 돌린다. 화면 확인은 `--autoplay --shot <초> <파일.bmp> --exit-after <초>`. Windows 헤더의 `near`/`far`/`DrawText` 매크로와 이름이 겹치지 않게 주의.

### 2026-11-12 · Claude
- 한 일: 실습 14~24(특히 공통틀·19·21·23) 틀을 활용해 프로젝트 뼈대 제작. Debug/Release x64 MSBuild 경고 없이 빌드, 실행하여 셰이더 컴파일 오류 없음·Enter로 Title→Playing 전환·장면(바닥 텍스처, 동물 6마리, 원숭이, 균열·바위, HUD) 렌더 확인(스크린샷).
- 변경 파일: `Stampede.sln`, `Stampede.vcxproj`, `StampedeSettings.props`, `.gitignore`, `src/**`, `shaders/*`, `third_party/**`(실습3-9 동봉본 복사, 약 7MB), `plan.md`, `AGENTS.md`, `docs/PROGRESS.md`
- 파일 소유(권장): `render/ model/ ui/`=장수현, `logic/`=김동형, `core/`=공동(변경 시 여기에 기록)
- 다음 에이전트 참고: 점프·능력·충돌은 `Game.cpp`의 TODO 두 곳이 진입점이다. 미검증: 마우스 클릭 버튼·창 크기 변경·피킹 정확도(수동 확인 필요, 자동 검증은 Enter 전환과 렌더 스크린샷만 수행). 커밋·푸시는 하지 않았다.

### 2026-11-11 · Codex
- 한 일: 제안서와 저장소를 대조해 개발 환경, 핵심 범위, 담당, 일정과 다음 작업을 갱신했다.
- 변경 파일: `docs/PROGRESS.md`
- 다음 에이전트 참고: 빌드 도구와 창·입력 라이브러리부터 정한다. 제안서에 따라 Gemini는 개념 확인, Codex는 팀이 작성한 코드 검토, Claude는 오류 원인 탐색에 활용하고, 구현과 검증은 담당 팀원이 수행한다.

### 2026-11-11 · Claude
- 한 일: 제안서 docx를 기준으로 구현 계획 `plan.md` 작성 (기술 스택·구조·기능별 설계·일정·테스트·위험)
- 변경 파일: `plan.md`, `docs/PROGRESS.md`
- 다음 에이전트 참고: `plan.md`의 **[제안]** 표시 항목(라이브러리, 디렉터리 구조, GameState 필드 등)은 제안서에 없는 제안이므로 팀 확정 전까지 임의로 굳히지 말 것. 확정 항목은 `plan.md` 11장 참고.

### 2026-11-11 · Claude
- 한 일: 멀티 에이전트 협업 환경 세팅 (`AGENTS.md`, `CLAUDE.md`, `GEMINI.md`, `docs/PROGRESS.md`)
- 다음 에이전트 참고: 아직 코드가 없으므로 제안서(`컴퓨터그래픽스_최종프로젝트_제안서.docx`)를 먼저 읽을 것
