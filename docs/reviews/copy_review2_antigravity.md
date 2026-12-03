# 화면 문구·설명 2차 검토 (Antigravity, Gemini 4 Neon High)

> 2026-12-04. 토끼 안내로 문구를 고친 뒤 받은 두 번째 검토 원문이다. 최종 문구 98개 목록과 `docs/ui/` 그림 29장을 주었다. Antigravity CLI(`agy`)를 읽기 전용 모드(`--mode plan`)로 실행했다. 반영 결과는 `docs/PROGRESS.md` 작업 로그에 적는다.

> **확인 범위**: 지정된 화면 그림 29장을 모두 열어 확인했고, [Tutorial.cpp](../../src/logic/Tutorial.cpp), [Menu.cpp](../../src/ui/Menu.cpp), [Hud.cpp](../../src/ui/Hud.cpp), [UiCommon.cpp](../../src/ui/UiCommon.cpp), [WorldGuides.cpp](../../src/ui/WorldGuides.cpp), [Simulation.cpp](../../src/logic/Simulation.cpp), [Stage.cpp](../../src/logic/Stage.cpp), [Config.h](../../src/core/Config.h), [Game.cpp](../../src/core/Game.cpp) 및 첫 검토([copy_review_antigravity.md](../../docs/reviews/copy_review_antigravity.md))를 대조했습니다. 플레이 중 알림 띠([Simulation.cpp](../../src/logic/Simulation.cpp))와 월드 위 글자([WorldGuides.cpp](../../src/ui/WorldGuides.cpp))는 이번 그림 목록에 없어 소스 기준으로만 확인했습니다.

---

## 1. 총평

첫 검토에서 지적한 낱말·말투 불일치(`조향`/`점프`/`멈춤`/`불길 장벽`, `~하자`/`~해라` 혼용, 영문 창 제목, 능력 이름 알림)가 빠짐없이 정리됐고, 토끼 캐릭터를 도입한 덕분에 설명 문구가 한층 살아났습니다. 토끼의 말과 시스템 문구(메뉴·인트로·알림·결과 판)의 경계도 매우 깔끔하게 나뉘어 있으며, 새로 추가한 그림 설명(초록 확인 표시, 단계 점, 마우스 아이콘, `"지금"` + `Space`, `"2+"`·`"35초 안"`) 대부분이 첫눈에 뜻을 정확히 전합니다. 남아 있는 아쉬운 점은 크게 세 가지입니다. 첫째, 토끼 대사 몇 군데에 어미 없는 매뉴얼식 끝맺음(`Space.`)이나 조사·어휘의 미세한 어색함이 남아 있습니다. 둘째, 실패 화면의 `MissedJump`·`Rock` 문구가 실제 판정 규칙과 살짝 어긋나고, 6줄 모두 `~었어야지!` 구조로 반복됩니다. 셋째, 부분 별 결과 화면([15b_result_partial_stars.png](../../docs/ui/15b_result_partial_stars.png))에서 위쪽 채워진 별 위치와 아래쪽 달성한 기준 아이콘 위치가 서로 엇갈려 보입니다.

---

## 2. 토끼의 말 검토 표

