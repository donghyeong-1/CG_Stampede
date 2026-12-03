# 수업 근거 대조표 (COURSE_MAP)

> 기능마다 "어느 강의자료·실습의 방식으로 구현했는가"를 적는다. 틀과 규칙은 `plan_final.md` 9.1.
> 강의자료 쪽 번호는 PDF 쪽 번호(= 슬라이드 하단 번호), 실습 번호는 `C:\code\study\2-2\CG\실습3-9\실습NN`.
> 기능을 넣거나 고친 작업자가 자기 구역에 줄을 추가한다. 다른 구역은 건드리지 않는다.

열: `기능 | 코드 위치(파일:함수) | 강의자료 쪽 | 실습 | 한 줄 원리 | 수업 코드와 다른 점`

## 1. 창·메인 루프·입력 (`src/main.cpp`, `src/core/`)

| 기능 | 코드 위치 | 강의자료 | 실습 | 한 줄 원리 | 수업 코드와 다른 점 |
|---|---|---|---|---|---|
| 창·컨텍스트 초기화 | `src/main.cpp:main` | 지엘1 17쪽 | 실습14 main | `glfwInit` → 3.3 Core 힌트 3줄 → `glfwCreateWindow` → `glfwMakeContextCurrent` → `glewExperimental = GL_TRUE; glewInit()`. 실패하면 정리 후 `return -1` | 실패 원인을 `std::cerr`로 한 줄 출력한다. 실행 옵션(`--selftest` 등)을 먼저 읽는다 |
| 준비 순서 | `src/main.cpp:main` | GLSL2 6~9쪽 | 실습14·26·30 main | `make_vertexShaders(); make_fragmentShaders(); shaderProgramID = make_shaderProgram(); InitBuffer(); InitTexture();` 뒤에 `InitGame()`(실습의 `ResetBox()` 자리) | 같음 |
| 메인 루프 | `src/main.cpp:main` | 지엘1 47쪽 | 실습14:125-136 | `glfwPollEvents` → dt(`min(…, 0.1)`) → `InputProcess(window, dt)` → `Update(dt)` → `DrawScene()` → `glfwSwapBuffers` | 검증용 화면 저장(`--shot`)과 종료 시각(`--exit-after`) 검사가 `glfwSwapBuffers` 바로 앞에 들어간다 |
| 누르고 있는 키(조향) | `src/core/Game.cpp:InputProcess` | 지엘1 26·36~42쪽 | 실습14·29 `InputProcess` | 매 프레임 `glfwGetKey(window, GLFW_KEY_A/D)`가 `GLFW_PRESS`인지 보고 −1~+1 값을 만든다 | 값을 바로 움직이지 않고 `gameState.player.steerInput`에 넣어 규칙(`StepSimulation`)이 쓴다. 화살표 키도 받는다 |
| 한 번 누르는 키 | `src/core/Game.cpp:KeyCallback` | 지엘1 26·36~42쪽 | 실습14 `KeyCallback` | `action == GLFW_PRESS`일 때만, 화면 상태(`GameMode`)별 `switch`로 시작·일시정지·능력·재시작·종료 | 같은 키가 화면 상태에 따라 다른 일을 한다(Title의 Enter = 시작, Playing의 R = 재시작) |
| 마우스 클릭 | `src/core/Game.cpp:MouseButtonCallback` | 지엘1 36~42쪽 | 실습14 | 왼쪽 버튼 `GLFW_PRESS`에서 Playing이면 조준한 동물로 점프(`StartJump`), 아니면 버튼 판정(`HitButton`) | 조준 대상은 피킹(범위 밖, 규칙 구역)이 미리 골라 둔다 |
| 커서 위치 | `src/core/Game.cpp:CursorPosCallback` | 지엘1 36~42쪽 | 실습14 `MousePosition` | 창 좌표 × (프레임버퍼 크기 / 창 크기)로 프레임버퍼 픽셀로 바꿔 저장한다 | 실습은 바로 NDC로 바꾸지만, 여기서는 UI와 피킹이 함께 쓰도록 픽셀(좌상단 원점)로 둔다. DPI 배율이 달라도 맞는다 |
| 창 크기 변경 | `src/core/Game.cpp:FramebufferSizeCallback` | 좌표계2 19쪽 | 실습26·30 `FramebufferSizeCallback` | `glViewport(0, 0, w, h)` 후 크기를 저장해 투영 aspect와 UI 배치에 쓴다 | 크기를 최소 1로 고정해 창을 최소화해도 0으로 나누지 않는다 |
| 화면 상태 | `src/core/Game.cpp`(전역 `gameState`), `src/core/GameState.h:GameMode` | — | 실습24:81 | `enum class GameMode { Title, Playing, Result }` + 전역 상태 하나 | 상태 구조체는 규칙 쪽과 함께 쓰므로 `GameState.h`에 따로 있다 |
| 리소스 경로 | `src/core/Platform.cpp:AssetPath` | — | 실습14 `AssetPath` | 실행 파일 폴더 → 작업 폴더 순으로 셰이더·텍스처를 찾는다 | 실습의 `__FILE__` 폴더 후보는 뺐다(빌드 후 복사로 실행 파일 옆에 항상 있다) |

