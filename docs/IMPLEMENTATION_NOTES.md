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
- 동작 순서: 1) `Stampede.vcxproj`가 `src\**\*.cpp`를 모두 컴파일한다(새 파일은 자동 포함). 2) 각 `.cpp`는 필요한 헤더만 `#include`한다. 3) 여러 파일이 쓰는 전역(`shaderProgramID`, `uniforms`, `VAO`, `VBO`, `floorTexture`, `cubeRange` 등)은 한 `.cpp`에서 정의하고 헤더에서 `extern`으로 선언한다. 4) 그 파일 안에서만 쓰는 함수·변수·상수는 `static`으로 둬 다른 파일과 이름이 부딪히지 않게 한다. 5) 링커가 모든 `.obj`를 묶어 `Stampede.exe` 하나를 만든다.
- 코드 위치: `Stampede.vcxproj`(`ClCompile Include="src\**\*.cpp"`), `src/render/Shader.h`(`extern GLuint shaderProgramID`), `src/render/Renderer.h`(`extern GLuint VAO, VBO`), `src/core/Platform.h`(공통 `#include` 모음)
- 수업 내용과 닿는 부분: 함수·구조체 모양은 실습 그대로다(`make_shaderProgram`, `InitBuffer`, `InitTexture`, `DrawCube(parent, position, size, color)`, `KeyCallback`, `InputProcess` → `Update` → `DrawScene`). 클래스·네임스페이스는 쓰지 않고 구조체 + 전역 + 함수로만 짰다.
- 받을 만한 질문과 답:
  - Q 실습처럼 한 파일로 쓰면 안 되나? / A 동작은 같다. 파일을 합쳐도 함수 이름·전역이 그대로라 컴파일된다. 나눈 이유는 동시 작업과 규칙 자동 검사(그리기 코드 없이 규칙만 실행) 때문이다.
  - Q `static` 함수와 그냥 함수는 무엇이 다른가? / A `static`을 붙인 함수·전역은 그 `.cpp` 안에서만 보인다. 예를 들어 `Models.cpp`의 `Hash()`, `Renderer.cpp`의 `DrawShape()`는 다른 파일에서 부를 수 없고, 다른 파일에 같은 이름이 있어도 충돌하지 않는다.
  - Q `extern`은 왜 쓰나? / A 전역 변수는 한 곳에서만 정의(`GLuint VAO = 0;`)해야 한다. 헤더에 `extern GLuint VAO;`로 "어딘가에 있다"고만 알리면 여러 `.cpp`가 같은 변수를 쓴다. 헤더에 정의까지 쓰면 링크할 때 중복 정의 오류가 난다.
  - Q 셰이더 파일은 어떻게 실행 파일 옆으로 가나? / A `StampedeSettings.props`의 `CopyRuntimeAssets` 단계가 빌드 후 `shaders/`, `assets/textures/`, `glew32.dll`을 `bin/<구성>/`에 복사하고, `AssetPath()`가 실행 파일 폴더부터 찾는다.
- 직접 확인하는 방법: 솔루션 탐색기에서 `src` 아래 폴더를 본다. `Shader.h`의 `extern` 줄을 지우면 `main.cpp`의 `shaderProgramID`가 "선언되지 않은 식별자" 오류가 난다.

