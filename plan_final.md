# STAMPEDE 최종 확장 계획 (plan_final.md)

> 작성: 2026-12-04 (Claude). 마감: **2026-12-06** (솔루션·소스·셰이더·리소스·최종 보고서·발표자료 제출).
> 앞선 계획은 `plan.md`(1~4단계, 대부분 완료), 진행 기록은 `docs/PROGRESS.md`.
> 이 문서는 남은 이틀 동안 할 일을 정한다: ① 코드를 수업 방식으로 정렬 ② 동물·장애물 2종씩 추가 ③ 스테이지 2개 추가 ④ UI/UX ⑤ 튜토리얼 ⑥ 제출물.
> **2026-12-04 사용자 확정**: 동물·장애물 조합, 정렬 범위, 담당 폴더 수정 여부를 확정했다(13장). 보고서·발표자료는 사용자가 따로 지시할 때 시작한다.
> 표시: **[수업]** = 강의자료·실습에 근거가 있는 방식, **[범위 밖]** = 수업에 없어 따로 설명을 남겨야 하는 구현.

## 0. 요약

| 항목 | 지금 | 목표 |
|---|---|---|
| 코드 방식 | 클래스·네임스페이스, 셰이더 2벌, 방향광, 자체 BMP 로더 | 실습 26~31 틀(전역 + 구조체 + 함수, 셰이더 1벌, `lightPos` 조명, stb_image) |
| 탑승 동물 | 가젤, 들소 | + 코끼리, 하마 (4종) |
| 장애물 | 균열, 바위 (+ 통나무) | + 불길 장벽, 강 (4종 + 통나무) |
| 스테이지 | 협곡 1개 | 튜토리얼 + 3개 |
| 화면 | 타이틀, HUD, 결과 | + 스테이지 선택, 인트로, 일시정지 메뉴, 미니맵, 별점 |
| 설명 자료 | 없음 | `docs/COURSE_MAP.md`(수업 근거 대조표), `docs/IMPLEMENTATION_NOTES.md`(범위 밖 구현 설명) |

작업은 오케스트레이션으로 진행하고, 작업자 모델은 **Opus 5.5 / 추론 강도 높음**으로 고정한다(8장).

## 1. 기준 자료

| 자료 | 위치 | 비고 |
|---|---|---|
| 강의자료 PDF 7개 | `C:\Users\ohama\OneDrive\Desktop\한국공학대\2026\컴퓨터 그래픽스\지엘1~5 *.pdf` | Read 도구로는 렌더링이 안 된다. PyMuPDF로 텍스트를 뽑아 읽는다 |
| 실습 코드 14~31 | `C:\code\study\2-2\CG\실습3-9\실습NN\` | 25번 없음. 공통 설정은 `PracticeSettings.props` |
| 제안서 | `컴퓨터그래픽스_최종프로젝트_제안서.docx` | 3장 "기능별 구현 계획과 개인별 역할"이 3장 대조표의 기준 |

2026-12-04에 강의자료 7개(전 쪽)와 실습 17개(전 파일)를 읽고 정리한 결과가 2장이다. 작업자는 PDF를 다시 읽지 않고 2장을 기준으로 삼되, 애매하면 표에 적힌 실습 파일을 직접 연다.

## 2. 수업 방식 기준

### 2.1 수업이 가르친 방식 (따라야 하는 것)

| 영역 | 수업 방식 | 근거 |
|---|---|---|
| 창·초기화 | GLFW + GLEW, 3.3 Core 힌트 3줄, `glewExperimental = GL_TRUE`, 실패 시 정리 후 `return -1` | 지엘1 17쪽, 실습14 main |
| 메인 루프 | `glfwPollEvents` → dt(`min(..., 0.1)`) → `InputProcess(window, dt)` → `Update(dt)` → 그리기 → `glfwSwapBuffers` | 지엘1 47쪽, 실습14:125-136 |
| 입력 | 누르고 있는 키는 `glfwGetKey` 폴링, 한 번 누르는 키·클릭은 이름 있는 콜백(`KeyCallback`, `MouseButtonCallback`, `CursorPosCallback`, `FramebufferSizeCallback`) | 지엘1 26·36~42쪽 |
| 셰이더 파일 | `vertex.glsl`, `fragment.glsl` 한 벌. `#version 330 core` | GLSL1 21~22쪽, 전 실습 |
| 셰이더 로딩 | `filetobuf` → `MakeShader`(실패 로그 `std::cerr`) → `make_vertexShaders` / `make_fragmentShaders` / `make_shaderProgram`. 링크 후 `glDeleteShader` | GLSL2 6~9쪽, 실습14:165-235 |
| uniform 위치 | `make_shaderProgram`에서 한 번 조회해 구조체에 저장, `< 0` 검사 | 실습26:56-59, 223-242 |
| 정점 | 평평한 `struct Vertex { float x, y, z; float nx, ny, nz; float u, v; }`. location 0 = 위치, 1 = 법선, 2 = UV. stride `sizeof(Vertex)`, 오프셋 `offsetof` | 텍스처 11~12쪽, 실습14:236-247 |
| 버퍼 | `InitBuffer()`에서 VAO 먼저 바인딩 → VBO. 도형은 `BuildCube()` 등으로 직접 생성, 한 VBO 안에서 `{first, count}` 범위로 나눠 `glDrawArrays` | GLSL2 31쪽, 실습19:296-311, 실습30:244-313 |
| 변환 | 단위행렬에서 만든 `translate * rotate * scale`의 곱(T·R·S). 피벗 회전은 `T(p)·R·T(-p)` | 좌표계1 2·25~27쪽, 실습14:322-328 |
| 계층 | 부모 행렬을 돌려주는 함수 체인(`TankModel() → MiddleModel() → …`) + `DrawCube(parent, position, size, color)` | 실습19:436-437, 543-544, 실습23:638-643 |
| 행렬 전달 | `model`, `view`, `projection`을 따로. `glUniformMatrix4fv(loc, 1, GL_FALSE, glm::value_ptr(m))`. view·projection은 장면 시작 때 한 번 | 좌표계2 17~18쪽, 실습26:257-270 |
| 카메라·투영 | `glm::lookAt(cameraPos, cameraTarget, cameraUp)`, `glm::perspective(glm::radians(fov), aspect, near, far)`, UI는 `glm::ortho`. aspect는 프레임버퍼 크기에서 | 좌표계2 8·13·14·19쪽 |
| 조명 | 프래그먼트 셰이더 Phong: `(ambient + diffuse + specular) * objectColor`. uniform `lightPos / lightColor / objectColor / viewPos / useLighting`. 법선은 `mat3(transpose(inverse(model))) * vNormal` | 조명 14~19쪽, 실습26 셰이더 |
| 조명 변화 | 색은 `lightColor` 교체, 세기는 `lightColor`에 곱, 위치는 `lightPos` 이동. 스스로 빛나는 것은 `useLighting = false` | 실습26·27·29 |
| 텍스처 | `stb_image`(`STB_IMAGE_IMPLEMENTATION`은 cpp 한 곳, `stbi_set_flip_vertically_on_load`), `InitTexture()`에서 REPEAT / LINEAR → `glTexImage2D` → `stbi_image_free`. FS는 `uniform sampler2D` + `texture()` | 텍스처 13·14·24쪽, 실습30:315-345 |
| 반투명 | `glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA)`. 불투명 먼저, 투명은 먼 것부터, 그동안 `glDepthMask(GL_FALSE)` | 텍스처 29~30쪽, 실습31:429-473 |
| 뷰포트 분할 | `glViewport` + `glScissor`로 영역마다 지우고 같은 장면을 다른 투영으로 다시 그림 | 실습22:564-625 |
| 충돌 | AABB(축별 `abs` 차 ≤ 반크기 합). 큰 dt는 `ceil(dt * 120)` 서브스텝 | 실습23:344-348, 실습21:516-518 |
| 상태 | `enum class` + 전역 상태. 목표값 접근 `Approach`, `sin(phase)` 진동, 구간 `glm::mix` 보간 | 실습24:81, 실습15:552, 실습17:484 |
| 작은 조각 여러 개 | 구조체 고정 배열(`Snow snow[420]`), 바닥에 닿으면 재배치 | 실습29:499-527 |
| 코드 모양 | `struct`와 전역 함수(클래스·네임스페이스 없음), 함수 PascalCase, 변수 camelCase, 상수 `constexpr` UPPER_SNAKE, 한국어 한 줄 주석, Allman 중괄호 | 전 실습 |

