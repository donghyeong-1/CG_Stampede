# AGENTS.md — STAMPEDE (컴퓨터그래픽스 최종 프로젝트)

이 파일은 Claude Code, Codex, Gemini(Antigravity) 모두가 공통으로 읽는 **단일 규칙 원본**이다.
도구별 파일(`CLAUDE.md`, `GEMINI.md`)은 이 파일을 가리키기만 하며, 규칙 수정은 이 파일에서만 한다.

## 프로젝트 개요

- 프로젝트명: STAMPEDE
- 과목: 컴퓨터그래픽스 (2학년 2학기) 최종 프로젝트
- 기획 문서: `컴퓨터그래픽스_최종프로젝트_제안서.docx`
- 기술 스택: C++17, OpenGL 3.3 Core, GLFW 3.4, GLEW 2.2.0, GLM 1.0.3 (모두 `third_party/`에 동봉). 수업 실습 14~24 틀 기반. 자세한 구성은 `plan.md` 2·3장.
- 빌드: `Stampede.sln`을 Visual Studio(2022 이상)에서 열고 x64 Debug/Release 빌드(F5). 또는 `MSBuild Stampede.sln /p:Configuration=Release /p:Platform=x64`.
- 실행: `bin/<구성>/Stampede.exe` (셰이더·텍스처·`glew32.dll`은 빌드 후 자동 복사). 소스는 `src/**` 아래에 추가하면 자동 포함된다.
- 조작: 메뉴는 방향키·W/S + Enter 또는 마우스 클릭. 플레이 중 A/D=조향(갈림길에서는 구간 끝에 닿는 순간 붙어 있는 쪽으로 간다. 가운데면 바위에 부딪힌다), 마우스=조준, 좌클릭=조준한 동물로 점프, Space=능력(가젤 도약/들소 돌진/코끼리 물 뿌리기/하마 가속), Q=덤블링·E=춤(묘기. 기록 모드에서 점수, 하는 동안 조작 불가), P/Esc=일시정지 메뉴(그 안의 "소리"로 크기 단계를 돌린다), M=미니맵, R=다시 시작, K=디버그 피해, `-`/`=`=소리 한 단계 작게/크게(어느 화면에서나. 크게·보통·작게·끔, 저장 파일 `volume` 줄). Esc는 타이틀에서만 종료다.
- 검증: `bin/Release/Stampede.exe --selftest`(창 없이 규칙 검증, 실패 수가 종료 코드), `--savetest <파일>`(저장 왕복). 화면 확인은 `--autoplay [--stage 1|2|3|t] [--path <LRL>] --shot <초> <파일.bmp> --exit-after <초>`(`--path`는 갈림길 세 번의 왼쪽 L·오른쪽 R, 또는 `easy`(쉬운 길만)·`hard`(험한 길만, 아기 3마리를 구한다). 없으면 탄 동물에 맞는 쪽. `--tricks`를 붙이면 봇이 묘기도 쓴다), 기록 모드는 `--record [시드]`, 캐릭터는 `--character monkey|rabbit`, 특정 화면은 `--screen <title|select|intro|countdown|play|pause|result|fail|tutorial|record-result|…>`(이름 전체는 `src/core/Game.cpp`의 `ShowTestScreen`. V7에서 더한 것: `hint-rescue`·`hint-oncoming`·`hint-trick`(첫 만남 안내), `volume`·`pause-volume`(소리 크기 판), `title-none`·`title-some`·`title-all`(타이틀 무리), `fork-approach-35`·`-30`·`-20`·`-10`(`--stage`와 함께, 첫 갈림길 앞 카메라)), 창 크기는 `--window <폭> <높이>`, 동물·장애물 전시는 `--showcase [카메라 0~4] [바닥 0~2]`, 성능 측정은 `--fps --autoplay --stage 2 --exit-after 25`(수직 동기를 끄고 프레임 시간과 그리기 호출 수 출력). 영상은 `--capture <이름> [fps]`(V8: 고정 dt로 `<이름>.mp4`(ffmpeg, 경로는 `STAMPEDE_FFMPEG` 또는 `--ffmpeg`)와 `<이름>.wav`를 쓴다. `--autoplay` 등과 함께 쓰고, `--path`의 `C`는 갈림길 가운데로 가서 부딪힌다. 화면 `pause-volume-demo`는 일시정지 메뉴에서 소리 단계를 돌린다), 발표 영상 전체는 `python tools/make_demo_video.py`(자막만 다시 입히기는 `subs`, 자막 원본 `docs/video/subtitles.srt`, 검토표 `docs/video/subtitle_review_sheet.md`)로 만든다. 구조물(장식) 배치 규칙은 `--proptest`(길 안 침범·높이 제한·장애물 주변·카메라 시선, 위반 수가 종료 코드)로, 꺾이는 길의 구간 행렬·피킹·카메라는 `--tracktest`로, 효과음 파일과 섞개는 `--soundtest`로 검사한다. 검증용 옵션(`--autoplay`, `--screen`, `--shot`, `--exit-after`, `--fps`, `--showcase`, `--record`, `--character`)으로 실행하면 창이 **두 번째 모니터**에 뜨고 키보드 초점을 가져가지 않는다(사용자가 주 모니터에서 작업 중이므로. `--monitor <번호>`로 바꿀 수 있고 모니터가 하나면 그대로 뜬다). 게임을 시험 삼아 띄울 때는 이 옵션들 중 하나를 붙여 두 번째 모니터에 뜨게 한다. **규칙·수치·배치를 바꾸면 selftest를 통과시킨 뒤 커밋한다.**
- 구조: 규칙은 `src/logic/Simulation.cpp`(OpenGL 호출 금지), 스테이지 정의는 `src/logic/Stage.cpp`의 `STAGES[]`(스테이지마다 구간 4개와 갈림길 3번), 기록 모드의 길 만들기는 `src/logic/Record.cpp`, 저장은 `src/core/Save.cpp`, 튜토리얼은 `src/logic/Tutorial.cpp`, 수치는 `src/core/Config.h`, 진행·입력은 `src/core/Game.cpp`, 그리기 기반은 `src/render`, 모델·월드 장면은 `src/model`(`Scene.cpp`의 `DrawWorld`. 규칙은 곧은 길 그대로 두고 그릴 때만 `Track.cpp`의 구간 행렬로 길을 꺾는다), 화면·메뉴·미니맵은 `src/ui`, 블록 효과(불·연기·먼지·물)는 `src/fx`, 효과음은 `src/audio`(`assets/sounds/*.wav`를 읽어 여러 소리를 섞어 낸다. 소리 파일은 `tools/make_sfx_elevenlabs.py`로 만들고 API 키는 `.env`에 둔다). 아기 동물은 `src/model/Babies.cpp`, 갈림길 모양과 위험/안전 표지판은 `src/model/Junction.cpp`. 지금의 기획은 `plan_v4.md`(스테이지마다 갈림길 3곳의 험한 길에 아기 동물 1마리씩, 9마리를 구하면 토끼가 열린다). 클래스·네임스페이스 없이 구조체 + 전역 함수로 쓴다(수업 실습 방식).

