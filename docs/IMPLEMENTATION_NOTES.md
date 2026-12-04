# 수업 범위 밖 구현 설명 (IMPLEMENTATION_NOTES)

> 강의자료·실습에 없는 방식으로 구현한 부분을, 나중에 질문을 받았을 때 답할 수 있도록 정리한다.
> 대상 목록은 `plan_final.md` 2.4, 규칙은 9.2. 기능을 넣거나 고친 작업자가 자기 구역에 항목을 쓴다. 다른 구역은 건드리지 않는다.

항목 틀:

```
### 항목 이름
- 무엇을 하는가: 한두 문장
- 왜 수업 방식으로 안 되는가
- 동작 순서: 1) … 2) … 3) …  (식이 있으면 식과 각 기호의 뜻)
- 코드 위치: 파일:함수
- 수업 내용과 닿는 부분
- 받을 만한 질문과 답: Q … / A …  (3개 이상)
- 직접 확인하는 방법: 어떤 키·옵션으로 무엇을 보면 되는가
```

## 1. 구조·진행 (`src/main.cpp`, `src/core/`)

### 소스 파일 분할(헤더)
- 무엇을 하는가: 실습처럼 한 `.cpp`에 모두 쓰지 않고 `src/core`(진행), `src/render`(셰이더·버퍼·텍스처·그리기 함수), `src/model`(모델), `src/fx`(효과 조각), `src/ui`(HUD), `src/audio`(효과음), `src/logic`(규칙)로 나눴다. 헤더(`.h`)에는 구조체·함수 선언과 여러 파일이 같이 쓰는 전역 변수의 `extern` 선언만 둔다.
- 왜 수업 방식으로 안 되는가: 코드가 3천 줄이 넘고 두 사람(과 여러 AI 작업자)이 동시에 고친다. 한 파일이면 같은 줄을 동시에 고쳐 충돌이 계속 난다. 규칙(`logic`)은 OpenGL 없이 `--selftest`로 검사해야 해서 그리기 코드와 떨어져 있어야 한다.
- 동작 순서: 1) `Stampede.vcxproj`가 `src\**\*.cpp`를 모두 컴파일한다(새 파일은 자동 포함). 2) 각 `.cpp`는 필요한 헤더만 `#include`한다. 3) 여러 파일이 쓰는 전역(`shaderProgramID`, `uniforms`, `VAO`, `VBO`, `floorTextures[]`, `waterTexture`, `cubeRange` 등)은 한 `.cpp`에서 정의하고 헤더에서 `extern`으로 선언한다. 4) 그 파일 안에서만 쓰는 함수·변수·상수는 `static`으로 둬 다른 파일과 이름이 부딪히지 않게 한다. 5) 링커가 모든 `.obj`를 묶어 `Stampede.exe` 하나를 만든다.
- 코드 위치: `Stampede.vcxproj`(`ClCompile Include="src\**\*.cpp"`), `src/render/Shader.h`(`extern GLuint shaderProgramID`), `src/render/Renderer.h`(`extern GLuint VAO, VBO`), `src/core/Platform.h`(공통 `#include` 모음)
- 수업 내용과 닿는 부분: 함수·구조체 모양은 실습 그대로다(`make_shaderProgram`, `InitBuffer`, `InitTexture`, `DrawCube(parent, position, size, color)`, `KeyCallback`, `InputProcess` → `Update` → `DrawScene`). 클래스·네임스페이스는 쓰지 않고 구조체 + 전역 + 함수로만 짰다.
- 받을 만한 질문과 답:
  - Q 실습처럼 한 파일로 쓰면 안 되나? / A 동작은 같다. 파일을 합쳐도 함수 이름·전역이 그대로라 컴파일된다. 나눈 이유는 동시 작업과 규칙 자동 검사(그리기 코드 없이 규칙만 실행) 때문이다.
  - Q `static` 함수와 그냥 함수는 무엇이 다른가? / A `static`을 붙인 함수·전역은 그 `.cpp` 안에서만 보인다. 예를 들어 `Models.cpp`의 `Hash()`, `Renderer.cpp`의 `DrawShape()`는 다른 파일에서 부를 수 없고, 다른 파일에 같은 이름이 있어도 충돌하지 않는다.
  - Q `extern`은 왜 쓰나? / A 전역 변수는 한 곳에서만 정의(`GLuint VAO = 0;`)해야 한다. 헤더에 `extern GLuint VAO;`로 "어딘가에 있다"고만 알리면 여러 `.cpp`가 같은 변수를 쓴다. 헤더에 정의까지 쓰면 링크할 때 중복 정의 오류가 난다.
  - Q 셰이더 파일은 어떻게 실행 파일 옆으로 가나? / A `StampedeSettings.props`의 `CopyRuntimeAssets` 단계가 빌드 후 `shaders/`, `assets/textures/`, `glew32.dll`을 `bin/<구성>/`에 복사하고, `AssetPath()`가 실행 파일 폴더부터 찾는다.
- 직접 확인하는 방법: 솔루션 탐색기에서 `src` 아래 폴더를 본다. `Shader.h`의 `extern` 줄을 지우면 `main.cpp`의 `shaderProgramID`가 "선언되지 않은 식별자" 오류가 난다.

### 화면 흔들림
- 무엇을 하는가: 바위·통나무가 부서지거나, 불길이 꺼지거나, 피해를 받으면 0.2~0.4초 동안 카메라가 떨리다가 잦아든다.
- 왜 수업 방식으로 안 되는가: 수업은 카메라를 키로 옮기거나 돌리는 것까지만 다룬다. 타격감을 주는 연출은 다루지 않는다.
- 동작 순서: 1) 사건이 생기면 `shakeLeft`(남은 시간)와 `shakePower`(세기)를 정한다: 통나무 0.24초·0.12m, 불길 꺼짐 0.2초·0.1m, 바위 0.4초·0.25m, 피해 0.4초·0.3m(사건 감지는 "효과음" 항목의 `WatchState` 비교). 2) 매 프레임 `shakeLeft -= dt`. 3) 흔들림 크기 `amount = shakePower × shakeLeft / 0.4`(시간이 갈수록 0으로 줄어든다). 4) 오프셋 = `(sin(71t), sin(97t + 1.3), sin(83t + 2.1)) × amount` — 빠르기가 서로 다른 사인파 세 개라 규칙적으로 보이지 않는다(t = 실행 후 지난 시간). 5) `SetCameraShake(오프셋)`이 `lookAt`의 눈 위치와 바라보는 점에 같은 값을 더해 화면 전체가 평행 이동한다.
- 코드 위치: `src/core/Game.cpp:UpdateShake`, `StartShake`, `UpdatePlaying`(세기 지정), `src/logic/Camera.cpp:SetCameraShake`, `CameraEye`, `ViewMatrix`
- 수업 내용과 닿는 부분: `glm::lookAt(cameraPos, cameraTarget, cameraUp)`(좌표계2 8쪽)의 `cameraPos`와 `cameraTarget`에 작은 벡터를 더하는 것뿐이다. `sin(phase)` 진동은 실습15와 같다.
- 받을 만한 질문과 답:
  - Q 왜 눈 위치와 바라보는 점에 같은 값을 더하나? / A 둘 다 옮기면 카메라 방향은 그대로이고 위치만 떨려 화면이 위아래·좌우로 흔들린다. 눈만 옮기면 화면이 회전하듯 기울어 어지럽다.
  - Q 흔들림이 게임 규칙(조준·충돌)에 영향을 주나? / A 피킹이 쓰는 `ViewMatrix()`에도 더해지므로 흔들리는 동안 조준 레이도 같이 흔들린다. 화면에 보이는 그대로 조준되므로 어긋나지 않는다. 충돌 판정은 월드 좌표만 쓰므로 영향이 없다.
  - Q 일시정지 중에는? / A `Update`가 `paused`일 때 `UpdateShake`를 부르지 않아 흔들림도 그 자리에서 멈춘다.
  - Q 프레임 속도가 달라도 같은가? / A 남은 시간을 `dt`로 줄이고 사인파 입력이 실제 시간이라 프레임 수와 무관하다.
- 직접 확인하는 방법: 게임 중 K 키(디버그 피해)를 누르면 화면 가장자리가 그을린 빨강으로 번지며 0.4초 흔들린다. 들소로 바위를 돌진(Space)해도 흔들린다.

### 화면 저장(`glReadPixels`)과 검증 옵션
- 무엇을 하는가: `--shot <초> <파일.bmp>`를 주면 그 시각에 그려진 화면을 24비트 BMP로 저장한다. `--autoplay`(자동 플레이), `--exit-after <초>`(자동 종료), `--selftest`(창 없이 규칙 검사)와 함께 써서 사람이 플레이하지 않아도 화면을 확인한다.
- 왜 수업 방식으로 안 되는가: 수업은 화면을 파일로 저장하지 않는다. 여러 사람이 번갈아 고치므로 "고친 뒤에도 화면이 같은가"를 자동으로 찍어 비교할 방법이 필요했다(`docs/baseline/`과 `docs/aligned/`).
- 동작 순서: 1) `main`이 명령줄에서 `--shot` 목록을 읽는다. 2) 루프에서 `DrawScene()`까지 끝난 뒤, `glfwSwapBuffers` **전에** 시각이 된 항목을 저장한다(교체 전이라 백 버퍼에 방금 그린 그림이 있다). 3) `glReadBuffer(GL_BACK)` → `glPixelStorei(GL_PACK_ALIGNMENT, 4)` → `glReadPixels(0, 0, w, h, GL_BGR, GL_UNSIGNED_BYTE, …)`. 4) BMP는 아래 행부터·BGR 순서·행을 4바이트 배수로 채우는 형식이라 OpenGL이 돌려준 순서와 같아 그대로 쓴다. 5) 54바이트 헤더(파일 크기, 폭·높이, 24비트)를 붙여 파일로 쓴다.
- 코드 위치: `src/core/Game.cpp:SaveScreenshot`, `src/main.cpp:main`(옵션·호출 시점), `src/logic/AutoPlay.cpp:RunSelfTest`, `AutoPlayStep`
- 수업 내용과 닿는 부분: 프레임버퍼·더블 버퍼(`glfwSwapBuffers`, 지엘1). `glReadPixels`는 `glTexImage2D`(텍스처 강의)의 반대 방향, 즉 GPU → CPU로 픽셀을 옮기는 함수다.
- 받을 만한 질문과 답:
  - Q 왜 `glfwSwapBuffers` 전에 읽나? / A 교체 후의 백 버퍼 내용은 정의되지 않는다. 방금 그린 그림은 교체 전 백 버퍼에 있다.
  - Q 왜 행 정렬을 4로 맞추나? / A BMP는 한 행 바이트 수가 4의 배수여야 한다. 폭 × 3이 4의 배수가 아니면 행 끝에 빈 바이트가 들어가는데, `GL_PACK_ALIGNMENT = 4`면 OpenGL도 같은 방식으로 채워 준다.
  - Q 위아래가 뒤집히지 않나? / A OpenGL은 왼쪽 아래가 (0, 0)이라 아래 행부터 돌려주고, BMP도 높이가 양수면 아래 행부터 저장하므로 그대로 맞는다.
  - Q 자동 플레이로 찍은 화면이 매번 같은가? / A 규칙은 같지만 프레임 시간(dt)이 실행마다 조금 달라 위치가 약간씩 다르다. 구도·모델·UI가 같은지 눈으로 비교하는 용도다.
- 직접 확인하는 방법: `bin\Release`에서 `Stampede.exe --autoplay --shot 5 play5.bmp --exit-after 6`을 실행하면 `play5.bmp`가 생긴다. `Stampede.exe --selftest`는 `SELFTEST OK (0 failed)`를 출력한다. 화면별 그림은 `docs/ui/`.

### 저장 형식 2판(임시 파일에 쓰고 이름 바꾸기, 1판 올림)

- 무엇을 하는가. 파일 경로 라이브러리(`std::filesystem`)로 실행 파일 옆 `save.txt`를 찾고, 이야기 진행, 캐릭터 선택·해금과 캐릭터별 기록 모드 최고 거리·바퀴를 보관한다.
- 왜 수업 방식으로 안 되는가. 수업은 셰이더·텍스처 파일을 읽는다. 게임의 진행을 보존하고 이전 형식도 읽을 수 있게 만드는 과정은 별도로 필요하다.
- 동작 순서
  1. `ReadSaveFile`이 줄마다 이름과 값을 읽어 임시 `SaveData`에 담는다. 숫자와 범위를 검사하고 모르는 이름의 줄은 건너뛴다. 판 번호가 없으면 기존 네 항목을 유지하고 새 항목을 기본값으로 채워 메모리에서 2판으로 올린다.
  2. `ExecutableFolder`가 Windows에서 실행 파일의 경로를 얻고, `path::parent_path`로 폴더를 구한다. 진행 코드는 이 폴더와 파일명을 `/`로 이어 저장 경로를 만든다. `AssetPath`도 같은 경로 형식으로 실행 파일 옆과 현재 폴더에서 자산을 찾는다. `SaveScreenshot`과 `RunSaveTest`는 명령줄에서 받은 경로를 `u8path`로 바꿔 쓰기 함수에 넘긴다.
  3. `WriteSaveFile`이 같은 폴더에 프로세스 번호와 호출 순번이 붙은 임시 파일을 완성하고 닫는다. `std::filesystem::rename`이 성공하면 그 파일이 기존 저장을 대체한다. `std::error_code`로 성공 여부를 받고, 쓰기나 이름 바꾸기에 실패하면 `remove`로 임시 파일을 정리한 뒤 `false`를 돌려준다.
  4. 자동 플레이와 예시 화면의 저장은 진행 코드의 `saveEnabled`로 제어한다.
- 파일 예시
  ```text
  # STAMPEDE save
  version 2
  tutorialDone 1
  unlockedStages 2
  stage 1 73.17 3
  stage 2 0 0
  stage 3 0 0
  rabbitUnlocked 0
  character 0
  record 0 546 3
  record 1 0 0
  ```
- 코드 위치는 `src/core/Save.cpp`의 `ReadSaveFile`, `WriteSaveText`, `WriteSaveFile`, `HasTemporarySave`, `RunSaveTest`, `src/core/Platform.cpp`의 `ExecutableFolder`, `AssetPath`, `src/core/Game.cpp`의 `InitGame`, `FinishResult`, `ActivateMenuItem`, `SaveScreenshot`이다.
- 수업 내용과 닿는 부분은 C++ 파일 입출력과 실행 파일 기준 경로다. 형식 올림과 파일 바꾸기는 수업 범위 밖이다.
- 받을 만한 질문과 답
  - Q 저장 중 프로그램이 꺼지면 어떻게 되는가? / A 먼저 임시 파일을 쓰므로 이름을 바꾸기 전까지 이전 저장 파일이 유지된다. 갑자기 종료되면 임시 파일이 남을 수 있고, 다음 시작은 `save.txt`를 읽는다.
  - Q 판 번호 없는 파일을 읽은 순간 디스크의 파일도 바뀌는가? / A 메모리에서 2판의 기본값을 채운다. 다음 정상 저장에서 2판 파일을 쓴다.
  - Q 손상된 숫자 한 줄만 생기면 어떻게 되는가? / A 읽는 동안 별도 구조체에 담으므로 파일을 거부할 때 기존 진행 상태가 부분적으로 바뀌지 않는다.
  - Q 실수 값을 왜 유효 숫자 9자리까지 쓰는가? / A `float` 값을 같은 값으로 다시 읽을 수 있어, 파일 왕복 반올림 때문에 같은 거리가 새 기록으로 처리되는 일을 막는다.
  - Q 교체 실패는 어떻게 재현하는가? / A `RunSaveTest`가 Windows의 `CreateFileW`로 기존 검사 파일을 열면서 읽기 공유(`FILE_SHARE_READ`)만 허용한다. 파일이 열린 동안에는 삭제 공유 권한이 없어 이름 바꾸기가 실패한다. 핸들을 닫고 기존 값을 다시 읽은 뒤 경로의 임시 파일 접두어로 남은 파일도 검사한다.
- 알려진 한계
  - 쓰기 권한이 없거나 교체가 막히면 결과·캐릭터 선택은 화면에 반영되지만 재실행하면 마지막으로 저장한 값이 보인다. 한 사람이 한 창으로 플레이하는 과제 범위에서 오류 표시와 재시도 메뉴는 생략했다.
  - 같은 설치에서 두 창을 열면 뒤에 저장하는 창이 처음 읽어 둔 진행으로 다른 창의 새 기록이나 해금을 덮을 수 있다. 한 사람이 한 창으로 플레이하는 과제 범위에서 두 창의 변경 합치기는 생략했다.
- 직접 확인하려면 `--savetest build/savetest.txt`로 2판 왕복, 1판 올림, 잘못된 파일 거부, 교체 실패 시 원본 유지와 임시 파일 정리를 확인한다.

### 저장 형식 3판(구한 아기 비트, 기록 점수, 2판·1판 올림)
- 무엇을 하는가: 4차 확장에서 별을 아기 구조로 바꾸면서 `stage` 줄의 세 번째 값을 "구한 아기 비트(0~7)"로, `record` 줄 끝에 "최고 점수"를 더했다. 쓰기·임시 파일 교체 방식은 2판과 같다.
- 동작 순서: 1) `stage` 줄의 세 번째 값은 판 번호를 다 읽기 전에는 뜻을 모르므로 따로 담아 두었다가, 3판이면 `rescued`, 1·2판이면 별(0~3)로 보고 버린다. 2) `record` 줄은 3판이면 점수가 꼭 있어야 하고, 1·2판에 점수가 있으면 거부한다. 3) 2판의 `rabbitUnlocked`, `character`, 기록 거리·바퀴는 그대로 올리고 점수는 0. 1판은 예전처럼 토끼·캐릭터·기록을 기본값으로 둔다. 4) 읽은 뒤 `bestStars`(화면 호환)는 구한 수로 다시 센다.
- 파일 예시: `version 3`, `stage 1 73.17 5`(1·3번째 갈림길의 아기), `record 0 546 3 702`(거리, 바퀴, 점수).
- 코드 위치: `src/core/Save.cpp:ReadStageLine`, `ReadRecordLine`, `ReadSaveFile`, `WriteSaveText`, `RunSaveTest`
- 받을 만한 질문과 답:
  - Q 2판 파일의 별 3개는 어디로 가는가? / A 버린다(기획). 대신 그때 열려 있던 토끼는 그대로 열어 둔다. 별로 토끼를 연 사람이 다시 잠기지 않게 하려는 것이다.
  - Q 점수가 없는 3판 줄은 어떻게 되는가? / A 3판은 모든 항목을 쓰므로 빠진 것은 손상으로 보고 파일 전체를 거부한다(읽어 둔 진행을 덮어쓰지 않음).
  - Q 숫자 뒤의 값을 "있으면 읽고 없으면 되돌리기"는 어떻게 하는가? / A `tellg`로 위치를 기억해 두고 정수 읽기가 실패하면 `clear`로 실패 표시를 지우고 `seekg`로 되돌린다. 남은 글자는 기존의 "줄 끝에 남은 글자" 검사가 거부한다.
- 직접 확인하는 방법: `--savetest build/savetest.txt`의 3판 왕복, 1판·2판 올림, 범위 밖 비트(8)·점수 없는 3판 줄 거부.

### 임시 저장 순번의 원자 연산(`std::atomic`)

- 무엇을 하는가. 같은 프로세스 안에서 저장을 호출할 때마다 임시 파일 이름에 다른 순번을 붙인다.
- 왜 수업 방식으로 안 되는가. 실습의 일반 정수 증가는 한 스레드에서 사용한다. 여러 호출에서 일반 정수를 동시에 읽고 증가시키면 같은 번호를 읽거나 증가를 놓칠 수 있다.
- 동작 순서. `WriteSaveFile`의 정적 변수 `nextTemp`는 프로세스가 시작한 뒤 0부터 센다. 후위 증가 `nextTemp++`는 이전 값을 하나 돌려주고 값을 올리는 일을 한 번의 원자 연산(atomic operation)으로 한다. 그 값과 Windows의 프로세스 번호를 임시 파일 경로 뒤에 붙인다.
- 코드 위치는 `src/core/Save.cpp`의 `WriteSaveFile`이다.
- 수업 내용과 닿는 부분은 정수 카운터와 후위 증가 연산자다.
- 받을 만한 질문과 답
  - Q 왜 정적 지역 변수인가? / A 함수 호출이 끝나도 값이 남아 다음 호출이 이어서 센다.
  - Q 게임 창 두 개는 순번을 같이 쓰는가? / A 프로세스마다 순번을 따로 세며, 임시 이름에는 각 프로세스 번호도 들어간다.
  - Q 원자 연산이 저장 내용도 보호하는가? / A 이 연산이 보호하는 값은 순번 하나다. 두 창에서 오래된 진행을 쓰는 문제는 위 저장 항목에 적혀 있다.
- 직접 확인하려면 `--savetest build/savetest.txt`에서 임시 파일을 정리하는지 확인하고, 순번을 붙이는 식은 `WriteSaveFile`에서 읽는다.

### 검증용 실행 옵션(`--stage`, `--screen`, `--window`, `--savetest`)
- 무엇을 하는가: 사람이 메뉴를 눌러 들어가지 않아도 원하는 화면을 바로 띄워 `--shot`으로 찍는다. 창 크기를 바꿔 배치가 잘리지 않는지 본다.
- 왜 수업 방식으로 안 되는가: 수업 실습은 실행 옵션을 받지 않는다. 화면이 타이틀 → 선택 → 인트로 → 플레이 → 결과로 늘어나 손으로 매번 들어가 확인하기 어렵다.
- 동작 순서: 1) `main`이 명령줄을 읽어 `LaunchOptions { autoPlay, stage, screen }`과 창 크기를 정한다. 2) `--stage 1|2|3|t`는 `STAGES` 번호(0~2, 훈련장 = 3)로 바꾼다. 정의가 없는 번호는 `BuildStage`가 `STAGE_COUNT` 안으로 막는다. 3) `InitGame`이 `--screen`이 있으면 `ShowTestScreen`으로 그 화면(title, select, intro, countdown, play, pause, result(별 2개), result-full(별 3개), fail, 피해 원인별 fail-jump·-crack·-rock·-log·-fire·-water, tutorial, 훈련장 단계별 tutorial-dodge·-mount·-leap·-charge, 단계별 안내 종이 tutorial-panel-steer…-done, 첫 만남 종이 hint-fire·hint-river)을 바로 띄운다. tutorial로 시작하는 이름은 훈련장을 만들고, 단계 이름이 붙으면 `tutorial.step`을 그 단계로 바꾸고 패널을 닫는다(강조 표시 확인용). result·fail은 예시 값(기록 = 기준 시간 × 0.8, 체력 1 또는 0)으로 결과 처리를 한 번 한다. 4) `--autoplay`는 타이틀(1초) → "스테이지 선택" → 0.6초 뒤 그 스테이지 인트로 → 0.6초 뒤 플레이 순으로 스스로 넘긴다. 5) `--window <폭> <높이>`는 `glfwCreateWindow` 크기만 바꾼다.
- 코드 위치: `src/main.cpp:main`, `ParseStage`, `src/core/Game.cpp:InitGame`, `ShowTestScreen`, `UpdateAutoPlay`, `RunSaveTest`
- 수업 내용과 닿는 부분: 화면 전환은 실습24의 `enum class` 상태 값을 바꾸는 것과 같다. 옵션은 그 상태를 처음부터 다른 값으로 두는 것뿐이다.
- 받을 만한 질문과 답:
  - Q `--screen`으로 띄운 화면은 진짜 게임 화면과 같은가? / A 같은 `Enter…` 함수와 같은 그리기 함수를 거친다. 다른 점은 결과 화면의 기록·체력이 예시 값이라는 것과, `tutorial-*`는 단계 값을 바로 바꾸므로 그 단계의 시작 위치가 아니라 훈련장 출발점에서 강조를 보여 준다는 것이다.
  - Q 자동 플레이가 메뉴를 넘기는 것과 사람이 누르는 것이 같은 길인가? / A 타이틀은 커서를 "스테이지 선택"에 두고 `ActivateMenuItem`(사람의 Enter·클릭과 같은 함수)을 부른다. 스테이지 선택은 잠김을 무시하고 `EnterIntro`를 바로 부른다(검증용).
  - Q 저장 파일은? / A `--autoplay`와 `--screen`에서는 저장 파일 읽기와 쓰기를 건너뛴다. 진행 화면의 별과 잠김은 현재 실행의 메모리 값에서 읽는다.
- 직접 확인하는 방법: `Stampede.exe --screen pause --shot 1 pause.bmp --exit-after 1.2`, `Stampede.exe --window 800 600 --screen play --shot 1.5 play.bmp --exit-after 1.7`, `Stampede.exe --autoplay --stage 3 --shot 56 result.bmp --exit-after 56.3`(자동 플레이 결과 화면은 스테이지 1 약 27초, 2 약 41초, 3 약 51초, 훈련장 약 18초부터), `Stampede.exe --screen tutorial-mount --shot 1.2 mount.bmp --exit-after 1.4`. 이렇게 찍은 화면이 `docs/ui/`에 있다.

### 기록 모드와 캐릭터의 화면 연결

- 무엇을 하는가. 기록 모드를 기존 메뉴·인트로·플레이·결과 화면에 연결하고, 저장한 캐릭터로 이야기와 기록을 시작한다.
- 왜 수업 방식으로 안 되는가. 수업에서는 바퀴가 바뀌면서 만들어지는 배치, 저장 조건에 따른 잠금, 캐릭터별 진행 기록을 다루지 않는다.
- 동작 순서
  1. 캐릭터 판의 선택은 기존 `MenuAction`을 거쳐 `state.character`와 `save.character`에 기록한다. 잠긴 판은 설명용 널빤지와 현재 별 수를 그리며 선택 동작은 건너뛴다.
  2. 기록을 열면 `StartRecordRun`을 호출해 배치를 만들고 기존 인트로를 보여 준다. 결과의 다시는 새 시드, 같은 길은 `state.runSeed`로 시작한다.
  3. 규칙이 바퀴를 올리면 `UpdatePlaying`이 바닥·구조물·효과를 갱신하고 카메라를 현재 위치로 옮긴다. 끝난 기록은 `ApplyRecordToSave`를 통해 선택한 캐릭터에 반영한다.
  4. 화면 위쪽의 기록 판은 최고 도달 거리와 현재 바퀴를 읽는다. 이전 최고 거리를 처음 넘으면 알림과 소리를 내고, 결과 판에서 마지막 피해의 안내와 길 번호를 보여 준다.
- 수업 내용과 닿는 부분은 실습24의 상태 변경, 실습19의 부모 행렬, 실습30·31의 텍스처와 알파 블렌딩이다.
- 코드 위치는 `src/core/Game.cpp`의 `ActivateMenuItem`, `EnterRecord`, `UpdatePlaying`, `FinishResult`와 `src/ui/Menu.cpp`, `Hud.cpp`다.
- 받을 만한 질문과 답
  - Q 마우스와 키보드가 캐릭터 판을 따로 구현하는가? / A 둘 다 같은 메뉴 항목을 활성화한다. 마우스만 `MenuItemRect`로 그 판을 찾는다.
  - Q 바퀴가 바뀌면 카메라를 왜 바로 옮기는가? / A 플레이어의 지역 z가 새 배치의 시작점으로 돌아가므로 이전 위치부터 보간하면 카메라가 장면을 가로지른다.
  - Q 검증 실행에서 최고 기록을 만들면 실제 저장 파일에도 들어가는가? / A 검증 실행은 저장 파일을 읽거나 쓰지 않는다. 결과 판에서 기록이 보이도록 그 실행의 메모리 값만 갱신한다.
- 직접 확인하려면 `--record 7 --exit-after 32`, `--autoplay --record 7 --exit-after 210`, `--screen select-rabbit-locked --exit-after 2`, `--screen record-result-best --character rabbit --exit-after 2`를 실행한다.

### 생략할 수 있는 실행 옵션(`std::optional`)

- 무엇을 하는가. 선택값(`std::optional`)에 기록 시드와 캐릭터 옵션이 들어왔는지를 함께 담는다.
- 왜 수업 방식으로 안 되는가. 실습의 일반 숫자나 열거형 변수는 기본값과 직접 입력한 같은 값을 구분하려면 입력 여부를 따로 기억해야 한다. 이 게임에서는 시드 0과 원숭이도 정상 입력이다.
- 동작 순서. `LaunchOptions`의 두 선택값은 빈 채 시작한다. `main`이 유효한 인수를 읽으면 값을 넣는다. `InitGame`은 기록을 열 때 시드를 받았으면 그 값을 쓰고, 생략했으면 `NewRecordSeed`를 부른다. 화면 예시는 시드 기본값 7을, 캐릭터는 저장된 선택을 `value_or`로 꺼낸다. 캐릭터 옵션까지 생략했고 저장의 토끼가 잠겼다면 원숭이를 쓴다.
- 코드 위치는 `src/core/Game.h`의 `LaunchOptions`, `src/main.cpp`의 `main`, `src/core/Game.cpp`의 `InitGame`이다.
- 수업 내용과 닿는 부분은 조건문과 열거형 캐릭터 값이다.
- 받을 만한 질문과 답
  - Q 시드 0을 넣으면 빈 값으로 처리되는가? / A 선택값의 참·거짓은 값의 유무를 따로 확인한다. 0도 들어 있으면 `*options.recordSeed`로 0을 꺼낸다.
  - Q `value_or`는 언제 기본값을 돌려주는가? / A 선택값이 비었을 때 기본값을, 들어 있으면 그 값을 돌려준다.
  - Q 원숭이를 직접 선택한 것과 옵션을 생략한 것은 어떻게 구분하는가? / A 직접 선택하면 `Character::Monkey`가 들어 있다. 생략하면 비어 있으므로 `InitGame`이 메모리에 있는 저장값을 사용한다.
- 직접 확인하려면 `--record 0 --exit-after 3`과 `--record --exit-after 3`을 실행해 인트로에 표시하는 시드를 본다.

### 명령줄의 정수 읽기(`std::from_chars`)

- 무엇을 하는가. `--record` 뒤에 주어진 문자열에서 0 이상인 정수 시드를 읽는다.
- 왜 수업 방식으로 안 되는가. 실습의 입력 콜백은 GLFW가 이미 해석한 키 번호를 받는다. 여기서는 문자열 끝까지 숫자인지와 시드 자료형의 범위에 맞는지 검사한다.
- 동작 순서. `main`은 문자열의 시작과 끝 위치를 `std::from_chars`에 넘겨 `unsigned int`로 읽는다. 결과의 오류 코드 `ec`에 오류가 없고 읽고 남은 위치 `ptr`이 끝과 같을 때만 시드를 저장한다. 실패하면 안내를 출력하고 종료 코드 2를 돌려준다.
- 코드 위치는 `src/main.cpp`의 `main`이다.
- 수업 내용과 닿는 부분은 정수와 조건 검사다.
- 받을 만한 질문과 답
  - Q `7abc`에서 왜 7만 쓰지 않는가? / A 읽기 위치가 `a`에서 멈춰 문자열 끝 검사에 걸린다.
  - Q 아주 큰 수도 넣을 수 있는가? / A `unsigned int` 범위를 넘으면 변환 결과의 오류 코드로 검출한다.
  - Q `--record --exit-after 3`은 오류인가? / A 다음 인수가 옵션으로 시작하므로 시드를 생략한 것으로 처리한다.
- 직접 확인하려면 `--record 7abc`와 `--record -1`에서 오류 메시지와 종료 코드 2를 확인한다.

### 시계 값에서 새 시드 얻기(`std::chrono`)