### 2.2 현재 코드와의 차이 (A 단계에서 고칠 것)

| # | 현재 | 바꿀 모양 | 파일 |
|---|---|---|---|
| A1 | `shaders/phong.*`, `shaders/ui.*` 2벌. `uModel/uViewProj/uNormalMatrix/uLightDir/…` | `shaders/vertex.glsl`, `shaders/fragment.glsl` 1벌. 2.3의 uniform 이름. UI도 같은 프로그램으로 그림(`useLighting = false`, `view = 단위행렬`, `projection = ortho`) | `shaders/*`, `render/*` |
| A2 | `class Shader`(이름 → 위치 캐시 맵) | `filetobuf / MakeShader / make_vertexShaders / make_fragmentShaders / make_shaderProgram` + `struct Uniforms` | `render/Shader.*` |
| A3 | `class Mesh` 3개(VAO 3개), `glm::vec3` 정점 | 평평한 `Vertex`, `InitBuffer()` 하나에서 큐브·사각형을 한 VBO에 넣고 범위로 그림. 바닥은 스테이지를 만들 때 월드 좌표 기준 UV로 정점을 만들어 올림(UV 반복은 좌표값 > 1 + `GL_REPEAT`) | `render/Mesh.*` |
| A4 | 방향광 `uLightDir`, `uAmbient/uSpecular` | 점광원 `lightPos`(플레이어 기준 높고 먼 곳에 둬 방향광처럼 보이게). 진행도에 따라 `lightColor` 색·세기 보간 | `render/Light.h`, 셰이더 |
| A5 | `uHighlight`, `uUnlit`, `uUvScale`, `uUvOffset` | 강조는 C++에서 `objectColor`를 섞어 전달, 발광은 `useLighting = false`, UV는 정점에 굽기 → uniform 4개 삭제 | 셰이더, `render/*`, `model/*` |
| A6 | 자체 BMP 로더 + mipmap | `stb_image` + `InitTexture()`. mipmap은 유지(2.4). `third_party/include/stb_image.h`는 실습 폴더에서 복사(완료) | `render/Texture.*`, `assets/` |
| A7 | 글자 텍스처 R8(빨강 = 불투명도), 전용 셰이더 분기 | RGBA(흰색 + 알파)로 올려 `texel.a * alpha` 식 하나로 처리(실습30·31 FS와 같은 식) | `render/Text.*` |
| A8 | `class Renderer / Camera / Game / ParticleSystem / TextCache` | 구조체 + 전역 + 함수. `DrawCube(parent, position, size, color)`, `BeginScene()`, `cameraPos / cameraTarget / cameraUp` | `render/*`, `logic/Camera.*`, `core/Game.*`, `fx/*` |
| A9 | `namespace cfg`, 익명 네임스페이스 | 전역 `constexpr` UPPER_SNAKE. 파일 안에서만 쓰는 함수는 `static` | 전 파일 |
| A10 | 람다 콜백, `Game::Frame` | 이름 있는 콜백 4개 + `InputProcess(window, dt)` → `Update(dt)` → `DrawScene()` 순서의 루프 | `main.cpp`, `core/Game.*` |
| A11 | 모델이 `Joint()` 헬퍼 + 인라인 행렬 | 부모 행렬 체인 함수(`AnimalModel() → NeckModel() → HeadModel()`), 다리는 `T(pivot) * R(angle)` 뒤에 `DrawCube` | `model/Models.cpp` |
| A12 | 충돌 판정이 조건식으로 흩어져 있음 | `OverlapXZ(centerA, halfA, centerB, halfB)` 하나로 모으고, `Update`에서 `ceil(dt * 120)` 서브스텝 | `logic/Simulation.cpp` |
| A13 | `glm::unProject` 한 줄 | 마우스 → NDC(실습14 `MousePosition` 식) → `inverse(projection * view)`를 곱해 근·원 평면 점 → 레이. "Vclip = P·V·M·v를 거꾸로"로 설명 가능하게 | `logic/Camera.cpp` |
| A14 | 효과 조각이 `std::vector` + 클래스 | `Particle particles[MAX_PARTICLES]` 고정 배열 + 수명 0이면 빈 칸(실습29 눈 방식) | `fx/Particles.*` |
| A15 | 블렌딩 순서가 UI에만 있음 | 월드에도 "불투명 전부 → 반투명(먼 것부터, `glDepthMask(GL_FALSE)`)" 단계 추가. B 단계의 물·불길·사거리 원이 쓴다 | `render/*`, `core/Game.cpp` |