## 2. 셰이더·버퍼·텍스처·조명 (`shaders/`, `src/render/`)

| 기능 | 코드 위치 | 강의자료 | 실습 | 한 줄 원리 | 수업 코드와 다른 점 |
|---|---|---|---|---|---|
| 셰이더 파일 1벌 | `shaders/vertex.glsl`, `shaders/fragment.glsl` | GLSL1 21~22쪽 | 전 실습 | `#version 330 core`, 정점 셰이더는 `projection * view * model * vec4(vPos, 1.0)` | 월드와 UI를 같은 프로그램으로 그린다(`IMPLEMENTATION_NOTES.md` "단일 셰이더로 UI까지") |
| 셰이더 읽기·컴파일·링크 | `src/render/Shader.cpp:filetobuf`, `MakeShader`, `make_vertexShaders`, `make_fragmentShaders`, `make_shaderProgram` | GLSL2 6~9쪽 | 실습14:165-235, 실습26 | 파일 → 문자열 → `glShaderSource/glCompileShader`(실패 로그 `std::cerr`) → `glAttachShader/glLinkProgram` → `glDeleteShader` | 파일 이름이 `shaders/` 폴더 아래다 |
| uniform 위치 저장 | `src/render/Shader.h:Uniforms`, `Shader.cpp:make_shaderProgram` | 좌표계2 17~18쪽 | 실습26:56-59, 223-242 | 링크 직후 `glGetUniformLocation`을 한 번씩 불러 구조체에 저장하고, `< 0`이면 `uniform missing: 이름`을 출력 | 15개(실습26의 8개 + `useTexture, outTexture, alpha, ambientStrength, shininess, fogColor, fogAmount`). 없어도 프로그램을 지우지 않고 경고만 한다 |
| 정점 구조 | `src/render/Renderer.h:Vertex`, `Renderer.cpp:InitBuffer` | 텍스처 11~12쪽 | 실습14:236-247, 실습30 | `struct Vertex { float x, y, z; float nx, ny, nz; float u, v; }`, location 0/1/2, stride `sizeof(Vertex)`, 오프셋 `offsetof` | 색은 정점이 아니라 `objectColor` uniform으로 준다(실습26과 같음) |
| 한 VBO를 범위로 나눠 그리기 | `src/render/Renderer.cpp:InitBuffer`, `BuildCube`, `BuildQuad`, `DrawShape` | GLSL2 31쪽 | 실습19:296-311, 실습30:244-313 | VAO 먼저 바인딩 → VBO 하나에 육면체 36개·사각형 6개·바닥 정점을 이어 붙이고 `DrawRange{first, count}`로 `glDrawArrays` | 실습30의 `Face{first, count}`와 같은 구조체를 `DrawRange`라 부른다 |
| 육면체 | `src/render/Renderer.cpp:BuildCube` | 조명 14~19쪽(법선) | 실습26·30 `BuildCube` | 꼭짓점 8개와 면마다 반시계 순서 4개 → 삼각형 2개. 법선 = 두 변의 외적 | 같음(실습30의 꼭짓점·면 순서를 그대로 썼다) |
| 바닥(월드 좌표 UV) | `src/render/Renderer.cpp:BuildFloor`, `DrawFloor`, `src/model/Scene.cpp:BuildStageWorld` | 텍스처 13·14쪽 | 실습30 | 바닥 조각 정점을 월드 좌표 그대로 만들고 UV = (x, z) / `FLOOR_TILE_METERS`. 1을 넘는 UV는 `GL_REPEAT`로 반복 | 스테이지를 만들 때 VBO를 다시 올린다. 균열·강 자리를 비워 조각이 나뉘어도 무늬가 이어진다 |
| 행렬 전달 | `src/render/Renderer.cpp:BeginScene`, `DrawShape` | 좌표계2 17~18쪽 | 실습26:257-270 | `view`·`projection`은 장면 시작 때 한 번, `model`은 물체마다 `glUniformMatrix4fv(loc, 1, GL_FALSE, glm::value_ptr(m))` | 같음 |
| UI 직교 투영 | `src/render/Renderer.cpp:BeginUi`, `DrawUiQuad` | 좌표계2 8·13·14쪽 | 실습26·30(`glm::ortho`) | `projection = glm::ortho(0, w, h, 0, -1, 1)`, `view = 단위행렬`, `model = T(x, y, 0) * S(w, h, 1)` × 단위 사각형 | bottom/top을 뒤집어 좌상단이 (0, 0)인 픽셀 좌표로 쓴다 |
| Phong 조명 | `shaders/fragment.glsl` | 조명 14~19쪽 | 실습26 fragment.glsl | `(ambient + diffuse + specular) * objectColor`, `ambient = ambientStrength * lightColor`, `diffuse = max(dot(N, L), 0) * lightColor`, `specular = pow(max(dot(V, R), 0), shininess) * lightColor` | 실습의 상수 0.3·128을 uniform(`AMBIENT_STRENGTH = 0.33`, `SHININESS = 64`, `Config.h`)으로 뺐다. 텍스처 색을 곱하고 마지막에 안개를 섞는다 |
| 법선 변환 | `shaders/vertex.glsl` | 조명 14~19쪽 | 실습26 vertex.glsl | `Normal = mat3(transpose(inverse(model))) * vNormal` — 비균일 크기에서도 법선이 면에 수직 | 같음 |
| 광원 위치(방향광처럼) | `src/render/Light.h:LightForProgress` | 조명 14~19쪽 | 실습26·29 `LightPosition` | 점광원 `lightPos`를 카메라 초점에서 (−0.4, 1, −0.3) 방향으로 `LIGHT_DISTANCE = 300` m 떨어진 곳에 둔다. 멀리 있으니 장면 어디서나 거의 같은 방향에서 빛이 온다 | 광원이 카메라 초점을 따라 움직인다(실습은 고정 또는 공전) |
| 조명 색·세기 변화(스테이지별) | `src/render/Light.h:LightForProgress`, `src/core/Game.cpp:DrawScene` | 조명 14~19쪽 | 실습27·29 | 진행도 t로 `lightColor = mix(stage.lightStart, stage.lightEnd, t) * mix(0.96, 0.82, t)`. 색은 스테이지 정의(`StageDef`)에서 읽는다 | 실습은 키로 바꾸고, 여기서는 진행도와 스테이지로 바뀐다(잿빛 숲은 어두운 주황, 강기슭은 끝이 새벽빛) |
| 스스로 빛나는 면 | `src/render/Renderer.cpp:DrawGlowCube` | 조명 14~19쪽 | 실습26(`useLighting`) | `useLighting = false`면 조명 계산 없이 `objectColor` 그대로 | 같음. 불꽃·숯불·균열 불빛·결승선에 쓴다 |
| 텍스처 읽기 | `src/render/Texture.cpp:InitTexture`, `LoadTexture`(`floorTextures[3]`, `waterTexture`) | 텍스처 13·14·24쪽 | 실습30:315-345 | `stbi_set_flip_vertically_on_load(1)` → `stbi_load(…, STBI_rgb_alpha)` → `glTexImage2D(GL_RGBA8)` → `GL_REPEAT` → `stbi_image_free`. 실패하면 `stbi_failure_reason()` 출력 | mipmap 사용(`IMPLEMENTATION_NOTES.md` "mipmap"). 파일이 없으면 코드로 만든 체크 무늬로 대신한다. `STB_IMAGE_IMPLEMENTATION`은 `Texture.cpp` 한 곳 |
| 텍스처·알파 섞기 | `shaders/fragment.glsl` | 텍스처 14쪽 | 실습30·31 fragment.glsl | `useTexture`면 `texel = texture(outTexture, TexCoord)`, 색 = `objectColor * texel.rgb`, `FragColor.a = texel.a * alpha` | 실습은 텍스처 색만 쓰고, 여기서는 `objectColor`를 곱한다(글자 색을 바꾸기 위해) |
| 반투명 그리기 순서 | `src/render/Renderer.cpp:DrawTransparentCube`, `DrawTransparentObjects`, `src/core/Game.cpp:DrawScene` | 텍스처 29~30쪽 | 실습31:429-473 | 불투명 전부 → 반투명을 카메라에서 먼 것부터 정렬, `glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA)`, 그동안 `glDepthMask(GL_FALSE)`, 육면체는 뒷면(`GL_FRONT` 컬링) → 앞면 순 | 불길 판(`DrawTransparentCube`, 발광)과 물 평면(`DrawTransparentQuad`, 텍스처)을 한 목록에 모아 중심까지 거리로 정렬한다. 얇은 물 평면은 컬링을 끄고 한 번만 그린다 |
| 깊이 검사·뒷면 제거 | `src/render/Renderer.cpp:BeginScene` | — | 실습14·30 | `glEnable(GL_DEPTH_TEST)`, `glEnable(GL_CULL_FACE); glCullFace(GL_BACK)`, 매 프레임 `glClear(COLOR | DEPTH)` | 하늘색(안개색)으로 지운다 |
| 스테이지별 바닥 텍스처 | `src/model/Scene.cpp:DrawWorld` → `src/render/Renderer.cpp:DrawFloor(textureIndex)` | 텍스처 13·14쪽 | 실습30(면마다 다른 텍스처) | 같은 바닥 정점에 `glBindTexture`만 바꿔 흙(0)·재(1)·풀밭(2) 그림을 입힌다 | 그림은 `tools/make_ground_texture.py`로 코드로 만든 이음매 없는 BMP |
| 하늘·안개 색(스테이지별) | `src/render/Renderer.cpp:BeginScene(…, background)`, `src/model/Scene.cpp:WorldSkyColor` | — | 실습26 `BeginScene(…, background)` | `glClearColor(background)`로 지우고 같은 색을 `fogColor`로 넘겨 먼 물체가 하늘에 녹아들게 한다 | 실습26의 `background` 인자와 같은 모양. 안개는 범위 밖 항목 |
| 물 평면(텍스처 + 블렌딩 + UV 이동) | `src/model/Models.cpp:DrawRiver` → `src/render/Renderer.cpp:DrawTransparentQuad`, `DrawQuadItem` | 텍스처 13·14·29~30쪽 | 실습30(텍스처), 실습31(블렌딩), 실습26(`GL_DYNAMIC_DRAW`) | 네 꼭짓점의 UV = 월드 (x, z) / 3 + (시간 × 0.25, 0). 매 프레임 정점 6개를 동적 버퍼에 `glBufferData(GL_DYNAMIC_DRAW)`로 다시 올려 무늬가 흐르게 하고, `alpha = 0.62`로 강바닥과 잠긴 하마가 비친다 | 반투명 목록에 "텍스처 사각형"을 넣을 수 있게 넓혔다(`IMPLEMENTATION_NOTES.md` "반투명 텍스처 사각형") |
| 스스로 빛나는 반투명(불길 판) | `src/render/Renderer.cpp:DrawTransparentCube(…, lit = false)` | 조명 14~19쪽, 텍스처 29~30쪽 | 실습26(`useLighting`), 실습31 | 반투명 목록 항목마다 `useLighting`을 따로 저장해 불길 판은 조명 없이 색 그대로, 블렌딩으로 뒤가 비친다 | — |