- 무엇을 하는가. 새 기록 판을 열 때 별도 입력이 없으면 시간 값으로 시드를 만든다.
- 왜 수업 방식으로 안 되는가. 실습의 프레임 시간은 움직임의 간격을 재는 데 쓰인다. 이 게임은 새 판에 쓸 정수를 얻고, 같은 길을 고르면 그 정수를 다시 전달해야 한다.
- 동작 순서. `steady_clock::now()`에서 기준점 이후의 시간 길이(`time_since_epoch`)를 얻고 `count()`로 눈금 수를 받는다. `unsigned long long`으로 바꾼 값의 상위 32비트를 아래로 옮기고 원래 값과 배타적 논리합(XOR)을 계산한다. `unsigned int`로 바꾸면 하위 32비트에 섞인 결과가 남는다.
- 코드 위치는 `src/core/Game.cpp`의 `NewRecordSeed`, `InitGame`, `RestartStage`, `ActivateMenuItem`이다.
- 수업 내용과 닿는 부분은 실습23에서 시간을 읽고 계산하는 방식과 난수 엔진의 시드다.
- 받을 만한 질문과 답
  - Q `steady_clock`의 값은 날짜나 시각인가? / A 단조 시계의 기준점에서 센 눈금이다. 컴퓨터의 날짜와 시간대를 해석하지 않는다.
  - Q 왜 32비트 이동과 XOR을 하는가? / A 반환할 정수에 원래 값의 상위 부분도 섞기 위해서다.
  - Q 시계가 같으면 같은 길이 나올 수 있는가? / A 같은 값을 섞으면 같은 시드가 나오며 서로 다른 값도 32비트에서 겹칠 수 있다. 같은 길을 고를 때는 저장한 `runSeed`를 그대로 전달한다.
- 직접 확인하려면 시드 없이 기록 모드를 두 번 띄워 표시값을 보고, `--record 7`을 반복해 고정 입력과 비교한다.

## 2. 화면 (`shaders/`, `src/render/`, `src/model/`, `src/ui/`, `src/fx/`, `src/audio/`)

### 메뉴 입력 통일(커서 하나)과 글자 폭 미리 재기
- 무엇을 하는가: 모든 메뉴(타이틀·스테이지 선택·일시정지·결과)를 키보드(방향키·W/S, Enter·Space)와 마우스(가리키기·클릭) 둘 다로 쓴다. 강조는 `state.menuCursor` 하나뿐이다. 긴 낱말을 판 폭에 맞출 때는 그리기 전에 글자 폭을 잰다.
- 왜 수업 방식으로 안 되는가: 수업은 키·마우스 콜백까지만 다루고 메뉴 화면이나 글자 배치를 다루지 않는다.
- 동작 순서: 1) `CurrentMenu(state)`가 지금 화면의 항목 배열(동작, 글자, 색, 잠김, 카드 여부)을 만든다. 2) `KeyCallback`은 먼저 `HandleMenuKey`를 불러 방향키면 `menuCursor = (cursor ± 1 + n) % n`, Enter·Space면 `ActivateMenuItem(items[cursor])`. 3) `CursorPosCallback`은 `HitMenuItem`으로 가리킨 항목이 있으면 `menuCursor`를 그 번호로 바꾼다. 4) `MouseButtonCallback`은 클릭한 항목을 커서로 두고 같은 `ActivateMenuItem`을 부른다. 5) 그리기는 `i == menuCursor`인 판만 옆으로 나오고 커지며 발자국 그림이 붙는다(이징 값으로 부드럽게, 테두리 상자 없음). 낱말이 판 폭의 80%보다 길면 `TextWidth`로 재서 글자 크기를 줄인다. 6) 글자 폭은 `TextWidth(글자, 크기)`가 글자 텍스처(`GetTextTexture`)를 미리 만들어 폭을 돌려준다(같은 글자·크기는 저장돼 있어 그릴 때 다시 만들지 않는다).
- 코드 위치: `src/ui/Menu.cpp:CurrentMenu`, `MenuItemRect`, `HitMenuItem`, `DrawPostItem`, `DrawStageCard`, `UpdateSelectEase`, `src/core/Game.cpp:HandleMenuKey`, `ActivateMenuItem`, `CursorPosCallback`, `MouseButtonCallback`, `src/ui/UiCommon.cpp:TextWidth`
- 수업 내용과 닿는 부분: 콜백 입력(지엘1 26·36~42쪽, 실습14), 직교 투영 사각형·블렌딩(실습26·30·31). 메뉴 사각형은 버튼 하나를 그리던 `ButtonRect` 방식을 배열로 늘린 것이다.
- 받을 만한 질문과 답:
  - Q 키보드와 마우스가 서로 다른 항목을 강조하는 일은 없나? / A 강조 값이 `menuCursor` 하나라서 마지막에 움직인 쪽이 강조된다. 마우스가 항목 위에 있다가 키보드로 옮기면 강조가 키보드를 따라가고, 마우스를 다시 움직이면 마우스 쪽으로 온다.
  - Q 그리기와 클릭 판정이 어긋나지 않나? / A 둘 다 `MenuItemRect(state, menu, i)`를 쓴다. 창 크기가 바뀌어도 같은 식으로 계산된다.
  - Q 잠긴 카드를 누르면? / A `ActivateMenuItem`이 `locked`를 보고 둔탁한 소리만 내고 돌아간다. 카드는 X자로 덧댄 널빤지로 잠김을 보여 준다.
  - Q 판을 기울였는데 클릭 판정은? / A 판정은 기울이기 전 사각형(`MenuItemRect`)이다. 기울기가 4° 이하라 모서리 몇 픽셀 차이뿐이고, 창 메시지로 각 판 가운데를 눌러 확인했다.
  - Q 메뉴 항목은 화면마다 고정인가? / A `CurrentMenu`가 상태를 보고 매번 만든다. 결과 화면은 다음 스테이지가 있을 때만 "다음", 훈련장 결과는 "실전으로", 훈련장 일시정지에는 "건너뛰기"가 더해진다. 낱말은 화면마다 같은 뜻에 같은 말(시작·계속·다시·다음·스테이지·뒤로·나가기)을 쓴다.
  - Q 일시정지 중 A/D는? / A 메뉴가 떠 있으면 A/D도 커서 이동으로 쓰고, 조향은 `UpdatePlaying`이 멈춰 있어 적용되지 않는다.
- 직접 확인하는 방법: 타이틀에서 ↓·Enter만으로 스테이지 선택 → →(잠긴 카드)·Enter(안 들어감) → ←·Enter → Enter(인트로 건너뛰기) → Esc(일시정지) → ↓↓·Enter(스테이지 선택) → Esc(타이틀) → ↓↓·Enter(종료). 마우스만으로도 같은 순서가 된다(일시정지를 여는 것만 P/Esc 키).

### 튜토리얼 강조와 월드 위치 글자
- 무엇을 하는가: 훈련장에서 지금 단계의 대상을 월드 안에 표시한다. 갈아탈 동물 위 큰 화살표, 피할 통나무 위 주황 화살표, 균열·바위 앞 바닥의 "여기서 Space" 띠. 그 옆에 "클릭!", "비켜!", "여기서" + Space 키 그림을 월드 위치에 맞춰 외곽선 글자로 띄운다.
- 왜 수업 방식으로 안 되는가: 화살표·띠는 수업의 `DrawGlowCube`·`DrawTransparentCube`(실습26·31)만 쓴다. 다만 "월드의 한 점 위에 화면 글자를 붙이는 것"은 수업에 없다. 글자는 UI(직교 투영)로 그려야 또렷하므로, 월드 점이 화면 어디에 그려지는지 직접 계산해야 한다.
- 동작 순서: 1) 규칙 쪽 `TutorialHighlight(state)`가 대상(`TutorialFocus`: 동물 id, 장애물 번호, 통나무 번호, 없으면 −1)을 준다. 2) `DrawWorldGuides`(월드 그리기 중)가 대상이 아직 앞에 있으면 화살표(`T(위치 + 흔들림) * R(2t, Y) * S(1.5~1.6)`)와 띠(`DrawTransparentCube(…, lit = false)`, 알파 = 0.35 + 0.15·sin 6t)를 그린다. 3) `DrawWorldGuideLabels`(UI 그리기 중)가 같은 위치를 `clip = projection · view · (x, y, z, 1)`로 바꾸고, `w ≤ 0`(카메라 뒤)이면 건너뛰고, `ndc = clip.xyz / w`, 화면 x = `(ndc.x · 0.5 + 0.5) · 폭`, y = `(0.5 − ndc.y · 0.5) · 높이`(위가 0이므로 뒤집는다)에 글자를 그린다. 4) 안내 패널이 떠 있으면 글자는 숨긴다.
- 코드 위치: `src/ui/WorldGuides.cpp:DrawTutorialFocus`, `DrawGuideArrow`, `FocusObstacle`, `FocusHazard`, `SpaceBandCenter`, `WorldToScreen`, `DrawWorldGuideLabels`, 대상은 `src/logic/Tutorial.cpp:TutorialHighlight`
- 수업 내용과 닿는 부분: 좌표 변환 파이프라인(좌표계1 14~16쪽) 그대로다 — GPU가 정점에 하는 `P·V·M·v` → w 나눗셈 → 뷰포트 변환을 CPU에서 한 점에 똑같이 한다. 피킹(3구역)은 이 반대 방향이다.
- 받을 만한 질문과 답:
  - Q 띠를 바닥 텍스처에 그리지 않고 상자로 한 이유는? / A 바닥 정점은 스테이지마다 한 번만 올리므로 단계마다 바뀌는 표시는 따로 그려야 한다. 얇은 반투명 상자는 기존 반투명 목록(먼 것부터 정렬)에 그대로 들어간다.
  - Q 글자는 왜 3D로 그리지 않나? / A 글자 텍스처를 월드 사각형에 입히면 멀수록 작아지고 비스듬히 보여 읽기 어렵다. 위치만 월드에서 가져오고 크기는 화면 기준으로 고정했다.
  - Q 화면 흔들림이 있으면 글자도 흔들리나? / A 같은 `ViewMatrix()`(흔들림 포함)로 계산하므로 화살표와 함께 움직인다.
- 직접 확인하는 방법: `Stampede.exe --screen tutorial-dodge`(통나무 화살표), `--screen tutorial-mount`(가젤 화살표), `--autoplay --stage t --shot 6 leap.bmp`("여기서 Space" 띠). `docs/ui/06~09_*`.

### 토끼가 말해 주는 안내(말투와 문구)
- 무엇을 하는가: 튜토리얼·첫 만남·실패 화면·스테이지 선택의 안내는 "이 협곡을 먼저 달려 본 토끼"가 원숭이에게 말해 주는 반말(~해, ~야, ~지, ~돼)로 쓴다. 토끼 얼굴 그림과 종이 말풍선(꼬리 포함)으로 토끼의 말임을 보인다. 토끼의 말이 아닌 메뉴·제목은 명사형, 알림·인트로 한 줄은 담백한 평서형(~한다, ~했다)으로 쓴다.
- 왜 수업 방식으로 안 되는가: 그래픽스 수업 범위 밖(글 쓰기·캐릭터 설정)이다. 그리기는 수업 방식 그대로다(텍스처 사각형 + 블렌딩).
- 동작 순서: 1) 문구는 규칙 쪽(`Tutorial.cpp:TutorialTitle`, `TutorialText`, `PanelTitle`, `PanelText`, `Simulation.cpp`의 알림)과 화면 쪽(`Menu.cpp:FailLine`, 스테이지 선택 질문, 훈련장 결과 한마디)에 있다. 2) `DrawRabbitBubble`이 토끼 얼굴 → 종이 → 꼬리 순서로 그리고 종이의 부모 행렬을 돌려준다. 3) 종이 안 글자는 첫 문장을 크게, 둘째 문장을 작게 쓴다(`". "`, `"! "`에서 나눈다). 4) 실패 화면은 `player.hurtCause`가 결과 화면까지 남아 있으므로(죽은 뒤에는 `SpawnHerd`가 불리지 않는다) 그 값으로 한 줄을 고른다.
- 문구(토끼): 좌우 이동 "A, D로 옆으로 움직여! / 왼쪽, 오른쪽 한 번씩 가 봐." · 피하기 "통나무는 옆으로 피해야 해! / A, D로 비켜 가면 돼." · 갈아타기 "가젤을 클릭해서 갈아타! / 노란 원 안에 있는 애한테만 닿아." · 도약 "균열 앞에서 Space야! / 가젤이 뛰어넘어 줄 거야." · 돌진 "들소로 갈아타고 Space! / 바위 바로 앞에서 눌러야 부서져." · 준비 끝 "이제 다 배웠어! / 출구까지 달리면 끝이야." · 첫 만남 불길 "불길은 코끼리가 꺼 줘! / 코끼리로 갈아타고 불길 앞에서 Space." · 강 "강은 하마를 타야 건너! / 다른 애들은 물에 빠져." · 균열 "균열은 가젤로 뛰어넘어! / 균열 앞에서 Space야." · 바위 "바위는 들소가 부숴 줘! / 들소로 갈아타고 바위 앞에서 Space." · 스테이지 선택 "어디로 달릴래?" · 훈련장 결과 "이제 실전이야!" · 실패(착지 실패·균열·바위·통나무·불길·강) "노란 원 안에 있는 애한테 뛰었어야지!", "균열은 가젤로 뛰어넘었어야지!", "바위는 들소로 들이받았어야지!", "통나무는 옆으로 피했어야지!", "불길은 코끼리로 껐어야지!", "강은 하마를 탔어야지!"
- 문구(시스템): 알림 "바위가 부서졌다", "통나무가 부서졌다", "균열을 넘었다", "강을 건넜다", "불길을 껐다", "물이 안 닿았다", "강 너머로는 못 뛴다", "너무 멀다", "아직 못 쓴다", "바닥에 떨어졌다", "균열에 빠졌다", "바위에 부딪혔다", "통나무에 부딪혔다", "불길에 닿았다", "물에 빠졌다". 능력 이름 알림(도약·돌진·가속)은 눈앞의 동작으로 보이므로 띄우지 않는다. 인트로 "가젤로 넘고 들소로 부순다", "코끼리로 불길을 끈다", "하마를 타고 강을 건넌다", "하나씩 몸에 익힌다".
- 낱말 통일: 갈아타기(점프·옮겨 타기 대신), 좌우 이동(조향 대신), 일시정지(멈춤 대신), 불길(불길 장벽 대신), 지도, 훈련장, 건너뛰기, 스테이지 3 이름은 "새벽 강기슭".
- 코드 위치: `src/ui/UiCommon.cpp:DrawRabbitBubble`, `src/ui/Hud.cpp:DrawTutorialPanel`, `src/ui/Menu.cpp:FailLine`, `DrawRabbitLine`, `DrawStageSelect`, `src/logic/Tutorial.cpp`(문자열), `src/logic/Simulation.cpp`(알림 문자열), 그림은 `tools/make_ui_textures.py:paint_rabbit`, `speech_tail`
- 수업 내용과 닿는 부분: 토끼 얼굴·꼬리·종이 모두 알파가 있는 텍스처 사각형을 블렌딩으로 겹친다(실습30·31).
- 받을 만한 질문과 답:
  - Q 왜 안내를 캐릭터의 말로 바꿨나? / A 같은 정보라도 시스템 문장으로 쓰면 교과서처럼 읽힌다. 먼저 달려 본 친구가 옆에서 알려 주는 말투가 게임 세계와 어울리고, 토끼 얼굴이 있으면 "이건 안내"라는 것이 한눈에 보인다.
  - Q 왜 "바위를 부쉈다"를 "바위가 부서졌다"로 바꿨나? / A 맞춤법은 맞지만 주아 글꼴에서 "쉈"이 다른 글자처럼 읽힌다는 지적이 있어, 그 글자가 들어가지 않는 문장으로 바꿨다.
  - Q 실패 원인은 어떻게 아나? / A 피해를 줄 때 `ApplyHurt`가 `player.hurtCause`에 원인을 적는다. 체력이 0이 되어 결과로 넘어가면 복귀(`SpawnHerd`)를 하지 않으므로 마지막 원인이 그대로 남는다.
- 직접 확인하는 방법: `Stampede.exe --screen tutorial-panel-steer`(…`-done`), `--screen hint-fire --stage 2`, `--screen hint-river --stage 3`, `--screen fail-jump`(…`-crack`, `-rock`, `-log`, `-fire`, `-water`), `--screen select`. 그림은 `docs/ui/05_*`, `13_*`, `16_*`, `02_*`.

### 단일 셰이더로 UI까지 그리기
- 무엇을 하는가: 월드(원근 투영 + 조명)와 화면 위 UI(사각형·글자)를 셰이더 프로그램 하나(`shaders/vertex.glsl`, `fragment.glsl`)로 모두 그린다. UI를 그릴 때는 uniform 값만 바꾼다.
- 왜 수업 방식으로 안 되는가: 수업은 3D 장면만 그리고 화면 고정 UI(HUD)를 다루지 않는다. 실습마다 셰이더가 한 벌이라, UI 전용 셰이더를 따로 두기보다 같은 셰이더를 다르게 쓰는 쪽이 수업 방식에 가깝다.
- 동작 순서: 1) 월드를 다 그린 뒤 `BeginUi(w, h)`가 깊이 검사·뒷면 제거를 끄고 알파 블렌딩을 켠다. 2) `view = 단위행렬`, `projection = glm::ortho(0, w, h, 0, -1, 1)`을 넘긴다 — 픽셀 좌표 (x, y)가 그대로 화면 위치가 되고, bottom/top을 뒤집어 y가 아래로 커진다. 3) `useLighting = false`(조명 없이 색 그대로), `fogAmount = 0`(안개 없음). 4) 사각형 하나는 VBO의 단위 사각형 (0,0)~(1,1)에 `model = parent * T(x, y, 0) * S(폭, 높이, 1)`을 곱해 그린다(`parent`는 기울인 판의 `T · R · S`, 없으면 단위행렬). 색은 `objectColor`, 불투명도는 `alpha`. 5) 글자는 같은 사각형에 `useTexture = true`로 글자 텍스처를 입힌다. 6) `EndUi()`가 상태를 되돌린다.
- 식: 정점 셰이더는 그대로 `gl_Position = projection * view * model * vPos`. UI에서는 `= ortho * I * T*S * vPos`. 프래그먼트 셰이더는 `useLighting`이 거짓이면 `result = objectColor * texel.rgb`, `FragColor = vec4(result, texel.a * alpha)`.
- 코드 위치: `src/render/Renderer.cpp:BeginUi`, `DrawUiQuad`, `DrawRect`, `UiPivot`, `DrawUiRect`, `DrawUiLabel`, `DrawLabel`, `EndUi`, `shaders/fragment.glsl`
- 수업 내용과 닿는 부분: 직교 투영 `glm::ortho`(좌표계2 13·14쪽), `T * S` 모델 행렬(좌표계1), `useLighting = false`(실습26), `texel.a * alpha` 블렌딩(실습30·31, 텍스처 29~30쪽).
- 받을 만한 질문과 답:
  - Q UI에서 `view`를 단위행렬로 두는 이유는? / A UI는 카메라와 무관하게 화면에 붙어 있어야 한다. 카메라 변환을 하지 않고 직교 투영만 하면 픽셀 좌표가 곧 화면 위치다.
  - Q 왜 `ortho`의 bottom과 top을 (h, 0)으로 뒤집었나? / A 마우스·창 좌표는 왼쪽 위가 (0, 0)이고 아래로 커진다. 투영을 뒤집어 두면 UI 배치와 버튼 클릭 판정을 같은 좌표로 쓸 수 있다.
  - Q 뒷면 제거를 왜 끄나? / A y축을 뒤집으면 사각형의 정점 순서가 화면에서 시계 방향이 되어 뒷면으로 판정된다. UI는 앞뒤 구분이 필요 없어 끈다.
  - Q UI가 월드 물체에 가려지지 않는 이유는? / A UI를 마지막에 그리고 깊이 검사를 꺼 두기 때문이다. 그린 순서대로 위에 덮인다.
  - Q 안개가 UI에 묻지 않나? / A 안개 식이 `clamp(…, 0, fogAmount)`라 `fogAmount = 0`이면 섞는 비율이 0이다.
- 직접 확인하는 방법: 창 크기를 바꿔도 HUD가 창 높이 비율로 따라 움직인다. `BeginUi`에서 `glDisable(GL_DEPTH_TEST)`를 지우면 글자가 절벽 뒤로 숨는 것을 볼 수 있다.

### 글꼴 파일 올려 쓰기(배민 주아)와 글자 출력(Windows GDI → 텍스처)
- 무엇을 하는가: UI 글자를 배민 주아 글꼴(`assets/fonts/Jua-Regular.ttf`, SIL OFL 1.1)로 그린다. 글꼴 파일을 시스템에 설치하지 않고 이 프로그램이 실행되는 동안에만 올려 쓰고, 글자를 GDI로 비트맵에 그린 뒤 OpenGL 텍스처로 올려 UI 사각형에 입힌다. 주아에 없는 글자가 섞인 문자열만 맑은 고딕으로 그리고 알린다.
- 왜 수업 방식으로 안 되는가: 수업은 글자 출력을 다루지 않는다. 글꼴 파일을 읽는 라이브러리(FreeType 등)는 동봉하지 않았고, 한글 수천 자를 담은 글자 그림판(아틀라스)을 직접 만들기도 어렵다. 손으로 쓴 듯한 둥근 글꼴은 Windows 기본 글꼴에 없어서 파일을 함께 넣었다.
- 동작 순서: 1) 처음 글자를 그릴 때 `AddFontResourceExW(실행 폴더/assets/fonts/Jua-Regular.ttf, FR_PRIVATE, 0)`로 글꼴을 올린다(`FR_PRIVATE`: 이 프로세스만 쓰고, 끝나면 사라진다). 빌드가 `assets\fonts`를 실행 폴더로 복사한다(`StampedeSettings.props`). 2) UTF-8 문자열을 `MultiByteToWideChar`로 UTF-16으로 바꾼다. 3) 메모리 DC에 `CreateFontW(높이, …, FW_NORMAL, …, L"Jua")`를 고른다. 주아는 굵기가 하나라 `FW_BOLD`를 주면 GDI가 가짜로 굵게 만들어 뭉개지므로 보통 굵기로 쓴다. 4) `GetGlyphIndicesW(…, GGI_MARK_NONEXISTING_GLYPHS)`로 글자마다 글꼴 안의 번호를 얻는다. 0xFFFF가 하나라도 있으면(없는 글자) 그 문자열만 맑은 고딕으로 바꿔 그리고 `std::cerr`에 알린다. 5) `GetTextExtentPoint32W`로 폭·높이를 재고, 32비트 DIB(위 행부터)를 검은색으로 채운 뒤 `TextOutW`로 흰 글자를 그린다. 6) 밝기(초록 값)를 불투명도로 옮겨 RGBA = (255, 255, 255, 밝기)를 `glTexImage2D(GL_RGBA8)`로 올린다. 7) 그리기는 `DrawUiLabel`이 판의 부모 행렬 위 사각형에 입히고, 셰이더가 `objectColor * 흰색 = 글자색`, 알파 = `texel.a * alpha`로 섞는다. 8) 같은 (크기, 문자열)은 `"크기:문자열"` 키로 저장해 다시 만들지 않는다(300개가 넘으면 비운다).
- 코드 위치: `src/render/Text.cpp:LoadGameFont`, `MakeFont`, `FontHasAllGlyphs`, `Rasterize`, `GetTextTexture`, `src/render/Renderer.cpp:DrawUiLabel`, `DrawLabel`, `src/ui/UiCommon.cpp:Ink`, `OutlinedLabel`, `TextWidth`, `StampedeSettings.props`(`RuntimeFonts` 복사), 출처는 `third_party/README.md`
- 수업 내용과 닿는 부분: 만들어진 뒤에는 수업의 텍스처 그리기와 같다 — `glGenTextures` → `glBindTexture` → `glTexImage2D` → 사각형 UV → `texture()` → 알파 블렌딩(텍스처 13·14·29~30쪽, 실습30·31).
- 받을 만한 질문과 답:
  - Q 글꼴을 설치하지 않고 어떻게 쓰나? / A `AddFontResourceExW`에 `FR_PRIVATE`를 주면 이 프로그램 안에서만 글꼴 이름("Jua")으로 고를 수 있다. 다른 PC에서도 실행 폴더에 파일만 있으면 된다.
  - Q 주아에 없는 글자는? / A 주아에는 KS X 1001(자주 쓰는 한글 2,350자) 밖의 음절과 일부 기호가 없을 수 있다. 그리기 전에 `GetGlyphIndicesW`로 없는 글자를 찾아 그 문자열만 맑은 고딕으로 그리고 경고를 낸다. 모든 화면을 돌려 경고가 나오지 않게 문구를 맞췄다(★ ▶ · → 같은 기호는 쓰지 않고 그림으로 그린다).
  - Q 글자에 그림자가 없는데 어떻게 읽히나? / A 글자는 밝은 나무판(먹색) 또는 짙은 나무판(크림색) 위에 둔다. 판 위 글자의 대비는 5.6:1 이상이다. 바탕 없이 월드 위에 뜨는 글자는 짙은 갈색 외곽선을 둘러 불길·밝은 바닥 앞에서도 읽힌다.
  - Q 왜 흰 글자로 만들고 색은 따로 주나? / A 흰색(1, 1, 1)에 `objectColor`를 곱하면 원하는 색이 그대로 나온다. 한 번 만든 텍스처로 먹색·크림색·외곽선을 모두 그린다.
  - Q 글자를 기울여 그리면 흐리지 않나? / A 기울인 글자는 정수 픽셀에 맞출 수 없어 선형 보간으로 조금 부드러워진다. 판 기울기가 4° 이하라 읽는 데 문제는 없다. 기울이지 않는 글자는 `DrawLabel`이 정수 픽셀에 맞춘다.
- 직접 확인하는 방법: 아무 화면이나 띄워 콘솔에 "font:" 경고가 없는지 본다. `assets/fonts`를 실행 폴더에서 지우면 "font: … 맑은 고딕으로 그린다"가 나오고 글꼴이 바뀐다.

### UI 그림을 스크립트로 만들기(나무판·종이·밧줄·작은 그림·아기 얼굴·말풍선)
- 무엇을 하는가: 버튼·패널·카드에 쓰는 나무판(널빤지, 여러 장 이은 판), 찢긴 종이, 꼰 밧줄, 사슬과 별·하트·발자국·못·깃발·모래시계·키·원숭이·장애물 그림, 동물 4종 옆모습, 안내하는 토끼·원숭이 얼굴(보통·"아이고"), 아기 동물 4종 얼굴 8장(울음·웃음), 둥근 말풍선 몸통(`bubble.png`), 말풍선 꼬리, 확인 표시, 마우스, 단계 점·고리, 화면 가장자리 띠 등 46장을 `tools/make_ui_textures.py`(Python + PIL + numpy)로 직접 그려 `assets/textures/ui/*.png`(알파 포함)로 저장한다. 게임은 이 그림을 텍스처로 읽어 사각형에 입힌다.
- 왜 수업 방식으로 안 되는가: 수업은 준비된 그림 파일을 읽는 것(stb_image)까지만 다룬다. 외부 그림을 받아 쓰지 않기로 해서 그림 자체를 코드로 만들었다. 게임 쪽은 실습30과 같이 파일을 읽어 텍스처로 쓴다.
- 동작 순서: 1) 나무결: 2차원 값 잡음(가로로 긴 나무 섬유)과 완만한 결 흐름을 섞되, 글자가 놓이는 가운데 띠는 마스크(`edge_weight_mask`)로 명암 차를 크게 줄여 잔잔하게 만들고, 결·옹이·닳은 자국·못 눌림은 가장자리와 못 주변에 모은다. 2) 모서리: 위쪽은 밝게, 아래·옆은 어둡게(두께), 귀퉁이는 비스듬히 깎고 끝을 잡음으로 들쭉날쭉하게(알파 0). 3) 종이: 가운데는 고운 크림색으로 유지하고 그을린 얼룩과 변색은 가장자리와 못 주변에 둔다. 4) 말풍선(`bubble.png`): 9등분(9-slice)으로 늘려 쓸 수 있게 사방 테두리 두께를 일정하게 맞춘 둥근 사각형. 5) 작은 그림과 아기 얼굴: 4배 크기로 다각형·원을 그린 뒤 `LANCZOS`로 줄인다. 아기 동물 8장(`baby_<동물>_cry/smile.png`, 128×128)은 16픽셀로 줄여도 울음(큰 파란 눈물·벌린 붉은 입)과 웃음(반달 눈·분홍 볼)이 구분되도록 표정을 단순하고 굵게 그린 뒤 `MaxFilter`로 짙은 갈색 외곽선을 두른다. 6) 게임에서는 `DrawPlank`가 판 그림 위에 판마다 다른 결 줄·갈라진 틈·못을 덧그리고, 판을 -4°~+4°로 기울여 같은 그림이라도 판마다 다르게 보인다.
- 식: 가운데 띠 대비 검증(WCAG 2.1, `DrawPlank`의 최악 `tint` 0.93/1.05 기준): 밝은 판 위 먹색 7.25~7.29:1, 짙은 판 위 크림색 6.70~7.07:1, 종이 위 먹색 10.70:1(모두 4.5:1 기준 이상).
- 코드 위치: `tools/make_ui_textures.py`(`wood`, `edge_weight_mask`, `add_knot`, `add_nail_wear`, `bevel`, `rough_alpha`, `plank`, `board`, `paper`, `bubble`, `draw_baby_expression`, `paint_baby_*`, `outlined`), 읽기는 `src/render/Texture.cpp:LoadUiTexture`, 그리기는 `src/ui/UiCommon.cpp:DrawPlank`, `DrawPaper`, `DrawIcon`, `DrawRope`, `DrawKey`
- 수업 내용과 닿는 부분: 결과 파일은 `stbi_load` → `glTexImage2D` → 텍스처 사각형 → 알파 블렌딩(텍스처 13·14·29~30쪽, 실습30·31). 판의 기울기와 그 위의 못·글자는 부모 행렬(`T · R · S`, 실습19)로 붙인다.
- 받을 만한 질문과 답:
  - Q 화면 가장자리 띠를 왜 그림 한 장으로 바꿨나? / A 처음에는 알파가 다른 얇은 사각형 14장을 쌓았는데, 층마다 경계가 가는 가로줄로 보였다. 256단계 그림 한 장을 늘이면 텍스처 선형 보간이 사이를 메워 매끄럽다.
  - Q 판마다 모양이 다른데 그림이 여러 장인가? / A 널빤지·큰 판은 밝은 것·짙은 것 두 장씩이다. 판마다 다른 것은 기울기·색 농도·덧그린 결과 틈·못 위치이고, 모두 판 번호에서 `UiHash`(고정 난수)로 정해 매 프레임 같다.
  - Q UI 그림을 뒤집지 않고 올리는 이유는? / A 바닥 그림은 `stbi_set_flip_vertically_on_load(1)`로 뒤집어 v = 0이 아래가 되게 했지만, UI 사각형은 화면 위쪽이 v = 0이라 뒤집지 않아야 그림이 바로 선다. UI 그림을 읽는 동안만 뒤집기를 끈다.
  - Q 그림이 작게 줄어 그려지면 지글거리지 않나? / A UI 그림도 mipmap을 만들어 `GL_LINEAR_MIPMAP_LINEAR`로 줄인다. 가장자리는 `GL_CLAMP_TO_EDGE`라 반대편 색이 번지지 않는다.
  - Q 색 대비는 어떻게 맞췄나? / A 스크립트의 판 색을 바꿔 가며 평균 색과 글자 색의 대비(WCAG 식)를 계산했다: 밝은 판 위 먹색 5.6:1 이상, 짙은 판 위 크림색 6.7:1 이상, 종이 위 먹색 8.6:1. 밝은 판 위에는 불씨 주황 글자를 쓰지 않는다(1.3:1).
- 직접 확인하는 방법: `python tools/make_ui_textures.py` 후 빌드하면 실행 폴더에 복사된다. 그림 파일을 지우면 `assets/textures/ui/…: can't fopen` 경고와 함께 그 자리에 색만 칠한 사각형이 그려진다.