### 2.3 정렬 후 셰이더 (목표 형태)

```glsl
// shaders/vertex.glsl
#version 330 core
layout (location = 0) in vec3 vPos;
layout (location = 1) in vec3 vNormal;
layout (location = 2) in vec2 vTexCoord;
out vec3 FragPos;
out vec3 Normal;
out vec2 TexCoord;
uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
void main()
{
    gl_Position = projection * view * model * vec4(vPos, 1.0);
    FragPos = vec3(model * vec4(vPos, 1.0));
    Normal = mat3(transpose(inverse(model))) * vNormal; // 비균일 스케일에서도 법선 유지(실습26)
    TexCoord = vTexCoord;
}
```

`fragment.glsl`은 실습26의 조명 식을 그대로 두고 세 가지만 더한다.

| 추가 | 내용 | 근거 |
|---|---|---|
| `uniform bool useTexture; uniform sampler2D outTexture;` | `texel = texture(outTexture, TexCoord)`를 `objectColor`에 곱함 | 텍스처 14쪽 주석(`texture() * vec4(result, 1.0)`) |
| `uniform float alpha;` | `FragColor = vec4(result, texel.a * alpha)` | 실습30·31 FS |
| `uniform vec3 fogColor; uniform float fogAmount;` | 조명 계산 뒤 거리 비율로 `mix` | **[범위 밖]** 내장 함수 `mix / clamp / distance`(GLSL1 19쪽)만 사용 |

`ambientStrength`와 `shininess`는 실습 셰이더에 상수(0.3, 128.0)로 들어 있다. 제안서가 "Phong 계수를 정한다"고 했으므로 uniform으로 빼서 `Config.h`에서 정한다. 식은 바꾸지 않는다.

### 2.4 수업 범위 밖이라 남기는 것 (설명 문서 대상)

아래는 수업에 대체 방법이 없거나 게임에 꼭 필요해서 유지한다. 전부 `docs/IMPLEMENTATION_NOTES.md`에 항목을 만든다(9장).

| 항목 | 유지하는 이유 | 수업 내용과의 연결점 |
|---|---|---|
| 소스 파일 분할(헤더) | 3천 줄이 넘어 한 파일로는 두 사람이 나눠 작업할 수 없다 | 함수·구조체 모양은 실습과 같게 유지 |
| 마우스 피킹(레이, 레이-AABB 슬랩) | 제안서 필수 기능인데 수업·실습에 없다 | 좌표 변환 파이프라인(좌표계1 14~16쪽)의 역방향, 실습14의 NDC 변환 |
| 글자 출력(Windows GDI → 텍스처) | 수업에 글자 출력이 없다. 한글 UI 필요 | 만든 뒤에는 텍스처 사각형 + 알파 블렌딩(텍스처 강의) |
| 효과음(`PlaySound`, 코드로 만든 파형) | 수업에 오디오가 없다 | 없음(그래픽스와 무관) |
| 안개 | 먼 곳을 흐려 깊이감을 준다 | GLSL 내장 함수 |
| 화면 흔들림, 카메라 지수 보간 | 피해·파괴 연출, 프레임 속도와 무관한 추적 | `lookAt`의 eye·target에 값을 더하는 것 |
| 자체 검증(`--selftest`), 자동 플레이, 화면 저장(`glReadPixels`) | 규칙을 바꿀 때마다 클리어 가능 여부를 확인 | 없음(개발 도구) |
| 저장 파일(기록·해제 스테이지) | 다시 실행해도 진행 유지 | 없음 |
| 고정 무늬용 `Hash()` | 매 프레임 같은 절벽·바위 모양 | 실습의 `Random()`을 시드 고정으로 바꾼 것 |

**mipmap (2026-12-04 사용자 확정)**: 수업은 `GL_LINEAR`만 쓰지만 꼭 그것만 쓸 필요는 없다. 바닥처럼 멀리까지 이어지는 텍스처에는 `glGenerateMipmap` + `GL_LINEAR_MIPMAP_LINEAR`를 유지하고 **[범위 밖]** 항목으로 `IMPLEMENTATION_NOTES.md`에 설명을 남긴다.

## 3. 제안서 3장 기능별 대조표

제안서의 "직접 구현할 작업"을 수업 근거와 묶은 표다. `docs/COURSE_MAP.md`의 뼈대이며 보고서 3장에 그대로 쓴다.