### 화면 흔들림
- 무엇을 하는가: 바위·통나무가 부서지거나 피해를 받으면 0.24~0.4초 동안 카메라가 떨리다가 잦아든다.
- 왜 수업 방식으로 안 되는가: 수업은 카메라를 키로 옮기거나 돌리는 것까지만 다룬다. 타격감을 주는 연출은 다루지 않는다.
- 동작 순서: 1) 사건이 생기면 `shakeLeft`(남은 시간)와 `shakePower`(세기)를 정한다: 통나무 0.24초·0.12m, 바위 0.4초·0.25m, 피해 0.4초·0.3m. 2) 매 프레임 `shakeLeft -= dt`. 3) 흔들림 크기 `amount = shakePower × shakeLeft / 0.4`(시간이 갈수록 0으로 줄어든다). 4) 오프셋 = `(sin(71t), sin(97t + 1.3), sin(83t + 2.1)) × amount` — 빠르기가 서로 다른 사인파 세 개라 규칙적으로 보이지 않는다(t = 실행 후 지난 시간). 5) `camera.SetShake(오프셋)`이 `lookAt`의 눈 위치와 바라보는 점에 같은 값을 더해 화면 전체가 평행 이동한다.
- 코드 위치: `src/core/Game.cpp:UpdateShake`, `UpdatePlaying`(세기 지정), `src/logic/Camera.h:SetShake`, `Eye`, `Camera.cpp:View`
- 수업 내용과 닿는 부분: `glm::lookAt(cameraPos, cameraTarget, cameraUp)`(좌표계2 8쪽)의 `cameraPos`와 `cameraTarget`에 작은 벡터를 더하는 것뿐이다. `sin(phase)` 진동은 실습15와 같다.
- 받을 만한 질문과 답:
  - Q 왜 눈 위치와 바라보는 점에 같은 값을 더하나? / A 둘 다 옮기면 카메라 방향은 그대로이고 위치만 떨려 화면이 위아래·좌우로 흔들린다. 눈만 옮기면 화면이 회전하듯 기울어 어지럽다.
  - Q 흔들림이 게임 규칙(조준·충돌)에 영향을 주나? / A 피킹이 쓰는 `View()`에도 더해지므로 흔들리는 동안 조준 레이도 같이 흔들린다. 화면에 보이는 그대로 조준되므로 어긋나지 않는다. 충돌 판정은 월드 좌표만 쓰므로 영향이 없다.
  - Q 일시정지 중에는? / A `Update`가 `paused`일 때 `UpdateShake`를 부르지 않아 흔들림도 그 자리에서 멈춘다.
  - Q 프레임 속도가 달라도 같은가? / A 남은 시간을 `dt`로 줄이고 사인파 입력이 실제 시간이라 프레임 수와 무관하다.
- 직접 확인하는 방법: 게임 중 K 키(디버그 피해)를 누르면 붉게 번쩍이며 0.4초 흔들린다. 들소로 바위를 돌진(Space)해도 흔들린다.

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
- 직접 확인하는 방법: `bin\Release`에서 `Stampede.exe --autoplay --shot 5 play5.bmp --exit-after 6`을 실행하면 `play5.bmp`가 생긴다. `Stampede.exe --selftest`는 `SELFTEST OK (0 failed)`를 출력한다.

### 최고 기록 파일
- 무엇을 하는가: 탈출에 성공한 가장 빠른 기록(초)을 실행 파일 옆 `best_record.txt`에 저장해, 다시 실행해도 결과 화면에 "최고 기록"이 나온다.
- 왜 수업 방식으로 안 되는가: 수업은 파일 저장을 다루지 않는다(셰이더·이미지 읽기만 한다).
- 동작 순서: 1) `InitGame`에서 `ExecutableFolder() / "best_record.txt"`를 `std::ifstream`으로 열어 실수 하나를 읽는다. 0보다 크면 `bestTime`으로 쓴다. 2) 결과가 성공이면 `FinishRecord`가 `bestTime`이 없거나 이번 기록이 더 짧은지 비교해 `newRecord`를 정한다. 3) 새 기록이면 `bestTime`을 바꾸고, 자동 플레이가 아니면 `std::ofstream`으로 파일을 덮어쓴다(`기록\n` 한 줄). 4) 결과 화면이 `newRecord`면 "신기록!"을 노란색으로 표시한다.
- 코드 위치: `src/core/Game.cpp:InitGame`, `FinishRecord`, `src/core/Platform.cpp:ExecutableFolder`, `src/ui/Hud.cpp:DrawResult`
- 수업 내용과 닿는 부분: 없음(C++ 표준 파일 입출력). 실행 파일 폴더를 구하는 방법은 실습의 `AssetPath`와 같다(`GetModuleFileNameW`).
- 받을 만한 질문과 답:
  - Q 왜 작업 폴더가 아니라 실행 파일 옆에 저장하나? / A Visual Studio에서 실행하면 작업 폴더가 프로젝트 폴더이고, 탐색기에서 실행하면 `bin\Release`라 위치가 달라진다. 실행 파일 폴더는 어떻게 실행해도 같다.
  - Q 자동 플레이 기록은 왜 저장하지 않나? / A 검증용 봇의 기록이 사람의 최고 기록을 덮어쓰지 않게 하기 위해서다. 화면에는 표시한다.
  - Q 파일이 깨졌거나 없으면? / A 읽기가 실패하거나 0 이하면 기록이 없는 것으로 보고 시작한다. 프로그램이 멈추지 않는다.
  - Q git에 올라가나? / A `bin/`은 `.gitignore`에 있어 PC마다 따로 남는다.