### 효과음(`PlaySound`, 코드로 만든 파형)과 사건 감지
- 무엇을 하는가: 시작·점프·착지·도약·돌진·바위 파괴·통나무 파괴·피해·성공·실패·일시정지·물 뿌리기·물 첨벙 13가지 효과음을 소리 파일 없이 코드로 파형을 계산해 만들고 Windows의 `PlaySound`로 재생한다. 게임 중 어떤 일이 막 일어났는지는 지난 갱신과 이번 갱신의 상태를 비교해 알아낸다.
- 왜 수업 방식으로 안 되는가: 수업에 오디오가 없다(그래픽스와 무관). 외부 오디오 라이브러리나 소리 파일을 쓰지 않으려고 Windows 기본 함수만 썼다.
- 동작 순서: 1) 처음 그 소리가 필요할 때 `Synthesize`가 음(`AddTone`)을 겹쳐 샘플 배열을 만든다. 한 음은 주파수가 `from → to`로 미끄러지는 사인파에 잡음을 `noise` 비율로 섞은 것이다: `wave = sin(phase) × (1 − noise) + 난수 × noise`, `phase += 2π × 주파수 / 22050`. 2) 소리 크기 곡선 `(1 − t) × min(1, 40t)`을 곱해 시작은 짧게 커지고(딸깍 소리 방지) 끝으로 갈수록 줄어든다. 3) `MakeWav`가 22050 Hz·16비트·모노 PCM WAV 형식(RIFF 헤더 44바이트 + 샘플)으로 메모리에 포장한다. 4) `PlaySoundA(메모리, nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT)`로 비동기 재생한다. 5) 만든 WAV는 `waves[]`에 두고 다시 쓴다.
- 사건 감지: `UpdatePlaying`은 지난 갱신이 끝났을 때의 상태(`WatchState`: 플레이어 상태, 부서진 바위 수, 꺼진 불길 수, 부서진 통나무 수, 탄 하마가 강 안인지)를 전역에 저장해 두고, 규칙을 진행한 뒤 같은 값을 다시 재서 비교한다. 점프(클릭)와 능력(Space)은 입력 콜백에서 바로 시작되므로 한 갱신 안의 "전·후"만 비교하면 놓친다. 스테이지를 새로 만들면(`ResetStage`) 저장값을 비워 첫 갱신은 비교하지 않는다.
- 사건 → 소리(한 갱신에 겹치면 아래쪽이 이긴다):

  | 사건(비교 조건) | 소리 | 연출 |
  |---|---|---|
  | 점프 시작(`isJumping`이 켜짐) | `Jump` | — |
  | 착지(점프 중 → 탑승) | `Land` | 흙먼지 |
  | 능력 시작(`abilityActive`가 켜짐) | 가젤 `Leap`, 들소 `Charge`, 코끼리 `Spray`, 하마 `Charge` | 가젤 착지 때 흙먼지 |
  | 통나무 부서짐 | `LogBreak` | 흙먼지, 흔들림 0.24초 |
  | 하마가 강에 들어감·나옴(피해 연출 중 제외) | `Splash` | — |
  | 불길이 꺼짐(`FireWall`의 `consumed` 수 증가) | `Spray` | 흔들림 0.2초 |
  | 바위 부서짐(`Rock`의 `consumed` 수 증가) | `RockBreak` | 흙먼지, 흔들림 0.4초 |
  | 피해 연출 시작(`respawnTimer`가 켜짐. 원인 `Water`면 `Splash`, 나머지 `Fire`·`Crack`·`Rock`·`Log`·`MissedJump`는 `Hurt`) | `Hurt` / `Splash` | 흔들림 0.4초, 화면 가장자리 빨강 |
  | 결과(`mode == Result`) | `Clear` / `Fail` | 저장 |

- 코드 위치: `src/audio/Sound.cpp:AddTone`, `Synthesize`, `MakeWav`, `PlaySfx`, `SetSoundMuted`, `src/core/Game.cpp:UpdatePlaying`, `Watch`, `WatchState`, `AbilitySound`, `ConsumedObstacles`, `PlayerInRiver`
- 수업 내용과 닿는 부분: 소리는 없음(그래픽스와 무관). 링크는 `StampedeSettings.props`의 `winmm.lib`. 상태 값 비교는 실습24의 상태 전환을 보는 방식과 같다.
- 받을 만한 질문과 답:
  - Q 소리 두 개가 동시에 나나? / A 안 난다. `PlaySound`는 한 번에 한 소리만 재생해 새 소리가 앞 소리를 끊는다. 그래서 한 갱신에 여러 사건이 겹치면 더 중요한 소리(피해·결과)를 고른다. 동시 재생이 필요하면 `waveOut`으로 직접 섞어야 한다.
  - Q 튜토리얼에서는 체력이 줄지 않는데 피해음이 나나? / A 난다. 체력 감소가 아니라 피해 연출이 시작된 순간(`respawnTimer`가 0 → 양수)을 보기 때문이다.
  - Q 불길이 꺼질 때 바위 파괴 연출이 나오지 않는 이유는? / A 바위와 불길 모두 `consumed`를 쓰지만 `ConsumedObstacles(종류)`로 종류별로 따로 센다.
  - Q WAV 데이터를 왜 전역에 두나? / A `SND_ASYNC`는 재생이 끝나기 전에 함수가 돌아오므로, 재생 중에 메모리가 사라지면 안 된다. 프로그램이 끝날 때까지 `waves[]`에 남겨 둔다.
  - Q 자동 플레이에서는? / A `InitGame`이 `SetSoundMuted(true)`를 불러 검증 중에는 소리를 내지 않는다.
  - Q 거친 소리는 어떻게 만드나? / A 낮은 주파수(바위 90 → 40 Hz)에 잡음 비율 0.75를 섞는다. 물 뿌리기(`Spray`)는 1800 → 900 Hz에 잡음 0.9, 물 첨벙(`Splash`)은 짧은 낮은 음 + 높은 잡음 두 겹이다. 잡음은 선형 합동 난수(`seed = seed × 1664525 + 1013904223`)다.
- 직접 확인하는 방법: 일반 실행에서 Enter(시작음), 좌클릭 점프(상승음), P(짧은 삑), 스테이지 2 코끼리로 Space(쉭), 스테이지 3 하마로 강에 들어갈 때(첨벙). `--autoplay`에서는 소리가 나지 않는다.

### 안개(스테이지별 값)와 안개를 끄는 그리기
- 무엇을 하는가: 카메라에서 멀어질수록 물체 색에 지평선 하늘색을 섞어 먼 협곡이 흐려 보이게 한다. 시작 거리·짙어지는 거리·최대 비율은 스테이지마다 다르다(숲은 가깝고 짙게, 강기슭은 멀고 옅게). 출구의 빛기둥과 하늘 배경은 안개를 섞지 않고 그린다.
- 왜 수업 방식으로 안 되는가: 수업 셰이더에는 안개가 없다. 협곡이 100m 넘게 이어져 먼 곳이 또렷하면 깊이감이 없고 화면이 어지럽다.
- 동작 순서: 1) 조명 계산(실습26 식 + 불빛)으로 `result`를 구한다. 2) `fog = clamp((distance(viewPos, FragPos) − fogStart) / fogRange, 0, fogAmount)`. 3) `result = mix(result, fogColor, fog)`. 4) `fogColor`는 화면을 지우는 지평선 색과 같다: `mix(skyColor, horizonEnd, 진행도)`, 출구 40m 앞부터는 `exitGlowColor` 쪽으로 최대 35% 밝아진다(`StageHorizonColor`). 5) 안개를 섞지 않을 항목(출구 빛기둥)은 그리는 동안만 `fogAmount = 0`으로 두고 끝나면 장면 값으로 되돌린다. UI·하늘 배경·미니맵도 `fogAmount = 0`이다.
- 기호: `FragPos` = 조각의 월드 위치, `viewPos` = 카메라 위치, `fogStart` = 안개가 시작되는 거리(m), `fogRange` = 0 → 1로 짙어지는 거리(m), `fogAmount` = 가장 먼 곳에서 섞이는 최대 비율.
- 스테이지 값(`StageDef::fogStart / fogRange / fogMax`): 불타는 협곡 25 / 70 / 0.6(예전 상수 그대로), 잿빛 숲 16 / 50 / 0.65, 새벽 강기슭 32 / 90 / 0.45, 훈련장 30 / 80 / 0.5.
- 코드 위치: `shaders/fragment.glsl`, `src/render/Renderer.cpp:BeginScene`(`light.fogColor / fogStart / fogRange / fogMax`), `DrawQuadItem`(`fogged = false`), `src/model/Sky.cpp:StageHorizonColor`, `src/ui/WorldGuides.cpp:DrawMinimapWorld`(미니맵은 안개 끔)
- 수업 내용과 닿는 부분: GLSL 내장 함수 `distance`, `clamp`, `mix`(GLSL1 19쪽)만 썼다. `FragPos`·`viewPos`는 실습26 셰이더의 거울 반사 계산에 이미 있는 값이다. 값을 uniform으로 넘기는 것은 `lightColor`를 넘기는 것과 같다.
- 받을 만한 질문과 답:
  - Q 왜 끝까지 하늘색으로 만들지 않고 최대 비율에서 멈추나? / A 먼 출구 문이나 절벽이 완전히 사라지면 어디로 가는지 알 수 없다. 형태는 보이게 남긴다.
  - Q 안개를 조명 전에 섞으면? / A 안개색까지 조명을 받아 어두운 면에서는 하늘색이 아니게 된다. 조명 뒤에 섞어야 먼 곳이 배경과 같은 색이 된다.
  - Q 출구 빛기둥은 왜 안개를 끄나? / A 빛기둥은 "저기가 출구"라는 목표 표시라 멀어도 흐려지면 안 된다. 스스로 빛나는 물체이기도 하다(안개 속 등불이 보이는 것과 같다).
  - Q 미니맵은 왜 안개를 끄나? / A 미니맵 카메라는 바닥에서 30m 위라 숲 스테이지(16m부터 안개)에서는 길 전체가 안개색으로 덮인다. 위에서 내려다보는 지도에는 안개가 필요 없다.
  - Q 거리 대신 깊이(z)를 쓰면? / A 화면 가장자리의 물체가 같은 깊이라도 실제로는 더 멀다. `distance`를 쓰면 카메라를 돌려도 안개 두께가 변하지 않는다.
- 직접 확인하는 방법: `--autoplay --stage 2`(가까운 짙은 안개)와 `--stage 3`(먼 옅은 안개)를 비교한다. 출구 40m 앞에서 화면 위쪽이 출구 빛 색으로 밝아진다. `docs/visual/compare_s3_exit.jpg`.

### mipmap
- 무엇을 하는가: 바닥 텍스처(256×256)를 올린 뒤 절반·4분의 1 … 크기의 축소본을 미리 만들어 두고(`glGenerateMipmap`), 멀리 있어 작게 보이는 바닥은 작은 축소본에서 색을 읽는다.
- 왜 수업 방식으로 안 되는가: 수업은 `GL_LINEAR`만 쓴다. 바닥은 카메라 앞에서 100m 이상 비스듬히 이어져서, 먼 곳에서는 화면 한 픽셀에 텍스처 수십 텍셀이 들어간다. `GL_LINEAR`는 그중 4개만 섞으므로 먼 바닥 무늬가 지글거리고(앨리어싱) 움직일 때 반짝인다. 사용자 확정(2026-12-04)으로 유지했다.
- 동작 순서: 1) `glTexImage2D`로 원본(레벨 0)을 올린다. 2) `glGenerateMipmap(GL_TEXTURE_2D)`이 128, 64, … 1 크기의 레벨을 차례로 만든다(각 레벨은 바로 위 레벨 2×2 텍셀의 평균). 3) `GL_TEXTURE_MIN_FILTER = GL_LINEAR_MIPMAP_LINEAR`: 축소될 때 화면 픽셀 크기에 맞는 두 레벨을 골라 각각 선형 보간한 뒤 두 결과를 다시 섞는다(삼선형 보간). 4) `GL_TEXTURE_MAG_FILTER = GL_LINEAR`: 확대될 때(가까운 바닥)는 원본만 쓴다.
- 코드 위치: `src/render/Texture.cpp:SetRepeatMipmap`, `LoadTexture`, `MakeCheckerTexture`
- 수업 내용과 닿는 부분: 텍스처 필터(`glTexParameteri`의 MIN/MAG 필터, 텍스처 강의)와 같은 함수에 값만 다르게 준다. `GL_REPEAT`·`stb_image`·`InitTexture` 흐름은 실습30과 같다.
- 받을 만한 질문과 답:
  - Q 메모리를 얼마나 더 쓰나? / A 각 레벨이 앞 레벨의 1/4이라 합이 원본의 약 1/3이다(1/4 + 1/16 + … ≈ 1/3).
  - Q 확대 필터에는 왜 mipmap을 안 쓰나? / A 확대될 때는 원본보다 큰 레벨이 없어서 의미가 없다. `GL_TEXTURE_MAG_FILTER`에는 mipmap 값을 줄 수도 없다.
  - Q 글자 텍스처에는 왜 안 쓰나? / A 글자는 항상 원래 크기(1텍셀 = 1픽셀)로 그려 축소가 일어나지 않는다.
  - Q 어느 레벨을 쓸지는 누가 정하나? / A GPU가 이웃 픽셀 사이의 UV 변화량(화면 한 픽셀이 텍스처 몇 텍셀을 덮는지)으로 정한다. 코드에서 고르지 않는다.
- 직접 확인하는 방법: `SetRepeatMipmap`의 MIN 필터를 `GL_LINEAR`로 바꾸고 실행하면 화면 위쪽 먼 바닥의 무늬가 자글자글해지고 달릴 때 반짝인다.

### 고정 무늬용 `Hash()`
- 무엇을 하는가: 절벽 덩어리의 높이·색, 불타는 나무 위치, 바위 장벽 조각의 크기·각도, 통나무 숯불 위치를 "무작위처럼 보이지만 매 프레임 같은 값"으로 정한다.
- 왜 수업 방식으로 안 되는가: 실습의 `Random()`(`std::mt19937`)은 부를 때마다 다른 값을 준다. 모델은 매 프레임 다시 그리므로 그대로 쓰면 절벽 모양이 매 프레임 바뀌어 깜빡인다. 값을 배열에 저장해 둘 수도 있지만, 정수 번호에서 바로 계산하면 저장할 필요가 없다.
- 동작 순서: 1) 정수 n(덩어리 번호 × 2 + 좌우 같은 식)을 받는다. 2) `s = sin(n × 12.9898) × 43758.5453` — 큰 수를 곱해 sin 값의 소수 아래 자리를 앞으로 끌어온다. 3) `s − floor(s)`로 소수 부분만 남겨 0~1 값을 돌려준다. 4) n이 같으면 항상 같은 값이고, n이 1만 달라도 값이 크게 달라 무작위처럼 보인다. 5) 같은 덩어리의 여러 성질은 `Hash(seed)`, `Hash(seed + 300)`, `Hash(seed + 600)`처럼 번호를 띄워 서로 다른 값을 얻는다.
- 코드 위치: `src/model/Models.cpp:Hash`, `MakeWallBlock`, `DrawRockWall`, `DrawBurntTree`, `DrawBurningLog`
- 수업 내용과 닿는 부분: 실습의 `Random(low, high)`를 시드 고정으로 바꾼 것과 같다. 결과에 `low + (high − low) × Hash(n)`을 곱해 범위를 맞추는 방식도 같다.
- 받을 만한 질문과 답:
  - Q 진짜 난수인가? / A 아니다. 같은 n이면 언제나 같은 값이다. 그래서 매 프레임, 매 실행 같은 협곡이 나온다.
  - Q 왜 12.9898, 43758.5453인가? / A 셰이더에서 널리 쓰이는 값으로, 특별한 의미보다는 결과가 고르게 퍼지는 큰 무리수 비슷한 수다. 값이 고르게 흩어지기만 하면 다른 수여도 된다.
  - Q 그림과 불꽃 위치가 어떻게 맞나? / A `DrawCanyonWalls`(나무 그리기)와 `CanyonFireSpots`(불꽃 위치)가 같은 `MakeWallBlock`을 불러 같은 `Hash` 값을 쓴다.
  - Q 효과 조각(불꽃·먼지)도 `Hash`를 쓰나? / A 아니다. 효과 조각은 매번 달라야 하므로 `Particles.cpp`의 선형 합동 난수(`Random()`)를 쓴다.
- 직접 확인하는 방법: 게임을 여러 번 다시 시작해도 절벽 모양과 불타는 나무 위치가 같다. `Hash`의 43758.5453을 바꾸면 협곡 모양 전체가 달라진다.

### 반투명 텍스처 사각형(흐르는 물 평면)과 거리 정렬
- 무엇을 하는가: 강의 물 평면을 "텍스처를 입힌 반투명 사각형"으로 그린다. 매 프레임 UV를 밀어 물결 무늬가 협곡을 가로질러 흐르고, 반투명이라 그 아래 강바닥·돌·잠긴 하마가 비친다. 불길 판(반투명 육면체)과 같은 목록에 넣어 카메라에서 먼 것부터 섞는다.
- 왜 수업 방식으로 안 되는가: 수업은 반투명 육면체를 "먼 것부터" 그리는 것(실습31)과 텍스처 사각형(실습30)을 따로 보여 준다. 한 장면에 종류가 다른 반투명 물체(불길 판, 물 평면)가 섞이면 둘을 한 목록에서 함께 정렬해야 순서가 맞는다. 또 이 프로젝트는 정적 도형을 VBO 하나에 모아 두므로, 매 프레임 UV가 바뀌는 물 평면은 따로 다시 올릴 버퍼가 필요하다.
- 동작 순서: 1) `DrawRiver`가 물 평면의 네 꼭짓점(월드 좌표, 위에서 볼 때 반시계 방향)과 UV를 계산한다: `u = x / 3 + time × 0.25`, `v = z / 3`. 2) `DrawTransparentQuad`가 두 변의 외적으로 법선을 구하고 정점 6개(삼각형 2개)를 목록 항목에 복사한다. 중심까지 거리도 저장한다. 3) 불투명 물체를 다 그린 뒤 `DrawTransparentObjects`가 목록(불길 판 + 물 평면)을 거리 내림차순으로 `std::sort`한다. 4) 블렌딩 `GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA`를 켜고 `glDepthMask(GL_FALSE)`. 5) 물 평면 항목이면 `DrawQuadItem`이 동적 VAO/VBO를 묶고 `glBufferData(…, GL_DYNAMIC_DRAW)`로 정점 6개를 올린 뒤, `useTexture = true`, `glBindTexture(waterTexture)`로 그린다. 얇은 평면이라 이때만 뒷면 제거를 끈다. 6) 다 그리면 깊이 쓰기·블렌딩을 되돌린다.
- 식: 화면 색 = `물색 × α + 뒤에 이미 그려진 색 × (1 − α)`, α = `texel.a × alpha`(물 텍스처는 불투명이라 α = 0.62).
- 코드 위치: `src/model/Models.cpp:DrawRiver`, `src/render/Renderer.cpp:DrawTransparentQuad`, `DrawQuadItem`, `DrawTransparentObjects`, `InitBuffer`(동적 VAO/VBO)
- 수업 내용과 닿는 부분: 텍스처 좌표와 `GL_REPEAT`(텍스처 13·14쪽, 실습30), 알파 블렌딩과 그리기 순서(텍스처 29~30쪽, 실습31), 매 프레임 `glBufferData(GL_DYNAMIC_DRAW)`로 정점 올리기(실습26 `DrawVertices`).
- 받을 만한 질문과 답:
  - Q 물을 불투명 물체보다 나중에 그리는 이유는? / A 블렌딩은 "이미 그려진 색"과 섞는다. 강바닥과 하마가 먼저 그려져 있어야 물 너머로 비친다. 물을 먼저 그리면 섞을 대상이 하늘색뿐이다.
  - Q 물을 그릴 때 깊이 쓰기를 끄는 이유는? / A 물이 깊이 버퍼에 기록되면 그 뒤에 그리는 다른 반투명 물체(물 너머의 불길 판)가 깊이 검사에서 버려진다. 깊이 검사는 켜 둬서 물 앞의 불투명 물체(하마 등)는 여전히 물을 가린다.
  - Q UV만 바꾸는데 왜 정점을 다시 올리나? / A 셰이더는 그대로 두고(uniform을 늘리지 않고) 정점의 UV를 바꾸는 방식이 수업에서 배운 방법이다. 정점 6개라 매 프레임 올려도 부담이 없다. UV 오프셋 uniform을 쓰는 방법도 있지만 셰이더 1벌·최소 uniform 원칙 때문에 쓰지 않았다.
  - Q 왜 정적 VBO와 따로 동적 버퍼를 두나? / A 정적 VBO에는 육면체·사각형·바닥이 함께 있어 매 프레임 통째로 다시 올리면 낭비다. 바뀌는 정점만 작은 동적 버퍼에 올린다.
  - Q 중심 거리로 정렬하면 항상 맞나? / A 아니다. 큰 평면과 작은 육면체가 서로 걸치면 중심 거리 순서가 실제 앞뒤와 다를 수 있다. 이 게임에서는 물(강)과 불길이 z로 떨어져 있어 겹치지 않는다.
- 직접 확인하는 방법: `Stampede.exe --showcase 1`(앞쪽에서 본 강) — 물 아래 강바닥 돌과 하마 다리가 비치고 무늬가 옆으로 흐른다. `docs/showcase/view1.png`.

### 스스로 빛나는 반투명(불길 판)
- 무엇을 하는가: 불길의 판은 반투명이면서 조명과 무관하게 밝게 보여야 한다. 반투명 목록의 항목마다 `useLighting` 값을 따로 저장해 불길 판은 조명 없이(`lit = false`) 색 그대로 섞는다.
- 왜 수업 방식으로 안 되는가: 수업은 "조명 끄기(`useLighting = false`, 실습26)"와 "반투명(실습31)"을 따로 다룬다. 불길 판을 조명으로 그리면 빛을 등진 앞면이 어두운 갈색이 되어 불처럼 보이지 않는다.
- 동작 순서: 1) `DrawFireWall`이 판마다 `DrawTransparentCube(base, 위치, 크기, 색, alpha, false)`를 부른다. 2) 목록 항목에 `lit = false`가 저장된다. 3) `DrawTransparentObjects`가 정렬 후 항목마다 `glUniform1i(useLighting, item.lit)`, `glUniform1f(alpha, item.alpha)`를 넘기고, 뒷면 → 앞면 순으로 그린다. 4) 셰이더는 `useLighting`이 거짓이면 `result = objectColor`, 마지막에 `FragColor.a = alpha`로 섞는다.
- 식: 판 높이 = 기본 높이 × (0.8 + 0.2·sin(φ)), 알파 = (0.38 + 0.14·sin(1.3φ + 1)), φ = 시간 × (2.6 + 0.7 × 겹 번호) + 칸 번호 × 1.9 + 겹 번호 × 1.3. 꺼질 때는 둘 다 `1 − (stateTime − breakTime) / 0.6`(0 이상)을 곱한다.
- 코드 위치: `src/model/Models.cpp:DrawFireWall`, `FireStrength`, `src/render/Renderer.cpp:DrawTransparentCube`, `DrawTransparentObjects`
- 수업 내용과 닿는 부분: 실습26의 `useLighting`, 실습31의 블렌딩·깊이 쓰기 끄기·뒷면 먼저 그리기. 새 식은 없다. 이미 있는 두 스위치를 항목마다 함께 쓴다.
- 받을 만한 질문과 답:
  - Q 불길 판을 덧셈 블렌딩(`GL_ONE`)으로 하면 더 밝지 않나? / A 더 밝지만 수업은 `GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA`만 다뤘고, 덧셈은 겹칠수록 하얗게 타 버려 색이 사라진다. 같은 블렌딩을 쓰고 색을 겹마다(빨강 → 주황 → 노랑) 달리했다.
  - Q 꺼지는 동안 왜 알파와 높이를 함께 줄이나? / A 알파만 줄이면 같은 크기의 유리판이 옅어지는 것처럼 보인다. 높이도 낮추면 불길이 주저앉으며 꺼지는 것처럼 보인다.
  - Q 불길이 꺼진 뒤에도 장벽이 남아 있나? / A 반투명 판은 그리지 않고, 숯 더미·통나무(불투명)는 남는다. 숯불은 발광을 끄고 회색 재로 바뀐다. 꺼진 자리에서는 연기 조각만 나온다.
  - Q 불길 판끼리 겹친 곳의 순서는? / A 판마다 중심 거리로 정렬해 뒤 겹(빨강)부터 앞 겹(노랑) 순으로 섞는다. 같은 겹의 칸들은 옆으로 붙어 있어 거의 겹치지 않는다.
- 직접 확인하는 방법: `Stampede.exe --showcase 2` 또는 `--showcase 3` — 불길 판 너머로 바위·나무가 비치고, 뒤쪽 꺼지는 불길은 낮고 옅다. `docs/showcase/view2.png`, `view3.png`.

### 육면체 월드 크기 비례 UV 반복(`texScale`)과 텍스처 바인딩 최소화
- 무엇을 하는가: 절벽·동물 몸통·바위 장벽·통나무 상자에 반복 텍스처를 입힐 때, 상자의 가로·세로·깊이가 달라도 무늬가 늘어나지 않게 월드 크기(m)에 비례해 UV를 반복시킨다. 같은 질감의 상자를 이어 그릴 때는 중복 `glBindTexture` 호출을 생략한다.
- 왜 수업 방식으로 안 되는가: 수업(실습30)의 단위 육면체는 6면 모두 UV가 `(0,0)~(1,1)`로 고정돼 있다. 이 정점을 `scale(4, 8, 5)`처럼 길게 늘인 절벽 상자에 그대로 쓰면 텍스처가 세로로 2배 늘어나 보인다. 상자마다 정점을 새로 만들어 올리면 동적 버퍼 비용이 커지므로, 기존 VBO 단위 육면체를 그대로 쓰고 정점 셰이더에 `vec3 texScale` uniform 하나만 더해 해결했다.
- 동작 순서:
  1. `DrawTexturedCube(parent, position, size, color, texture, tileMeters)`가 `scale = abs(size) / tileMeters`를 `uniform vec3 texScale`로 넘긴다.
  2. 정점 셰이더(`shaders/vertex.glsl`)는 `texScale.x > 0`이면 면 법선 `vNormal`이 가리키는 축을 보고 그 면의 가로·세로 축 길이를 고른다: `±Y`면은 `texScale.xz`, `±X`면은 `texScale.zy`, `±Z`면은 `texScale.xy`. 최종 `TexCoord = vTexCoord * faceScale`.
  3. 프래그먼트 셰이더는 기존 식 그대로 `color = objectColor * texture(outTexture, TexCoord).rgb`를 계산한다. 텍스처 평균 밝기를 ~0.88(224/255)로 맞춰 기존 `WallTheme`의 구역별 명암과 밤 대비가 어두워지지 않는다.
  4. `Renderer.cpp`의 `UseTextureState`가 현재 묶인 텍스처 번호(`activeTexture`)를 기억해 같은 텍스처로 연속 그릴 때 `glBindTexture`를 생략한다. `DrawCanyonWalls`는 1패스로 절벽 바위를 모두 이어 그린 뒤 2패스로 단색 그을린 나무를 그려 구간당 절벽 텍스처 바인딩이 1번만 일어난다.
  5. `Config.h` 끝의 `USE_WALL_TEXTURES`·`USE_MODEL_TEXTURES`를 `false`로 바꾸면 `DrawCube` 경로로 돌아가 기존과 똑같은 단색 상자가 그려진다.
- 코드 위치: `shaders/vertex.glsl`(`texScale`), `src/render/Shader.h/.cpp`(`uniforms.texScale`), `src/render/Renderer.h/.cpp`(`DrawTexturedCube`, `UseTextureState`, `SetTexScaleState`), `src/render/Texture.h/.cpp`(`WorldTexture`, `worldTextures[]`), `src/model/Models.cpp`(`ChooseWallTexture`, `DrawCanyonWalls`, `ModelCube`), `src/core/Config.h`(`USE_WALL_TEXTURES`, `USE_MODEL_TEXTURES`)
- 수업 내용과 닿는 부분: 정점 구조의 UV(`location = 2`), 단위 육면체 `BuildCube`, `GL_REPEAT` 반복과 `stbi_load` → `glTexImage2D`는 실습30 그대로다. 셰이더는 단일 프로그램 1벌을 유지하며 uniform 1개만 추가했다.
- 받을 만한 질문과 답:
  - Q `texScale`을 `0`으로 두면 바닥·UI에 영향이 없나? / A `texScale.x > 0.0`일 때만 곱하고 그 외에는 `TexCoord = vTexCoord` 그대로 넘기므로 바닥·물·하늘·UI의 정점 UV는 전혀 변하지 않는다.
  - Q 육면체 면별 축(`xz`, `zy`, `xy`)이 맞는 근거는? / A `Renderer.cpp:BuildCube`의 정점 순서에서 `±Z`면은 `u=X, v=Y`, `±X`면은 `u=Z, v=Y`, `±Y`면은 `u=X, v=Z`다. `vNormal`은 로컬 단위 육면체 법선(축에 평행한 단위벡터)이므로 `abs(vNormal.y) > 0.5` 등으로 정확히 분기된다.
  - Q `objectColor * texel.rgb`로 곱하면 밤 스테이지에서 너무 어두워지지 않나? / A 곱하는 텍스처의 평균 휘도를 224~238/255(약 0.88~0.93)로 밝게 정규화해 두었기 때문에, 곱셈 후 전체 밝기가 거의 줄지 않고 기존 들소·통나무의 밤 대비가 유지된다.
  - Q 그리기 호출(draw call)이 늘어나나? / A 기존 `DrawCube` 자리를 `DrawTexturedCube`로 바꿀 뿐 상자 수가 같으므로 프레임당 그리기 호출 수는 변하지 않는다(스테이지 2 기준 1,559 → 1,561번, 1.017 → 1.018ms).
- 직접 확인하는 방법: `Stampede.exe --autoplay --stage 1 --shot 12 s1.bmp --exit-after 13`과 `Config.h`의 `USE_WALL_TEXTURES = false` 전환 결과를 비교한다. 전후 그림은 `docs/visual/textures/`.

### 코드로 만든 바닥·물 텍스처
- 무엇을 하는가: 바닥 3종(갈라진 흙, 재 덮인 땅, 젖은 풀밭)과 물 그림(256×256)을 외부 이미지 없이 파이썬 스크립트로 그려 `assets/textures/*.bmp`로 저장한다. 가로·세로 끝이 이어져 `GL_REPEAT`로 반복해도 이음매가 보이지 않는다.
- 왜 수업 방식으로 안 되는가: 수업은 준비된 그림 파일을 읽는 것(stb_image)까지만 다룬다. 저작권 걱정 없이 스테이지마다 분위기에 맞는 그림이 필요해서 직접 만들었다. 게임은 파일만 읽으므로 실행 중에는 수업 방식 그대로다.
- 동작 순서: 1) 셀 무늬(보로노이): 칸마다 점 하나를 두고, 픽셀에서 가장 가까운 점과 두 번째로 가까운 점까지의 거리 차를 구한다. 차가 작은 곳이 셀 경계 = 흙의 틈, 물의 밝은 물결선이 된다. 2) 값 잡음: 4·16·64칸 격자의 난수를 부드럽게 보간해 겹쳐 얼룩을 만든다. 3) 재: 회색 + 큰 검은 얼룩(숯) + 드문 주황 점(불씨). 풀밭: 초록 + 가는 결 + 진흙 웅덩이. 물: 푸른색 + 셀 경계를 밝게. 4) 격자 번호를 크기로 나눈 나머지로 되감아(끝 칸 다음이 첫 칸) 이음매 없이 반복되게 한다. 5) 24비트 BMP로 저장한다. `ground.bmp`는 예전 스크립트와 같은 난수 순서라 바이트까지 같다.
- 코드 위치: `tools/make_ground_texture.py`(`dirt`, `ash`, `grass`, `water`, `cracked`, `value_noise`), 읽기는 `src/render/Texture.cpp:InitTexture`
- 수업 내용과 닿는 부분: 결과 파일은 실습30과 같이 `stbi_load` → `glTexImage2D` → `GL_REPEAT`로 쓴다. UV가 1을 넘으면 반복된다는 것을 이음매 없는 그림으로 확인할 수 있다.
- 받을 만한 질문과 답:
  - Q 왜 PNG가 아니라 BMP인가? / A 파이썬 표준 라이브러리만으로 쓸 수 있는 가장 간단한 형식이라서다. stb_image가 BMP도 읽으므로 C++ 쪽은 같다.
  - Q 이음매가 안 보이는 원리는? / A 무늬를 만드는 모든 격자(셀 점, 잡음 격자)를 텍스처 크기에서 되감는다. 오른쪽 끝 픽셀이 참고하는 격자가 왼쪽 끝과 같아서 이어 붙이면 연속이다.
  - Q 그림을 바꾸려면? / A 같은 이름·크기의 이미지로 바꿔 넣으면 된다. 파일이 없거나 읽지 못하면 `stbi_failure_reason()`을 출력하고 체크 무늬로 대신한다.