| 기능 (제안서) | 담당 | 수업 근거 | 현재 구현 | 정렬 작업 | 이번 확장 |
|---|---|---|---|---|---|
| 카메라·대상 선택 | 김동형 | 좌표계2 5~8쪽(`lookAt`), 14·18쪽(`perspective`), 19쪽(크기 콜백), 실습20(쿼터뷰 오프셋), 실습14(NDC 변환) | `Camera` 클래스, `unProject`, 슬랩 교차 | A8, A13 | 스테이지별 카메라 오프셋, 사거리 원 표시, 미니맵용 직교 카메라 |
| 점프·능력·규칙 | 김동형 | 지엘1 26·36~38·47쪽(입력·dt), 실습23(AABB·점프·착지), 실습21(서브스텝), 실습24(`enum class` 상태), 실습17(`glm::mix` 보간) | `Simulation.cpp`(OpenGL 호출 없음), 27개 자체 검증 | A9, A12 | 장애물 규칙표(4종), 코끼리·하마 규칙, 스테이지 전환, 튜토리얼 상태 머신 |
| 모델·모션 | 장수현 | GLSL2 31쪽(VAO/VBO), 좌표계1 25~27쪽(T·R·S), 실습19·23(계층 체인, `DrawCube(parent, …)`), 실습19(`sin(phase)`) | 상자 조합 3종, `Joint()` 헬퍼 | A3, A11 | 코끼리(3마디 코·귀·상아), 하마(입 여닫기), 불길 장벽·강 모델 |
| 셰이더·텍스처 | 장수현 | 조명 14~19쪽, 실습26(셰이더·`useLighting`), 실습27·29(색·세기), 텍스처 11~18·24쪽(stb_image, 객체별 텍스처) | 방향광 Phong, BMP 로더 | A1, A2, A4~A7 | 스테이지별 조명 색·바닥 텍스처 3종, 물 텍스처 |
| HUD·화면 전환 | 장수현 | 좌표계2 13쪽(`ortho`), 텍스처 25~31쪽(블렌딩), 실습31(배경 평면·반투명), 실습22(뷰포트 분할) | 타이틀·HUD·결과, 버튼 2종 | A1, A7, A15 | 스테이지 선택·인트로·일시정지 메뉴·별점·미니맵·튜토리얼 안내 |
| 빌드·통합 | 공동 | 지엘1 54~60쪽(설치·링크), `PracticeSettings.props` | `Stampede.sln`, `StampedeSettings.props` | — | 깨끗한 폴더에서 빌드 확인, 제출 묶음 |

제안서가 선택 기능으로 둔 OBJ 모델(실습17)은 이번에도 하지 않는다. 상자 조합으로 통일한다는 11/16 결정을 유지한다.

## 4. 추가 콘텐츠 설계

### 4.1 장애물 규칙표

장애물 4종을 한 표로 다룬다. `Simulation.cpp`는 장애물 종류마다 흩어진 조건문 대신 이 표의 "통과 방식" 네 가지만 구현한다.

| 장애물 | 맞는 동물 | 통과 방식 | 틀렸을 때 | 타지 않은 동물 |
|---|---|---|---|---|
| 균열 `Crack` | 가젤 | **도약**: 능력 지속 중에 위를 지남 | 추락, 체력 -1 | 가젤만 스스로 넘음 |
| 바위 `Rock` | 들소 | **돌진**: 능력 지속 중에 닿으면 부서짐 | 충돌, 체력 -1 | 부서질 때까지 대기 |
| 불길 장벽 `FireWall` | 코끼리 | **물 뿌리기**: Space를 누른 순간 앞쪽 `SPRAY_RANGE`(6m) 안의 불길이 꺼짐 | 화상, 체력 -1 | 꺼질 때까지 대기 |
| 강 `River` | 하마 | **헤엄**: 타고 있으면 통과(능력 불필요). 물에서는 속도 0.7배 | 물에 빠짐, 체력 -1 | 하마만 스스로 건넘 |

- 네 가지가 서로 다른 조작이다: 타이밍 맞춰 누르기(도약), 닿을 때 누르기(돌진), 닿기 전에 누르기(물 뿌리기), 미리 갈아타 두기(헤엄).
- 강의 길이(z)는 6m로 점프 사거리 5.5m보다 길다. 건너편 동물로 점프해 건너뛸 수 없다.
- 하마의 Space는 짧은 가속이다(육지·물 공통, 기존 `ABILITY_SPEED_SCALE`).
- 코끼리가 사거리 밖에서 Space를 누르면 물만 뿌리고 쿨다운이 돈다(오사용).
- 복귀할 때 타고 있을 동물은 "마지막으로 지난 장애물의 맞는 동물"로 일반화한다(`CounterAnimal(type)`).
- 피해 1회·무적·체크포인트 규칙은 그대로다. `HurtCause`에 `Fire`, `Water`를 더한다.

### 4.2 새 동물 2종

| 동물 | 모양(상자 조합) | 계층 구조 | 능력 연출 | 수치 초안 |
|---|---|---|---|---|
| 코끼리 | 회색, 가장 큼. 큰 귀 2장, 흰 상아, 굵은 다리 | 몸통 → 머리 → 코 3마디(마디마다 `T(pivot) * R`) → 귀(펄럭임) | 코를 들어 올리고 물 조각(파란 큐브)을 앞으로 뿜음. 불길은 `alpha`가 줄며 꺼짐 | 반크기 (0.7, 1.0, 1.3), 속도 2.6 |
| 하마 | 보랏빛 회색, 낮고 넓은 통 모양, 아주 짧은 다리, 큰 주둥이 | 몸통 → 머리 → 아래턱(여닫기) | 물에서는 몸이 반쯤 잠기고(`yOffset` 음수) 물보라 조각이 튐 | 반크기 (0.65, 0.6, 1.2), 속도 2.7 |

코끼리 코는 실습19 탱크(몸체 → 포탑 → 포신)와 같은 다단 계층이라 "계층 변환"을 가장 잘 보여 주는 모델이다.

### 4.3 새 장애물 2종의 화면 표현

| 장애물 | 표현 | 쓰는 수업 기법 |
|---|---|---|
| 불길 장벽 | 바닥의 숯 더미(불투명 큐브) + 반투명 주황 판 여러 겹(높이·알파가 `sin`으로 일렁임) + 불꽃 조각. 꺼지면 알파가 0으로 줄고 연기 조각만 남음 | 알파 블렌딩, `glDepthMask(GL_FALSE)`, 먼 것부터 그리기(텍스처 29~30쪽, 실습31), `useLighting = false` |
| 강 | 바닥을 0.8m 낮춘 강바닥 + 반투명 물 평면(물 텍스처, UV를 매 프레임 밀어 흐르게) + 강기슭 턱 | 텍스처 매핑, UV 반복, 블렌딩. UV 이동은 정점을 다시 올리는 방식(`GL_DYNAMIC_DRAW`, 실습14~29) |