## 3. 모델·모션·효과 (`src/model/`, `src/fx/`)

| 기능 | 코드 위치 | 강의자료 | 실습 | 한 줄 원리 | 수업 코드와 다른 점 |
|---|---|---|---|---|---|
| 부모 행렬을 받는 육면체 | `src/render/Renderer.cpp:DrawCube` | 좌표계1 2·25~27쪽 | 실습19:533, 실습23:319 | `model = parent * T(position) * S(size)` — 오른쪽부터 적용: 단위 육면체를 늘리고 → 옮기고 → 부모 좌표계에 붙인다 | 실습은 정점을 복사해 색을 칠하지만, 여기서는 VBO의 육면체 범위를 그대로 그리고 색은 uniform으로 준다. `vp` 인자 대신 `view/projection`을 장면 시작 때 넘긴다 |
| 부모 행렬 체인(가젤 목·머리·뿔) | `src/model/Models.cpp:AnimalModel` → `GazelleNeckModel` → `GazelleHeadModel` → `GazelleHornModel` | 좌표계1 25~27쪽 | 실습19:429-462(`TankModel → MiddleModel → UpperModel → GunModel`) | 자식 함수가 부모 함수의 행렬에 `T(관절) * R(각도)`를 곱해 돌려준다. 몸통이 움직이면 목·머리·뿔이 함께 따라간다 | 동물이 여러 마리라 함수가 `const Animal &`를 인자로 받는다 |
| 다리 흔들기 | `src/model/Models.cpp:LegModel`, `DrawLeg` | 좌표계1 25~27쪽 | 실습23:638-643(`DrawRobot`의 팔·다리) | `parent * T(pivot) * R(angle, X)` 뒤에 `DrawCube(…, {0, -길이/2, 0}, …)` — 육면체를 내려 피벗이 윗면에 오게 한다 | 원숭이 팔다리도 같은 함수로 그린다 |
| 달리기 모션 | `src/model/Models.cpp:DrawGazelle`, `DrawBison` | — | 실습15:552(`sin(phase)`) | 다리 각도 = `sin(legPhase) * 38°`(들소 30°), 대각선 다리끼리 같은 부호 | 위상은 규칙 쪽이 속도에 맞춰 늘린다 |
| 바위 파편 | `src/model/Models.cpp:DrawRockWall` | 좌표계1 25~27쪽 | 실습21·23 | `T(center) * R(yaw, Y) * R(spin, X)`. 부서진 뒤에는 중심 = 처음 위치 + v·t − ½·9.8·t², 크기는 1.4초 동안 0으로 | 모양은 `Hash()` 고정 무늬(범위 밖)로 정한다 |
| 그을린 나무 가지 | `src/model/Models.cpp:TreeModel`, `BranchModel`, `DrawBurntTree` | 좌표계1 25~27쪽 | 실습19 | `tree * T(줄기 높이) * R(yaw, Y) * R(tilt, X)` 뒤에 가지 육면체 | — |
| 조준·능력 강조 | `src/model/Models.cpp:Highlight` | 조명 14~19쪽 | 실습26(`objectColor`) | C++에서 `objectColor = mix(색, 노랑, 강조 × 0.45)`로 바꿔 넘긴다. 조명은 그 색에 그대로 적용된다 | 예전에는 셰이더에서 조명 뒤에 섞었다(`uHighlight` 삭제) |
| 효과 조각 고정 배열 | `src/fx/Particles.cpp:particles`, `Add`, `UpdateParticles`, `DrawParticles` | — | 실습29:499-527(`Snow snow[420]`) | `Particle particles[MAX_PARTICLES = 1500]`, 수명(`life`)이 0 이하면 빈 칸. 새 조각은 빈 칸을 찾아 넣고, 빈 칸이 없으면 버린다 | 실습은 바닥에 닿으면 바로 다시 배치하지만, 여기서는 수명이 끝나면 빈 칸으로 두고 불·연기·먼지마다 새로 채운다 |
| 효과 조각 움직임·모양 | `src/fx/Particles.cpp:UpdateParticles`, `DrawParticles` | 좌표계1 25~27쪽 | 실습17:484(`glm::mix`), 실습29 | 속도 += 위쪽 가속·감쇠, 위치 += 속도 × dt. 색·크기는 수명 비율로 `glm::mix`, 행렬은 `T(위치) * R(회전각, 조각 축)` | 사라질 때 투명해지는 대신 크기가 0으로 줄어든다(블록 느낌 유지) |
| 불꽃·불티 발광 | `src/fx/Particles.cpp:DrawParticles` → `DrawGlowCube` | 조명 14~19쪽 | 실습26(`useLighting = false`) | 불꽃은 조명과 무관하게 밝아야 하므로 조명을 끄고 색 그대로 | — |
| 코끼리 코 계층(3마디) | `src/model/Models.cpp:ElephantHeadModel` → `TrunkModel(animal, 0~2)` | 좌표계1 25~27쪽 | 실습19:429-462(몸체 → 포탑 → 포신) | 마디 k의 행렬 = (k = 0이면 머리, 아니면 마디 k−1의 행렬) × `T(앞 마디 끝) * R(각도, X)`. 각도는 `mix(늘어뜨린 각, 든 각, abilityPose)`라 코를 들면 세 마디가 차례로 굽어 끝이 앞·위를 향한다(합 −42° → −115°) | 자식 함수가 자기 번호를 하나 줄여 부모를 부르는 재귀 체인. 코끝 위치·방향은 같은 행렬에 (0, −길이, 0)을 곱해 구한다(`ElephantTrunkTip`) |
| 코끼리 귀 펄럭임·상아 | `src/model/Models.cpp:ElephantEarModel`, `ElephantTuskModel` | 좌표계1 25~27쪽 | 실습15(`sin(phase)`), 실습23 | 귀 = 머리 × `T(머리 옆면) * R(−side × (14 + 14·sin(2·legPhase)), Y)` — 앞 가장자리를 경첩으로 바깥으로 벌어졌다 닫힌다. 상아 = 머리 × `T(입가) * R(−25°, X)` | 좌우를 `side = ±1`로 한 함수에서 처리 |
| 코끼리·하마 다리 | `src/model/Models.cpp:DrawElephant`, `DrawHippo` → `LegModel`, `DrawLeg` | 좌표계1 25~27쪽 | 실습23:638-643 | 기존 다리와 같은 `T(pivot) * R(sin(legPhase) × 각, X)`. 코끼리 22°, 하마 25°, 대각선 다리끼리 같은 부호 | 코끼리 발톱은 다리 행렬에 붙은 작은 육면체 |
| 하마 아래턱 여닫기 | `src/model/Models.cpp:HippoHeadModel` → `HippoJawModel` | 좌표계1 25~27쪽 | 실습19·23 | 아래턱 = 머리 × `T(턱 경첩) * R(abilityPose × 40°, X)`. 턱에 붙은 입속(분홍)·아래 송곳니도 함께 돈다. 머리도 `abilityPose × −8°`만큼 들린다 | 몸통 → 머리 → 턱 3단 체인 |
| 헤엄치는 하마 | `src/model/Scene.cpp:DrawWorld`, `src/model/Models.cpp:AnimalModel` | 좌표계1 25~27쪽 | — | 규칙이 정한 `yOffset = −SWIM_DEPTH`만큼 몸통 행렬을 내려, 물 평면(y = 0.1) 아래 부분이 반투명 물 너머로 보인다 | — |
| 불길 장벽 블렌딩 순서 | `src/model/Models.cpp:DrawFireWall` → `DrawTransparentCube(…, lit = false)`, `src/render/Renderer.cpp:DrawTransparentObjects` | 텍스처 29~30쪽 | 실습31:429-473 | 숯 더미·통나무(불투명)를 먼저 그리고, 불길 판 3겹 × 6칸(+ 혀 모양 불꽃)은 목록에 넣었다가 카메라에서 먼 것부터 `glDepthMask(GL_FALSE)`로 섞는다. 판의 높이·알파 = 기본값 × (0.8 + 0.2·sin(위상)), 꺼지면 `(stateTime − breakTime) / 0.6`만큼 둘 다 0으로 | 칸마다 박자가 다른 `sin`으로 일렁인다 |
| 강바닥·강기슭 | `src/model/Models.cpp:DrawRiver` | 좌표계1 25~27쪽 | 실습19(바닥 육면체) | 바닥을 비운 자리에 0.8 m 낮은 강바닥 육면체, 바닥 아래로 앞뒤 둑 벽, 둑 가장자리에 낮은 턱과 돌 | — |
| 숲 모양 벽(스테이지 2) | `src/model/Models.cpp:MakeWallBlock(…, WallStyle::Forest)`, `DrawCanyonWalls`, `CanyonFireSpots` | 좌표계1 25~27쪽 | 실습19 | 절벽 높이를 낮추고(0.5~1.0 m) 덩어리마다 키 큰(2.6~4.2 m) 불탄 나무 3그루를 세운다. 불붙은 나무 위치는 그리기와 불꽃 방출이 같은 함수에서 얻는다 | 지금은 재 바닥(텍스처 1번) 스테이지를 숲으로 그린다 |
| 물줄기·물보라·연기 조각 | `src/fx/Particles.cpp:EmitWater`, `EmitSplash`, `EmitSmoke`, `src/model/Scene.cpp:UpdateWorldEffects` | — | 실습29(조각 고정 배열) | 물줄기 = 코끝에서 코 방향 × 6~8 m/s, 중력 −9.8로 떨어진다(`abilityPose`에 비례한 개수). 물보라 = 물에 잠긴 동물 둘레에서 위로 튀는 파란·흰 조각. 꺼진 불길에서는 연기만 | 물줄기는 붉은 조명 아래 물빛이 흐려지지 않게 발광으로 그린다 |