- 직접 확인하는 방법: `python tools/make_ground_texture.py` 후 `Stampede.exe --showcase 0 1`(재 바닥), `--showcase 0 2`(풀밭). `docs/showcase/floor1.png`, `floor2.png`.

### 전시 장면(`--showcase`)
- 무엇을 하는가: 규칙 없이 동물 4종(코를 든·내린 코끼리, 땅 위·물속 하마)과 장애물 4종 + 통나무를 한 화면에 늘어놓고, 고정 카메라 다섯 자리 중 하나로 보여 준다. 화면 확인과 보고서 그림용이다.
- 왜 수업 방식으로 안 되는가: 개발 도구라 수업에 대응하는 내용이 없다. 규칙 작업(코끼리·하마·스테이지 2·3)과 화면 작업을 동시에 하기 때문에, 규칙 없이도 모델·반투명 순서를 눈으로 확인할 장면이 필요했다.
- 동작 순서: 1) `main`이 `--showcase [카메라] [바닥]`을 읽고 `InitGame` 뒤 `StartShowcase`를 부른다. 2) `BuildShowcase`가 `GameState`의 동물·장애물·통나무를 직접 채우고(장애물 z 오름차순), 불길 하나는 `consumed = true, breakTime = time − 0.3`으로 둬 절반쯤 꺼진 채 멈추게 한다. 3) `BuildStageWorld`로 균열·강 자리를 비운 바닥을 다시 올린다. 4) `DrawScene`은 `ShowcaseCamera(view)`의 눈·바라보는 점으로 `glm::lookAt`을 만들고 UI를 그리지 않는다. 5) 규칙(`StepSimulation`)은 돌지 않지만 효과 조각·물 무늬·불길 일렁임은 실행 시간으로 계속 움직인다.
- 코드 위치: `src/model/Scene.cpp:BuildShowcase`, `BuildStageWorld`, `StageWallStyle`, `DrawWorld`, `ShowcaseCamera`, `src/model/Props.cpp:AppendPropFireSpots`, `src/core/Game.cpp:StartShowcase`, `DrawScene`, `src/main.cpp:main`
- 수업 내용과 닿는 부분: 카메라는 `glm::lookAt(eye, target, up)`(좌표계2 8쪽)을 고정값으로 쓴 것이다.
- 받을 만한 질문과 답:
  - Q 게임 규칙에 영향을 주나? / A 없다. `--showcase`를 줄 때만 상태를 채우고, 모드가 Playing이 아니라 규칙이 돌지 않는다.
  - Q 카메라 번호는? / A 0 = 뒤쪽 위 전체, 1 = 앞쪽에서 거꾸로(강·물속 하마), 2 = 불길을 낮게, 3 = 코를 든 코끼리 옆, 4 = 입 벌린 하마 앞.
  - Q 꺼지는 불길이 왜 멈춰 있나? / A 꺼진 정도는 규칙 시간(`state.time`)으로 계산하는데 전시 장면에서는 규칙 시간이 흐르지 않는다. 같은 그림을 다시 찍을 수 있게 일부러 멈춰 둔다.
  - Q 바닥 번호를 바꾸면 나무와 불 위치는 어떻게 맞추는가? / A `StageWallStyle`이 전시 바닥 번호를 포함해 실제 벽 양식을 정한다. `BuildStageWorld`는 그 양식으로 구조물 배치에서 참조할 절벽 모양을 준비하고, `AppendPropFireSpots`에도 그 양식을 전달해 불이 붙은 나무의 자리를 다시 계산한다.
- 직접 확인하는 방법: `Stampede.exe --showcase 3 --shot 1 view3.bmp --exit-after 2`. 결과는 `docs/showcase/`.

### 불빛: 보조 점광원 여러 개(배열 uniform, 거리 감쇠, 고르기)
- 무엇을 하는가: 불길 장벽·불붙은 통나무·불타는 나무(구조물의 타는 덤불 포함)가 주변의 바닥·절벽·동물을 주황빛으로 비춘다. 매 프레임 추적점에서 가까운 불 4개만 광원으로 쓰고, 세기가 느리게 일렁인다.
- 왜 수업 방식으로 안 되는가: 수업은 점광원 하나(`lightPos`)만 다룬다. 거리 감쇠는 조명 6쪽에 "실습문제에서 추가"라고만 나오고, 광원 여러 개와 배열 uniform은 다루지 않는다.
- 동작 순서: 1) 후보 모으기(`ChooseFireLights`): 꺼지지 않은 불길 장벽(세기 2.6, 꺼지는 동안 0.6초에 걸쳐 0으로), 부서지지 않은 통나무(1.0), 불 위치 목록 `WorldFireSpots()`(0.8 × 불꽃 크기). 추적점에서 16m 안의 것만. 2) 가까운 순으로 4개(`std::partial_sort`). 3) 자리 맞추기: 광원 자리 4칸(`fireSlots`)에 같은 불은 같은 칸을 계속 쓰고, 새 불은 빈 칸에 넣는다. 칸마다 세기 비율 `weight`를 목록 안이면 1, 밖이면 0 쪽으로 초당 4씩(0.25초) 옮긴다. 범위 끝 4m에서는 세기를 0으로 줄인다. 4) 일렁임: `1 + 0.08·sin(2.3t + φ) + 0.06·sin(3.9t + 2.1φ)`(±14%, φ는 불 위치로 정한 위상). 5) `BeginScene`이 `glUniform3fv(firePos 위치, 개수, …)`로 배열을 한 번에 넘긴다. 6) 셰이더가 광원마다 산란 반사 × 감쇠를 더하고, 합을 0.6으로 자른다.
- 식: `fireLight = min( Σ max(N·Lᵢ, 0) · 1 / (1 + 0.22·dᵢ + 0.20·dᵢ²) · fireColorᵢ , 0.6 )`, `result = (ambient + diffuse + specular + fireLight) · color`. `N` = 법선, `Lᵢ` = 조각에서 불 i로 가는 단위 벡터, `dᵢ` = 그 거리(m), `fireColorᵢ` = (1, 0.55, 0.22) × 세기 × weight × 일렁임 × 스테이지 배율(밤 1.6).
- 코드 위치: `shaders/fragment.glsl`(`fireCount`, `firePos[4]`, `fireColor[4]`, `FIRE_LIGHT_MAX`), `src/render/Shader.cpp:make_shaderProgram`(배열 첫 원소 위치), `src/render/Renderer.cpp:BeginScene`, `src/render/Light.h:Light`, `src/model/Sky.cpp:ChooseFireLights`, `StageLight`
- 수업 내용과 닿는 부분: 각 불의 식은 실습26의 산란 반사 `max(dot(N, L), 0) * lightColor`와 같다. 광원 수만큼 더할 뿐이다. 거울 반사는 주 광원에만 쓴다.
- 받을 만한 질문과 답:
  - Q 왜 4개뿐인가? / A 프래그먼트마다 광원 수만큼 계산이 늘어난다. 화면에서 동시에 비추는 불은 몇 개뿐이라 가까운 4개면 충분하다. 재 보니 평균 프레임 시간이 1.70 → 1.86ms(스테이지 2)였다.
  - Q 배열 uniform은 어떻게 넘기나? / A `glGetUniformLocation(program, "firePos")`가 첫 원소 위치를 준다. `glUniform3fv(위치, 개수, 첫 원소 주소)`로 연속된 vec3 여러 개를 한 번에 넘긴다.
  - Q 거리 감쇠 식의 0.22, 0.20은? / A `1 / (상수 + 1차 + 2차)` 모양의 흔한 감쇠 식에서 약 20m 범위용 계수다. 3m에서 약 0.29, 6m에서 약 0.1이 되어 불 바로 옆만 밝아진다.
  - Q 가까운 순서가 바뀌면 불빛이 툭 꺼지지 않나? / A 같은 불은 같은 칸에 두고 세기를 0.25초에 걸쳐 켜고 끈다. 범위 끝 4m에서도 세기가 이미 0에 가깝다. 0.05초 간격 61장의 밝기 차이가 최대 2.7/255였다.
  - Q 불빛이 동물 색을 덮지 않나? / A 불빛 합을 0.6으로 자른다. 불빛도 물체 색에 곱해지므로 색조는 남고 밝기만 오른다.
- 직접 확인하는 방법: `--autoplay --stage 2 --shot 20 a.bmp`(밤에 통나무·불길 옆 바닥이 주황으로 밝다). 셰이더의 `fireCount` 반복을 지우면 불 주변이 어두워진다. `docs/visual/after_night_firelight.jpg`.

### 움직이는 해·달과 하늘 배경(그라데이션·해·연기 띠)
- 무엇을 하는가: 진행도에 따라 주 광원(해·달)이 하늘에서 호를 그리며 옮겨 간다(스테이지 1 낮 → 노을, 2 밤의 달, 3 새벽 해돋이, 훈련장 낮 고정). 화면 뒤에 하늘 그라데이션을 깔고, 실제 광원 방향에 해·달 원반을, 그 앞에 천천히 흐르는 연기·구름 띠를 그린다. 타이틀은 출발점에서 해(달) 쪽 하늘을 올려다본다.
- 왜 수업 방식으로 안 되는가: 광원 공전(실습26)과 배경 평면(실습31)은 수업에 있다. 하지만 하늘 색을 "보는 방향의 고도"에 맞추는 것과 하늘의 한 방향을 화면 위치로 바꾸는 것은 수업에 없다.
- 동작 순서: 1) 해 방향 = `SkyDirection(방위, 고도)` = (−sin a·cos e, sin e, cos a·cos e). 방위·고도는 `StageDef`의 시작 → 끝 값을 진행도로 보간한다. `lightPos = 추적점 + 해 방향 × 300m`. 2) 그라데이션: 화면 아래·위 가장자리를 `inverse(P·V)`로 거꾸로 따라가 시선의 고도를 구하고, 고도 −4° → v = 0, 60° → v = 1로 바꿔 사각형의 v로 준다. 텍스처는 흰색에 알파만 있어 위쪽 색으로 물들이면 지평선 색(화면 지우는 색) 위에 덮인다. 게임 화면은 지평선 아래만 보므로 v < 0 → 그리지 않는다. 3) 해·달: `P·V·(눈 + 해 방향 × 150)`을 w로 나눠 화면 위치를 구하고, 거기에 원반 사각형을 그린다. 4) 연기 띠: 카메라가 보는 방위의 고도 2~12°, 9~24° 구간을 같은 방법으로 화면 y로 바꿔 띠를 깔고, u를 시간에 따라 민다(구름 그림은 가로 `GL_REPEAT`). 5) 모두 `DrawBackgroundQuad`로 깊이 검사·쓰기를 끄고 맨 먼저 그린다(실습31). 그린 뒤 월드 행렬을 되돌린다.
- 코드 위치: `src/model/Sky.cpp:SunDirection`, `StageLight`, `DrawSky`, `ElevationAtScreenY`, `SkyToScreen`, `TitleCamera`, `src/render/Renderer.cpp:DrawBackgroundQuad`, `src/render/Light.h:SkyDirection`, `src/logic/Stage.cpp`(화면 전용 필드)
- 수업 내용과 닿는 부분: 광원 위치를 각도로 옮기기(실습26 `LightPosition`의 `RotateY`), 색·세기 바꾸기(실습27·29), 배경 평면(실습31: 깊이 끄고 먼저), 투영 행렬과 w 나눗셈(좌표계2).
- 받을 만한 질문과 답:
  - Q 게임 중에는 해가 안 보이는데? / A 카메라가 9m 위에서 32° 내려다보고 세로 시야가 45°라 화면 맨 위도 지평선보다 약 10° 아래다. 해는 실제 방향에 그리므로 타이틀처럼 하늘을 올려다볼 때만 보인다. 게임 중에는 해의 위치가 조명 방향(밝은 면·그림자 방향)으로 드러난다.
  - Q 해를 출구 쪽(앞) 하늘에 둔 이유는? / A 타이틀에서 길과 해가 한 화면에 보이고, 그림자가 카메라 쪽으로 비어져 나와 보인다. 위에서 내려다보는 화면이라 윗면이 밝으면 동물이 잘 읽힌다. 대신 카메라 쪽 앞면은 주변광만 받아, 해가 낮은 노을·새벽에는 주변광을 올렸다.
  - Q 하늘이 월드를 가리지 않는 이유는? / A 깊이 버퍼에 쓰지 않고 맨 먼저 그린다. 뒤에 그리는 월드 물체가 깊이 검사에서 항상 이긴다.
  - Q 밤에 어떻게 길이 보이나? / A 달빛(`lightColor`)은 약하고 푸르게, 주변광 세기는 0.55로 올려 하한을 둔다. 길·동물은 늘 보이고, 불 주변만 주황으로 밝다.
- 직접 확인하는 방법: `--screen title --stage 1 / 2 / 3`(해·달·새벽 해). `docs/visual/after_title.jpg`, `after_title_stage2.jpg`, `after_title_stage3.jpg`.

### 둥근 그림자(해 반대쪽으로 밀기)
- 무엇을 하는가: 동물·점프 중인 원숭이·훈련장 토끼·바위 장벽·통나무 아래에 둥근 그림자를 깐다. 떠오르면 작아지고 옅어지며, 해 반대쪽으로 조금 밀려 카메라 쪽으로 비어져 나온다.
- 왜 수업 방식으로 안 되는가: 수업에 그림자가 없다. 모양 그대로의 그림자(투영 행렬, L7)는 겹친 곳이 진해지는 문제가 있어 하지 않았다.
- 동작 순서: 1) 물체마다 GameState의 위치·반크기·`yOffset`만 읽는다(모델 모양은 보지 않는다). 2) 크기 = 반크기 × (1.4, 1.2) / (1 + 0.35·높이), 진하기 = 0.55 × max(1 − 높이/3.5, 0.3). 3) 해 반대쪽으로 `min((물체 높이 + 뜬 높이) / tan(해 고도), 1.4m) × 0.6`만큼 민다. 4) 그림자 사각형이 균열·강 자리에 걸치거나, 물에 잠겼거나 떨어지는 중(`yOffset < 0`)이면 그리지 않는다. 5) 바닥 2cm 위의 반투명 텍스처 사각형(`DrawTransparentQuad`, 검은색, 조명 없음)으로 반투명 목록에 넣는다. 미니맵에는 그리지 않는다.
- 코드 위치: `src/model/Shadows.cpp:DrawShadows`, `DrawBlob`, `OverGap`, `tools/make_sky_textures.py`(shadow.png, 알파 = (1 − r²)^0.9)
- 수업 내용과 닿는 부분: 텍스처 매핑 + 알파 블렌딩(텍스처 25~31쪽, 실습30·31), 반투명은 먼 것부터·깊이 쓰기 끔.
- 받을 만한 질문과 답:
  - Q 그림자를 몸 바로 아래에 두면? / A 처음에 그렇게 했는데 위에서 비스듬히 보는 카메라에서는 몸통이 그림자를 거의 다 가려 보이지 않았다. 해 반대쪽(카메라 쪽)으로 밀어 해결했다.
  - Q 바닥과 겹쳐 깜빡이지 않나? / A 2cm 띄웠다. 깊이 정밀도는 50m에서도 2mm 안팎이라 충분하다.
  - Q 균열 위에서는 왜 안 그리나? / A 구멍 위 허공에 그림자가 떠 보인다. 그림자 사각형의 z 범위가 틈과 겹치면 그리지 않는다.
- 직접 확인하는 방법: `--autoplay --stage 1 --shot 4 a.bmp`(동물 뒤쪽 그림자), `--shot 6.9`(도약으로 떠오르는 가젤의 작아진 그림자). `docs/visual/after_s1_start.jpg`, `after_leap1.jpg`.

### 출구의 빛기둥
- 무엇을 하는가: 출구(z = 스테이지 길이) 뒤 2.5~12m에 세로로 긴 빛기둥 네 겹을 세운다. 조명·안개 없이 그려 멀리서도 같은 밝기로 보이고, 느리게 숨 쉬듯 ±8% 밝아졌다 어두워진다.
- 왜 수업 방식으로 안 되는가: 그리기는 수업 방식(텍스처 사각형 + 블렌딩, `useLighting = false`)이다. "안개를 끄는 항목"만 넘는다(위 안개 항목).
- 동작 순서: 1) 빛기둥 그림(beam.png): 가운데가 밝고 위·옆으로 투명하다. 2) 겹마다 (z, 반폭, 높이, 알파) = (+2.5, 3.2, 13, 0.30), (+5.5, 4.0, 15, 0.24), (+9, 4.6, 17, 0.20), (+12, 5.2, 18, 0.16). 3) `DrawTransparentQuad(…, lit = false, fogged = false)`로 반투명 목록에 넣어 먼 것부터 섞는다.
- 코드 위치: `src/model/Sky.cpp:DrawExitLight`, `src/model/Scene.cpp:DrawWorld`
- 받을 만한 질문과 답:
  - Q 출발점에서도 보이나? / A 타이틀 화면에서는 멀리 보인다. 게임 카메라는 앞쪽 약 55m까지만 화면에 들어와(맨 위가 지평선보다 10° 아래), 출구 55m 앞부터 보인다. 그 대신 출구 40m 앞부터 안개색이 밝아진다.
  - Q 출구 문과 겹치지 않나? / A 문은 z = 스테이지 길이에 서고 빛은 그 뒤 2.5m부터다. 빛이 반투명이라 문 사이로 비친다.
  - Q 왜 네 겹인가? / A 한 장이면 납작한 판으로 보인다. 깊이가 다른 여러 장이 겹치면 두께가 있는 빛처럼 보인다.
- 직접 확인하는 방법: `--showcase 0`(멀리 출구의 빛), `--autoplay --stage 3 --shot 48 e.bmp`. `docs/visual/after_showcase.jpg`.

### 코드로 만든 하늘·빛 그림
- 무엇을 하는가: 하늘 그라데이션, 구름 띠, 해, 달, 둥근 그림자, 빛기둥 그림을 파이썬 스크립트로 그려 `assets/textures/sky/*.png`로 저장한다.
- 왜 수업 방식으로 안 되는가: 수업은 준비된 그림을 읽는 것까지만 다룬다. 게임은 파일을 실습30처럼 읽는다.
- 동작 순서: 1) 그라데이션은 흰색에 알파만 `smoothstep`으로 바꾼다(게임이 색을 물들인다). 2) 구름은 값 잡음 세 겹을 더하고 위·아래 가장자리를 투명하게 하며, 가로는 격자를 되감아 이음매 없이 반복된다. 3) 해·달·그림자는 중심에서의 거리 r로 알파를 정한다(원반 + 빛무리, (1 − r²)^0.9). 4) 빛기둥은 가로 cos 종 모양 × 세로로 옅어짐.
- 코드 위치: `tools/make_sky_textures.py`, 읽기는 `src/render/Texture.cpp:LoadSkyTexture`(구름만 가로 `GL_REPEAT`, 나머지 `GL_CLAMP_TO_EDGE`)
- 받을 만한 질문과 답:
  - Q 그라데이션을 왜 흰색으로 만들었나? / A 스테이지·진행도마다 하늘색이 바뀐다. 흰 그림 한 장에 `objectColor`를 곱하면 그림 여러 장이 필요 없다.
  - Q 왜 CLAMP_TO_EDGE인가? / A 그라데이션의 v가 0~1을 넘을 때 반대쪽 색이 나오면 안 되고, 해·그림자 가장자리가 반복되어 이웃에 묻어나면 안 된다.
  - Q 그림을 바꾸려면? / A 같은 이름의 RGBA PNG로 바꿔 넣으면 된다. 읽지 못하면 이유를 출력하고 흰 1×1로 대신한다.
- 직접 확인하는 방법: `python tools/make_sky_textures.py` 후 `--screen title`.

### 구조물 놓는 규칙 검사(`--proptest`)와 카메라 시선 검사
- 무엇을 하는가: 창 없이 스테이지 4개의 구조물을 만들어, 모든 상자가 놓는 규칙(plan_visual.md 3.4)을 지키는지 센다: 길 안(|x| < 3.2m)에 11m보다 낮은 상자가 없는가, 카메라 쪽(+X, x < 12m)에 7m보다 높은 상자가 없는가, 장애물 앞뒤 2m의 길가(|x| < 4m)가 비어 있는가. 이어서 카메라가 지나는 길(추적점 + (4, 8, −9))이 상자 안에 들어가지 않는지, 카메라 → 원숭이 시선을 가리는 상자가 없는지 0.5m마다 확인한다. 시선 검사는 구조물뿐 아니라 절벽의 나무와 절벽 덩어리(`Models.cpp:CanyonWallBoxes`)까지 본다. 위반 수가 종료 코드다.
- 왜 수업 방식으로 안 되는가: 수업은 화면을 그리는 방법만 다룬다. 구조물은 충돌이 없어서 길 안에 놓이면 동물이 뚫고 지나가고, 카메라 위치에 놓이면 화면이 가려지는데, 수백 개를 눈으로 다 확인할 수 없다.
- 동작 순서: 1) `BuildStage`(규칙) → `CanyonFireSpots`(절벽 모양 기억) → `BuildProps` → `AppendPropFireSpots`를 게임과 같은 순서로 부른다. 2) `recordBoxes = true`이면 `PropCube`·`PropGlowCube`·`PropPicture`가 그리지 않고, 단위 육면체 꼭짓점 8개에 모델 행렬을 곱해 월드 AABB(최소·최대)를 모은다. OpenGL을 부르지 않는다. 3) 흔들림이 다른 시각 5개 × 깃발 높이 3개로 모두 기록해 규칙과 비교한다. 4) 시선 검사는 선분(눈 → 원숭이)과 AABB의 슬랩 교차: 축마다 `t0 = (min − a) / d`, `t1 = (max − a) / d`를 구해 들어가는 t의 최댓값이 나가는 t의 최솟값보다 크지 않으면 맞닿는다. 5) 10m당 벽 불 개수를 장애물 직전 / 그 밖 / 직후로 나눠 출력해 구간의 강약을 숫자로 본다.
- 코드 위치: `src/model/Props.cpp:RunPropTest`, `RecordModel`, `SegmentHitsBox`, `CountCameraProblems`, `src/main.cpp`(`--proptest`)
- 수업 내용과 닿는 부분: AABB 겹침(실습23:344-348)과 같은 축별 비교. 선분-AABB 슬랩 교차는 마우스 피킹(3구역 "레이-AABB 슬랩 교차")과 같은 식이다.
- 받을 만한 질문과 답:
  - Q 출구 깃발은 길 위 6m에 있는데 왜 통과하나? / A 출구에 닿으면 판이 끝나 카메라가 그 아래를 지나지 않는다. 출구 깃발 종류만 길 안 규칙에서 빼고, 뺀 상자 수를 따로 출력한다. 출구 문 자체(`Models.cpp:DrawExitMarker`)는 구조물 배열 밖이라 검사 대상이 아니다.
  - Q 절벽 나무는 어떻게 검사하나? / A `CanyonWallBoxes`가 `DrawCanyonWalls`를 "기록 모드"로 불러 나무·절벽 상자의 모델 행렬만 모은다(OpenGL 없음). 처음 돌렸을 때 숲 스테이지에서 카메라 쪽 나무가 시선을 600번 가렸다. 카메라 쪽 나무의 키를 시선 높이에 맞춰 줄이고(`CameraSideTreeLimit`) 가지를 바깥으로만 뻗게 해 0이 됐다.
  - Q 시선 검사는 왜 원숭이 x를 길 끝(±3.2m)까지만 보나? / A 그보다 바깥은 동물 몸이 절벽에 닿는 자리라 길가 구조물과 몸이 겹친다(가리는 것이 아니라 스친다). 대신 카메라 쪽 턱 위에는 키 큰 구조물을 두지 않아, 3m보다 높은 턱에는 풀도 두지 않는다.
- 직접 확인하는 방법: `bin\Release\Stampede.exe --proptest` — 스테이지마다 구조물 수, 종류별 개수, 한 화면 최대 상자 수, 불 10m당 개수, 위반 수. 구조물을 길 안으로 옮기면(예: `SIGN_POLE_X`를 −3.0으로) 위반이 나온다.

### 구조물을 보이는 구간만 그리기
- 무엇을 하는가: 구조물을 추적점 뒤 12m ~ 앞 50m(작은 것) / 90m(아치·원경)에 걸친 것만 그린다. 한 화면에 그리는 구조물 상자는 스테이지 2에서 최대 약 290개다.
- 왜 수업 방식으로 안 되는가: 수업 장면은 물체가 몇 개뿐이라 다 그린다. 이 게임은 상자 하나마다 그리기 호출을 한 번 하므로(묶어 그리기 없음) 스테이지 전체(최대 900여 개)를 그리면 그만큼 느려진다.
- 동작 순서: 1) 구조물마다 z 길이(`size.z`)와 큰 것 여부(`farReach`)를 배치 때 정한다. 2) `DrawProps`가 플레이어 z를 기준으로 범위 밖이면 건너뛴다. 3) 카메라는 추적점 9m 뒤에 있고 화면 위 끝이 수평 아래 약 10°라, 앞 50m보다 먼 낮은 물체는 어차피 화면 위로 벗어난다.
- 코드 위치: `src/model/Props.cpp:DrawProps`(`NEAR_BEHIND`, `NEAR_AHEAD`, `FAR_AHEAD`)
- 수업 내용과 닿는 부분: 투영의 시야 각·근평면(좌표계2 13·14쪽)으로 무엇이 화면에 들어오는지 계산한 결과를 C++에서 미리 거른 것이다.
- 받을 만한 질문과 답:
  - Q 그리기 호출이 얼마나 늘었나? / A `--fps --autoplay --stage 2`에서 3,455 → 3,808번(세 번 잰 가운데 값, +353), 평균 프레임 1.82 → 1.85ms.
  - Q 미니맵에서도 그리나? / A 아니다. 미니맵은 위에서 내려다보므로 길 위 구조물이 길을 덮는다. `DrawWorld(…, decorations = false)`가 구조물을 빼고 그린다.
  - Q 범위를 넘어갈 때 툭 나타나지 않나? / A 앞 50m 지점은 화면 위 끝 밖이고 안개가 짙은 거리라 나타나는 순간이 보이지 않는다.
- 직접 확인하는 방법: `bin\Release\Stampede.exe --fps --autoplay --stage 2 --exit-after 25`의 `draws=`. `NEAR_AHEAD`를 키우면 숫자가 늘어나고 화면은 거의 같다.

### 구간의 강약(벽 나무의 불 남김 표)
- 무엇을 하는가: 절벽 위 불타는 나무를 장애물 직전 12m는 거의 다 태우고(남김 비율 1.0), 장애물 직후 8m(복귀 지점·푯말)는 드물게(0.12), 그 밖은 0.62(훈련장 0.35), 출구 앞 12m는 0.25로 둔다. 스테이지 3은 마지막 장애물을 지나면 불이 없다. 장애물 직전의 길가에는 타는 덤불을 더한다.
- 왜 수업 방식으로 안 되는가: 수업에 "긴장도에 따라 장식 밀도를 바꾸는" 방법은 없다. 그리기(`DrawCanyonWalls`)와 불꽃 방출(`CanyonFireSpots`)이 같은 나무를 가리켜야 하는데, 두 함수는 규칙의 장애물 위치를 모른다.
- 동작 순서: 1) `BuildProps`가 장애물 위치로 구간 표(`WallFireZone{zStart, zEnd, keep}` 배열)를 만들어 `SetWallFireZones`로 넘긴다. 앞의 구간이 먼저 맞는다(직후 → 직전 → 출구 순). 2) 나무마다 고정 난수 = `Hash(floor(z × 10) × 2 + 쪽)`. 이 값이 남김 비율보다 작으면 탄다(`WallFireKept`). 3) `DrawCanyonWalls`는 탈 수 있는 나무 중 남은 것만 숯불(발광)로, 나머지는 잿더미로 그린다. 4) `AppendPropFireSpots`가 불 위치 목록에서 꺼진 나무(|x| > 4m) 자리를 빼고 타는 덤불 자리를 더한다. 불꽃 조각과 불빛 광원은 이 목록을 쓴다.
- 코드 위치: `src/model/Props.cpp:SetupWallFire`, `AppendPropFireSpots`, `src/model/Models.cpp:SetWallFireZones`, `WallFireKept`, `MakeWallBlock`, `DrawCanyonWalls`
- 수업 내용과 닿는 부분: 고정 무늬용 `Hash()`(이 구역 위 항목)를 그대로 쓴다.
- 받을 만한 질문과 답:
  - Q 왜 `CanyonFireSpots`가 아니라 `AppendPropFireSpots`에서 거르나? / A `BuildStageWorld`가 `CanyonFireSpots`를 `BuildProps`보다 먼저 부르므로 그때는 새 스테이지의 표가 아직 없다. 그래서 `CanyonFireSpots`는 "탈 수 있는" 나무를 모두 돌려주고, 표가 생긴 뒤 거른다.
  - Q 실제로 강약이 생겼나? / A `--proptest`의 "불 10m당" 줄: 스테이지 1은 직전 3.3 / 그 밖 1.2 / 직후 0.3, 스테이지 2는 8.3 / 6.5 / 1.0, 스테이지 3은 2.8 / 1.5 / 0.0(다듬기 뒤).
  - Q 불꽃 조각 수가 늘어 느려지지 않나? / A 전체 불 개수는 예전과 비슷하게 맞췄다(스테이지 2 전체: 예전 약 97곳(나무 약 242그루 × 40%), 지금 89곳이며 그중 11곳이 타는 덤불).
- 직접 확인하는 방법: 스테이지 1에서 균열을 넘은 직후(깃발이 올라가는 자리) 절벽 위 나무가 대부분 잿더미이고, 바위 앞 12m는 거의 다 탄다. `docs/visual/props/after_flag_rising.png`.

### 카메라 쪽 절벽·나무의 높이 상한(시선 높이)
- 무엇을 하는가: 카메라 쪽(+X) 절벽의 나무 키, 아래층·위층 높이를 "카메라 눈 → 길 끝의 원숭이" 시선 아래로 자른다. 숲 스테이지에서 나무 줄기·가지가 원숭이와 탄 동물을 가로지르던 문제를 없앴다.
- 왜 수업 방식으로 안 되는가: 수업 카메라는 가리는 물체를 다루지 않는다. 엔진의 스프링 암(카메라를 당겨 오는 장치) 대신 배치로 푼다.
- 동작 순서: 1) 카메라 눈은 추적점 + (4, 8, −9)다. 길 끝(x = 3.2)을 달리는 원숭이(높이 1.3m)에서 눈으로 가는 선은 x가 1m 바깥일수록 8 / 4 = 2m 높아진다: `시선 높이 = 1.3 + 2 × (x − 3.2)`. 2) 나무는 줄기 높이의 약 1.4배까지 가지가 닿고 줄기에서 0.1m 안쪽까지 뻗으므로 `키 상한 = (시선 높이(x − 0.1) − 0.3 − 밑동 높이) / 1.4`. 0.7m보다 작으면 나무를 세우지 않는다. 3) 카메라 쪽 나무의 가지는 방위 20~160°(바깥쪽)로만 뻗는다. 4) 협곡의 카메라 쪽 아래층·위층 윗면도 같은 식으로 깎는다(아래층 최소 1.6m, 위층 최소 0.4m). 5) `--proptest`의 시선 검사가 결과를 확인한다.
- 코드 위치: `src/model/Models.cpp:CameraSideTreeLimit`, `MakeWallBlock`, `DrawBurntTree`
- 수업 내용과 닿는 부분: 직선의 기울기 계산과 `glm::lookAt`의 눈·바라보는 점(좌표계2 8쪽).
- 받을 만한 질문과 답:
  - Q 왜 건너편(-X) 나무는 그대로인가? / A 건너편은 원숭이 너머에 있어 시선과 만나지 않는다. 화면에서 길 너머로 보이는 쪽이라 큰 나무·랜드마크를 그쪽에 둔다.
  - Q 절벽 모양이 달라지면 덩어리 번호로 정해진다는 원칙은? / A 그대로다. 높이 상한도 덩어리 번호와 안쪽 면 위치만으로 계산하므로 보이는 구간만 그려도 모양이 같다.
  - Q 불 위치는? / A `CanyonFireSpots`가 같은 `MakeWallBlock`을 쓰므로 줄어든 나무의 불 자리도 함께 바뀐다.