### 4.4 스테이지

| # | 이름 | 길이 | 장애물 순서 | 새로 나오는 것 | 분위기(조명 `lightColor` 시작 → 끝, 바닥) |
|---|---|---|---|---|---|
| T | 훈련장 | 60m | 통나무 → 균열 → 바위 | 조작 전부 | 밝은 낮빛 고정, 흙 |
| 1 | 불타는 협곡 | 100m | 균열 → 바위 → 균열 → 바위 (현행 유지) | 가젤, 들소 | 따뜻한 낮빛 → 붉은빛, 흙 |
| 2 | 잿빛 숲 | 130m | 불길 → 균열 → 불길 → 바위 → 균열 → 불길 | 코끼리, 불길 장벽 | 어두운 주황 → 짙은 붉은빛, 재 덮인 땅. 벽은 불탄 나무 줄 |
| 3 | 강기슭 탈출 | 160m | 강 → 바위 → 불길 → 균열 → 강 → 바위 → 불길 | 하마, 강 (4종 혼합) | 붉은빛 → 새벽의 푸르고 밝은 빛, 젖은 풀밭 |

- 스테이지는 `StageDef` 구조체 배열로 정의한다(길이, 장애물 목록, 동물 배치, 통나무, 조명 시작·끝 색, 하늘색, 바닥 텍스처 번호, 벽 색). `STAGE_LENGTH` 상수는 `state.stageLength`로 바꾼다.
- 배치 규칙은 지금과 같다: 장애물 앞 구간에 맞는 동물이 사거리 안에 오게, 다음 구간 동물은 사거리 밖에, 통나무는 대기 자리와 복귀 지점을 피해서.
- 정확한 좌표는 작업자가 정하고, **자동 플레이 봇이 스테이지마다 무피해로 클리어하는 것**을 통과 기준으로 삼는다.
- 스테이지 3의 끝 조명을 밝게 해서 "산불에서 벗어났다"는 것을 조명만으로 보여 준다. 제안서의 "진행도에 따라 방향광 색과 세기가 바뀐다"의 확장이다.

## 5. UI/UX

### 5.1 화면 흐름

```
Title ─ 게임 시작 ─▶ (튜토리얼을 안 했으면) Tutorial ─▶ StageSelect
  │                                                        │ 스테이지 카드 클릭 / Enter
  └─ 스테이지 선택 ─────────────────────────────────────────▶ Intro(2초 카드 + 3·2·1) ─▶ Playing
Playing ─ P ─▶ 일시정지 메뉴(계속 / 다시 시작 / 스테이지 선택 / 종료)
Playing ─ 출구 ─▶ Result(성공: 별점·기록·다음 스테이지)      Playing ─ 체력 0 ─▶ Result(실패: 다시 시작)
```

`GameMode`는 `Title, StageSelect, Intro, Playing, Result`로 늘린다. 튜토리얼은 스테이지 T를 `Playing`으로 돌리면서 `state.tutorial.active`를 켠 것이다.

### 5.2 추가·개선 항목

| 우선 | 항목 | 내용 | 수업 기법 |
|---|---|---|---|
| 필수 | 스테이지 선택 | 카드 3장(이름, 잠금 여부, 최고 기록, 별). 클리어하면 다음 카드가 열림 | 직교 투영, 블렌딩 |
| 필수 | 인트로 카드 | "STAGE 2 잿빛 숲 · 새 동물 코끼리 · 새 장애물 불길" + 카운트다운 | 〃 |
| 필수 | 결과 화면 | 별 1~3개(클리어 / 남은 체력 2 이상 / 기준 시간 이내), 다음 스테이지 버튼 | 〃 |
| 필수 | 일시정지 메뉴 | 버튼 4개. 지금은 문구만 있다 | 〃 |
| 필수 | 메뉴 조작 통일 | 마우스 클릭과 방향키 + Enter 둘 다. 선택된 버튼 강조 | 콜백 입력 |
| 필수 | HUD 정리 | 탑승 동물 아이콘(색 블록), 다음 장애물까지 거리(m), 맞는 동물이면 초록·아니면 노랑 | 직교 투영 |
| 필수 | 맞는 동물 표시 | 다음 장애물에 맞는 동물 머리 위에 초록 화살표(위아래로 흔들림) | 모델 변환, `sin` |
| 필수 | 사거리 원 | 플레이어 발밑에 점프 사거리를 반투명 고리로 표시 | 월드 공간 블렌딩 |
| 필수 | 실패 이유 알림 | 사거리 밖 클릭 "너무 멀다", 쿨다운 중 Space "대기 중" 등 | — |
| 권장 | 미니맵 | 화면 오른쪽 아래 작은 뷰포트에 위에서 본 직교 투영으로 앞쪽 40m를 다시 그림 | **뷰포트 분할(실습22)** |
| 권장 | 타이틀 배경 | 직교 투영 맨 뒤에 텍스처 사각형 | 실습31 배경 평면 |

글자는 지금처럼 GDI 텍스처를 쓴다. 버튼·카드 배치는 지금처럼 창 높이 비율로 잡아 창 크기를 바꿔도 잘리지 않게 한다.

### 5.3 저장

`best_record.txt`를 `save.txt`로 바꾼다. 내용은 튜토리얼 완료 여부, 열린 스테이지 수, 스테이지별 최고 기록과 별. 자동 플레이는 저장하지 않는다(현행 유지). **[범위 밖]**

## 6. 튜토리얼

스테이지 T에서 단계별로 진행한다. 각 단계에 들어가면 게임이 멈추고 안내 패널이 뜨며, Enter나 클릭으로 닫으면 움직인다. 조건을 채우면 다음 단계로 간다.