- 직접 확인하는 방법: 한 판을 성공한 뒤 `bin\Release\best_record.txt`를 열어 본다. 파일을 지우고 다시 실행하면 결과 화면에 최고 기록이 처음 값으로 나온다.

## 2. 화면 (`shaders/`, `src/render/`, `src/model/`, `src/ui/`, `src/fx/`, `src/audio/`)

### 단일 셰이더로 UI까지 그리기
- 무엇을 하는가: 월드(원근 투영 + 조명)와 화면 위 UI(사각형·글자)를 셰이더 프로그램 하나(`shaders/vertex.glsl`, `fragment.glsl`)로 모두 그린다. UI를 그릴 때는 uniform 값만 바꾼다.
- 왜 수업 방식으로 안 되는가: 수업은 3D 장면만 그리고 화면 고정 UI(HUD)를 다루지 않는다. 실습마다 셰이더가 한 벌이라, UI 전용 셰이더를 따로 두기보다 같은 셰이더를 다르게 쓰는 쪽이 수업 방식에 가깝다.
- 동작 순서: 1) 월드를 다 그린 뒤 `BeginUi(w, h)`가 깊이 검사·뒷면 제거를 끄고 알파 블렌딩을 켠다. 2) `view = 단위행렬`, `projection = glm::ortho(0, w, h, 0, -1, 1)`을 넘긴다 — 픽셀 좌표 (x, y)가 그대로 화면 위치가 되고, bottom/top을 뒤집어 y가 아래로 커진다. 3) `useLighting = false`(조명 없이 색 그대로), `fogAmount = 0`(안개 없음). 4) 사각형 하나는 VBO의 단위 사각형 (0,0)~(1,1)에 `model = T(x, y, 0) * S(폭, 높이, 1)`을 곱해 그린다. 색은 `objectColor`, 불투명도는 `alpha`. 5) 글자는 같은 사각형에 `useTexture = true`로 글자 텍스처를 입힌다. 6) `EndUi()`가 상태를 되돌린다.
- 식: 정점 셰이더는 그대로 `gl_Position = projection * view * model * vPos`. UI에서는 `= ortho * I * T*S * vPos`. 프래그먼트 셰이더는 `useLighting`이 거짓이면 `result = objectColor * texel.rgb`, `FragColor = vec4(result, texel.a * alpha)`.
- 코드 위치: `src/render/Renderer.cpp:BeginUi`, `DrawUiQuad`, `DrawRect`, `DrawLabel`, `EndUi`, `shaders/fragment.glsl`
- 수업 내용과 닿는 부분: 직교 투영 `glm::ortho`(좌표계2 13·14쪽), `T * S` 모델 행렬(좌표계1), `useLighting = false`(실습26), `texel.a * alpha` 블렌딩(실습30·31, 텍스처 29~30쪽).
- 받을 만한 질문과 답:
  - Q UI에서 `view`를 단위행렬로 두는 이유는? / A UI는 카메라와 무관하게 화면에 붙어 있어야 한다. 카메라 변환을 하지 않고 직교 투영만 하면 픽셀 좌표가 곧 화면 위치다.
  - Q 왜 `ortho`의 bottom과 top을 (h, 0)으로 뒤집었나? / A 마우스·창 좌표는 왼쪽 위가 (0, 0)이고 아래로 커진다. 투영을 뒤집어 두면 UI 배치와 버튼 클릭 판정을 같은 좌표로 쓸 수 있다.
  - Q 뒷면 제거를 왜 끄나? / A y축을 뒤집으면 사각형의 정점 순서가 화면에서 시계 방향이 되어 뒷면으로 판정된다. UI는 앞뒤 구분이 필요 없어 끈다.
  - Q UI가 월드 물체에 가려지지 않는 이유는? / A UI를 마지막에 그리고 깊이 검사를 꺼 두기 때문이다. 그린 순서대로 위에 덮인다.
  - Q 안개가 UI에 묻지 않나? / A 안개 식이 `clamp(…, 0, fogAmount)`라 `fogAmount = 0`이면 섞는 비율이 0이다.