- 직접 확인하는 방법: `--autoplay --stage 2 --shot 22 a.bmp --exit-after 23`. `docs/visual/polish/before_s2_22s.png`와 `after_s2_22s.png`를 비교.

### 해(달)를 가리지 않는 원경·랜드마크 배치
- 무엇을 하는가: 원경 실루엣의 키를 해 방향에서 낮추고, 랜드마크는 타이틀 화면에서 해 원반에 걸치는 자리를 건너뛰고 다음 후보 구간에 놓는다.
- 왜 수업 방식으로 안 되는가: 해는 하늘 배경에 그린 원반이라 깊이 검사 없이 가장 먼저 그려진다. 그 앞을 지나는 물체는 모두 해를 가리므로 배치에서 피해야 한다.
- 동작 순서: 1) 해의 방위·고도는 `StageDef`의 `sunAzimuthStart/End`, `sunElevationStart/End`(방위 0 = +Z, 90 = −X). 2) 원경: 진행도 0·0.5·1의 플레이 눈과 타이틀 눈에서 방위 차가 7° 안이면 "해보다 4° 낮은 선" 아래로 키를 자른다(`SunClearHeight`). 3) 랜드마크: 타이틀 눈에서 랜드마크 상자 꼭짓점 8개의 방위·고도 범위를 구하고, 3.5° 넓힌 범위 안에 해가 들면 그 구간을 건너뛴다(`HidesSunFromTitle`). 새벽 강기슭은 해가 길 끝 지평선(방위 5°, 고도 2°)이라 먼 구간이 모두 걸려 가까운 구간(출발점 ~ 첫 강)에 하나만 놓인다.
- 코드 위치: `src/model/Props.cpp:SunClearHeight`, `BackdropHeightUnderSun`, `HidesSunFromTitle`, `FindLandmarkSpots`
- 수업 내용과 닿는 부분: 방향 벡터 ↔ 각도 변환(`atan2`), 카메라 위치에서 본 방향.
- 받을 만한 질문과 답:
  - Q 플레이 화면은 왜 타이틀만큼 따지지 않나? / A 플레이 카메라는 화면 위 끝이 수평 아래 약 10°라 해(고도 2~42°)가 화면에 들어오지 않는다.
  - Q 타이틀 눈의 자리는? / A `Sky.cpp:TitleCamera`와 같은 식(출발점 뒤 5.5m, x = 2.5, 높이 = clamp(3 − 0.1 × 해 고도, 0.4, 3))을 그대로 쓴다. 한쪽을 바꾸면 다른 쪽도 바꿔야 한다.
- 직접 확인하는 방법: `--screen title --stage 3`. `docs/visual/polish/after_title_s3.png`에서 길 끝 위의 해가 보인다.

### 구간 행렬로 꺾이는 길 그리기
- 무엇을 하는가: 규칙은 "달린 거리 z, 좌우 x"의 곧은 길만 다루고, 화면이 구간마다 구간 행렬을 부모로 곱해 길을 T자 갈림길에서 90°씩 꺾어 그린다. 모델 코드(동물·절벽·구조물)는 곧은 길 좌표 그대로 그린다.
- 왜 수업 방식으로 안 되는가: 실습19의 부모 행렬은 물체 하나(탱크)의 부품을 잇는 데 쓴다. 여기서는 장면 전체를 구간마다 다른 부모로 그려야 하고, 그 부모가 "지금까지 지난 갈림길들의 회전을 차례로 이어 붙인 것"이라 렌더러가 지금 구간 행렬을 들고 있어야 한다. 반투명 목록·피킹·카메라·그림자·불빛도 같은 행렬을 알아야 한다.
- 동작 순서:
  1) 갈림길 k의 회전: `PivotTurn(zJ, turn) = T(0, 0, zJ) · R_y(−90° × turn) · T(0, 0, −zJ)`(실습14 `Around`). `turn`은 −1 왼쪽, +1 오른쪽. 화면 오른쪽이 −X라 오른쪽으로 꺾으면 +Z가 −X를 향하도록 −90°다.
  2) 구간 행렬: `LegMatrix(k) = LegMatrix(k − 1) · PivotTurn(zJ_k, turn_k)`, `LegMatrix(0) = I`. 오른쪽부터 적용되므로 구간 k의 점에는 갈림길 k의 회전이 먼저, 앞 갈림길들의 회전이 나중에 적용된다(실습19 몸체 → 포탑 → 포신).
  3) 렌더러: `SetWorldBase(LegMatrix(k))`로 지금 구간 행렬을 정하면 `DrawCube`·`DrawGlowCube`·`DrawFloor`가 `model = base · parent · T · S`로 그린다. 반투명 항목은 넣는 순간 `base`를 곱해 월드 행렬·월드 꼭짓점으로 기억하고, 먼 것부터의 정렬도 월드 거리로 한다. UI·하늘 배경(`DrawBackgroundQuad`)은 곱하지 않는다.
  4) 갈림길 지점 `(0, 0, zJ)`는 회전의 중심이라 두 구간 행렬로 옮겨도 같은 자리다. 바닥 가운데 네모(±4.7m)도 그 점을 중심으로 돌려 제자리이므로 앞 구간이 깔면 어느 쪽으로 꺾여도 이어진다.
  5) 아직 정해지지 않은 갈림길(`turn = 0`) 너머는 양쪽 길의 앞 15m를 `BranchMatrix(k, ±1)`로 미리 그리고 낙석 더미·안개로 막는다. 정해진 뒤에도 고르지 않은 쪽은 같은 모양으로 남는다.
- 코드 위치: `src/model/Track.cpp:PivotTurn`, `LegMatrix`, `BranchMatrix`, `PointLegMatrix`, `src/render/Renderer.cpp:SetWorldBase`, `DrawWorldCube`, `DrawTransparentCube`, `DrawTransparentQuad`, `src/model/Scene.cpp:DrawWorld`, `src/model/Junction.cpp`
- 수업 내용과 닿는 부분: 좌표계1 25~27쪽의 계층 변환과 행렬 곱 순서, 실습14 `Around`의 T(p)·R·T(−p), 실습19의 부모 행렬. 법선은 셰이더가 `transpose(inverse(model))`로 계산하므로 구간 행렬을 곱해도 그대로 맞다.
- 받을 만한 질문과 답:
  - Q 왜 규칙 좌표까지 꺾지 않았나? / A 충돌·점프·봇·자체 검증이 모두 곧은 길을 가정한다. 그리기에서만 돌리면 규칙 코드 한 줄도 고치지 않고 길이 꺾인다. 수업의 "모델 좌표는 그대로, 모델 행렬만 바꾼다"와 같은 생각이다.
  - Q 행렬 곱 순서가 바뀌면 어떻게 되나? / A `PivotTurn · LegMatrix(k−1)`로 곱하면 앞 갈림길의 회전이 먼저 적용되어 갈림길 k의 중심(규칙 좌표)이 이미 옮겨진 뒤에 돌게 되므로 꺾이는 자리가 어긋난다. `--tracktest`의 "구간 행렬" 항목이 갈림길 지점이 이어지는지 본다.
  - Q 반투명 물체는 왜 넣을 때 행렬을 곱해 두나? / A 반투명은 불투명을 다 그린 뒤 한꺼번에 그리는데, 그때의 렌더러 구간 행렬은 마지막으로 그린 구간의 것이다. 넣는 순간의 행렬을 같이 기억해야 제자리에 그려지고, 정렬 거리도 카메라와 같은 월드 좌표로 재야 먼 것부터가 맞다.
  - Q 구간이 바뀌는 순간 동물이 순간 이동하지 않나? / A 회전 중심이 길 가운데라 x ≠ 0인 동물은 경계에서 자리가 바뀐다(규칙은 이때 탄 동물의 x를 0으로 맞춘다). 그래서 탄 동물은 0.3초 동안 옛 자리·방향에서 새 자리·방향으로 옮겨 가게 그린다(아래 "탑승 동물의 꺾는 연출").
- 직접 확인하는 방법: `Stampede.exe --autoplay --stage 1 --path LRL`. 갈림길 앞의 정면 절벽·쐐기·표지판, 꺾은 뒤 화면 오른쪽 뒤로 지나온 길이 보인다. `--tracktest`의 구간 행렬 항목.

### 구간별 그리기와 길 띠 거르기
- 무엇을 하는가: 지금 구간과 앞뒤 구간의 가까운 부분만 그린다(지나온 구간은 갈림길에서 20m, 앞 구간은 추적점에서 120m까지). 그리고 한 구간을 그리는 동안 다른 구간의 길 위에 걸치는 상자는 그리지 않는다.
- 왜 수업 방식으로 안 되는가: 곧은 길에서는 물체가 서로 겹칠 일이 없었다. 꺾인 길에서는 앞 구간 끝의 절벽·구조물이 옆으로 열린 다음 구간의 길 위에 놓이고, 다음 구간 앞쪽의 바깥 물체가 앞 구간 길 위에 놓인다. 절벽·구조물 코드는 다른 작업자의 몫이라 그 안에서 고칠 수 없다.
- 동작 순서:
  1) `CollectLegViews`가 그릴 구간(행렬, z 범위)을 고른다. 아직 정해지지 않은 갈림길 너머는 양쪽 미리 보기만.
  2) 구간마다 `WorldClip`을 만든다: 자기 z 범위 + 다른 구간들의 역행렬과 z 범위(길 띠).
  3) 렌더러는 상자를 그리기 전에 상자 가운데(규칙 좌표)가 ① 자기 z 범위 안이고 ② 구간 행렬로 월드로 옮긴 뒤 다른 구간의 역행렬로 그 구간 좌표로 바꿨을 때 `|x| < 10m`이고 그 구간의 z 범위 안이 아니어야 그린다(`WorldClipAllows`).
  4) 왼쪽으로 꺾은 뒤에는 지나온 구간이 카메라 쪽(진행 방향의 왼쪽 뒤)에 놓이므로, 그 구간의 건너편(규칙 좌표 x < −4.7m) 절벽·구조물은 그리지 않는다(`WorldClip::xMin`). 그대로 두면 카메라 바로 옆에서 화면 왼쪽 아래를 덮는다. 오른쪽으로 꺾으면 지나온 구간은 건너편에 놓여 그대로 그린다.
  5) 이렇게 지워진 안쪽 모퉁이(갈림길에서 13.5m 사방)는 `Junction.cpp`가 낮은 바위로 메운다. 동물·장애물·통나무·원숭이는 거르지 않고 물체마다 그 물체의 구간 행렬 하나로 그린다(한 물체가 두 행렬로 나뉘지 않게).
- 코드 위치: `src/model/Scene.cpp:CollectLegViews`, `MakeLegClip`, `DrawWorld`, `src/render/Renderer.cpp:WorldClipAllows`, `DrawWorldCube`
- 수업 내용과 닿는 부분: 역행렬로 월드 점을 다른 좌표계로 옮기는 것은 피킹과 같은 생각이고(좌표계1 14~16쪽), 범위 밖을 그리지 않는 것은 투영의 시야 계산을 C++에서 미리 한 것이다.
- 받을 만한 질문과 답:
  - Q 왜 상자 가운데 한 점으로만 판단하나? / A 절벽 덩어리·구조물 상자는 5m 안팎이라 가운데로 소속을 정해도 충분하고, 계산이 행렬·벡터 곱 몇 번으로 끝난다. 큰 물체(동물)는 부품마다 따로 판단하면 갈라지므로 거르지 않고 물체 단위로 행렬을 정한다.
  - Q 그리기 호출이 얼마나 줄었나? / A `--fps --autoplay --stage 2 --exit-after 25`(세 번)에서 프레임당 3,724~3,732번 → 1,946~1,952번, 평균 프레임 2.59~2.69ms → 1.64~1.72ms(같은 PC, 규칙 병합본 b3bf3ab와 비교). 곧은 길에서는 다음 갈림길 너머(정면 절벽 뒤)까지 그렸는데, 이제 정해지지 않은 갈림길 너머는 양쪽 15m 미리 보기만 그린다. 스테이지 1은 1,793 → 1,193번, 3은 2,076 → 1,296번.
  - Q 다른 구간의 길 띠 폭 10m는 어디서 나왔나? / A 바닥 반폭 4.7m + 절벽 두 층(안쪽 면 4~4.6m, 깊이 4m + 1.2m 물러선 위층)이 길 가운데에서 약 10m까지 닿는다. 그 안에 다른 구간의 물체가 있으면 길이나 절벽과 겹친다.
- 직접 확인하는 방법: `--autoplay --stage 2 --path RLR`로 갈림길을 지날 때 길 위에 절벽·구조물이 서 있지 않은지 본다. `--fps`의 `draws=`.

### 카메라 방향 보간과 순간 이동(꺾는 동안의 카메라)
- 무엇을 하는가: 갈림길을 지나 구간 방향이 바뀌면 카메라의 오프셋(뒤 9m·위 8m·왼쪽 4m)과 시선 앞쪽을 새 방향으로 약 0.4초에 걸쳐 돌린다. 복귀·재시작처럼 순간 이동하면 보간 없이 바로 옮긴다.
- 왜 수업 방식으로 안 되는가: 실습20의 쿼터뷰는 오프셋이 고정이다. 구간마다 방향이 다르면 오프셋을 그 방향으로 돌려야 하고, 한 프레임에 90° 돌리면 화면이 튄다.
- 동작 순서:
  1) 목표 방향각 = 플레이어 구간 행렬의 +Z가 가리키는 방향 `atan2(M[2][0], M[2][2])`(`PlayerLegYaw`).
  2) `cameraYaw += wrap(목표 − cameraYaw) · (1 − exp(−7.5 · dt))`. `wrap`은 −π~π로 줄여 짧은 쪽으로 돈다. 0.4초면 95% 돈다(`CAMERA_TURN_RATE = 7.5`).
  3) `cameraPos = focus + R_y(cameraYaw) · (4, 8, −9) + shake`, `cameraTarget = focus + R_y(cameraYaw) · (0, 0, 3) + shake`. 추적점 `focus`는 탄 동물의 그리기 행렬로 옮긴 월드 점을 지금처럼 `1 − exp(−6 · dt)`로 따라간다. 흔들림은 맨 마지막에 더한다.
  4) 한 프레임에 플레이어 z가 3m 넘게 바뀌면(복귀·갈림길 바위에 부딪혀 20m 앞으로) `SnapCamera`가 `ResetCamera(목표, 방향각)`으로 보간을 끊는다(plan_v3.md E2).
  5) 갈림길 주변의 바위는 카메라가 지나가는 자리를 낮게 둔다: 안쪽 모퉁이 1.9~3.2m, 정면 절벽 앞턱 3.4~4.0m(카메라 눈높이 약 9.3m 아래), 높은 단은 카메라가 오지 않는 갈림길 뒤 10.5m부터.
- 코드 위치: `src/logic/Camera.cpp:FollowCamera`, `ResetCamera`, `CameraYaw`, `src/core/Game.cpp:CameraTargetWorld`, `SnapCamera`, `UpdatePlaying`, `src/model/Junction.cpp:BuildJunctionRocks`
- 수업 내용과 닿는 부분: `lookAt`의 eye·target에 값을 더하는 것(좌표계2 8·13쪽), 오프셋을 R_y로 돌리는 것은 실습20 카메라 공전과 같은 회전 행렬이다.
- 받을 만한 질문과 답:
  - Q 각도를 그냥 보간하면 안 되나? / A 방향각이 179°에서 −179°로 가면 차이가 358°라 반대쪽으로 한 바퀴 돈다. 차이를 −180~180°로 줄여(`wrap`) 짧은 쪽으로 돈다.
  - Q 프레임 속도가 달라도 같은가? / A 지수 보간이라 dt를 나눠 가도 결과가 같다. `--tracktest`가 dt 1/30과 1/120으로 0.4초 돌린 방향각이 같은지(차이 1e-3 rad 미만), 95% 돌았는지 본다.
  - Q 꺾는 동안 카메라가 절벽 속을 지나지 않나? / A `--tracktest`가 스테이지 3개 × 갈림길 3곳 × 왼쪽·오른쪽 × 좌우 위치 3가지(1/60초 간격, 약 2만 프레임)에서 카메라 눈이 바위 상자 안에 있거나 눈에서 원숭이로 가는 시선을 상자가 가리는 프레임이 없는지 센다. 모퉁이 바위를 11m로 높이면 이 검사가 실패하는 것을 확인했다.
  - Q 복귀할 때 왜 바로 옮기나? / A 보간을 그대로 두면 카메라가 죽은 자리에서 복귀 지점까지 0.5초 동안 화면을 쓸며 날아간다. 순간 이동한 대상은 카메라도 순간 이동하는 것이 덜 어지럽다.
- 직접 확인하는 방법: `--autoplay --stage 1 --path LRL --shot …`을 0.05초 간격으로 찍어 꺾는 동안 화면을 본다(`docs/visual/track/`). `--tracktest`.

### 탑승 동물의 꺾는 연출
- 무엇을 하는가: 구간이 바뀌는 순간 탄 동물이 90° 돌고 자리도 옮겨지는데(회전 중심이 길 가운데), 이것을 0.3초 동안 옛 자리·방향에서 새 자리·방향으로 옮겨 가게 그린다. 규칙 좌표는 그대로다.
- 왜 수업 방식으로 안 되는가: 규칙은 구간 경계에서 동물의 x를 0으로 맞추고 구간 행렬이 바뀌므로, 그대로 그리면 한 프레임에 동물이 90° 돌고 최대 수 m 옮겨진다.
- 동작 순서: 1) 매 프레임 동물마다 그 자리의 구간 행렬로 월드 자리·방향각을 구한다. 2) 지난 프레임과 구간이 다르고 z가 2m 넘게 바뀌지 않았으면(순간 이동이 아니면) 차이 `offset = 지난 프레임에 보인 자리 − 새 자리`, `yawDelta = 지난 방향 − 새 방향`을 기억하고 남은 시간 0.3초. 3) 남은 비율 w의 smoothstep `e = w²(3 − 2w)`로 그리는 부모 = `T(offset · e) · T(p) · R_y(yawDelta · e) · T(−p) · 구간 행렬`(p는 새 월드 자리). 원숭이·사거리 원·화살표·그림자도 이 행렬을 쓴다.
- 코드 위치: `src/model/Track.cpp:UpdateTurnBlend`, `AnimalDrawBase`, `PlayerDrawBase`
- 수업 내용과 닿는 부분: 실습14 `Around`(자기 자리를 중심으로 도는 T·R·T⁻¹), 실습17의 `glm::mix` 구간 보간.
- 받을 만한 질문과 답:
  - Q 진짜 호를 그리나? / A 자리 차이는 곧게, 방향은 각도로 줄어들어 합쳐 보면 모퉁이를 돌며 나가는 것처럼 보인다. 0.3초라 곡선과 직선의 차이는 눈에 띄지 않는다.
  - Q 피킹은 어느 자리로 하나? / A 그리는 자리와 같게, 같은 `AnimalDrawBase`의 역행렬로 레이를 옮긴다.
  - Q 복귀할 때도 미끄러지나? / A 아니다. z가 한 프레임에 2m 넘게 바뀌면 순간 이동으로 보고 연출을 끊는다.
- 직접 확인하는 방법: `--autoplay --stage 1 --path LRL`의 갈림길 통과를 0.05초 간격으로 찍은 화면.

### 꺾는 동안 동물에서 나오는 조각

- 무엇을 하는가. 코끼리의 물줄기와 달리는 동물의 뒷발 먼지가 화면에 보이는 동물의 자리와 방향에서 나온다.
- 왜 수업 방식으로 안 되는가. 실습의 눈은 하나의 좌표계에서 떨어진다. 여기서는 갈림길을 도는 동물이 잠깐 구간의 축과 다른 방향을 보며, 이미 떨어진 조각은 떨어진 자리에서 움직여야 한다.
- 동작 순서. 조각의 처음 위치와 속도를 동물의 그리기 행렬로 월드에 두고, 저장할 구간의 역행렬로 그 구간 좌표로 옮긴다. 동차 좌표(homogeneous coordinates)의 마지막 성분은 위치에 1, 속도에 0을 주어 속도에는 회전만 적용한다. 생성 이후에는 조각에 기록한 구간 행렬로만 그린다. 불티는 후보마다 임의의 생성점 z가 속한 구간을 구하고, 진로가 정해진 구간에서만 내보낸다.
- 코드 위치는 `src/model/Scene.cpp`의 `AnimalEmitterToLeg`, `UpdateWorldEffects`, `src/fx/Particles.cpp`의 `AddFromAnimal`, `EmitWater`, `EmitDust`, `EmitEmbers`, `DrawParticles`다.
- 수업 내용과 닿는 부분은 실습19의 부모 행렬과 실습29의 조각 갱신이다.
- 받을 만한 질문과 답
  - Q 왜 구간의 역행렬을 곱하는가? / A 그릴 때 저장 구간의 행렬을 곱한다. 미리 그 역행렬을 적용하면 두 구간 행렬이 상쇄돼 조각이 처음에 동물과 같은 자리와 방향을 쓴다.
  - Q 다음 프레임에 동물이 더 돌면 이미 나온 조각도 도는가? / A 조각은 생성 시 저장한 위치·속도와 구간 번호로 계속 움직인다. 다음 프레임의 동물 행렬은 그때 새로 나오는 조각에 쓰인다.
  - Q 불티는 왜 카메라 추적점의 구간 하나만 쓰지 않는가? / A 생성점은 추적점의 앞뒤에 흩어지므로 갈림길을 기준으로 다른 구간에 속할 수 있다.
- 직접 확인하려면 `--autoplay --stage 2 --path LRL`의 두 번째·세 번째 갈림길 통과를 `--shot`으로 0.05초 간격으로 찍어 뒷발 먼지를 본다. 코끼리의 물줄기는 `--autoplay --stage 2 --path LLL`로 실행해 세 번째 갈림길 직전(시작 후 약 63.3초)에 Space를 누르고 같은 간격으로 찍는다. `--showcase 3 1`에서도 코끝의 발사 방향을 볼 수 있다.

### 동적 배열(`std::vector`)의 수명과 바닥 묶음

- 무엇을 하는가. 장면에 있는 동물의 꺾기 연출, 구간별로 길이가 다른 배치, 구간마다 그릴 바닥 정점을 동적 배열(vector)에 둔다.
- 왜 수업 방식으로 안 되는가. 실습의 큐브 정점 수는 처음부터 정해져 있다. 여기서는 장애물·바퀴에 따라 바닥 조각 수가 바뀌고, 새로 배치하는 동물 번호는 현재 동물 수보다 훨씬 커질 수 있다.
- 동작 순서
  1. `UpdateTurnBlend`는 현재 동물에서 찾을 수 없는 번호의 기록을 지운다. 같은 번호가 있으면 그 기록을 이어 쓰고 새 번호는 한 칸만 추가한다. `ResetTurnBlend`는 새 장면이나 바퀴를 시작할 때 모든 원소를 비운다. `erase`와 `clear` 이후에도 벡터가 마련한 공간(capacity)은 재사용한다.
  2. `BuildStageWorld`는 지역 배열 `pieces`로 균열과 강 부분을 비운 뒤, 실제 구간과 미리 보기 구간에 속하는 조각을 `grouped`에 모아 `BuildFloor`로 넘긴다. 함수가 끝나면 두 지역 배열이 사라진다.
  3. `BuildFloor`는 정적 배열 `meshVertices`를 바닥 시작 위치까지 줄여 큐브·사각형 정점은 보존하고 이전 바닥은 지운다. 새 바닥 정점을 묶음 순으로 붙여 정점 버퍼(VBO)로 올린다. `floorGroups`에는 정점의 시작 번호와 개수만 남기고, `DrawFloor`는 그 범위를 쓴다.
  4. `TrackLegDef`는 장애물·동물·통나무를, `StageDef`는 구간을 벡터에 담는다. 이야기의 정의는 `STAGES`에 있고, 기록 모드에서는 `AdvanceRecordLap`이 현재 바퀴의 정의를 새 정의로 덮어쓴다.
- 코드 위치는 `src/model/Track.cpp`의 `UpdateTurnBlend`, `FindTurnBlend`, `ResetTurnBlend`, `src/model/Scene.cpp`의 `BuildStageWorld`, `src/render/Renderer.cpp`의 `InitBuffer`, `BuildFloor`, `UploadVertices`, `DrawFloor`, `src/logic/Stage.h`의 `TrackLegDef`, `StageDef`, `src/logic/Stage.cpp`의 `AdvanceRecordLap`이다.
- 수업 내용과 닿는 부분은 실습의 동물 구조체 배열과 정점을 버퍼로 올려 범위를 그리는 방식이다.
- 받을 만한 질문과 답
  - Q 번호가 1000인 동물이 들어오면 1001칸이 필요한가? / A 번호는 기록을 찾는 값이다. 현재 동물 한 마리당 최대 한 칸만 쓴다.
  - Q 벡터가 커지면 예전 주소는 어떻게 되는가? / A 새 공간으로 옮겨질 수 있다. 꺾기 연출은 각 동물을 처리할 때만 기록의 주소를 쓰고, 바닥은 정점 주소 대신 시작 번호와 개수를 보관한다.
  - Q 바퀴가 바뀔 때 이전 바닥이 왜 남지 않는가? / A `resize`로 이전 바닥 구간을 지우고 새 범위를 계산해 VBO를 갱신한다. 기본 상자·사각형의 정점은 바닥 앞에 있어 남는다.
- 직접 확인하려면 `--autoplay --record 7 --exit-after 100`에서 새 바퀴의 바닥과 동물 배치를 본다. 디버거에서 `turnBlends.size()`와 `state.animals.size()`를 보면 동물 번호가 커져도 보관 원소 수는 현재 동물 수 이하다.

### 람다와 캡처(lambda capture)

- 무엇을 하는가. 한 함수 안에서 여러 번 쓰는 작은 계산이나 검사 조건을 그 자리에서 정의한다. 대괄호로 바깥 지역 변수에 접근하는 방식을 정한다.
- 왜 수업 방식으로 안 되는가. 실습의 전역 함수만으로도 동작은 만들 수 있다. 현재 함수에만 필요한 조건을 전역 함수로 빼면, 지역 값과 결과 배열을 매번 인수로 넘겨야 한다.
- 동작 순서. `[zJ]`나 `[hh, row]`는 람다를 만들 때 값을 복사한다. `[&state]`, `[&board]`, `[&zones, &count]`는 호출 때 원래 변수를 본다. `[&]`는 본문에서 사용하는 바깥 지역 변수를 참조로 잡는 기본 설정이다. `[]`는 바깥 지역 변수 캡처가 없으며 인수나 전역 함수·상수를 사용할 수 있다.
- 코드 위치와 쓰인 곳
  - 값 캡처는 `src/model/Scene.cpp`의 `BuildStageWorld`에서 갈림길 z를, `src/model/Shadows.cpp`의 `DrawShadows`에서 추적점 z를, `src/ui/Menu.cpp`의 `DrawResult`에서 판의 반높이와 행 높이를, `src/logic/AutoPlay.cpp`의 `TestJump`에서 지울 동물 번호를 잡는다.
  - 참조 캡처는 `src/model/Scene.cpp`의 `UpdateWorldEffects`에서 추적점·상태를, `CollectLegViews`에서 그릴 구간 배열·개수를, `src/model/Props.cpp`의 `ResolveCheckpointSignZ`와 `RunPropTest`에서 상태를, `SetupWallFire`와 `SetupWallThemes`에서 구역 배열·개수를 잡는다. `src/model/Junction.cpp`의 `BuildJunctionRocks`는 벽 색으로 상자를 만들고, `src/model/Sky.cpp`의 `ChooseFireLights`는 상태·추적점으로 불 후보를 고른다. `src/model/Track.cpp`의 `UpdateTurnBlend`와 `src/model/TrackTest.cpp`의 `SweepJunction`은 현재 상태를, `DrawResult`는 판 행렬을, `src/core/Save.cpp`의 `RunSaveTest`는 실패 카운터를 잡는다.
  - 캡처 없이 쓰는 예는 `src/model/Models.cpp`의 `DrawExitMarker`(그림 사각형, 표기는 `[&]`지만 바깥 지역 변수를 쓰지 않음), `ResolveCheckpointSignZ`의 판 위치 제한, `SetupWallThemes`의 벽 주제 생성, `AppendPropFireSpots`의 불 거르기, `src/logic/AutoPlay.cpp`의 `TestClear` 등 `Run`에 넘기는 종료 조건, 아래 정렬의 비교 함수다.
- 수업 내용과 닿는 부분은 인수와 반환값을 받는 함수의 구조다.
- 받을 만한 질문과 답
  - Q 갈림길 z를 값으로 잡으면 무엇이 좋은가? / A 그 반복에서 검사할 경계값이 람다 안에 복사된다. 조건에 필요한 데이터도 한 값뿐이다.
  - Q 실패 카운터는 왜 참조로 잡는가? / A 여러 검사 호출이 `RunSaveTest`가 가진 카운터를 직접 증가시켜야 한다.
  - Q 지역 변수를 참조한 람다를 함수 밖에 저장해도 되나? / A 참조가 가리키는 지역 변수가 사라지면 쓸 수 없다. 여기서는 바깥 함수 안에서 필요한 호출을 바로 마친다.
- 직접 확인하려면 `RunSaveTest`의 `check`가 출력과 실패 수를 갱신하는 부분과 `DrawResult`의 두 람다를 비교한다.

### 조건에 맞는 원소 삭제(`std::remove_if`와 `erase`)

- 무엇을 하는가. 벡터에서 조건을 만족하는 원소를 여러 개 지운다.
- 왜 수업 방식으로 안 되는가. 고정 배열에서는 지울 자리를 손으로 당기고 유효 개수를 따로 세어야 한다. 이곳에서는 벡터의 실제 개수도 바꿔 다음 반복에 삭제 결과를 반영한다.
- 동작 순서. `std::remove_if`가 전체를 한 번 확인해 남길 원소를 앞쪽으로 모으고 그 새 끝을 돌려준다. `erase`가 그 위치부터 원래 끝까지 지워 크기를 줄인다.
- 코드 위치는 `src/model/Scene.cpp`의 `BuildStageWorld`(모퉁이 불 제외), `src/model/Props.cpp`의 `AppendPropFireSpots`(절벽 불 재계산), `src/model/Track.cpp`의 `UpdateTurnBlend`(사라진 동물의 기록 제거), `src/logic/AutoPlay.cpp`의 `TestJump`(착지 전에 대상 제거)다.
- 수업 내용과 닿는 부분은 배열에서 조건을 검사하는 반복문이다.
- 받을 만한 질문과 답
  - Q `remove_if`만 부르면 크기는 어떻게 되는가? / A 크기는 그대로다. 남은 원소들이 앞쪽에 모인 지점을 받아 `erase`로 끊어야 한다.
  - Q 조건 함수가 참이면 무슨 뜻인가? / A 그 원소를 삭제 대상으로 고른다.
  - Q 지울 원소가 없으면 어떻게 되는가? / A 새 끝이 원래 끝과 같으므로 `erase`의 범위가 비어 원소 수는 그대로다.