## 4. HUD·화면 전환 (`src/ui/`)

| 기능 | 코드 위치 | 강의자료 | 실습 | 한 줄 원리 | 수업 코드와 다른 점 |
|---|---|---|---|---|---|
| UI 사각형 | `src/render/Renderer.cpp:DrawRect` | 좌표계2 8·13·14쪽 | 실습26·30(직교 투영) | 단위 사각형에 `T(x, y, 0) * S(w, h, 1)`, `objectColor = rgb`, `alpha = a` | 픽셀 좌표·좌상단 원점 |
| 반투명 덮개·버튼 | `src/ui/Hud.cpp:DrawTitle`, `DrawResult`, `DrawPlayingHud`, `DrawButton` | 텍스처 29~30쪽 | 실습31(블렌딩) | `BeginUi`에서 깊이 검사를 끄고 `GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA` 블렌딩. 그린 순서대로 위에 덮인다 | — |
| 글자 사각형 | `src/render/Renderer.cpp:DrawLabel`, `src/ui/Hud.cpp:Label` | 텍스처 14쪽 | 실습30·31 fragment.glsl | 글자 텍스처(흰색 + 알파)를 사각형에 입히고 `texel.a * alpha`로 섞는다. 색은 `objectColor` | 글자 그림은 Windows GDI로 만든다(범위 밖). 그림자는 검은 글자를 글자 크기의 7%(최소 1픽셀)만큼 옮겨 먼저 그린다 |
| 버튼 클릭 판정 | `src/ui/Hud.cpp:ButtonRect`, `HitButton` | 지엘1 36~42쪽 | 실습14(마우스 콜백) | 그리기와 판정이 같은 `ButtonRect`를 쓰고, 커서 픽셀이 사각형 안인지 비교한다 | — |
| 창 크기 비례 배치 | `src/ui/Hud.cpp` 전체 | 좌표계2 19쪽 | 실습26(`AspectRatio`) | 위치·글자 크기를 프레임버퍼 높이 비율로 정해 창 크기가 바뀌어도 잘리지 않는다 | — |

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