## 언어 및 코딩 규칙

- 응답, 코드 주석, 문서는 한국어로 작성한다.
- 변수명, 함수명, 클래스명, 파일명은 영어로 작성한다.
- 식별자(API 이름, 경로 등)는 영어 원문을 유지한다.
- 기술 용어는 한국어 설명 뒤에 영어 원문을 괄호로 병기한다.
- 커밋 메시지는 한국어로 작성한다.
- 코드는 수업 강의자료와 실습 14~31의 방식으로 작성한다. 기준표는 `plan_final.md` 2장이다. 수업에 없는 방식을 써야 하면 `docs/IMPLEMENTATION_NOTES.md`에 동작 원리와 예상 질문·답을 남기고, 수업 근거가 있는 기능은 `docs/COURSE_MAP.md`에 강의 쪽 번호·실습 번호를 적는다(두 문서는 `plan_final.md` 9장의 틀을 따른다).

## 에이전트 협업 규칙 (필수)

여러 AI 에이전트가 번갈아 작업하므로 진행상황을 `docs/PROGRESS.md`로 공유한다.

1. **작업 시작 전**: `docs/PROGRESS.md`를 읽어 현재 상태, 진행 중인 작업, 다음 할 일을 파악한다.
2. **작업 시작 시**: "진행 중" 표에 본인(에이전트명)·작업 내용·건드리는 파일을 추가한다. 같은 파일을 다른 에이전트가 작업 중이면 피한다.
3. **작업 종료 시**: "진행 중"에서 항목을 제거하고, "작업 로그" 맨 위에 최신순으로 기록한다 (날짜, 에이전트, 한 일, 변경 파일, 다음 에이전트가 알아야 할 점).
4. 중요한 설계 결정은 "결정 사항"에 이유와 함께 남긴다.
5. 작업 단위가 끝나면 커밋하고 **반드시 푸시**한다. 미완성 상태로 세션을 끝내야 하면 로그에 어디까지 했는지 명시한 뒤 푸시한다.
6. 작업 시작 전에 `git pull`로 최신 상태를 받는다. 다른 컴퓨터에서 이어서 작업할 수 있도록 인수인계 내용은 모두 `docs/PROGRESS.md`에 적는다.
7. 에이전트 이름 표기: `Claude`, `Codex`, `Gemini`.
8. API 키 등 비밀 값은 커밋하지 않는다 (`.gitignore`, `.env.example` 사용).

## 금지 / 주의

- 다른 에이전트의 진행 중 작업 파일을 임의로 덮어쓰지 않는다.
- 이 파일과 `docs/PROGRESS.md`의 구조를 임의로 바꾸지 않는다.