- 직접 확인하려면 `--selftest`의 착지 대상 소멸 검사와 `--proptest`의 갈림길 구조물·불 검사를 본다.

### 정렬과 비교 함수(`std::sort`, `std::partial_sort`)

- 무엇을 하는가. 투명한 물체의 그리기 순서를 정하고, 가까운 불빛을 고르며, 성능 측정의 95번째 백분위를 구한다.
- 왜 수업 방식으로 안 되는가. 실습의 알파 혼합은 섞는 식을 다룬다. 여러 반투명 물체는 카메라에 따라 순서를 다시 정해야 하고, 불 후보와 프레임 시간도 다른 순서로 다뤄야 한다.
- 동작 순서. 비교 함수 `compare(a, b)`가 참이면 a를 b보다 앞에 둔다. `DrawTransparentObjects`는 거리의 큰 값부터 전부 정렬해 먼 물체부터 그린다. `ChooseFireLights`는 거리의 작은 값부터 필요한 `keep`개만 앞에 정렬한다. `main`은 처음 1초를 빼고 모은 프레임 시간을 오름차순으로 정렬해 `min(count - 1, size_t(count * 0.95))`의 원소를 p95로 출력한다. `FindLandmarkSpots`는 후보 z를 기본 오름차순으로 정렬한다.
- 코드 위치는 `src/render/Renderer.cpp`의 `DrawTransparentObjects`, `src/model/Sky.cpp`의 `ChooseFireLights`, `src/main.cpp`의 `main`, `src/model/Props.cpp`의 `FindLandmarkSpots`다.
- 수업 내용과 닿는 부분은 실습31의 알파 혼합과 좌표로 구하는 거리다.
- 받을 만한 질문과 답
  - Q 비교에 왜 `>=`를 쓰면 안 되는가? / A 같은 두 값을 서로 앞에 둬야 한다고 판정하면 순서 조건이 모순된다. 거리 비교는 크거나 작을 때만 참이다.
  - Q 불빛 후보를 왜 부분 정렬하는가? / A 뒤쪽 후보는 셰이더에 전달할 자리를 고르는 데 쓰지 않는다. 앞의 가까운 후보들만 정렬되면 충분하다.
  - Q p95와 평균은 어떻게 다른가? / A 평균은 모든 프레임을 더해 개수로 나누고, p95는 정렬한 뒤 95% 부근의 느린 프레임 하나를 읽는다.
- 직접 확인하려면 `--fps --autoplay --stage 2 --exit-after 25`의 `avg`·`p95`·`max`를 보고, `--showcase 2 1`에서 반투명 물과 불길 장면을 본다.

### 절벽 덩어리 종류를 번호와 고정 무늬로 정하는 방식
- 무엇을 하는가: 5m 길이의 절벽 덩어리마다 기본·계단·기둥·움푹·무너짐·굴·폭포·좁은 목 8가지 중 하나의 종류를 정한다. 스테이지를 구역으로 나눠 구역마다 종류 비율·벽 높이·색 밝기가 달라지게 하고, 장애물 직전은 좁은 목, 직후 복귀 지점은 무너짐으로 강약을 둔다.
- 왜 수업 방식으로 안 되는가: 수업 실습은 난수(`Random`)를 실행할 때마다 새로 뽑거나 모든 물체를 고정 배열에 미리 넣어 둔다. 절벽은 매 프레임 보이는 구간(`visibleStart ~ visibleEnd`)만 골라 그리면서도, 어느 구간을 건너뛰어 그려도, 그리고 그리기·불 위치 계산(`CanyonFireSpots`)·구조물 배치(`CanyonWallBlockShape`)·검증(`CanyonWallBoxes`) 중 누가 불러도 늘 똑같은 모양이 나와야 한다.
- 동작 순서:
  1) 구역 주제(`SetWallThemes`)와 장애물·갈림길 강약(`SetWallReliefZones`) 표를 스테이지 시작 시 `Props.cpp:SetupWallThemes`가 `state.legs[]`의 실제 구간 경계로 채운다(표가 비어 있으면 스테이지 길이를 4등분한 기본 주제를 쓰고, 훈련장은 단일 구역으로 둔다).
  2) `MakeWallBlock(index, sideIndex, ...)`은 덩어리 번호 `index`와 좌우 `sideIndex`(0 = 건너편 −X, 1 = 카메라 쪽 +X)만으로 `centerZ = zStart + (index + 0.5) × 5`를 구한다.
  3) `RawBlockKind`가 먼저 `WallReliefZone` 표를 확인해 갈림길 직전·직후 10m는 양쪽 모두 6m 이하(`maxHeight = 6.0`, 숲 나무 0그루)의 무너짐(`Collapsed`)으로, 장애물 ±2m·표지판 자리면 큰 모양 회피(`avoidFeature = true`)를 켜고, 장애물 직전이면 `Narrow`, 직후 복귀 지점이면 `Collapsed`를 고른다.
  4) 강제 종류가 없으면 `WallThemeAt(centerZ)`의 가중치 배열 `weights[0..7]`에서 제약에 걸리는 종류(카메라 쪽이나 회피 구역의 기둥·굴·폭포, 숲의 기둥·폭포)의 가중치를 0으로 만든 뒤, `pick = Hash(index × 2 + sideIndex + 1050) × total`로 누적 가중치에서 하나를 뽑는다(`Hash(n) = fract(sin(n × 12.9898) × 43758.5453)`).
  5) `PickBlockKind`는 건너편에서 기둥·굴·폭포가 바로 앞 번호(`index - 1`)의 `RawBlockKind`와 같으면 계단·기본으로 엇갈리게 바꿔 같은 큰 모양의 연속 반복을 막는다.
  6) 높이·안쪽 면·나무 배치·세부 상자(`DrawBasicBlock` ~ `DrawNarrowBlock`)도 모두 `seed = index × 2 + sideIndex`의 `Hash`만으로 결정한다. 카메라 쪽(+X)은 모든 상자의 윗면을 시선 높이 `1.3 + 2 × (minX - 3.2) - 0.25`(최대 6.8m) 아래로 자른다.
  7) `WallGapAt(side, block.z)`에 걸리는 빈 자리(갈림길에서 옆으로 열리는 곳)는 종류와 무관하게 덩어리와 나무를 모두 건너뛴다.
- 코드 위치: `src/model/Models.h`(`WallBlockKind`, `WallTheme`, `WallReliefZone`, `SetWallThemes`, `SetWallReliefZones`, `SetWallTime`, `CanyonWallBlockKind`, `CanyonWallKindCounts`), `src/model/Models.cpp:WallThemeAt`, `RawBlockKind`, `PickBlockKind`, `MakeWallBlock`, `DrawCanyonWalls`, `src/model/Props.cpp:SetupWallThemes`, `RunPropTest`
- 수업 내용과 닿는 부분: 선택된 종류를 그리는 과정은 실습19의 부모 행렬 `T · R · S`와 `DrawCube(parent, position, size, color)` 그대로다. 폭포는 실습31의 반투명 블렌딩(`DrawTransparentCube`)과 실습15의 `sin` 진동을 쓰고, `Hash()`는 실습의 `Random()`을 번호 기반 고정 값으로 바꾼 것이다.
- 받을 만한 질문과 답:
  - Q 왜 덩어리를 배열에 미리 저장하지 않고 매번 `index`로 계산하나? / A `DrawCanyonWalls`가 보이는 구간(`visibleStart ~ visibleEnd`)만 골라 그리는데, `index`만으로 모양이 결정되면 앞쪽 덩어리를 건너뛰어도 뒤쪽 모양이 절대 흔들리지 않는다. 메모리도 쓰지 않고 스테이지 길이가 240~280m나 기록 모드로 늘어나도 배열 크기 상한에 걸리지 않는다.
  - Q 앞 덩어리(`index - 1`)를 비교하면 재귀로 느려지지 않나? / A `PickBlockKind`는 자기 자신(`PickBlockKind`)이 아니라 1차 추첨 함수 `RawBlockKind(index - 1)`만 한 번 본다. 항상 최대 2번 호출로 끝나므로 계산량이 일정하다.
  - Q 밤 스테이지(잿빛 숲)에서 굴 입구와 갈라진 틈이 검은 얼룩처럼 보이지 않나? / A 굴 안쪽 벽과 갈라진 틈의 색에 최소 밝기 하한(`glm::max(color * 0.34, (0.065, 0.062, 0.082))` 등)을 두고, 굴 입구 앞에 따뜻한 갈색 나무 기둥·가로대 받침목을 세워 밤 조명 아래서도 구조가 읽히게 했다.
  - Q 폭포의 반투명 판이나 기둥이 길을 침범하거나 카메라를 가리지 않나? / A 기둥·굴·폭포는 건너편(−X)에만 놓고 모든 상자를 `|x| ≥ halfWidth(4.0m)` 바깥에 둔다. 반투명 판도 `RockTransparentCube`를 거쳐 `CanyonWallBoxes`에 기록되므로 `--proptest`가 모든 상자의 길 안 침범·카메라 겹침·시선 가림을 자동으로 검사한다.
- 직접 확인하는 방법: `bin\Release\Stampede.exe --proptest`에서 스테이지별 "절벽 종류:" 개수와 위반 0건을 확인한다. 화면 비교는 `docs/visual/cliffs/before_*`와 `after_*`(스테이지 1~3 구역 4곳, 타이틀, `--showcase`).

### 갈림길 주변 구조물·표지판 정리와 벽 양식 맞춤
- 무엇을 하는가: 1) 갈림길 앞뒤 `JUNCTION_CORNER`(13.5m) 안에 길가·절벽 턱 구조물과 구조물 불을 배치 단계에서 비운다. 2) 갈림길 표지판(`FORK_SIGN_DISTANCE` = 20m 앞) 앞뒤 6m 안에 겹치는 체크포인트 표지판은 달려온 쪽으로 옮기거나 세우지 않는다. 3) 숲·강기슭의 갈림길 바위 색과 윗면 띠를 스테이지 벽 양식에 맞추고 숲 정면 높은 단 위에 기존 불탄 나무(`DrawBurntTree`) 8그루를 세운다. 4) 오른쪽으로 꺾은 직후 화면 왼쪽 1/4을 덮던 정면 앞턱 평판을 3단 × 3구간 계단과 윗면 돌덩이로 나눈다.
- 왜 수업 방식으로 안 되는가: 수업 실습은 직선 단일 장면에 정적 배치를 한다. 꺾이는 갈림길에서는 앞 구간과 다음 구간의 구조물·표지판·정면 절벽이 서로 겹치거나 시야를 차지하므로, 배치 규칙과 구간별 모양 분할·자동 검증(`--proptest`)으로 미리 풀어야 한다.
- 동작 순서:
  1) `Props.cpp`: `NearForkRange(state, zMin, zMax, JUNCTION_CORNER)`로 길가(`EdgeStone`, 덤불·그루터기·갈대 등), 절벽 턱, 선반·수레·랜드마크·다리 잔해, 구조물 불이 갈림길 앞뒤 13.5m에 걸치지 않게 배치를 건너뛴다(`Plateau`·`Backdrop`·`ExitFlags` 제외).
  2) `ResolveCheckpointSignZ`: `ForkSignZ`로 갈림길 표지판 자리를 구하고, 체크포인트 표지판·깃대 전체 범위가 갈림길 표지판 앞뒤 6m 또는 갈림길 13.5m 안에 걸치면 직전 장애물 뒤 여유까지 앞으로 옮겨 본다. 자리가 없으면 세우지 않는다(갈림길 표지판 두 장이 다음 구간 양쪽을 안내한다).
  3) `Junction.cpp`: `floorTexture`로 벽 양식을 가른다(1 = 숲, 2 = 강기슭, 0 = 협곡). 숲은 사암 윗띠 대신 어두운 잿빛 재 윗면(`JunctionCapColor`)을 쓰고 높은 단(4.1~4.8m) 위에 `Models.cpp:DrawBurntTree`로 불탄 나무 8그루를 세운다. 강기슭은 젖은 흙·이끼 톤 윗면으로 맞춘다. 쐐기 바위의 자리·크기·숯불 띠와 안쪽 모퉁이 높이(1.9~3.2m)는 `--tracktest` 카메라 검사 기준 그대로 둔다.
  4) 정면 앞턱(`zJ + 4.5 ~ 10.5`)의 좌우 날개와 가운데를 z 3단 × x 3구간 계단(기존 3.4~4.0m 이하)과 `RockCapChunk` 작은 돌덩이로 나누고, `Models.cpp:DrawCollapsedBlock`의 갈림길 직후 카메라 쪽 낮은 벽 윗면에도 시선 높이 아래 작은 돌 2개를 얹는다.
  5) `RunPropTest`(`--proptest`): `갈림길 구조물` 항목으로 갈림길 13.5m 내 구조물·구조물 불, 그리고 갈림길 표지판 ±6m 내 체크포인트 표지판 겹침을 검사한다.
- 코드 위치: `src/model/Props.cpp:NearForkRange`, `ForkSignZ`, `NearForkSignRange`, `ResolveCheckpointSignZ`, `PlaceWallProps`, `PlaceCheckpointSigns`, `AppendPropFireSpots`, `RunPropTest`, `src/model/Junction.cpp:JunctionRockColor`, `JunctionCapColor`, `RockCapChunk`, `BuildJunctionRocks`, `src/model/Models.h/.cpp:DrawBurntTree`, `DrawCollapsedBlock`
- 수업 내용과 닿는 부분: 정면 계단·돌덩이와 불탄 나무는 모두 실습19·23의 부모 행렬(`T · R · S`, 오른쪽부터 적용)과 `DrawCube`/`DrawGlowCube` 조합을 그대로 쓴다. 새 셰이더·새 텍스처·새 모델 없이 기존 `DrawBurntTree`를 재사용했다.
- 받을 만한 질문과 답:
  - Q 렌더러(`WorldClip`)가 갈림길 근처 상자를 이미 지우는데 배치 단계에서 또 피하는 이유는? / A 렌더러가 매 프레임 그리기 직전에 버리는 대신 배치 자체를 비우면 불필요한 상자·구조물 불을 만들지 않고, 모퉁이 경계에 애매하게 걸린 장식이 반쯤 잘려 보이는 문제도 없어진다.
  - Q 갈림길 앞 체크포인트 표지판을 옮기지 않고 세우지 않는 경우가 많은 이유는? / A 본 스테이지 1~3의 각 구간 마지막 장애물 뒤 체크포인트가 갈림길 표지판(갈림길 20m 앞)과 0.4~1.8m 차이로 붙어 있고, 6m 앞으로 옮기면 직전 장애물 앞쪽으로 넘어간다. 또 오른쪽 길 장애물이 왼쪽과 달라 체크포인트 표지판이 오히려 갈림길 표지판과 모순되므로 세우지 않는 쪽이 명확하다.
  - Q 오른쪽으로 꺾은 직후 화면 왼쪽 1/4을 덮던 평판의 정체는 무엇이었나? / A 오른쪽으로 90° 꺾으면 앞 구간의 정면 절벽 오른쪽 날개(`x = -17 ~ -6`, `z = zJ + 4.5 ~ 10.5`, 높이 3.8m 단일 상자)가 새 구간의 카메라 쪽(+X) 벽이 된다. 이 11m × 6m 평판을 3단 × 3구간 계단과 돌덩이로 나누되 모든 높이를 기존 3.8m 이하로 두어 `--tracktest` 2만 프레임 카메라 검사를 깨뜨리지 않고 평판 느낌을 없앴다.
- 직접 확인하는 방법: `--proptest`(갈림길 구조물 0), `--tracktest`(20,412프레임 0), `--autoplay --stage 2 --path RLR --shot 21.3 …`, `--autoplay --record 7 --character rabbit --shot 19 …`. 전후 비교 화면은 `docs/visual/junction/`.

### 아기 동물 구조·탑승 보간, 마주 오는 동물 경고 띠, 묘기 피벗 변환
- 무엇을 하는가: 1) 길가에서 우는 아기 동물을 구한 순간 0.4초 동안 탄 동물(또는 점프 중인 플레이어)의 등으로 포물선 보간해 옮기고, 최대 3마리를 한 줄로 앉힌다. 2) 마주 달려오는 동물이 `active`가 된 직후 1초 동안 그 줄(x)의 바닥에 붉은 반투명 경고 띠를 플레이어 쪽으로 펼친다. 3) 묘기(`Trick::Tumble`, `Trick::Dance`)를 모델 코드 수정 없이 부모 행렬의 피벗 변환으로 원숭이·토끼 모두에 적용한다. 4) 건너편(-X) 절벽 높이 2.5m 이상 턱 위에 장식 아기를 두고 `--proptest` 상자 검사를 함께 받는다.
- 왜 수업 방식으로 안 되는가: 수업 실습은 한 좌표계 안의 정적 계층 변환만 다룬다. 구한 아기는 길가의 구간 행렬(`LegMatrix`)에서 움직이는 탑승 동물의 행렬(`AnimalDrawBase`)로 좌표계를 옮겨 타야 하고, 절벽 장식 아기는 OpenGL 컨텍스트가 없는 `--proptest`에서 모든 상자의 AABB를 검사해야 한다.
- 동작 순서:
  1) 구한 아기 보간(`Babies.cpp:DrawBabies`): 구한 아기들을 `rescueTime` 오름차순으로 정렬해 슬롯 `0..2`를 정한다. 구한 뒤 경과 시간 `t = (state.time - rescueTime) / 0.4`가 1 미만이면 길가 시작점을 `inverse(rideBase) · LegMatrix(leg) · baby.position`으로 탑승 부모 좌표계로 옮긴 뒤, `mix(startLocal, seatPos, t)`에 포물선 높이 `4 · t · (1 - t) · 1.15m`를 더해 뛰어오르게 한다.
  2) 마주 오는 동물과 경고 띠(`Scene.cpp:DrawOncomers`): 어른 동물 모델을 `LegMatrix(leg) · T(position) · R_y(180°)`로 -Z 방향으로 세우고 머리 위에 발광 붉은 `!`를 붙인다. `oncomer.activeTime`(없으면 처음 켜진 시각 기록)부터 1초 동안 `SkyImage::Beam` 텍스처의 밝은 구간(`v = 0.06 ~ 0.58`)을 입힌 반투명 사각형 2겹을 `zFront → zFront - 22m`(구간 시작점 안쪽) 바닥에 깐다.
  3) 묘기 부모 행렬(`Scene.cpp:PlayerTrickMatrix`): `DrawMonkey`/`DrawRabbitRider`는 이미 규칙 좌표 `player.position`에 모델을 그리므로, `T(pivot + lift) · R · T(-pivot)`(실습14 `Around`와 같은 피벗 회전)을 `PlayerDrawBase` 뒤에 곱해 제자리에서 덤블링(몸 중심 피벗, +0.9m 포물선, X축 360°)과 춤(앉은 자리 피벗, 앞 72% Z축 ±18°·2박자 뜀 + 끝 28% Y축 360° 돌기)을 만든다.
  4) 절벽 장식 아기 검증(`Babies.cpp:SetBabyBoxRecorder`, `Props.cpp:PlaceCliffBabies`, `DrawCliffBaby`): `recordBoxes`가 켜진 `--proptest`에서는 `DrawBaby`가 `DrawCube` 대신 상자 모델 행렬을 벡터에 담아 `RecordModel`로 넘긴다. 숲 스테이지처럼 둔덕이 2.5m보다 낮은 곳은 바위 받침(`prop.ledge`)을 세워 2.6m 턱 위에 올린다.
- 코드 위치: `src/model/Babies.h/.cpp`(`DrawBaby`, `DrawBabies`, `SetBabyBoxRecorder`), `src/model/Scene.cpp`(`DrawOncomers`, `PlayerTrickMatrix`, `DrawTitleDiorama`, `DrawWorld`), `src/model/Props.cpp`(`PlaceCliffBabies`, `DrawCliffBaby`)
- 수업 내용과 닿는 부분: 아기 동물 4종의 몸통·다리·머리·귀·코·턱은 실습19·23의 부모 행렬 체인(`T · R · S`, 오른쪽부터 적용)과 `DrawCube`/`DrawGlowCube`만 쓰고(마리당 19~22상자), 경고 띠는 실습31의 반투명 텍스처 사각형(`DrawTransparentQuad`), 묘기는 실습14 `Around`의 피벗 회전과 실습15의 `sin` 주기 함수다.
- 받을 만한 질문과 답:
  - Q 구한 아기 보간에 왜 `inverse(rideBase)`를 곱하는가? / A 아기의 원래 자리는 길 구간의 `LegMatrix` 기준이고, 도착할 등 자리는 꺾기 연출이 포함된 `AnimalDrawBase` 기준이다. 시작점을 탑승 좌표계로 한 번 옮겨 보간하면 갈림길을 꺾는 순간에 구해도 위치가 튀지 않는다.
  - Q 원숭이와 토끼의 모델 코드를 고치지 않고 어떻게 둘 다 묘기를 하는가? / A 두 캐릭터 모두 `player.position`을 기준으로 그리므로 `SetWorldBase(PlayerDrawBase · PlayerTrickMatrix)`로 바깥 행렬에 피벗 회전을 곱하면 모델 안쪽을 건드리지 않고 동일하게 적용된다.
  - Q 마주 오는 동물 경고 띠에 왜 `SkyImage::Beam` 텍스처를 썼는가? / A `DrawTransparentQuad`는 텍스처 사각형 전용이며 새 텍스처를 추가하지 않는 제약이 있다. `Beam` 텍스처는 흰색 바탕에 가운데가 밝고 양옆·끝이 부드럽게 투명해지므로 붉은 `objectColor`를 곱해 경고 띠로 재사용했다.
- 직접 확인하는 방법: `--showcase 5~12 0`(아기 4종 울음·웃음, 길가, 등 1·3마리, 마주 오는 동물·경고 띠, 덤블링·춤), `--screen title`(1280×720·800×600), `--proptest`(절벽 아기 6~7마리·위반 0), `docs/visual/babies/`.

### 카메라를 향하는 말풍선(빌보드)과 타이틀 전용 불빛
- 무엇을 하는가: 1) 길가에서 우는 아기 머리 위와 갈림길의 험한 쪽 표지판 위에 아기 얼굴이 든 말풍선(꼬리·둥근 네모·얼굴 그림 세 장)을 띄우고, 카메라가 어디서 보든 화면과 나란하게 세운다. 2) 타이틀 장면에서만 인물들 앞에 약한 불빛 하나를 켠다.
- 왜 수업 방식으로 안 되는가: 수업의 텍스처 사각형은 모델 좌표에 고정된 판이다. 플레이 카메라는 뒤 위에서 내려다보고 갈림길에서 방향도 바뀌므로, 고정된 판은 비스듬히 누워 얇게 보이거나 뒷면이 보인다. 매 프레임 카메라 방향에 맞춰 판을 다시 세워야 한다(빌보드, billboard). 타이틀 불빛은 수업의 점광원 하나로는 해(달)를 등진 인물의 얼굴을 밝힐 수 없어, 이미 있는 보조 점광원 배열(불빛)에 자리 하나를 더한다.
- 동작 순서:
  1) 보기 행렬 `view = lookAt(eye, target, up)`의 회전 부분은 카메라 축을 행으로 가진다. 그래서 `right = (view[0][0], view[1][0], view[2][0])`, `up = (view[0][1], view[1][1], view[2][1])`, `back = (view[0][2], view[1][2], view[2][2])`가 월드 좌표의 카메라 오른쪽·위·뒤 방향이다(`Babies.cpp:DrawBabyBubble`).
  2) 꼬리 끝(월드)에서 `up` 방향으로 꼬리 → 몸통 → 얼굴 순서로 가운데를 잡고, 네 꼭짓점을 `가운데 ± right·반폭 ± up·반높이`로 만든다. 꼬리 그림은 끝이 왼쪽을 가리키므로 UV를 90° 돌려 아래를 가리키게 한다.
  3) `DrawTransparentQuad`는 넣는 순간의 구간 행렬을 꼭짓점에 곱하므로, 월드 꼭짓점에 `inverse(WorldBase())`를 먼저 곱해 넣는다. 그래서 표지판을 그리던 구간 행렬을 바꾸지 않고 같은 함수를 부를 수 있다.
  4) 반투명 목록은 사각형 가운데의 카메라 거리로 먼 것부터 그린다. 세 장이 같은 자리에 겹치므로 얼굴은 `back × 0.06m` 앞으로, 꼬리는 뒤로 밀어 순서를 고정한다(꼬리 → 몸통 → 얼굴).
  5) 크기 = 1.45m × (0.7 + 0.3 × 가까움), 가까움 = clamp((22 − 앞까지 거리) / 12, 0, 1). 구하면 웃는 얼굴로 바꾸고 0.4초 동안 `fade = 1 − 경과/0.4`로 크기·알파를 줄이며 위로 띄운다.
  6) 타이틀 불빛(`Sky.cpp:ChooseFireLights`): `state.mode == GameMode::Title`이면 `TitleFillLight()`(인물 앞 1.8m, 머리 높이)를 거리 0인 후보로 넣어 늘 골라지게 한다. 셰이더의 불빛 식(산란만, 감쇠 `1 / (1 + 0.22d + 0.20d²)`, 합 0.6 상한)은 그대로다. 불꽃 조각을 내는 `WorldFireSpots`에는 넣지 않아 그 자리에 불이 생기지 않는다.
- 코드 위치: `src/model/Babies.cpp`(`DrawBabyBubble`, `BillboardQuad`, `DrawBabyBubbles`, `BabyFaceTexture`), `src/model/Junction.cpp`(`DrawForkSigns`, `ForkBaby`, `ForkBabySaved`), `src/model/Scene.cpp`(`DrawWorld`, `TitleFillLight`), `src/model/Sky.cpp`(`ChooseFireLights`)
- 수업 내용과 닿는 부분: 보기 행렬은 실습20의 `glm::lookAt`, 텍스처 사각형·블렌딩은 실습30·31, 조명 없이 그리기는 실습26의 `useLighting = false`, 불빛은 실습26 점광원 식을 여러 개로 늘린 기존 확장(위 "불빛: 보조 점광원 여러 개")이다.
- 받을 만한 질문과 답:
  - Q 왜 보기 행렬의 "행"이 카메라 축인가? / A `lookAt`의 회전 부분은 월드 축을 카메라 축으로 바꾸는 직교 행렬이고, 직교 행렬의 역은 전치다. 카메라 축을 월드로 되돌리는 행렬(역)의 열 = 원래 행렬의 행이므로, 행을 읽으면 월드 좌표의 카메라 오른쪽·위·뒤 방향이 나온다.
  - Q 말풍선이 미니맵이나 타이틀에서 이상하게 보이지 않는가? / A 플레이 카메라의 `ViewMatrix()`로 세우므로 플레이 중의 본 화면에서만 그린다(`DrawWorld`의 `decorations && state.mode == GameMode::Playing`). 미니맵·타이틀·전시 장면에서는 부르지 않는다.
  - Q 말풍선이 바위에 가려지지 않는가? / A 반투명 목록은 깊이 검사를 그대로 하므로 앞의 바위에 가려질 수 있다. 그래서 꼬리 끝을 1.7배로 키운 아기 머리 위 1.9m에 두어 플레이 카메라(눈높이 약 9.3m)에서 바위 장벽 위로 보이게 했다.
  - Q 타이틀 불빛을 왜 `WorldFireSpots`가 아니라 후보 목록에 바로 넣었는가? / A `WorldFireSpots`는 불꽃 조각을 내는 자리 목록이기도 해서, 넣으면 인물 앞에 불꽃이 피어난다. 빛만 필요하므로 광원 후보에만 넣었다.
- 직접 확인하는 방법: `--autoplay --stage 1 --path hard --shot 23.3 a.bmp`(10m 앞 말풍선), `--shot 10 b.bmp`(갈림길 표지판 위 말풍선), `--shot 25.75 c.bmp`(구한 순간 웃는 말풍선), `--screen title`(타이틀 불빛), `docs/visual/babies/v2_*.png`.

## 3. 규칙 (`src/logic/`)

### 마우스 피킹(역변환으로 레이 만들기)
- 무엇을 하는가: 마우스가 가리키는 화면 픽셀을 3차원 월드의 반직선(레이)으로 바꾼다. 이 레이에 맞는 동물이 점프 대상이 된다.
- 왜 수업 방식으로 안 되는가: 수업은 정점을 화면으로 보내는 방향(`P·V·M·v`)만 다루고, 화면의 점에서 월드의 물체를 고르는 방법은 없다. 제안서의 "마우스로 조준한 동물로 점프"에는 꼭 필요하다.
- 동작 순서:
  1) 픽셀 → NDC(실습14 식): `x = mouseX / width * 2 - 1`, `y = 1 - mouseY / height * 2`. `mouseX, mouseY`는 프레임버퍼 픽셀(좌상단 원점), `width, height`는 프레임버퍼 크기다. y는 화면 아래로 커지고 NDC는 위로 커지므로 뒤집는다.
  2) 그릴 때는 `Vclip = P·V·M·v`, `NDC = Vclip.xyz / Vclip.w`다. 레이는 월드 좌표에서 쓰므로 M을 빼고, 반대로 가려면 `(P·V)⁻¹`를 곱한다: `nearClip = inverse(P·V) · (x, y, -1, 1)`, `farClip = inverse(P·V) · (x, y, +1, 1)`. NDC z = -1은 근평면(0.1m), +1은 원평면(200m)이다.
  3) 동차 나눗셈: `nearPoint = nearClip.xyz / nearClip.w`, `farPoint = farClip.xyz / farClip.w`. 원근 투영은 w에 깊이를 넣어 두고 나눠서 먼 것을 작게 만들었으므로, 거꾸로 갈 때도 w로 나눠야 진짜 3차원 점이 된다.
  4) 레이 = 시작점 `nearPoint`, 방향 `normalize(farPoint - nearPoint)`. 화면의 한 점에 겹쳐 보이는 모든 월드 점이 이 선 위에 있다.
- 코드 위치: `src/logic/Camera.cpp:ScreenRay`, 사용처 `src/logic/Picking.cpp:PickAnimalAt`(4차 확장부터 강조와 클릭이 함께 쓴다. 레이가 빗나가면 아래 "조준 원"으로 보정한다), `src/core/Game.cpp:Update`(강조), `MouseButtonCallback`(클릭)
- 꺾이는 길(구간 행렬)에서: 화면 레이는 월드 좌표이고 동물 상자는 규칙 좌표(곧은 길)에 있다. `PickAnimal`은 동물마다 그 동물을 그리는 모델 행렬(구간 행렬 + 꺾는 연출, `AnimalDrawBase`)의 역행렬을 레이에 곱해 레이를 동물 쪽 좌표로 옮긴 뒤 지금의 레이-상자 교차를 그대로 쓴다. 시작점은 `inverse(M) · (o, 1)`(이동까지), 방향은 `inverse(M) · (d, 0)`(회전만). M은 회전·이동뿐이라 방향의 길이가 1 그대로이고 t도 월드 거리 그대로여서 여러 구간의 동물을 t로 비교해도 된다. 점프 사거리 판정은 규칙이 규칙 좌표로 하므로 그대로다.
- 수업 내용과 닿는 부분: 좌표계1 14~16쪽의 좌표 변환 파이프라인(모델 → 월드 → 뷰 → 클립 → NDC → 화면)을 끝에서 앞으로 되짚는다. NDC 식은 실습14 `MousePosition`과 같다. 행렬은 같은 `ViewMatrix()`, `ProjectionMatrix()`를 쓴다.
- 받을 만한 질문과 답:
  - Q 왜 w로 나누는가? / A 투영 행렬을 곱한 결과는 동차 좌표라서 w가 1이 아니다. 그릴 때 GPU가 xyz를 w로 나눠 NDC를 만들었으므로(원근 나눗셈), 역행렬을 곱한 결과도 w로 나눠야 월드의 점이 된다. 나누지 않으면 원평면 점이 엉뚱한 곳에 찍힌다.
  - Q 왜 점 두 개(근평면·원평면)가 필요한가? / A 화면의 2차원 점은 깊이를 모르므로 하나의 3차원 점이 아니라 선에 대응한다. 깊이 -1과 +1의 두 점을 구하면 그 선의 방향을 알 수 있다.
  - Q 창 크기가 바뀌면 무엇이 달라지는가? / A NDC 식의 `width, height`와 투영 행렬의 aspect가 함께 바뀐다. 둘 다 같은 프레임버퍼 크기에서 계산하므로 조준이 어긋나지 않는다. selftest가 창 크기 4종(1280×720, 800×600, 1920×1080, 500×900)에서 확인한다.
  - Q 길이 꺾인 구간의 동물은 어떻게 고르나? / A 레이를 그 동물의 모델 행렬의 역행렬로 옮긴다. 그릴 때 `월드 = M · 규칙 좌표`이므로 `규칙 좌표 = M⁻¹ · 월드`다. 상자를 월드로 돌리면 축 정렬이 아니게 되지만, 레이를 옮기면 상자는 축 정렬 그대로라 슬랩 교차를 그대로 쓴다. `--tracktest`가 왼쪽·오른쪽으로 꺾인 구간에서 동물 가운데를 화면에 투영한 점으로 쏜 레이가 그 동물을 고르는지, 그리고 레이를 옮기지 않으면 맞지 않는지(검사가 의미 있는지) 본다.
  - Q `glm::unProject`와 무엇이 다른가? / A 결과는 같다. `unProject`가 안에서 하는 일(뷰포트 → NDC, 역행렬, w 나눗셈)을 단계별로 풀어 쓴 것이다. selftest가 두 결과를 비교한다(시작점 1mm, 방향 1e-4 이내).