> 토끼 대사 중 문제가 없는 문구([Menu.cpp:374](../../src/ui/Menu.cpp#L374), [Menu.cpp:486](../../src/ui/Menu.cpp#L486), [Menu.cpp:488](../../src/ui/Menu.cpp#L488), [Menu.cpp:489](../../src/ui/Menu.cpp#L489), [Menu.cpp:628](../../src/ui/Menu.cpp#L628), [Tutorial.cpp:204](../../src/logic/Tutorial.cpp#L204), [Tutorial.cpp:205](../../src/logic/Tutorial.cpp#L205), [Tutorial.cpp:206](../../src/logic/Tutorial.cpp#L206), [Tutorial.cpp:207](../../src/logic/Tutorial.cpp#L207), 미사용 [Tutorial.cpp:233](../../src/logic/Tutorial.cpp#L233))은 제외했습니다. 호칭 `"애"`·`"애들"`과 어미 `"~야"`·`"~지"`는 동물이 친구에게 말하는 반말 구어로 자연스럽습니다.

| 곳 | 지금 문구 | 문제 | 바꿀 문구 | 이유 |
|---|---|---|---|---|
| [Tutorial.cpp:203](../../src/logic/Tutorial.cpp#L203) ([05_tutorial_panel_1_steer.png](../../docs/ui/05_tutorial_panel_1_steer.png)) | `"A, D로 옆으로 움직여! 왼쪽, 오른쪽 한 번씩 가 봐."` | `"D로 옆으로"`에 조사 `로`가 연달아 겹치고, `"움직여!"`가 다른 단계의 친근한 말투에 비해 약간 명령조로 들림 | `"A, D 누르면 옆으로 움직여! 왼쪽, 오른쪽 한 번씩 가 봐."` | 조사 중복을 없애고 친구가 조작법을 알려 주는 어감으로 맞춤(큰 줄 길이도 2단계와 비슷함) |
| [Tutorial.cpp:208](../../src/logic/Tutorial.cpp#L208) ([05_tutorial_panel_6_done.png](../../docs/ui/05_tutorial_panel_6_done.png)) | `"이제 다 배웠어! 출구까지 달리면 끝이야."` | 바로 위 단계 제목 `"준비 끝"`과 둘째 줄 `"끝이야"`에 `"끝"`이 겹침(직후 결과 판도 `"훈련 끝"`) | `"이제 다 배웠어! 출구까지 달려가면 돼."` | 같은 종이 안의 `"끝"` 반복을 빼고 2단계(`"~면 돼."`)와 같은 부드러운 반말로 마무리 |
| [Tutorial.cpp:230](../../src/logic/Tutorial.cpp#L230) ([13_first_meeting_fire.png](../../docs/ui/13_first_meeting_fire.png)) | `"불길은 코끼리가 꺼 줘! 코끼리로 갈아타고 불길 앞에서 Space."` | 둘째 줄이 어미 없이 `"Space."`로 뚝 끊겨 토끼 말투에 시스템 설명체(전보체)가 섞임. `"코끼리"`·`"불길"`도 앞뒤 문장에 둘 다 반복됨 | `"불길은 코끼리가 꺼 줘! 갈아타고 불길 앞에서 Space 눌러."` | 동사(`눌러.`)를 넣어 토끼 말투를 끝까지 유지하고, 불필요한 단어 반복을 줄여 길이도 짧게 유지 |
| [Tutorial.cpp:232](../../src/logic/Tutorial.cpp#L232) ([13b_first_meeting_river.png](../../docs/ui/13b_first_meeting_river.png)) | `"강은 하마를 타야 건너! 다른 애들은 물에 빠져."` | `"타야 건너!"`가 느낌표와 붙어 살짝 명령형처럼 들리거나 말이 뚝 잘린 느낌을 줌 | `"강은 하마를 타고 건너야 해! 다른 애들은 물에 빠져."` | 2단계(`"통나무는 옆으로 피해야 해!"`)와 같은 자연스러운 구어 리듬이고 종이 첫 줄 폭에도 무리 없이 들어감 |
| [Tutorial.cpp:234](../../src/logic/Tutorial.cpp#L234) (미사용 예비 문구) | `"바위는 들소가 부숴 줘! 들소로 갈아타고 바위 앞에서 Space."` | [Tutorial.cpp:230](../../src/logic/Tutorial.cpp#L230)과 마찬가지로 어미 없는 `"Space."`와 단어 반복 | `"바위는 들소가 부숴 줘! 갈아타고 바위 앞에서 Space 눌러."` | 예비 문구도 불길 첫 만남과 같은 토끼 말투로 정리 |
| [Menu.cpp:485](../../src/ui/Menu.cpp#L485) ([16_result_fail_jump.png](../../docs/ui/16_result_fail_jump.png), [23_result_fail_800x600.png](../../docs/ui/23_result_fail_800x600.png)) | `"노란 원 안에 있는 애한테 뛰었어야지!"` | 실제 규칙([Simulation.cpp:411-415](../../src/logic/Simulation.cpp#L411-L415))상 노란 원 밖 동물은 클릭해도 `"너무 멀다"`만 뜨고 아예 점프가 안 됨. 착지 실패(`MissedJump`)는 원 가장자리의 동물이나 멈춰 뒤처지는 동물로 뛰어 비행 중(0.6초) 거리가 벌어졌을 때 발생함([Simulation.cpp:190-201](../../src/logic/Simulation.cpp#L190-L201)). 실패 문구 6개 중 혼자만 두 줄로 줄바꿈되기도 함 | `"더 가까운 애한테 뛰었어야지!"` | 실제 실패 원인(너무 가장자리/멀어지는 대상)과 정확히 맞고, 다른 5줄처럼 1280×720에서 깔끔하게 한 줄로 들어감 |
| [Menu.cpp:487](../../src/ui/Menu.cpp#L487) ([16_result_fail_rock.png](../../docs/ui/16_result_fail_rock.png)) | `"바위는 들소로 들이받았어야지!"` | 들소를 탄 채 Space를 안 눌러 바위에 부딪혀 죽었을 때 플레이어는 이미 들소로 "들이받은" 셈이라 헷갈림. 다른 화면에서는 모두 `돌진`/`부순다`를 쓰는데 여기만 `들이받다`를 씀 | `"바위는 들소로 부수고 갔어야지!"` | Space로 바위를 부숴야 한다는 뜻이 분명하고, 주아 글꼴에서 깨지는 `"쉈"`을 피하면서도 한 줄 길이를 유지 |
| [Menu.cpp:490](../../src/ui/Menu.cpp#L490) ([16_result_fail_water.png](../../docs/ui/16_result_fail_water.png)) | `"강은 하마를 탔어야지!"` | 구어로 뜻은 통하지만 `"강은 ... 탔어야지"`의 호응이 살짝 어색함 | `"강에선 하마를 탔어야지!"` | 한 글자만 더해 조사 호응을 자연스럽게 다듬음 |

---

## 3. 나머지 문구 검토 표

**고칠 곳이 없습니다.**

메뉴([Menu.cpp:65-96](../../src/ui/Menu.cpp#L65-L96)), 인트로 4줄([Menu.cpp:8-11](../../src/ui/Menu.cpp#L8-L11)), 일시정지 조작법([Menu.cpp:449-450](../../src/ui/Menu.cpp#L449-L450)), 결과 판([Menu.cpp:555-633](../../src/ui/Menu.cpp#L555-L633)), HUD([Hud.cpp:144-145](../../src/ui/Hud.cpp#L144-L145)), 월드 라벨([WorldGuides.cpp:170-175](../../src/ui/WorldGuides.cpp#L170-L175)), 플레이 알림 15종([Simulation.cpp:228-471](../../src/logic/Simulation.cpp#L228-L471)), 스테이지 이름([Stage.cpp:12-153](../../src/logic/Stage.cpp#L12-L153)), 창 제목([Game.cpp:702-704](../../src/core/Game.cpp#L702-L704)) 모두 명사형·평서형으로 일관되고 낱말 통일도 지켜져 있습니다. 토끼 말투가 시스템 문구에 섞인 곳도 없습니다.

---

## 4. 그림 설명에 대한 의견

### 그대로 둘 것
- **HUD "맞는 동물 탑승" 초록 확인 표시** ([12_stage2_hud_elephant_fire.png](../../docs/ui/12_stage2_hud_elephant_fire.png), [12b_stage2_hud_now.png](../../docs/ui/12b_stage2_hud_now.png), [14_stage3_hud_hippo_river.png](../../docs/ui/14_stage3_hud_hippo_river.png)): 예전 검은 발자국과 달리 코끼리·하마 위에서도 선명하게 눈에 띄고 "준비 완료" 뜻이 즉각 전달됩니다.
- **HUD `"지금"` + `Space` 키 그림** ([12b_stage2_hud_now.png](../../docs/ui/12b_stage2_hud_now.png)): 어두운 배경 위에서도 외곽선 덕분에 잘 읽히고, 지금 무엇을 눌러야 하는지 시선 이동 없이 바로 이어집니다.
- **튜토리얼 단계 점과 고리** ([05_tutorial_panel_1_steer.png](../../docs/ui/05_tutorial_panel_1_steer.png)~[05_tutorial_panel_6_done.png](../../docs/ui/05_tutorial_panel_6_done.png), [24_tutorial_panel_800x600.png](../../docs/ui/24_tutorial_panel_800x600.png)): 모서리의 회색 못과 확실히 구별되고, 6단계 중 어디쯤인지 글자 없이 바로 보입니다.
- **종이 오른쪽 아래 `Enter` + 마우스 그림 및 일시정지 조작법의 마우스 그림** ([05_tutorial_panel_1_steer.png](../../docs/ui/05_tutorial_panel_1_steer.png), [13_first_meeting_fire.png](../../docs/ui/13_first_meeting_fire.png), [17_pause_menu.png](../../docs/ui/17_pause_menu.png)): 왼쪽 버튼이 주황색으로 칠해져 있어 좌클릭 뜻이 단번에 읽힙니다. 발자국 아이콘이 떠맡던 역할이 깔끔하게 정리됐습니다.
- **결과 판 기준 표기 `"2+"`, `"35초 안"`** ([15c_result_full_stars.png](../../docs/ui/15c_result_full_stars.png)): 하트 1개 + `2+`, 모래시계 + `35초 안` 조합이 아주 직관적입니다. 못 딴 기준을 옅게 그리는 대비도 잘 보입니다.
- **토끼 얼굴 두 표정과 말풍선** ([02_stage_select.png](../../docs/ui/02_stage_select.png), [11_tutorial_result.png](../../docs/ui/11_tutorial_result.png), [16_result_fail_log.png](../../docs/ui/16_result_fail_log.png), [24_tutorial_panel_800x600.png](../../docs/ui/24_tutorial_panel_800x600.png)): 800×600에서도 잘림이나 메뉴 겹침 없이 깔끔하게 자리 잡았습니다.

### 고칠 것
- **부분 별 결과 판의 별 위치와 기준 그림 위치 어긋남** ([15b_result_partial_stars.png](../../docs/ui/15b_result_partial_stars.png), [Menu.cpp:565-596](../../src/ui/Menu.cpp#L565-L596)):
  - [15b_result_partial_stars.png](../../docs/ui/15b_result_partial_stars.png)에서 체력이 1칸이라 `2+` 기준은 못 채우고 `35초 안`(`28.0초`)은 채워 별 2개를 땄는데, 위쪽 별은 왼쪽부터 채워져(`i < state.stars`) **2번 별이 채워지고 3번 별이 비어 있는** 반면, 바로 아래 줄은 **2번(`하트 2+`)이 옅고 3번(`35초 안`)이 진합니다**.
  - 세로 열이 서로 짝으로 보이는 배치이므로, 각 별의 채움 여부(`earned`)를 바로 아래 기준의 달성 여부(`met`)와 1:1로 맞추는 편이 헷갈리지 않습니다(2번 별만 비고 3번 별이 채워지게).

---

## 5. 잘된 것 몇 가지와 이유

- **토끼의 "아이고" 표정 + 원인별 한마디** ([16_result_fail_log.png](../../docs/ui/16_result_fail_log.png), [16_result_fail_fire.png](../../docs/ui/16_result_fail_fire.png)): 첫 검토 당시 똑같은 훈수 문구만 뜨던 실패 화면이 게임에서 가장 개성 있고 기억에 남는 화면으로 바뀌었습니다.
- **스테이지 선택의 `"어디로 달릴래?"` + 훈련장 결과의 `"이제 실전이야!"` → `"실전으로"` 흐름** ([02_stage_select.png](../../docs/ui/02_stage_select.png), [11_tutorial_result.png](../../docs/ui/11_tutorial_result.png)): 토끼 말풍선이 시선을 자연스럽게 버튼(`실전으로`)과 스테이지 카드로 이끌어 줍니다.
- **훈련장 2·3·4단계 토끼 대사** ([Tutorial.cpp:204-206](../../src/logic/Tutorial.cpp#L204-L206)): `"통나무는 옆으로 피해야 해! A, D로 비켜 가면 돼."`, `"가젤을 클릭해서 갈아타! 노란 원 안에 있는 애한테만 닿아."`, `"균열 앞에서 Space야! 가젤이 뛰어넘어 줄 거야."`는 AI가 쓴 번역투가 전혀 없고, 실제 한국어 화자가 친구에게 말해 주듯 경쾌하고 정확합니다.
- **메뉴 널빤지 폭 자동 조절** ([01_title.png](../../docs/ui/01_title.png), [10_tutorial_pause_skip.png](../../docs/ui/10_tutorial_pause_skip.png)): `"스테이지"`·`"건너뛰기"`·`"실전으로"`처럼 4글자 버튼도 다른 버튼과 똑같은 글자 크기로 또렷하게 들어가 화면 완성도가 크게 올라갔습니다.
- **`"새벽 강기슭"`과 인트로 4줄** ([03_intro_stage2.png](../../docs/ui/03_intro_stage2.png), [04_intro_stage3.png](../../docs/ui/04_intro_stage3.png)): 배경(새벽빛·젖은 풀밭)과 이름이 찰떡이고, 인트로 문장도 군더더기 없이 담백합니다.

---

## 6. 사용자가 골라야 하는 것

1. **실패 화면 6줄의 `"~었어야지!"` 통일 vs 약간의 변화** ([Menu.cpp:485-490](../../src/ui/Menu.cpp#L485-L490)):
   - 지금 6줄은 전부 `~었어야지!`로 끝나고, 장애물 5줄은 모두 `[장애물]은 [수단] [동사]었어야지!` 틀입니다. 한 번 실패할 때 한 줄만 보므로 토끼 특유의 말버릇처럼 느껴질 수도 있지만, 여러 번 연속으로 실패하면 같은 틀의 잔소리처럼 반복돼 보일 수 있습니다.
   - **선택 A (말버릇 유지)**: 위 2절 표처럼 `MissedJump`·`Rock`·`Water`의 사실 관계와 조사만 고치고 6줄 모두 `~었어야지!`로 통일한다.
   - **선택 B (살짝 변주)**: 3~4줄은 `~었어야지!`를 유지하되, 2줄 정도는 어미를 바꾼다(예: `MissedJump` → `"좀 더 가까운 애한테 뛰자!"`, `Rock` → `"바위는 들소 돌진으로 부수지!"`).
2. **부분 별 결과 판의 별 채움 방식** ([15b_result_partial_stars.png](../../docs/ui/15b_result_partial_stars.png)):
   - **선택 A (추천 — 위아래 1:1 연동)**: 각 별이 바로 아래 기준(`깃발` / `하트 2+` / `35초 안`)에 대응해 채워지도록 바꾼다(체력 기준만 놓치면 가운데 별만 비게 됨).
   - **선택 B (왼쪽부터 별 채우기 유지)**: 별을 왼쪽부터 채우는 관례를 유지하고 싶다면, 별 3개와 기준 3개가 세로 1:1 짝처럼 보이지 않도록 기준 줄의 가로 간격·위치를 별과 분리해 배치한다.