| 단계 | 안내 | 통과 조건 | 화면 강조 |
|---|---|---|---|
| 1 조향 | "A / D로 좌우로 움직인다" | 왼쪽·오른쪽으로 각각 1m 이상 이동 | A, D 키 그림 |
| 2 피하기 | "불붙은 통나무는 피한다" | 통나무를 지나감 | 통나무 위 화살표 |
| 3 갈아타기 | "마우스로 가젤을 가리키고 클릭" | 가젤에 탑승 | 대상 동물 강조, 사거리 원 |
| 4 도약 | "균열 앞에서 Space" | 균열 통과 | 균열 앞 바닥에 "여기서 Space" 띠 |
| 5 돌진 | "들소로 갈아타고 바위에 닿기 직전 Space" | 바위 파괴 | 들소 강조 |
| 6 완료 | "준비 끝! 장애물에 맞는 동물을 미리 골라 타자" | 출구 도착 | — |

- 튜토리얼에서는 체력이 줄지 않는다. 실패하면 그 단계의 시작 지점으로 돌아가 같은 안내를 다시 보여 준다.
- 구현은 `logic/Tutorial.cpp`의 `enum class TutorialStep` 상태 머신이다(실습24 방식). `GameState`만 읽고 쓰며 OpenGL을 호출하지 않으므로 selftest로 검증한다. 패널은 `ui/Hud.cpp`가 `state.tutorial`을 읽어 그린다.
- 타이틀과 일시정지 메뉴에서 건너뛸 수 있다.
- 스테이지 2·3에서 코끼리·하마·불길·강이 처음 나올 때는 같은 패널을 한 번씩만 띄운다("첫 만남 안내").

## 7. 공용 상태 변경 (`core/GameState.h`, `core/Config.h`)

병렬 작업 전에 B0 단계에서 한 번에 넣는다. 이후 추가는 `docs/PROGRESS.md`에 알린다.

```cpp
enum class GameMode { Title, StageSelect, Intro, Playing, Result };
enum class AnimalType { Gazelle, Bison, Elephant, Hippo };
enum class ObstacleType { Crack, Rock, FireWall, River };
enum class HurtCause { None, MissedJump, Crack, Rock, Log, Fire, Water };
enum class TutorialStep { None, Steer, Dodge, Mount, Leap, Charge, Done };

struct TutorialState { bool active; TutorialStep step; bool panelOpen; float stepStartZ; float movedLeft, movedRight; };
struct SaveData { bool tutorialDone; int unlockedStages; float bestTime[3]; int bestStars[3]; };
// GameState에 추가: int stageIndex; float stageLength; float introLeft; int menuCursor; int stars;
//                  TutorialState tutorial; SaveData save; int hintsShown(비트);
// Animal에 추가: float abilityPose(코 들기·입 벌리기 0~1). Obstacle은 consumed / breakTime을 불길 꺼짐에도 재사용.
```

`Config.h` 추가 수치: `SPRAY_RANGE 6.0`, `RIVER_SPEED_SCALE 0.7`, `SWIM_DEPTH 0.5`, `AMBIENT_STRENGTH 0.3`, `SHININESS 128`, `INTRO_TIME 2.0`, 별 기준 시간(스테이지별).

## 8. 작업 순서와 오케스트레이션

> **진행 상황(2026-12-04)**: P0, A, B0, B, C 단계를 마쳤다. 남은 것은 D 단계다. 실제 분담은 계획과 조금 달랐다: 규칙 쪽 작업자가 B-1·C-1·C-2(규칙 부분)를 이어서 했고, 화면·진행 정렬(A10 포함)은 A-R이, 통합 마무리는 UI 작업자가 했다. 자세한 기록은 `docs/PROGRESS.md` 작업 로그.

### 8.1 방식

- 오케스트레이터(이 세션)가 단계를 나누고, 통합·빌드·검증·커밋을 맡는다.
- 작업자는 **Opus 5.5, 추론 강도 높음**. 한 단계에 최대 3명, 건드리는 폴더를 겹치지 않게 나눈다.
- 작업자에게 주는 것: 이 문서의 해당 절, 2장 기준표, 참고할 실습 파일 경로, 건드릴 파일 목록, 완료 조건.
- 작업자가 돌려줄 것: 바꾼 파일, 검증 결과, `COURSE_MAP.md` / `IMPLEMENTATION_NOTES.md`에 넣을 항목.
- 단계마다 통과 조건을 만족해야 다음으로 간다. 통과하면 커밋·푸시하고 `docs/PROGRESS.md`에 기록한다.

### 8.2 단계