- 직접 확인하는 방법: 게임 중 동물 위에 마우스를 올리면 그 동물이 강조된다. 창 크기를 바꾼 뒤에도 같은지 본다. `Stampede.exe --selftest`의 "피킹 레이: … glm::unProject와 일치", "피킹: 창 크기 4종에서 …" 항목.

### 레이-AABB 슬랩 교차
- 무엇을 하는가: 피킹 레이가 동물의 충돌 상자(축 정렬 상자, AABB)를 지나는지, 지난다면 레이 시작점에서 얼마나 떨어진 곳(t)에서 처음 닿는지 구한다. 여러 동물이 맞으면 t가 가장 작은(화면에서 가장 앞의) 동물을 고른다.
- 왜 수업 방식으로 안 되는가: 수업의 충돌은 상자끼리 겹침(실습23 `OverlapXZ`)뿐이고, 선과 상자의 교차는 없다.
- 동작 순서:
  1) 레이 `P(t) = origin + t·direction`, 상자 `[boxMin, boxMax]`. 상자는 x·y·z 세 쌍의 평행한 평면(슬랩) 사이의 공통 부분이다.
  2) 축마다 레이가 슬랩에 들어가고 나가는 t: `t0 = (boxMin[axis] - origin[axis]) / direction[axis]`, `t1 = (boxMax[axis] - origin[axis]) / direction[axis]`. 방향이 음수면 `t0 > t1`이므로 바꾼다.
  3) 세 축 모두 안에 있어야 상자 안이므로 `tMin = 가장 늦게 들어가는 t`, `tMax = 가장 일찍 나가는 t`. `tMin > tMax`면 어떤 t에서도 세 슬랩 안에 동시에 있지 않으므로 빗나간다.
  4) 방향 성분이 0에 가까운 축(평면과 평행)은 나눗셈 대신 "시작점이 슬랩 안인가"만 본다.
  5) `tMin`은 0에서 시작하므로 레이 시작점 뒤쪽의 상자는 맞지 않는다.
- 코드 위치: `src/logic/Picking.cpp:RayIntersectsAabb`, `AnimalAabb`(발바닥 `y = 0` 기준으로 `halfSize.y`만큼 올린 상자), `PickAnimal(state, ray, limitRange)`(탑승 중인 동물은 늘 빼고, `limitRange`면 사거리 `JUMP_RANGE` 밖 동물도 뺀다)
- 수업 내용과 닿는 부분: 상자는 실습23과 같이 중심 ± 반크기로 정의한 AABB이고, 축별로 따로 비교한다는 생각도 `OverlapXZ`와 같다.
- 받을 만한 질문과 답:
  - Q 동물이 겹쳐 보이면 어느 쪽이 선택되는가? / A t(카메라에서 레이를 따라간 거리)가 가장 작은, 즉 화면에서 앞에 있는 동물이다.
  - Q 왜 회전한 상자(OBB)가 아니라 축 정렬 상자인가? / A 동물은 늘 +Z로 달리고 몸을 돌리지 않으므로 축 정렬 상자로 충분하고, 축마다 나눗셈 두 번으로 끝나 계산이 단순하다.
  - Q 사거리 밖 동물은 어떻게 막는가? / A 마우스를 올렸을 때의 강조는 교차 전에 거리가 `JUMP_RANGE`(5.5m)를 넘으면 건너뛰어 강조되지 않는다. 클릭은 사거리와 무관하게 가리킨 동물을 고르고, `StartJump`가 거리를 보고 "너무 멀다!" 알림과 함께 거절한다(체력은 그대로). 어느 동물을 눌렀는지 알려 주기 위해서다.
- 직접 확인하는 방법: 멀리 있는 동물에 마우스를 올려도 강조되지 않고, 가까이 오면 강조된다. 먼 동물을 클릭하면 "너무 멀다!"가 뜬다. selftest "피킹: 창 크기 4종에서 조준한 동물과 선택된 동물이 일치"(화면 구석을 가리키면 아무것도 고르지 않는 것도 함께 본다).

### 카메라 지수 보간 추적
- 무엇을 하는가: 카메라가 탑승 동물을 바로 붙어 따라가지 않고 부드럽게 늦게 따라간다. 점프·피해로 대상이 순간 이동해도 화면이 튀지 않는다.
- 왜 수업 방식으로 안 되는가: 실습20의 카메라는 고정된 점을 본다. `cameraPos += (target - cameraPos) * 상수`처럼 프레임마다 같은 비율을 쓰면 프레임 속도에 따라 따라가는 빠르기가 달라진다.
- 동작 순서:
  1) `blend = 1 - exp(-k · dt)`. `k`는 `CAMERA_FOLLOW_SPEED`(6.0, 1/초), `dt`는 이번 프레임 시간(초).
  2) `cameraFocus += (target - cameraFocus) · blend`. 남은 차이는 매 프레임 `exp(-k·dt)`배가 된다.
  3) `cameraPos = cameraFocus + (4, 8, -9) + shake`, `cameraTarget = cameraFocus + (0, 0, 3) + shake`, `ViewMatrix() = glm::lookAt(cameraPos, cameraTarget, cameraUp)`.
  4) 추적 대상(`Game.cpp:CameraTarget`)은 원숭이 위치인데, 높이 변화는 25%만 따라가 점프 때 화면이 출렁이지 않는다.
- 코드 위치: `src/logic/Camera.cpp:FollowCamera`, `ResetCamera`(시작·재시작 때 보간 없이 바로 옮김), `SetCameraShake`
- 꺾이는 길: 추적점은 월드 좌표(탄 동물의 그리기 행렬로 옮긴 점)이고, 오프셋은 구간 방향각으로 돌린다. 방향각 보간과 순간 이동은 2구역 "카메라 방향 보간과 순간 이동".
- 수업 내용과 닿는 부분: 결국 `lookAt`의 eye와 target에 값을 더하는 것뿐이다(좌표계2 8·13쪽). 오프셋으로 쿼터뷰를 만드는 방식은 실습20과 같다.
- 받을 만한 질문과 답:
  - Q 왜 지수(exp)를 쓰는가? / A 두 프레임 dt1, dt2로 나눠 가도 남는 차이가 `exp(-k·dt1)·exp(-k·dt2) = exp(-k·(dt1+dt2))`로, 한 번에 dt1+dt2 간 것과 같다. 그래서 30fps든 144fps든 같은 시간에 같은 만큼 따라간다.
  - Q 얼마나 늦게 따라가는가? / A 차이가 절반이 되는 시간은 `ln2 / k = 0.693 / 6 ≈ 0.12초`다. 0.5초 뒤에는 처음 차이의 약 5%만 남는다.
  - Q 화면 흔들림은 어떻게 넣었는가? / A `Game.cpp:UpdateShake`가 빠르기가 다른 사인파 세 개로 만든 작은 벡터를 `SetCameraShake`로 넘기면 `cameraPos`와 `cameraTarget`에 똑같이 더한다. 두 점이 함께 움직이므로 보는 방향은 그대로이고 화면만 평행 이동한다.
- 직접 확인하는 방법: 다른 동물로 점프하면 카메라가 미끄러지듯 따라간다. `K`(디버그 피해)를 누르면 흔들림이 보인다.

### 자체 검증(`--selftest`)과 자동 플레이 봇
- 무엇을 하는가: 창을 띄우지 않고 규칙 코드만 돌려 "스테이지가 클리어 가능한가, 피해가 한 번씩만 들어가는가" 같은 항목 57개를 검사한다(스테이지 1·2·3·훈련장 봇 클리어, 장애물 규칙표, 튜토리얼, 별·저장, 배치 규칙 포함). 자동 플레이 봇은 사람 대신 조향·점프·능력을 골라 한 판을 끝까지 진행한다.
- 왜 수업 방식으로 안 되는가: 그래픽스와 무관한 개발 도구다. 규칙·수치·배치를 바꿀 때마다 직접 플레이해서 확인하기 어렵기 때문에 넣었다.
- 동작 순서:
  1) `main.cpp`가 `--selftest`를 보면 창을 만들지 않고 `RunSelfTest()`를 부른다. 규칙(`Simulation.cpp`)이 OpenGL을 호출하지 않으므로 창 없이 돈다.
  2) 각 시험은 `BuildStage(state, 0)`으로 새 판을 만들고 `StepSimulation(state, 1/120)`을 반복하며 조건을 본다. `Check(조건, 이름)`이 `[PASS]`/`[FAIL]`을 출력하고 실패 수가 종료 코드가 된다.
  3) 봇(`AutoPlayStep`): 매 프레임 ① `DodgeDirection`으로 8m 앞 통나무를 피하도록 조향, ② 다음 장애물에 맞는 동물(`CounterAnimal`: 균열 = 가젤, 바위 = 들소, 불길 = 코끼리, 강 = 하마)을 타고 있지 않으면 사거리 안·장애물 앞쪽에서 가장 가까운 그 종류로 점프, ③ 맞는 동물이면 통과 방식별 시점(`AbilityTime`)에 능력을 쓴다: 균열은 동물 중심이 1.2m 앞, 바위는 앞쪽 끝이 2.0m 앞, 불길은 앞쪽 끝이 `SPRAY_RANGE - 2`(4m) 안, 강은 쓰지 않는다. ④ 안내 패널이 뜨면 `CloseTutorialPanel`로 닫고, 튜토리얼 조향 단계에서는 왼쪽·오른쪽으로 1.1m씩 움직인다.
  4) 서브스텝 검사는 같은 판을 dt 1/120과 1/20으로 돌려 성공 여부·남은 체력·피해 원인 순서가 같은지 본다. 피킹 레이 검사는 `ScreenRay`를 `glm::unProject`(검증 코드에서만 사용)와 비교한다.
- 코드 위치: `src/logic/AutoPlay.cpp:AutoPlayStep`, `RunSelfTest`와 `Test*` 함수들, `src/main.cpp`(옵션 처리), 화면 확인용 `--autoplay --shot <초> <파일.bmp> --exit-after <초>`는 `src/core/Game.cpp`
- 수업 내용과 닿는 부분: 없다(개발 도구). 다만 봇도 사람과 같은 공개 함수(`StartJump`, `UseAbility`, `steerInput`)만 쓰므로 규칙을 우회하지 않는다.
- 받을 만한 질문과 답:
  - Q 봇이 규칙을 몰래 바꾸거나 상태를 직접 고치지 않는가? / A 봇은 `steerInput`을 정하고 `StartJump`, `UseAbility`를 부르는 것만 한다. 사람이 키·마우스로 할 수 있는 일과 같다. 사거리 밖 점프처럼 사람이 못 하는 행동은 규칙 함수가 거절한다.
  - Q 무엇을 검사하는가? / A 봇이 무피해로 클리어, 입력이 없으면 피해가 정확히 체력만큼 1씩 들어가고 실패, 점프 성공·실패 조건, 능력 오사용(들소로 균열, 가젤로 바위) 시 피해 1회, 통나무 회피·파괴·도약, 재시작 초기화, 피킹, 서브스텝, 스테이지 정의다.
  - Q 화면은 어떻게 확인하는가? / A `--autoplay --shot 10 play10.bmp --exit-after 41`은 봇으로 진행하다 10초에 화면을 `glReadPixels`로 BMP 저장하고 41초에 끝낸다. 바꾸기 전 화면(`docs/baseline/`)과 눈으로 비교한다.
  - Q 왜 dt를 1/120로 고정하는가? / A 실행할 때마다 같은 결과가 나와야 실패를 다시 볼 수 있다. 실제 게임 dt는 프레임마다 다르지만 서브스텝이 1/120 이하로 나눠 주므로 같은 규칙으로 돈다.
- 직접 확인하는 방법: `bin\Release\Stampede.exe --selftest` → 마지막 줄 `SELFTEST OK (0 failed)`. `bin\Release\Stampede.exe --autoplay`로 봇 플레이를 본다.

### 검사에서 종료 조건을 바꾸는 함수 템플릿(template)

- 무엇을 하는가. `Run`은 봇 사용 여부와 종료 조건을 받아 같은 방식으로 규칙을 진행한다.
- 왜 수업 방식으로 안 되는가. 자체 검증은 각 항목마다 끝내는 시점이 다르다. 같은 시간 반복을 항목마다 복사하면 시간 간격이나 종료 처리도 여러 곳을 맞춰야 한다.
- 동작 순서. 컴파일러가 넘겨받은 조건 함수의 자료형을 `Predicate`로 추론한다. `Run`은 각 단계에서 `until(state)`가 참이면 성공, 플레이가 끝났으면 실패를 반환한다. 계속할 수 있으면 필요할 때 봇 입력을 넣고 규칙을 1/120초 진행한다. 시간 한도를 채우면 조건을 한 번 더 본다.
- 코드 위치는 `src/logic/AutoPlay.cpp`의 `Run`, `TestClear`, `TestNoInputFails`, `TestJump`다.
- 수업 내용과 닿는 부분은 실습23의 시간 갱신 반복과 조건문이다.
- 받을 만한 질문과 답
  - Q `Predicate`는 무슨 자료형인가? / A 조건을 호출할 수 있는 자료형이다. 여기서는 전달한 람다마다 컴파일러가 그 자료형을 알아낸다.
  - Q 멈추는 조건을 어떻게 넘기는가? / A 예를 들어 `TestClear`는 `GameState`의 모드가 결과 화면이면 참인 람다를 넘긴다.
  - Q 실제 창의 프레임 속도가 달라지면 자체 검증도 달라지는가? / A 이 함수는 창 없이 매번 같은 1/120초 델타 시간으로 규칙을 진행한다.
- 직접 확인하려면 `--selftest`에서 봇 완주, 입력 없이 실패, 착지 검사가 한 명령으로 실행되는지 본다.

### 착지 판정 규칙(움직이는 대상 추적, 실려 가는 거리)
- 무엇을 하는가: 점프하는 0.6초 동안 대상 동물도 계속 달리므로, 원숭이는 대상의 현재 위치를 따라 날아가고, 착지 순간 "정말 닿을 수 있었는가"를 따로 판정한다.
- 왜 수업 방식으로 안 되는가: 실습23의 점프는 제자리에서 수직으로 뛰고 중력으로 떨어져 상자 윗면에 앉는다. 여기서는 움직이는 다른 물체로 옮겨 타야 하는데, 처음 위치로 착지 지점을 정해 두면 동물이 이미 지나가 거의 항상 빗나간다.
- 동작 순서:
  1) 시작(`StartJump`): 대상이 있고, 타고 있는 동물이 아니고, 원숭이와 대상의 거리 ≤ `JUMP_RANGE`(5.5m)여야 시작한다. `jumpCarry = 타던 동물 속도`(돌진·도약 중이면 2배)를 저장한다.
  2) 비행(`UpdateJump`): 매 스텝 `jumpEnd = 대상의 현재 등 위치`. `s = jumpTime / JUMP_TIME`(0~1), `position = mix(jumpStart, jumpEnd, s) + (0, 4·JUMP_HEIGHT·s·(1-s), 0)`. 포물선 높이는 `s = 0.5`에서 `JUMP_HEIGHT`(2m)로 가장 높다.
  3) 착지(`s = 1`): 원숭이는 뛰어내린 동물의 속도만큼 앞으로 실려 간다고 보고 `carried = jumpStart + (0, 0, jumpCarry · JUMP_TIME)`을 잡는다. 대상이 남아 있고, 추락 중이 아니고(`IsFalling`: `yOffset < -(SWIM_DEPTH + 0.05)`이면 추락. 헤엄치는 하마의 `-SWIM_DEPTH`는 추락이 아니다), `carried`와 대상 발 위치의 수평 거리 ≤ `JUMP_RANGE · JUMP_LAND_SLACK`(5.5 × 1.15 = 6.325m)이면 성공.
  4) 실패하면 `ApplyHurt(MissedJump)`(체력 -1, 바닥으로 떨어지는 연출). 성공하면 그 동물에 타고, 그 동물은 이후 구간 대기 없이 계속 달린다(`segment = 0`).
- 코드 위치: `src/logic/Simulation.cpp:StartJump`, `UpdateJump`, 수치는 `src/core/Config.h`의 `JUMP_RANGE`, `JUMP_TIME`, `JUMP_HEIGHT`, `JUMP_LAND_SLACK`
- 수업 내용과 닿는 부분: 비행 위치는 실습17의 `glm::mix` 구간 보간과 같은 모양이고, 높이는 포물선 식이다. 대상 상자는 피킹과 같은 AABB다.
- 받을 만한 질문과 답:
  - Q 왜 "실려 가는 거리"를 따지는가? / A 달리던 동물에서 뛰면 원숭이도 그 속도로 앞으로 간다. 앞서 달리는 동물에는 닿기 쉽고, 뒤에 멈춰 있는 동물은 그동안 멀어져 닿지 못해야 자연스럽다. selftest "뒤에 멈춘 먼 동물에는 닿지 못해 착지 실패"가 이것을 본다.
  - Q 비행 중에 대상이 사라지면? / A `jumpEnd`는 마지막 값을 유지하고, 착지 순간 대상이 없으므로 실패(체력 -1)다.
  - Q 빈 곳을 클릭하면 체력이 깎이는가? / A 아니다. 레이에 맞은 동물이 없으면 `StartJump`가 불리지 않는다. 실수 클릭으로 체력을 잃지 않게 한 결정이다(`docs/PROGRESS.md` 결정 사항 2026-11-16).
  - Q 왜 1.15배 여유를 두는가? / A 시작은 5.5m 안이었는데 비행 중 둘 다 움직여 조금 벌어질 수 있다. 여유가 없으면 정상적인 점프도 경계에서 실패한다.
- 직접 확인하는 방법: 옆에서 나란히 달리는 동물로 점프하면 성공하고, 뒤에 처진 동물로 점프하면 "바닥에 떨어졌다"가 뜨고 하트가 하나 빈다. selftest의 "점프:" 항목들.

### 체크포인트 복귀
- 무엇을 하는가: 피해를 받으면 0.9초 연출 뒤, 마지막으로 지나온 장애물 뒤나 현재 구간 첫머리에서 다시 시작한다. 복귀 직후 1.5초 동안은 피해를 받지 않는다.
- 왜 수업 방식으로 안 되는가: 수업 실습에는 진행 상태를 저장했다가 되돌리는 구조가 없다. 제안서의 "안전 구간 복귀"와 "피해 1회 적용"을 위해 넣었다.
- 동작 순서:
  1) 체크포인트 = 지나온 장애물 수. 탄 동물의 뒤쪽 끝(`z - halfSize.z`)이 다음 장애물의 뒤쪽 끝 + 1m를 넘으면 1 올린다(`UpdateCheckpoint`).
  2) 피해(`ApplyHurt`): 피해 연출 중(`respawnTimer > 0`)이거나 무적(`invincibleLeft > 0`)이면 무시한다. 아니면 체력 -1, `respawnTimer = RESPAWN_DELAY`(0.9초), 원인(`HurtCause`) 기록, 점프·능력 중단. 그래서 같은 원인이 여러 스텝 이어져도 피해는 한 번이다.
  3) 연출(`UpdateHurt`): 균열이면 동물과 함께 아래로 떨어지고, 착지 실패면 바닥까지 떨어진다. 타이머가 끝났을 때 체력이 0이면 `Result`(실패)로 간다.
  4) 복귀(`SpawnHerd(state, checkpoint)`): 현재 구간의 장애물을 아직 지나지 않았다면 진입할 때 탔던 동물을 구간 첫머리에 둔다. 장애물을 지났다면 마지막 장애물에 맞는 동물(`CounterAnimal`)을 뒷면에서 `CHECKPOINT_MARGIN`(3m) 떨어진 곳에 둔다. 두 경우 모두 x = 0이다. 이미 지나온 장애물 앞에서 대기하던 동물은 다시 만들지 않는다. 가운데 바위에 맞으면 `RespawnBeforeFork`로 갈림길 20m 앞으로 복귀한다. 마지막에 `invincibleLeft = INVINCIBLE_TIME`(1.5초)가 적용된다.
- 코드 위치: `src/logic/Simulation.cpp:ApplyHurt`, `UpdateHurt`, `UpdateCheckpoint`, `src/logic/Stage.cpp:SpawnHerd`
- 수업 내용과 닿는 부분: 상태 값(`enum class HurtCause`)으로 연출을 나누는 것은 실습24의 상태 머신과 같다. 위치는 장애물 상자의 중심 ± 반크기로 계산한다.
- 받을 만한 질문과 답:
  - Q 왜 지나온 장애물 종류로 탈 동물을 정하는가? / A 균열을 지났다면 가젤을, 바위를 지났다면 들소를, 불길을 지났다면 코끼리를, 강을 지났다면 하마를 타고 있었을 것이므로 그 상태로 되돌린다. 다음 장애물에 맞는 동물은 그 구간 동물 떼에 있으므로 갈아타야 하는 것은 같다.
  - Q 통나무에 부딪히면 어디로 가는가? / A 현재 구간의 마지막 복귀 지점으로 돌아간다. 부서진 통나무는 부서진 채로 남는다.
  - Q 복귀 위치에 통나무가 있으면? / A 구간을 만들 때 통나무 자리가 복귀 지점과 겹치지 않도록 양쪽 길을 자체 검증한다.
  - Q 피해가 두 번 들어가는 일은 없는가? / A `ApplyHurt`가 연출 중·무적 중 호출을 무시한다. selftest "피해 연출 중 중복 피해 없음", "피해가 한 번에 정확히 1씩"이 확인한다.
- 직접 확인하는 방법: 들소를 탄 채 첫 균열에 들어가면 떨어졌다가 시작 지점(체크포인트 0)에서 들소를 타고 복귀한다. 균열을 넘은 뒤 바위에 가젤로 부딪히면 균열 뒤 3m에서 가젤을 타고 복귀한다. `K`로 즉시 피해를 줄 수도 있다.

### 튜토리얼 안내 패널이 규칙을 멈추는 방식
- 무엇을 하는가: 훈련장의 각 단계, 본 스테이지의 첫 불길·강, 협곡의 첫 갈림길 앞에서 안내 패널을 띄우고 게임을 멈춘다. Enter·클릭으로 닫으면 다시 움직인다.
- 왜 수업 방식으로 안 되는가: 단계 진행 자체는 실습24의 `enum class` 상태 머신과 같지만, "화면에 글을 띄우고 규칙 시간을 멈춘다"는 진행 제어는 수업에 없다. 일시정지(P)와 달리 규칙 쪽이 스스로 멈춰야 selftest에서 같은 조건을 검증할 수 있다.
- 동작 순서:
  1) `BuildStage`가 훈련장이면 `tutorial.active = true`, `step = Steer`, `panelOpen = true`로 시작한다.
  2) `StepSimulation`은 `panelOpen`이면 아무것도 하지 않고 돌아간다(시간·위치·쿨다운 모두 그대로).
  3) 서브스텝마다 `UpdateSimulation` 뒤에 `UpdateTutorial`이 지금 단계의 통과 조건(`StepCleared`)을 본다. 조건을 채우면 `EnterStep`이 다음 단계로 바꾸고 `stepStartZ = 원숭이 z`를 기록하고 `panelOpen = true`. 그 순간 남은 서브스텝은 버린다.
  4) 단계 조건: 좌우 이동 = 탄 동물 x 변화를 +X(화면 왼쪽)와 -X(화면 오른쪽)로 나눠 쌓아 각각 1m 이상, 피하기 = 단계 시작 지점 앞의 첫 통나무를 뒤쪽 끝까지 지남, 갈아타기 = 다음 장애물(균열)에 맞는 동물을 타고 있음, 도약 = 균열을 지나 체크포인트가 올라감, 돌진 = 바위가 부서짐(`consumed`), 완료 = 출구(`Result`).
  5) 실패: `ApplyHurt`는 튜토리얼에서 체력을 줄이지 않고 피해 연출만 한다. 연출이 끝나면 `RestartTutorialStep`이 `SpawnHerd`로 기본 동물 떼를 만든 뒤, 탄 동물을 `z = max(기본 복귀 z, min(stepStartZ, 다음 장애물 앞 - TUTORIAL_RESPAWN_GAP))`으로 옮기고(도약 단계는 가젤로 바꿔 태움), 같은 구간 동물도 같은 거리만큼 옮긴 다음 패널을 다시 연다.
  6) 첫 만남 안내(`CheckFirstMeeting`): 튜토리얼이 아니고, 다음 장애물이 불길·강이고, `hintsShown`에 그 종류의 비트(`1 << ObstacleType 번호`)가 없고, 원숭이가 장애물 앞면에서 `HINT_DISTANCE`(18m) 안이면 비트를 켜고 `tutorial.hint = 종류 번호`, `panelOpen = true`. `hintsShown`은 `BuildStage`가 지우지 않으므로 한 번 본 안내는 다시 뜨지 않는다.
- 코드 위치: `src/logic/Tutorial.cpp:UpdateTutorial`, `StepCleared`, `EnterStep`, `RestartTutorialStep`, `CheckFirstMeeting`, `CloseTutorialPanel`, `PanelTitle`, `PanelText`, `TutorialHighlight`, 멈춤은 `src/logic/Simulation.cpp:StepSimulation`
- 수업 내용과 닿는 부분: 단계는 실습24처럼 `enum class TutorialStep` 값 하나로 나누고 `switch`로 처리한다. 판정은 기존 규칙 상태(체크포인트, `consumed`, 탄 동물 종류)를 읽기만 한다.
- 받을 만한 질문과 답:
  - Q 패널이 떠 있는 동안 왜 시간이 흐르지 않는가? / A `StepSimulation`이 처음에 `panelOpen`을 보고 바로 돌아가므로 `state.time`, 동물 위치, 쿨다운이 하나도 바뀌지 않는다. 기록 시간에도 패널을 읽는 시간은 들어가지 않는다.
  - Q 튜토리얼에서 실패하면 어디로 돌아가는가? / A 그 단계를 시작한 z 근처다. 다만 다음 장애물 앞 7m보다 가깝지는 않게(바로 또 빠지지 않게), 지나온 장애물 뒤 3m보다 뒤로는 가지 않게 자른다. 갈아탈 동물도 함께 옮기므로 옆에 늘 있다.
  - Q 좌우 이동 단계에서 "왼쪽으로 1m"는 어떻게 재는가? / A 매 서브스텝 탄 동물의 x 변화량을 더한다. 화면 오른쪽이 월드 -X이므로 x가 늘면 왼쪽, 줄면 오른쪽에 쌓는다. 다른 동물로 갈아타면 그 순간의 위치 차이는 세지 않는다.
  - Q 첫 만남 안내가 같은 판에서 두 번 뜨지 않는 이유는? / A 띄울 때 `hintsShown`에 비트를 켜고, 띄우기 전에 그 비트를 본다. selftest "첫 만남 안내: … 처음 한 번만"이 봇으로 스테이지 2 전체를 돌며 패널이 한 번만 열리는지 센다.
- 화면 쪽: `src/ui/Hud.cpp:DrawTutorialPanel`이 `PanelTitle`·`PanelText`(한 문단)를 문장 끝(". ", "! ")에서 잘라 최대 3줄로 그린다. 진행 쪽(`Game.cpp:Update`)도 패널이 떠 있으면 `UpdatePlaying`을 부르지 않아 카메라·사건 감지가 멈춘다. 일시정지 메뉴가 뜨면 패널은 그리지 않는다. 훈련장 일시정지 메뉴의 "튜토리얼 건너뛰기"는 `tutorialDone`을 켜고 스테이지 선택으로 간다.
- 직접 확인하는 방법: 훈련장을 시작하면 첫 패널이 뜨고 Enter 전에는 아무것도 움직이지 않는다. 통나무에 일부러 부딪히면 체력은 그대로이고 같은 안내가 다시 뜬다. selftest의 "튜토리얼:" 항목들.

### 아기 동물 구조와 저장 갱신 규칙(비트 마스크)
- 무엇을 하는가: 4차 확장에서 별을 없애고 "험한 길의 우는 아기 구하기"로 바꿨다. 스테이지마다 갈림길 3곳의 험한 쪽 구간에 아기가 한 마리씩 있고, 탄 동물이 곁(1.6m)을 지나가면 구한다. 클리어한 판에서 구한 아기만 저장에 남기고, 9마리를 다 모으면 토끼가 열린다.
- 왜 수업 방식으로 안 되는가: 게임 진행 기록은 그래픽스 수업 범위 밖이다. 저장에는 "갈림길 몇 번째 아기를 구했는가"를 정수 하나의 비트로 담았는데, 비트 연산(`1 << i`, `|=`, `>> i & 1`)은 수업에서 다루지 않았다.
- 동작 순서:
  1) `BuildStage`가 구간 정의(`TrackLegDef::hasBaby`, `baby`, `hardTurn`)에서 `state.babies[]`를 채운다. 아기는 구간 `leg`(1~3), 험한 방향 `turn`, 규칙 좌표 `position`(길가 |x| = 2.4m)을 가진다.
  2) `UpdateBabies`(매 서브스텝, 탄 동물이 있을 때): 아기 구간에 들어오지 않았으면 건너뛴다. 다른 쪽 길로 들어갔거나 이미 다음 구간이면 `missed`. 탄 동물과 아기의 xz 거리 ≤ `BABY_RESCUE_RADIUS`(1.6m)이면 `rescued`, `rescueTime`, `rescueCount + 1`. 아기 z + 1.6m를 넘었는데 못 구했으면 `missed`(그 판에서는 다시 와도 못 구한다). 피해·복귀는 아기 상태를 건드리지 않는다.
  3) `RescuedMask`: 구한 아기마다 `mask |= 1 << (leg - 1)`. 갈림길 i(0부터)를 지나 들어가는 구간 i + 1의 아기가 비트 i다.
  4) `ApplyClearToSave`: 실패한 판이면 아무것도 하지 않는다. 클리어면 `save.rescued[스테이지] |= mask`(켜기만 하므로 한 번 구한 아기는 지워지지 않는다). `SavedRescueTotal`이 세 스테이지의 켜진 비트 수 합이고, 9가 되는 순간 `rabbitUnlocked`와 `newRabbitUnlock`. 최고 기록 시간과 다음 스테이지 열기는 예전과 같다.
  5) 화면 호환: 아직 별을 그리는 화면이 깨지지 않게 `bestStars[i]`에는 그 스테이지의 구한 수, `state.stars`에는 이번 판에 구한 수를 넣는다(화면 작업이 끝나면 지운다).