- 직접 확인하는 방법: 창 크기를 바꿔도 HUD가 창 높이 비율로 따라 움직인다. `BeginUi`에서 `glDisable(GL_DEPTH_TEST)`를 지우면 글자가 절벽 뒤로 숨는 것을 볼 수 있다.

### 글자 출력(Windows GDI → 텍스처)
- 무엇을 하는가: "체력", "다음 장애물: 바위" 같은 한글 UI 글자를 Windows가 기본으로 가진 글꼴(맑은 고딕)로 그려 OpenGL 텍스처로 올린 뒤, UI 사각형에 입혀 그린다.
- 왜 수업 방식으로 안 되는가: 수업은 글자 출력을 다루지 않는다. 글꼴 파일을 읽는 라이브러리(FreeType 등)는 동봉하지 않았고, 한글 수천 자를 담은 글자 그림판(아틀라스)을 직접 만들기도 어렵다.
- 동작 순서: 1) UTF-8 문자열을 `MultiByteToWideChar`로 UTF-16으로 바꾼다. 2) 메모리 DC와 굵은 맑은 고딕(`CreateFontW`, 높이 = 글자 픽셀 높이, 안티에일리어싱)을 만들고 `GetTextExtentPoint32W`로 글자 폭·높이를 잰다. 3) 32비트 DIB(위 행부터)를 검은색으로 채우고 `TextOutW`로 흰 글자를 그린다. 4) 검은 바탕의 흰 글자이므로 각 픽셀의 밝기(초록 값)가 곧 불투명도다. RGBA = (255, 255, 255, 밝기)로 옮겨 `glTexImage2D(GL_RGBA8)`로 올린다(`GL_CLAMP_TO_EDGE`, `GL_LINEAR`). 5) 그리기는 `DrawLabel`이 `useTexture = true`로 사각형에 입히고, 셰이더가 `objectColor * 흰색 = 글자색`, 알파 = `texel.a * alpha`로 섞는다. 6) 같은 (크기, 문자열)은 `"크기:문자열"` 키로 `std::unordered_map`에 저장해 다시 만들지 않는다. 300개가 넘으면 모두 지우고 새로 만든다(초 단위로 바뀌는 숫자가 계속 쌓이지 않게).
- 코드 위치: `src/render/Text.cpp:Rasterize`, `GetTextTexture`, `DeleteTextTextures`, `src/render/Renderer.cpp:DrawLabel`, `src/ui/Hud.cpp:Label`
- 수업 내용과 닿는 부분: 만들어진 뒤에는 수업의 텍스처 그리기와 같다 — `glGenTextures` → `glBindTexture` → `glTexImage2D` → 사각형 UV → `texture()` → 알파 블렌딩(텍스처 13·14·29~30쪽, 실습30·31).
- 받을 만한 질문과 답:
  - Q 왜 흰 글자로 만들고 색은 따로 주나? / A 흰색(1, 1, 1)에 `objectColor`를 곱하면 원하는 색이 그대로 나온다. 한 번 만든 텍스처로 흰색·노란색·초록색 글자와 검은 그림자를 모두 그릴 수 있다.
  - Q 텍스처를 위아래로 뒤집지 않는 이유는? / A GDI 비트맵을 위 행부터 만들었고, UI 사각형도 화면 위쪽(y = 0)이 v = 0이라 첫 행이 글자 윗부분으로 맞는다. 바닥 그림처럼 `stbi_set_flip_vertically_on_load`가 필요 없다.
  - Q 매 프레임 글자를 새로 그리면 느리지 않나? / A 처음 한 번만 GDI로 그리고 이후에는 저장된 텍스처를 쓴다. 매 프레임 하는 일은 사각형 하나를 그리는 것뿐이다.
  - Q 다른 OS에서도 되나? / A Windows 전용이다. 과제가 Windows PC용이라 문제없다고 판단했다(`docs/PROGRESS.md` 결정 사항).
  - Q 글자가 흐리지 않게 한 방법은? / A 그리는 위치를 `std::floor`로 정수 픽셀에 맞추고, 텍스처 크기를 화면 글자 크기와 같게 만들어 확대·축소가 일어나지 않게 했다.