| 단계 | 내용 | 작업자 · 파일 | 통과 조건 |
|---|---|---|---|
| **P0** 준비 (완료) | 기준 스크린샷 6장(`docs/baseline/*.png`), `refactor/course-style` 브랜치, `stb_image.h` 복사, `cfg::` 제거, 문서 2개 뼈대 | 오케스트레이터 | 기준 스크린샷 저장, selftest 통과 |
| **A-R** 화면·진행 쪽 정렬 | A1~A8, A10, A11, A14, A15 | 작업자 1(작업 트리 `course-render`): `shaders/`, `src/render/`, `src/model/`, `src/ui/`, `src/fx/`, `src/core/Game.*`, `src/main.cpp` | 빌드 경고 0, selftest 통과, 화면이 `docs/baseline/`과 같은 구도·색감 |
| **A-L** 규칙 쪽 정렬 | A8(카메라), A12, A13 + 스테이지 데이터화의 규칙 부분(`StageDef`, `stageIndex`, `stageLength`) | 작업자 2(작업 트리 `course-logic`): `src/logic/`, `src/core/GameState.h`(추가만) | selftest 27개 통과 |
| **A-C** 통합 | A9(완료: P0에서 `cfg::` 제거). 두 작업 트리 병합, 카메라 호출부 맞춤 | 오케스트레이터 | Debug·Release 경고 0, selftest 통과, 스크린샷 비교, 예외 문서 초판 |
| **B0** 스테이지 데이터화 | 7장 공용 상태, `StageDef`, `stageLength`, 스테이지별 조명·하늘·바닥 | 오케스트레이터 | 스테이지 1이 전과 똑같이 클리어됨 |
| **B-1** 규칙 | 4.1 규칙표, 코끼리·하마, 봇 일반화, selftest 추가 | 작업자 1: `src/logic/` | 새 검증 항목 통과 |
| **B-2** 모델·연출 | 4.2, 4.3, 텍스처 자산(바닥 3종·물), 스테이지별 벽 | 작업자 2: `src/model/`, `src/render/`, `src/fx/`, `assets/`, `tools/` | 시험 장면 스크린샷 |
| **B-3** UI/UX | 5장 필수 항목 | 작업자 3: `src/ui/`, 메뉴 입력 | 화면별 스크린샷, 창 크기 3종 |
| **C-1** 스테이지 2·3 배치 | 4.4 좌표, 난이도 | 작업자 1: `src/logic/Stage.cpp` | 봇이 3개 스테이지 무피해 클리어 |
| **C-2** 튜토리얼 | 6장 | 작업자 2: `src/logic/Tutorial.*`, `src/ui/` | 튜토리얼 봇 통과, 실패 복귀 검증 |
| **C-3** 통합 | 상태 전환, 저장, 첫 만남 안내, 효과음 연결, 미니맵(권장) | 오케스트레이터: `src/core/` | 타이틀부터 스테이지 3 결과까지 자동 진행 |
| **D-1** 점검 | 사람 손 플레이, 코드 리뷰(`/code-review`), 깨끗한 폴더 빌드, 다른 PC 실행 | 사용자 + 오케스트레이터 | 10장 점검표 |
| **D-2** 제출물 | 제출 묶음, `docs/AI_LOG.md`. 보고서·발표자료는 **사용자가 양식과 함께 따로 지시하면** 시작 | 오케스트레이터 + 사용자 검토 | 11장 |

A-R과 A-L은 폴더가 겹치지 않아 동시에 돌린다. B-1·B-2·B-3도 마찬가지다. C-1은 B-1이, C-2는 B-3이 끝나야 시작한다.

### 8.3 일정

| 날짜 | 할 일 | 끝났을 때의 상태 |
|---|---|---|
| 12/4 (금) | P0 → A-R ∥ A-L → A-C → B0 | 수업 방식으로 정렬된 코드로 스테이지 1이 그대로 동작 |
| 12/5 (토) 오전 | B-1 ∥ B-2 ∥ B-3 | 새 동물·장애물·화면이 각각 동작 |
| 12/5 (토) 오후 | C-1 ∥ C-2 → C-3 | 튜토리얼 + 3개 스테이지가 한 번에 이어짐. **밤에 기능 동결** |
| 12/6 (일) 오전 | D-1 | 오류 수정만 |
| 12/6 (일) 오후 | D-2(제출 묶음, 보고서·발표자료는 지시를 받은 뒤), 제출 | — |

### 8.4 밀릴 때 빼는 순서

1. 미니맵, 타이틀 배경
2. 스테이지 선택 화면(결과 화면의 "다음 스테이지" 버튼으로만 진행)
3. 스테이지 3의 분위기 연출(배치만 두고 스테이지 2 테마 재사용)
4. 하마와 강(동물·장애물 1종씩만 추가, 스테이지 3은 3종 혼합)

A 단계가 12/4 안에 통과 조건을 못 채우면 화면 쪽(A1~A7, A11: 채점자가 직접 보는 셰이더·버퍼·텍스처·변환)만 병합하고, 클래스 → 함수 전환(A8~A10)은 그만둔다. 그 경우 "구조는 파일 분할과 함께 범위 밖"으로 문서에 적는다.

끝까지 지킬 것: 수업 방식 셰이더·버퍼·텍스처, 코끼리 + 불길 장벽, 스테이지 2, 튜토리얼, 설명 문서 2개.

## 9. 설명 문서 (나중에 질문받을 때 답할 자료)

### 9.1 `docs/COURSE_MAP.md` — 수업 근거 대조표

기능마다 한 줄: `기능 | 코드 위치(파일:함수) | 강의자료 쪽 | 실습 번호 | 수업 코드와 다른 점`. 3장 표를 함수 단위로 풀어 쓴 것이다. 보고서와 발표의 "적용한 그래픽스 기술" 부분에 그대로 옮긴다.

### 9.2 `docs/IMPLEMENTATION_NOTES.md` — 범위 밖 구현 설명

2.4의 항목마다 아래 틀로 쓴다.

```
## 항목 이름
- 무엇을 하는가: 한두 문장
- 왜 수업 방식으로 안 되는가
- 동작 순서: 1) … 2) … 3) …  (식이 있으면 식과 각 기호의 뜻)
- 코드 위치: 파일:함수
- 수업 내용과 닿는 부분
- 받을 만한 질문과 답: Q … / A …  (3개 이상)
- 직접 확인하는 방법: 어떤 키·옵션으로 무엇을 보면 되는가
```

피킹을 예로 들면 "마우스 픽셀 → NDC → 역행렬 → 동차 나눗셈 → 레이 → 축마다 들어가는 t·나가는 t 비교" 순서와 "왜 w로 나누는가", "겹친 동물은 어느 쪽이 선택되는가", "창 크기가 바뀌면 무엇이 달라지는가" 같은 질문을 적는다.

수업 방식으로 쓴 부분도 담당자가 설명할 수 있어야 하므로, 새로 넣는 기능(코끼리 코 계층, 불길 블렌딩 순서, 미니맵 뷰포트)은 `COURSE_MAP.md`에 "한 줄 원리"를 함께 적는다.

**규칙: 기능을 넣은 작업자가 그 자리에서 두 문서의 항목을 쓴다. 문서 항목이 없으면 그 단계는 통과가 아니다.**

### 9.3 `docs/AI_LOG.md`