- 코드 위치: `src/logic/Simulation.cpp:UpdateBabies`, `src/logic/Stage.cpp:BuildStageLayout`, `CountBits`, `SavedRescueTotal`, `RescuedMask`, `ApplyClearToSave`, 구조체는 `src/core/GameState.h:Baby`, `SaveData::rescued`
- 수업 내용과 닿는 부분: 거리 판정은 `glm::length`(xz 평면)로 실습23의 축별 비교와 같은 생각이다. 상태 값(`rescued`, `missed`)은 실습24처럼 구조체 필드로 둔다.
- 받을 만한 질문과 답:
  - Q 왜 비트로 저장하는가? / A 스테이지마다 갈림길 3곳의 "구했다/못 구했다" 세 개를 정수 하나(0~7)에 담을 수 있어 저장 줄 형식(`stage 번호 최고기록 값`)을 바꾸지 않아도 된다. `mask >> i & 1`이 갈림길 i의 아기, 켜진 비트 수가 구한 수다.
  - Q 실패한 판에서 구한 아기는 왜 안 남기는가? / A 기획(plan_v4 2.1)이 "클리어한 판에서 구한 것만"이다. 험한 길로 가서 아기만 구하고 일부러 죽는 식으로 모으지 못하게 한다. selftest "구조 저장"이 확인한다.
  - Q 피해를 받아 뒤로 돌아가면 아기를 다시 구할 수 있는가? / A 구한 아기는 그대로 남고, 지나친(`missed`) 아기는 복귀해도 다시 구할 수 없다. 복귀 지점은 장애물 뒤이므로 아기를 지나친 뒤 돌아오는 일도 있어서, 한 번 정한 상태를 바꾸지 않는 쪽으로 정했다.
  - Q 첫 갈림길의 연습 처리(가운데 바위에 부딪혀도 체력 유지)는? / A 그대로다. 첫 갈림길도 험한 쪽에 아기와 통나무 하나가 더 있을 뿐 장애물과 동물은 같다.
- 직접 확인하는 방법: selftest의 "아기 배치", "아기 구조", "구조 저장", "토끼 해금" 항목. `--autoplay --path hard`는 3마리, `--path easy`는 0마리를 구하고 끝에 `result success … rescued N`을 출력한다. `--screen rescue`는 막 구한 장면.

### 갈림길을 규칙에서는 곧은 길로 다루는 방식

- 무엇을 하는가. 네 구간을 세 갈림길로 잇는다. 규칙은 구간을 지나도 달린 거리 z와 좌우 위치 x로 이동·점프·충돌을 계산한다.
- 왜 수업 방식으로 안 되는가. 수업의 상자 충돌은 같은 좌표계에서 동작한다. 꺾이는 길에서 구간을 선택하고 충돌 좌표와 그리기 좌표를 연결하는 일은 게임 규칙으로 정해야 한다.
- 동작 순서
  1. `BuildStage`가 구간 길이를 더해 각 `TrackLeg`의 시작과 끝을 정한다. 지도와 장식에 필요한 왼쪽 길의 장애물·통나무를 놓고, 동물은 첫 구간에 배치한다.
  2. 탑승 동물이 `zEnd`에 닿으면 `CheckFork`가 x를 비교한다. +0.6m보다 크면 왼쪽(-1), -0.6m보다 작으면 오른쪽(+1), 그 사이는 가운데 바위다. 튜토리얼의 체력 유지 방식은 불타는 협곡 첫 갈림길에도 적용한다.
  3. `EnterNextLeg`가 선택한 방향을 기록하고 해당 장애물 종류와 동물 떼를 놓는다. `MirrorLeg`는 장애물과 동물의 짝을 바꾸고, 강처럼 길이가 달라지면 뒤의 대기 위치를 그 차이만큼 옮긴다.
  4. 타지 않은 동물은 경계 앞에서 기다리다가 구간을 바꿀 때 사라진다. 피해를 받으면 같은 구간의 마지막 복귀 지점으로, 가운데 바위에 닿으면 갈림길 20m 앞으로 돌아간다.
- 코드 위치는 `src/logic/Stage.cpp`의 `BuildStage`, `MirrorLeg`, `EnterNextLeg`, `SpawnHerd`, `RespawnBeforeFork`와 `src/logic/Simulation.cpp`의 `CheckFork`, `UpdateNpc`, `StartJump`다.
- 수업 내용과 닿는 부분은 실습23의 축별 위치 비교와 실습24의 상태 전환이다. 구간 방향을 이용한 그리기에는 실습19의 부모·자식 행렬 합성을 적용한다.
- 받을 만한 질문과 답
  - Q x가 양수면 왜 왼쪽인가? / A 기존 카메라가 +Z 쪽을 볼 때 화면 오른쪽이 -X다. 갈림길 판정도 조향과 같은 `STEER_RIGHT_SIGN`을 쓴다.
  - Q 꺾기 전 동물에 탈 수 있는가? / A 타지 않은 동물은 갈림길 6m 앞에 멈추고, 경계 쪽 6m 안에서는 점프를 시작하지 못한다. 갈림길을 지난 뒤에는 새 구간의 동물만 남는다.
  - Q 오른쪽에 강이 생기면 건넌 뒤 동물에 닿을 수 있는가? / A 강의 뒷면이 달라지는 만큼 대기 위치를 옮긴다. 왼쪽과 오른쪽 모두 복귀 지점의 사거리와 장애물 앞에서 건너편까지의 거리를 자체 검증한다.
  - Q 장애물을 만나기 전에 피해를 받으면 무엇을 타는가? / A 새 구간 진입 시 기억한 동물로 구간 첫머리에서 이어 간다. 장애물을 지났으면 마지막으로 지난 장애물에 맞는 동물로 복귀한다.
- 직접 확인하려면 `--selftest`의 갈림길 판정·좌우 배치·경로 네 가지를 확인한다.

### 갈림길 경계 바로 앞의 실수(`std::nextafter`)

- 무엇을 하는가. 가운데 바위에 부딪힌 동물을 피해 연출 동안 갈림길 직전 구간에 세운다.
- 왜 수업 방식으로 안 되는가. 실습의 위치 비교는 상자에 닿았는지만 본다. 여기서는 경계와 같은 z부터 다음 구간으로 보므로 부딪힌 뒤의 z를 경계보다 작게 정해야 한다.
- 동작 순서. `CheckFork`가 끝점에 닿았고 가운데 범위에 있음을 확인하면, `std::nextafter(leg.zEnd, leg.zStart)`로 끝점에서 시작점 쪽에 있는 바로 이웃한 `float` 값을 얻는다. 동물과 탑승 위치를 그 값에 맞춰 피해를 적용한다. `LegOf`의 `z < zEnd` 조건을 만족해 이전 구간으로 그려진다.
- 코드 위치는 `src/logic/Simulation.cpp`의 `CheckFork`, `src/model/Track.cpp`의 `LegOf`다.
- 수업 내용과 닿는 부분은 실습23의 위치 비교와 충돌 처리다.
- 받을 만한 질문과 답
  - Q 그냥 z를 구간 끝에 두면 어떻게 되는가? / A 그 값은 다음 구간에 속하므로 그리기에서 다음 구간 방향이 적용될 수 있다.
  - Q 끝에서 작은 상수를 빼도 되는가? / A 값의 크기에 따라 너무 작은 차이는 같은 `float` 값으로 반올림된다. `nextafter`는 해당 위치에서 표현할 수 있는 가장 가까운 값을 고른다.
  - Q 두 번째 인수가 왜 시작점인가? / A 함수는 두 번째 값으로 향하는 쪽에서 이웃 값을 찾는다. 시작점은 끝점보다 작으므로 경계 바로 앞을 고른다.
- 직접 확인하려면 `--selftest`의 가운데 갈림길 피해 검사를 실행하고, `CheckFork`를 한 단계 실행해 충돌 후 z가 끝점보다 작은지 본다.

### 입력 버퍼

- 무엇을 하는가. 능력 준비 또는 착지 직전에 누른 Space·클릭을 게임 시간으로 최대 0.15초 기억한다.
- 왜 수업 방식으로 안 되는가. 수업 입력 콜백은 들어온 입력을 바로 처리한다. 한 번 눌렀을 때 조건이 아직 맞지 않으면 게임 상태로 입력을 보관해야 한다.
- 동작 순서
  1. `UseAbility`는 쿨다운이나 착지가 0.15초 안에 끝날 때 Space를 기억한다. `StartJump`는 착지 직전 다음 대상이 유효할 때 동물 번호를 기억한다.
  2. `StepSimulation`의 각 서브스텝에서 게임 시간 dt로 남은 시간을 줄인다. 준비되면 기존 함수로 한 번 실행하고 해당 예약을 지운다. 클릭은 실제 착지 위치에서 사거리와 대상을 다시 확인한다.
  3. 피해·복귀·재시작·규칙 정지 시 `ClearInputBuffer`가 예약을 비운다. 정지 중 갱신을 건너뛰는 화면에서는 일시정지 전환 시 이 함수를 호출한다.
- 코드 위치는 `src/logic/Simulation.cpp`의 `UseAbility`, `StartJump`, `RunBufferedAbility`, `UpdateInputBuffer`, `ClearInputBuffer`다.
- 수업 내용과 닿는 부분은 실습14의 입력 콜백과 실습23의 dt 타이머다.
- 받을 만한 질문과 답
  - Q 시계 시간으로 세면 왜 안 되는가? / A 일시정지나 안내를 읽는 시간은 게임에 들어가지 않는다. 서브스텝의 dt로 세면 자체 검증과 실제 플레이에서 같은 상태 변화가 일어난다.
  - Q 클릭을 기억하는 동안 동물이 움직이면 어떻게 되는가? / A 동물 번호만 보관하고 다시 실행할 때 현재 위치를 읽는다. 그 순간 대상이 없어졌거나 사거리 밖이면 예약을 소비하고 점프를 시작하지 않는다.
  - Q 버퍼에서 실행된 물 뿌리기도 소리와 안내로 이어지는가? / A 같은 `UseAbility`를 호출하므로 `abilityActive`, `consumed`, 알림이 함께 바뀐다. 기존 화면 효과 감지는 이 상태 변화를 읽는다.
- 직접 확인하려면 `--selftest`의 입력 버퍼 항목에서 0.1초 전 입력, 0.3초 전 입력, 착지 직전 클릭과 피해 시 초기화를 확인한다.

### 기록 모드의 길 만들기(시드, 구간별 시드, 검사와 다시 뽑기)

- 무엇을 하는가. 기록 모드에서 출구를 지날 때 네 구간으로 된 새 바퀴를 만들고, 이전 바퀴의 길이와 현재 z를 더해 가장 멀리 간 거리를 남긴다.
- 왜 수업 방식으로 안 되는가. 수업의 난수는 장면에 물체를 놓는 데 쓰인다. 여기서는 같은 시드에서 같은 구간을 만들어야 하고, 어떤 방향을 골라도 다음 장애물을 통과할 수 있어야 한다.
- 동작 순서
  1. 판 시드, 바퀴 번호, 구간 번호, 다시 뽑은 횟수를 부호 없는 정수로 섞고, 그 결과로 각 구간의 `std::mt19937`을 새로 시드한다. 출력값에 나머지 연산을 적용해 필요한 정수 범위를 얻는다.
  2. 후보에 길이·장애물·동물·통나무를 놓는다. 통나무는 구간 끝에서 뒤로 거슬러 배치한 뒤 `std::reverse`로 벡터의 순서를 뒤집어 z가 작은 것부터 둔다. 네 번째 바퀴부터 마지막 구간은 장애물 세 개를 놓고, 여분 동물을 줄인다. 이야기에서 지나지 않은 종류나 현재 바퀴에 열리지 않은 종류로 바뀌는 구간은 두 길에 같은 종류를 쓴다.
  3. 이야기에도 쓰는 `CheckLegLayout`으로 두 길의 사거리, 대기·복귀 자리, 갈림길 여유를 검사한다. 최대 20번의 후보에서 고르고, 모두 실패하면 확인된 기본 구간을 쓴다.
  4. 출구에서는 완주한 길이를 누적하고, 다음 바퀴의 `StageDef`로 현재 정의를 덮어쓴다. 시간·체력·능력 쿨다운·탑승 종류는 이어지며 체력이 0이면 기록 모드 결과가 열린다.
- 코드 위치는 `src/logic/Record.cpp`의 `GenerateRecordStage`, `MakeRecordLeg`, `RecordLegSeed`, `RecordRandomInt`와 `src/logic/Stage.cpp`의 `StartRecordRun`, `AdvanceRecordLap`이다.
- 수업 내용과 닿는 부분은 실습의 `std::mt19937`, 구조체 배열(실습29), 좌표와 반크기 비교(실습23)다.
- 받을 만한 질문과 답
  - Q 왼쪽을 고르면 뒤의 구간 난수는 달라지는가? / A 각 구간의 시드는 판 시드와 번호로 정해진다. 첫 갈림길에서 어느 쪽으로 가든 세 번째 구간의 정의가 같다.
  - Q C++의 정수 분포를 바로 쓰지 않는 이유는? / A 엔진 출력은 고정돼 있다. 엔진 값에서 정수로 바꾸는 식도 직접 정하면 표준 라이브러리 구현이 달라도 같은 구간을 얻을 수 있다.
  - Q 다시 뽑기에서 깰 수 없는 길이 계속 나오면? / A 후보를 20회까지만 만든다. 그 이후에는 길이 65m에 균열·바위를 놓은 기본 구간을 사용한다.
  - Q 복귀했는데 왜 기록 거리가 줄지 않는가? / A 화면의 현재 위치와 지금까지 가장 멀리 간 위치를 따로 관리한다. 기록값은 완주한 길이와 현재 z의 합이 이전 최대값을 넘을 때만 바뀐다.
  - Q 통나무 목록을 뒤집으면 난수도 다시 뽑는가? / A 이미 만든 통나무의 순서만 바꾼다. 같은 시드에서는 각각의 x와 z도 그대로 재현된다.
- 직접 확인하려면 `--selftest`의 시드 훑기, 고정 난수, 봇 완주, 바퀴 넘김 항목을 실행한다.

### 시드별로 다른 길의 개수 검사(`std::set`)

- 무엇을 하는가. 기록 모드의 시드 200개로 만든 경로 가운데 서로 다른 결과가 몇 개인지 센다.
- 왜 수업 방식으로 안 되는가. 구조체 배열로도 이전의 결과를 전부 돌며 중복을 확인할 수 있다. 집합(set)을 쓰면 삽입할 때 같은 결과가 이미 있는지를 처리한다.
- 동작 순서. `LegSignature`가 구간의 길이, 장애물·동물·통나무를 문자열로 만든다. `TestGeneration`은 시드 하나에 대해 세 바퀴의 모든 구간과 좌우 경로 문자열을 이어 붙인다. `different.insert(path)`로 시드마다 한 결과를 넣고, 마지막의 `different.size()`가 200인지 확인한다. 같은 시드로 다시 만든 정의와의 일치도 검사한다.
- 코드 위치는 `src/logic/RecordTests.cpp`의 `LegSignature`, `TestGeneration`이다.
- 수업 내용과 닿는 부분은 배열 반복과 결과 개수 세기다.
- 받을 만한 질문과 답
  - Q 집합에 같은 문자열을 두 번 넣으면 어떻게 되는가? / A 원소 수는 한 개로 유지된다.
  - Q 구간 하나만 비교해도 되는가? / A 우연히 하나가 같을 수 있다. 이 검사는 세 바퀴 전체와 각 구간의 양쪽 선택을 함께 비교한다.
  - Q 이 검사로 모든 시드가 서로 다른 길이라고 할 수 있는가? / A 이 결과는 검사에 고른 시드 200개와 각 시드의 처음 세 바퀴에 대한 것이다.
- 직접 확인하려면 `--selftest`에서 `서로 다른 3바퀴 길 200개`가 출력되는지 본다.

### 토끼의 사거리와 해금

토끼는 `JumpRange` 6.5m와 `StartHp` 2를 쓴다. 강 전체를 가로지르는 점프는 기존 강 판정을 따르며, 점프 시간과 착지 여유 배율은 두 캐릭터가 공유한다. 4차 확장부터 토끼는 별 9개 대신 아기 9마리(세 스테이지 × 갈림길 3곳의 험한 길)를 모두 구하면 열린다. 2판 저장에서 이미 열려 있던 토끼는 3판으로 올릴 때 그대로 열어 둔다.

### 조준 원(화면에 투영해 고르는 보정 피킹)
- 무엇을 하는가: 클릭이 동물 상자를 살짝 빗나가도 고를 수 있게 한다. 레이가 상자에 맞으면 지금처럼 가장 앞의 동물, 맞지 않으면 화면에 투영한 동물의 등 가운데가 커서에서 `AimRadiusPixels`(창 높이 × 0.047, 720p에서 약 34픽셀) 안인 동물 가운데 가장 가까운 것을 고른다. 강조(`hoveredAnimalId`)와 클릭이 같은 함수(`PickAnimalAt`)를 쓴다.
- 왜 수업 방식으로 안 되는가: 수업에는 화면의 점으로 물체를 고르는 방법 자체가 없다(위 "마우스 피킹"). 여기에 더해, 3차원 점을 화면 픽셀로 옮기는 계산을 직접 해서 2차원 거리로 비교한다.
- 동작 순서:
  1) 레이 피킹(`PickAnimal(state, ray, false)`)이 동물을 찾으면 그 동물.
  2) 못 찾으면 동물마다 `AnimalScreenPoint`: 등 가운데(`RiderPosition`)를 그 동물의 모델 행렬(`AnimalDrawBase`, 꺾이는 길의 구간 행렬)로 월드에 옮기고 `clip = P · V · world`. `clip.w ≤ 0.1`이면 카메라 뒤라 건너뛴다. `ndc = clip.xyz / w`, 화면 픽셀 `x = (ndc.x + 1) / 2 · 폭`, `y = (1 - ndc.y) / 2 · 높이`(마우스처럼 좌상단 원점).
  3) 커서와의 거리 ≤ 반지름인 것 가운데 가장 가까운 것. 고른 뒤 `limitRange`면 사거리를 확인한다(사거리 밖이면 강조하지 않고, 클릭은 `StartJump`가 "너무 멀다"를 알린다).
- 코드 위치: `src/logic/Picking.cpp:PickAnimalAt`, `AnimalScreenPoint`, `AimRadiusPixels`, 사용처 `src/core/Game.cpp:MouseButtonCallback`, `Update`
- 수업 내용과 닿는 부분: 좌표계1 14~16쪽의 변환 파이프라인(모델 → 월드 → 뷰 → 클립 → NDC → 화면)을 앞으로 그대로 간다. NDC → 픽셀 식은 실습14 `MousePosition`을 거꾸로 쓴 것이다.
- 받을 만한 질문과 답:
  - Q 반지름을 왜 창 높이에 비례시키는가? / A 원근 투영에서 화면에 보이는 동물 크기는 세로 시야각(45°)과 창 높이로 정해진다. 창을 키우면 동물도 같은 비율로 커지므로 반지름도 같은 비율이어야 조준 느낌이 같다.
  - Q 레이가 맞으면 왜 원 검사를 하지 않는가? / A 상자에 맞은 동물이 화면에서 가장 앞에 보이는 것이다. 원 검사를 먼저 하면 앞 동물을 가리키고 있는데 뒤 동물의 등 가운데가 더 가까워 뒤 동물이 골라지는 일이 생긴다.
  - Q 카메라 뒤의 점은 왜 빼는가? / A w가 0 이하이면 나눗셈 결과가 화면 반대쪽으로 뒤집혀 나와 엉뚱한 곳이 가깝게 계산될 수 있다.
- 직접 확인하는 방법: selftest "조준 원" 2개(창 3종에서 등 가운데 바로 위의 빗나간 점은 고르고 반지름의 1.3배 밖은 고르지 않음), `--tracktest`의 "조준 원" 2개(왼쪽·오른쪽으로 꺾인 구간).

### 쉬운 길·험한 길(구간 정의를 방향에 따라 합치기)
- 무엇을 하는가: 갈림길마다 한쪽을 험한 길로 정한다(`TrackLegDef::hardTurn`, `state.hardTurn[k]`). 험한 쪽에는 통나무(`hardLogs`), 마주 달려오는 동물(`oncomers`), 아기(`baby`)가 더 있다. 쉬운 쪽은 지금 배치 그대로다.
- 왜 수업 방식으로 안 되는가: 수업 실습은 장면을 구조체 값으로 한 번 만든다(실습23 `SetBox`). 여기서는 플레이어가 고른 방향에 따라 같은 정의를 다르게 풀어야 해서 "정의 + 방향 → 실제 구간" 함수를 따로 둔다.
- 동작 순서: `ResolveLeg(정의, 맞바꾸기, 방향)`가 오른쪽이면 장애물을 짝으로 맞바꾸고(`MirrorLeg`, 3차 확장 그대로), 방향이 `hardTurn`이면 `hardLogs`를 `logs`에 합쳐 z 순서로 정렬, 아니면 `oncomers`와 아기를 비운다. 고르기 전 지도는 왼쪽 길 기준이고, 갈림길을 지나는 순간 `EnterNextLeg`가 그 구간의 장애물·통나무(`PlaceLegLogs`)·마주 오는 동물(`PlaceLegOncomers`)을 고른 쪽으로 바꿔 놓는다.
- 코드 위치: `src/logic/Stage.cpp:WithHardSide`, `ResolveLeg`, `StageLegForTurn`, `EnterNextLeg`, `PlaceLegLogs`, `PlaceLegOncomers`, 배치 검사 `src/logic/LegLayout.cpp:CheckLegLayout`, 기록 모드 `src/logic/Record.cpp:AddRecordHardSide`
- 수업 내용과 닿는 부분: 구조체 배열로 장면 정의(실습23:353, 실습29:65-72). 정렬은 `std::sort`(위 "정렬과 비교 함수").
- 받을 만한 질문과 답:
  - Q 험한 길은 정말 공정한가? / A selftest가 세 스테이지의 LLL·RRR·LRL·RLR·쉬운 길만·험한 길만을 봇으로 돌려 모두 무피해 완주를 확인한다. 배치 검사는 아기가 갈림길 안내(20m) 앞에 있는지, 아기 쪽 통나무가 앞뒤 5m 안에 없는지, 마주 오는 동물이 지나는 길에 장애물·통나무가 없는지, 아기를 구한 뒤 비켜 설 줄이 비어 있는지도 본다.
  - Q 험한 방향은 어떻게 정했는가? / A 스테이지 1은 왼쪽·오른쪽·왼쪽, 2는 오른쪽·왼쪽·오른쪽, 3은 오른쪽·오른쪽·왼쪽으로 섞었다. 기록 모드는 구간 시드로 뽑는다.
  - Q 통나무를 왜 z 순서로 다시 정렬하는가? / A 피하기(`DodgeDirection`)가 앞에서부터 처음 걸리는 통나무를 보기 때문에 순서가 섞이면 먼 통나무를 먼저 피하려 할 수 있다.
- 직접 확인하는 방법: `--autoplay --path easy`, `--path hard`, selftest "아기 배치", "자동 플레이: 스테이지 N 경로 …".

### 마주 달려오는 동물(`Oncomer`)
- 무엇을 하는가: 험한 길(이야기 5곳, 기록 모드 2바퀴째부터)의 갈림길 가까이에 서 있다가, 플레이어가 22m 안으로 오면 -Z 쪽으로 달려온다(`active`, `activeTime`). 탄 동물과 겹치면 `HurtCause::Oncoming`으로 피해 1회, 체크포인트 복귀는 통나무와 같다. 아기 반대쪽 줄(|x| = 0.6m)로 달려오므로 아기 쪽에 붙어 있으면 무사하다.
- 왜 수업 방식으로 안 되는가: 이동과 충돌은 수업 방식(dt 곱 이동, `OverlapXZ`) 그대로지만, "가까워지면 켜진다", "복귀하면 아직 오지 않은 것을 되돌린다"는 게임 규칙이다.
- 동작 순서: 1) `UpdateOncomers`: 켜지지 않았으면 `z - 플레이어 z ≤ ONCOMER_TRIGGER`일 때 켠다. 켜졌으면 `z -= speed · speedScale · dt`. 플레이어보다 뒤로 가면 `passed`, 25m 뒤면 `active = false`. 2) `CheckOncomers`: 켜진 것과 탄 동물이 겹치면(가젤 도약으로 0.6m 넘게 떠 있으면 제외) `passed`로 바꾸고 `ApplyHurt`. 3) `SpawnHerdAt`(복귀): 복귀 지점보다 앞에 있던 것은 처음 자리로 되돌리되, 복귀하자마자 켜질 거리(22m 안)면 지나간 것으로 둔다(피할 틈이 없으므로). 4) `DodgeDirection`이 통나무 다음에 마주 오는 동물도 본다(내다보는 거리 × 2). 타지 않은 무리와 봇이 이것으로 피한다.
- 코드 위치: `src/logic/Simulation.cpp:UpdateOncomers`, `CheckOncomers`, `DodgeBox`, `DodgeDirection`, `src/logic/Stage.cpp:PlaceLegOncomers`, `SpawnHerdAt`
- 수업 내용과 닿는 부분: 실습23:466(dt 곱 이동), 실습23:344-348(`OverlapXZ`), 실습24:81(상태 값).
- 받을 만한 질문과 답:
  - Q 왜 마지막 장애물을 지난 뒤에 켜지게 했는가? / A 장애물을 넘는 중에 달려오면 피할 방법이 없다. 서 있는 자리를 "마지막 장애물 뒷면 + 22m" 뒤로 두어 켜지는 순간 플레이어가 장애물을 다 지났게 했다. 자리가 없는 구간(마지막 장애물이 갈림길에 가까운 곳)에는 두지 않았다.
  - Q 경고는 어떻게 보이는가? / A 규칙은 켜진 시각(`activeTime`)만 남긴다. 화면이 그 시각부터 1초 동안 경고 띠를 그리고 경고음을 낸다.
  - Q 왜 피하는 거리를 두 배로 보는가? / A 통나무는 서 있지만 마주 오는 동물은 플레이어 쪽으로 오므로 가까워지는 빠르기가 (탄 동물 + 5m/s)로 두세 배다. 같은 거리에서 피하기 시작하면 늦다.
- 직접 확인하는 방법: selftest "마주 오는 동물" 5개, `--screen oncoming --stage 2`, `--screen fail-oncoming`.

### 시간 배율(`speedScale`)과 쿨다운
- 무엇을 하는가: 플레이 시간에 따라 무리 전체가 빨라진다. 초당 0.0025씩 올라 이야기는 1.2배(스테이지 끝 무렵), 기록 모드는 바퀴 배율과 곱해 1.5배가 상한이다. 피해를 받으면 0.05 내린다(톱니 모양). 훈련장은 1배 그대로다.
- 왜 수업 방식으로 안 되는가: 이동 자체는 실습의 `속도 × dt`이고 배율 하나를 더 곱할 뿐이다. 다만 능력 쿨다운도 같은 배율로 줄이는 것이 게임 규칙 쪽의 결정이라 적어 둔다.
- 동작 순서: 탄 동물 속도 = 기본 속도(기록 모드는 바퀴 배율 포함) × `speedScale` × 능력 가속 2배 × 강 감속 0.7(모두 곱셈이라 순서와 무관). 타지 않은 동물과 마주 오는 동물도 `speedScale`을 곱한다. 쿨다운은 `cooldown -= dt · speedScale`.
- 코드 위치: `src/logic/Simulation.cpp:SpeedScaleMax`, `MountSpeed`, `UpdateNpc`, `UpdateOncomers`, `UpdateSimulation`, `ApplyHurt`, 수치는 `src/core/Config.h`
- 수업 내용과 닿는 부분: 실습23:466(dt 곱 이동).
- 받을 만한 질문과 답:
  - Q 쿨다운은 왜 같이 줄이는가? / A 배치는 1배 속도에 맞춰 "균열과 바위 사이 15m"처럼 거리로 정해져 있다. 무리만 빨라지면 같은 거리를 더 짧은 시간에 지나 쿨다운(3초)이 끝나기 전에 바위에 닿는다. 쿨다운도 같은 배율로 줄이면 거리로 따져 준비되는 지점이 1배와 같다. 실제로 1.2배에서 이 문제를 selftest가 찾았다.
  - Q 상한은 어떻게 정했는가? / A 기획 값(이야기 1.2, 기록 1.5)을 쓰고, selftest가 배율을 1.2·1.4·1.6·1.8·2.0으로 고정해 모든 경로를 봇으로 돌린다. 2.0배까지 무피해라 여유가 있다. 기록 모드는 1.5배 고정으로 시드 10개 × 3바퀴를 무피해로 달린다.
  - Q 갈림길 안내는 빨라져도 충분한가? / A 안내는 20m 앞에서 뜬다. 1.2배(3.1m/s)에서 6.4초, 기록 1.5배(3.9m/s)에서 5.1초 전이다. 옆으로 붙는 데는 0.3초 안팎이면 된다. 입력 버퍼(0.15초)는 시간 기준이라 그대로 둔다.
- 직접 확인하는 방법: selftest "속도" 항목과 출력 "속도 N배 고정: …", "기록 속도".

### 묘기와 기록 모드 점수
- 무엇을 하는가: 탄 채로 Q 덤블링(0.8초, 10점), E 춤(1.6초, 25점). 묘기 동안 조향·점프·능력이 먹지 않고, 피해를 받으면 무효다. 기록 모드 점수 = 달린 거리(m, 버림) + 구한 아기 × 30 + 묘기 점수이고, 새 기록은 점수로 판정한다.
- 왜 수업 방식으로 안 되는가: 상태(`Trick`)와 남은 시간 타이머는 실습24·23 방식 그대로다. 점수와 순위는 게임 규칙이다.
- 동작 순서: `StartTrick`이 탔을 때만, 능력·다른 묘기 중이 아닐 때, 훈련장·안내 종이가 없을 때 시작하고 입력 버퍼를 비운다. `UpdateTrick`이 `trickLeft -= dt`, 0이 되면 `trickCount + 1`, 기록 모드면 `trickScore += 점수`. `StartJump`·`UseAbility`는 묘기 중이면 바로 거절해 버퍼에도 남기지 않는다. `ApplyHurt`와 복귀가 묘기를 지운다. `ApplyRecordToSave`는 점수가 높으면 `recordScore`를, 거리가 길면 `recordDistance`·`recordLap`을 따로 바꾼다(2판 저장의 거리 기록을 점수 0 때문에 잃지 않게).
- 코드 위치: `src/logic/Simulation.cpp:StartTrick`, `UpdateTrick`, `TrickDuration`, `TrickScore`, `ComputeScore`, `src/logic/Stage.cpp:ApplyRecordToSave`, `IsNewRecord`, 키는 `src/core/Game.cpp:KeyCallback`
- 수업 내용과 닿는 부분: 실습24:81(`enum class` 상태), 실습23:466(dt 타이머), 실습14 `KeyCallback`.
- 받을 만한 질문과 답:
  - Q Q는 종료 키 아닌가? / A 타이틀·스테이지 선택·결과에서만 종료다. 플레이 중에는 Q가 비어 있었고, `KeyCallback`의 화면 상태별 `switch`에서 Playing 쪽에만 묘기를 넣었다.
  - Q 묘기 중에 눌러 둔 Space는 어떻게 되는가? / A 버리고 기억하지 않는다(기획 2.5). 묘기가 끝난 직후 갑자기 능력이 나가는 일이 없다.
  - Q 봇은 묘기를 쓰는가? / A 기본은 쓰지 않는다. `--tricks`를 주면 앞쪽에 장애물·통나무·마주 오는 동물·갈림길·구할 아기가 없을 때만 쓴다. selftest가 이 상태로 기록 2바퀴와 이야기 세 스테이지를 무피해로 달리는지 본다.
- 직접 확인하는 방법: selftest "묘기", "기록 점수", "묘기 봇". `--screen trick-tumble`, `--screen trick-dance`, `--record 7 --autoplay --tricks`.