- 직접 확인하는 방법: 타이틀 화면의 한글 문장과 게임 중 HUD. `Text.cpp`의 `L"Malgun Gothic"`을 다른 글꼴 이름으로 바꾸면 글꼴이 달라진다.

### 효과음(`PlaySound`, 코드로 만든 파형)
- 무엇을 하는가: 시작·점프·착지·도약·돌진·바위 파괴·통나무 파괴·피해·성공·실패·일시정지 11가지 효과음을 소리 파일 없이 코드로 파형을 계산해 만들고 Windows의 `PlaySound`로 재생한다.
- 왜 수업 방식으로 안 되는가: 수업에 오디오가 없다(그래픽스와 무관). 외부 오디오 라이브러리나 소리 파일을 쓰지 않으려고 Windows 기본 함수만 썼다.
- 동작 순서: 1) 처음 그 소리가 필요할 때 `Synthesize`가 음(`AddTone`)을 겹쳐 샘플 배열을 만든다. 한 음은 주파수가 `from → to`로 미끄러지는 사인파에 잡음을 `noise` 비율로 섞은 것이다: `wave = sin(phase) × (1 − noise) + 난수 × noise`, `phase += 2π × 주파수 / 22050`. 2) 소리 크기 곡선 `(1 − t) × min(1, 40t)`을 곱해 시작은 짧게 커지고(딸깍 소리 방지) 끝으로 갈수록 줄어든다. 3) `MakeWav`가 22050 Hz·16비트·모노 PCM WAV 형식(RIFF 헤더 44바이트 + 샘플)으로 메모리에 포장한다. 4) `PlaySoundA(메모리, nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT)`로 비동기 재생한다. 5) 만든 WAV는 `waves[]`에 두고 다시 쓴다.
- 코드 위치: `src/audio/Sound.cpp:AddTone`, `Synthesize`, `MakeWav`, `PlaySfx`, `SetSoundMuted`, `src/core/Game.cpp:UpdatePlaying`(어떤 사건에 어떤 소리)
- 수업 내용과 닿는 부분: 없음(그래픽스와 무관). 링크는 `StampedeSettings.props`의 `winmm.lib`.
- 받을 만한 질문과 답:
  - Q 소리 두 개가 동시에 나나? / A 안 난다. `PlaySound`는 한 번에 한 소리만 재생해 새 소리가 앞 소리를 끊는다. 그래서 한 프레임에 여러 사건이 겹치면 더 중요한 소리(피해·결과)를 고른다. 동시 재생이 필요하면 `waveOut`으로 직접 섞어야 한다.
  - Q WAV 데이터를 왜 전역에 두나? / A `SND_ASYNC`는 재생이 끝나기 전에 함수가 돌아오므로, 재생 중에 메모리가 사라지면 안 된다. 프로그램이 끝날 때까지 `waves[]`에 남겨 둔다.
  - Q 자동 플레이에서는? / A `InitGame`이 `SetSoundMuted(true)`를 불러 검증 중에는 소리를 내지 않는다.
  - Q 바위 파괴음처럼 거친 소리는 어떻게 만드나? / A 낮은 주파수(90 → 40 Hz)에 잡음 비율 0.75를 섞는다. 잡음은 선형 합동 난수(`seed = seed × 1664525 + 1013904223`)다.