제안서 4장이 약속한 AI 활용 기록 3~5건(사용 도구, 요청 요약, 채택·수정 판단, 검증 결과). 이번 확장에서 실제로 있었던 일을 D-2에서 정리한다. 후보: 수업 방식 정렬 전후 스크린샷 비교로 조명 차이를 잡은 일, 봇으로 배치 오류를 찾은 일.

## 10. 검증

| 종류 | 방법 | 기준 |
|---|---|---|
| 규칙 | `bin/Release/Stampede.exe --selftest` | 기존 27개 + 아래 추가 항목 모두 통과, 종료 코드 0 |
| 화면 | `--autoplay --shot <초> <파일> --exit-after <초>`. 스테이지 지정 옵션 `--stage <번호>` 추가 | 단계마다 스크린샷을 직접 보고 확인 |
| 빌드 | Debug·Release x64 MSBuild | 경고 0 |
| 제출 상태 | 새 폴더에 `git clone` 후 빌드·실행 | 추가 설치 없이 실행 |
| 사람 손 | 12/6 오전 사용자 플레이 | 아래 목록 |

selftest에 더할 항목:

- 스테이지 1·2·3과 튜토리얼을 봇이 무피해로 클리어
- 불길: 코끼리 물 뿌리기로 꺼짐 / 사거리 밖에서 누르면 안 꺼짐 / 다른 동물로 닿으면 체력 -1(한 번만)
- 강: 하마로 통과 / 다른 동물로 들어가면 체력 -1(한 번만) / 강 건너편 동물로는 점프 시작이 안 됨
- 복귀: 불길·강을 지난 뒤 피해를 받으면 맞는 동물을 타고 그 뒤에서 복귀
- 스테이지 전환: 다음 스테이지로 넘어가면 체력·쿨다운·체크포인트가 초기화, 길이·장애물 수가 정의와 일치
- 튜토리얼: 단계 조건을 채우기 전에는 다음으로 넘어가지 않음, 실패해도 체력 유지
- 저장: 클리어하면 다음 스테이지가 열리고 별·기록이 더 좋은 값으로만 갱신

사람 손으로 볼 것(자동 검증이 못 하는 것): 실제 마우스 클릭 점프, 메뉴 클릭과 방향키, 창 크기를 바꾼 상태의 UI·조준, 효과음, 반투명 물·불길이 겹칠 때의 모습, 튜토리얼 문구가 읽히는지, 난이도.

## 11. 제출물 (12/6)

| 제출물 | 내용 | 만드는 방법 |
|---|---|---|
| 솔루션·소스·셰이더·리소스 | `Stampede.sln`, `src/`, `shaders/`, `assets/`, `third_party/`, 실행 방법 | 새 폴더 clone → `bin/`, `build/`, `.git` 빼고 압축. 압축을 풀어 빌드되는지 확인 |
| 최종 보고서 | 개요, 조작법, 구현 기능과 **수업 기술 대조표**(`COURSE_MAP.md`), 범위 밖 구현 요약, 역할 분담, AI 활용 기록, 일정 대비 결과, 스크린샷 | **사용자가 양식·분량을 따로 지시할 때까지 시작하지 않는다.** 재료(`COURSE_MAP.md`, `IMPLEMENTATION_NOTES.md`, `AI_LOG.md`, 스크린샷)는 그 전에 갖춰 둔다 |
| 발표자료 | 게임 소개 → 시연 → 기술(계층 변환·조명·텍스처·블렌딩·뷰포트·피킹) → 역할 → 어려웠던 점 | 보고서와 같이 사용자 지시를 기다린다. 시연용 스크린샷은 C-3·D-1에서 미리 저장 |

## 12. 위험

| 위험 | 대응 |
|---|---|
| 정렬(A 단계) 중 화면이 달라지거나 규칙이 깨짐 | 별도 브랜치에서 진행, 기준 스크린샷과 selftest로 비교, 8.4의 축소 기준 |
| 조명 식을 수업 식으로 바꾸면 밝기·하이라이트가 달라짐 | `AMBIENT_STRENGTH`, `SHININESS`, `lightColor` 세기로 맞춤. 식은 바꾸지 않음 |
| 이틀에 범위가 큼 | 8.4 순서로 덜어냄. 12/5 밤 이후 기능 추가 금지 |
| 병렬 작업자가 공용 헤더를 동시에 고침 | 7장 변경은 B0에서 한 번에. 이후는 오케스트레이터만 수정 |
| 반투명이 겹쳐 순서가 틀려 보임 | 반투명 목록을 카메라 거리로 정렬해 한 곳에서 그림(A15) |
| 설명할 수 없는 코드가 늘어남 | 9장 규칙(문서 없으면 미통과), 새 기능은 가능한 한 2.1의 방식만 사용 |
| 다른 PC에서 실행 안 됨 | 기존 과제(`/MD` 런타임). D-1에서 재배포 패키지 동봉 여부 결정 |

## 13. 확정 사항 (2026-12-04 사용자 확인)

| # | 항목 | 확정 내용 |
|---|---|---|
| 1 | 새 동물·장애물 조합 | **코끼리 + 불길 장벽, 하마 + 강** (4장 그대로) |
| 2 | A 단계 범위 | **클래스·네임스페이스까지 실습 모양으로 전환**(A1~A15 전부). 12/4 안에 통과 조건을 못 채울 때의 축소 기준은 8.4를 따른다 |
| 3 | 보고서·발표자료 | 양식·분량은 사용자가 **나중에 따로 지시**한다. 그 전에는 초안도 만들지 않고 재료만 준비한다 |
| 4 | 장수현 담당 폴더 | `render/`, `model/`, `ui/`도 **함께 고친다**. 바꾼 내용은 `docs/PROGRESS.md`와 `COURSE_MAP.md`에 남겨 담당자가 설명할 수 있게 한다 |

| 5 | mipmap | `GL_LINEAR`만 쓰지 않아도 된다. **mipmap 유지**, 범위 밖 항목으로 설명을 남긴다 |