- 직접 확인하는 방법: 일반 실행에서 Enter(시작음), 좌클릭 점프(상승음), P(짧은 삑). `--autoplay`에서는 소리가 나지 않는다.

### 안개
- 무엇을 하는가: 카메라에서 멀어질수록 물체 색에 하늘색(산불 연기 색)을 섞어, 먼 협곡이 흐려 보이게 한다.
- 왜 수업 방식으로 안 되는가: 수업 셰이더에는 안개가 없다. 협곡이 100m 넘게 이어져 먼 곳이 또렷하면 깊이감이 없고 화면이 어지럽다.
- 동작 순서: 1) 조명 계산(실습26 식)으로 `result`를 구한다. 2) `fog = clamp((distance(viewPos, FragPos) − 25) / 70, 0, fogAmount)` — 25m까지는 0, 그 뒤로 70m마다 1씩 늘지만 `fogAmount`(월드 0.6)를 넘지 않는다. 3) `result = mix(result, fogColor, fog)` — `fogColor`는 화면을 지우는 하늘색 (0.62, 0.38, 0.26)과 같아 먼 물체가 하늘에 녹아든다. 4) UI는 `fogAmount = 0`이라 섞이지 않는다.
- 기호: `FragPos` = 조각의 월드 위치, `viewPos` = 카메라 위치, `fogAmount` = 가장 먼 곳에서 섞이는 최대 비율(약 67m부터 60%).
- 코드 위치: `shaders/fragment.glsl`, `src/render/Renderer.cpp:BeginScene`(`SKY_COLOR`, `FOG_MAX_AMOUNT`), `BeginUi`(`fogAmount = 0`)
- 수업 내용과 닿는 부분: GLSL 내장 함수 `distance`, `clamp`, `mix`(GLSL1 19쪽)만 썼다. `FragPos`·`viewPos`는 실습26 셰이더의 거울 반사 계산에 이미 있는 값이다.
- 받을 만한 질문과 답:
  - Q 왜 끝까지 하늘색으로 만들지 않고 60%에서 멈추나? / A 먼 출구 문이나 절벽이 완전히 사라지면 어디로 가는지 알 수 없다. 형태는 보이게 남긴다.
  - Q 안개를 조명 전에 섞으면? / A 안개색까지 조명을 받아 어두운 면에서는 하늘색이 아니게 된다. 조명 뒤에 섞어야 먼 곳이 배경과 같은 색이 된다.
  - Q 스스로 빛나는 불꽃에도 안개가 끼나? / A 끼인다. `useLighting`과 관계없이 마지막에 섞으므로 먼 불꽃도 흐려진다.
  - Q 거리 대신 깊이(z)를 쓰면? / A 화면 가장자리의 물체가 같은 깊이라도 실제로는 더 멀다. `distance`를 쓰면 카메라를 돌려도 안개 두께가 변하지 않는다.
- 직접 확인하는 방법: 게임 중 화면 위쪽 먼 절벽이 하늘색으로 흐려진다. `FOG_MAX_AMOUNT`를 0으로 바꾸면 먼 곳까지 또렷해진다.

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

## 3. 규칙 (`src/logic/`)
