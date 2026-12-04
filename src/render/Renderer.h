// [장수현] 그리기 함수 모음. 셰이더 1벌(shaders/vertex.glsl, fragment.glsl)로 월드(Phong 조명)와 UI(직교 투영)를 모두 그린다.
// 정점은 InitBuffer()에서 VBO 하나에 모아 올리고, 도형마다 {first, count} 범위로 나눠 glDrawArrays 한다(실습30).
// 월드 물체는 실습19·23의 DrawCube(parent, position, size, color)처럼 부모 행렬을 받아 계층 변환을 쌓는다.
#pragma once
#include "core/Platform.h"
#include "render/Light.h"
#include "render/Shader.h"
#include "render/Text.h"
#include "render/Texture.h"

// 정점 하나: 위치, 법선, 텍스처 좌표(location 0, 1, 2).
struct Vertex
{
    float x, y, z;
    float nx, ny, nz;
    float u, v;
};

// VBO 안에서 한 도형이 차지하는 범위(glDrawArrays의 first, count).
struct DrawRange
{
    GLint first;
    GLsizei count;
};

// 바닥 한 조각의 z 범위. 균열 자리는 비워 두고 조각으로 나눠 깐다.
// group: 같은 구간 행렬로 한 번에 그리는 묶음 번호(0 ~ MAX_FLOOR_GROUPS - 1). 구간 k의 길은 k, 갈림길에서 고르지 않은 쪽
// 길의 앞부분(미리 보기)은 MAX_LEGS + k를 쓴다(model/Scene.cpp).
struct FloorPiece
{
    float zStart, zEnd;
    int group = 0;
};
constexpr int MAX_FLOOR_GROUPS = 8;

// ── 구간 행렬로 그리는 범위(꺾이는 길) ──
// 한 구간을 그리는 동안 "이 구간의 물체만" 그리도록 거른다. 물체(상자·사각형)의 가운데를 규칙 좌표로 보고
// ① z가 [zMin, zMax) 밖이면 다른 구간의 것이므로 그리지 않고 ② 월드로 옮긴 가운데가 다른 구간의 길 띠
// (그 구간 좌표로 |x| < bandHalfWidth, z ∈ [bandZMin, bandZMax)) 안에 들어가면 그 길을 막으므로 그리지 않는다.
constexpr int MAX_CLIP_BANDS = 6;
struct WorldClip
{
    bool enabled = false;
    float zMin = -1.0e9f, zMax = 1.0e9f;
    float xMin = -1.0e9f; // 이보다 -X 쪽(규칙 좌표)의 물체는 그리지 않는다(왼쪽으로 꺾은 뒤 카메라 옆에 오는 지나온 구간의 건너편 절벽).
    float xMax = 1.0e9f;  // 이 값 이상(+X 쪽)의 물체는 그리지 않는다(위 절벽을 넘는 순간부터 가라앉히며 따로 그릴 때 그쪽만 남긴다).
    int bandCount = 0;
    glm::mat4 bandInverse[MAX_CLIP_BANDS]; // 다른 구간 행렬의 역행렬(월드 → 그 구간의 규칙 좌표).
    float bandZMin[MAX_CLIP_BANDS]{}, bandZMax[MAX_CLIP_BANDS]{};
    float bandHalfWidth = 10.0f;
};
// base(구간 행렬)로 옮겼을 때 규칙 좌표의 점 local을 이 구간에서 그려야 하는가(clip.enabled가 false면 늘 true).
// OpenGL을 부르지 않으므로 검증(--tracktest)에서도 쓴다.
bool WorldClipAllows(const WorldClip &clip, const glm::mat4 &base, const glm::vec3 &local);

enum class TextAlign { Left, Center, Right };

extern GLuint VAO, VBO;
extern DrawRange cubeRange, quadRange, floorRange;
extern int drawCallCount; // glDrawArrays를 부른 횟수(검증용 --fps가 프레임마다 읽고 0으로 되돌린다).

// ── 준비·정리 ──
void InitBuffer();         // VAO·VBO를 만들고 단위 육면체·단위 사각형을 올린다.
void DeleteShaderBuffer(); // VAO·VBO·텍스처·글자 텍스처·셰이더 프로그램 해제.
// 바닥 조각들을 규칙 좌표 그대로 정점으로 만들어 VBO 끝에 붙여 다시 올린다(묶음 번호 순서로 모아 묶음마다 범위를 기억).
// UV는 (x, z) / FLOOR_TILE_METERS이며 1을 넘는 값은 GL_REPEAT로 반복되므로 조각이 나뉘어도 무늬가 이어진다.
// 스테이지를 만들 때 한 번 호출한다.
void BuildFloor(const std::vector<FloorPiece> &pieces, float halfWidth);

// ── 월드(3D) ──
// 화면을 background(하늘색)로 지우고 view·projection·viewPos·조명을 한 번 넘긴다(실습26 BeginScene).
// light에는 주 광원 외에 주변광 세기, 안개(색·시작·범위·최대 비율), 불빛 목록(최대 MAX_FIRE_LIGHTS개)이 함께 들어 있다.
void BeginScene(const glm::mat4 &view, const glm::mat4 &projection, const glm::vec3 &viewPos, const Light &light,
                const glm::vec3 &background);
// ── 구간 행렬(꺾이는 길, plan_v3.md 3장) ──
// 월드 그리기(DrawCube, DrawGlowCube, DrawFloor, DrawTransparentCube / Quad)는 모델 행렬 앞에 "지금 구간 행렬"을 곱한다.
// 실습19에서 탱크 몸체 행렬을 포탑·포신의 부모로 곱하는 것과 같다: 최종 모델 = 구간 행렬 · parent · T · S.
// 모델 코드는 규칙 좌표(곧은 길)로 그리고, 길을 꺾는 것은 이 행렬 하나가 맡는다. UI 그리기에는 곱하지 않는다.
// BeginScene이 단위행렬·거르기 끔으로 되돌린다. SetWorldBase는 거르기를 끈다(필요하면 뒤이어 SetWorldClip).
void SetWorldBase(const glm::mat4 &base);
void SetWorldClip(const WorldClip &clip);
const glm::mat4 &WorldBase();
// parent * T(position) * S(size). 크기는 전체 길이(반크기 아님).
void DrawCube(const glm::mat4 &parent, const glm::vec3 &position, const glm::vec3 &size, const glm::vec3 &color);
// 텍스처를 입힌 육면체: 색은 texture × color로 곱한다. tileMeters(m)마다 무늬가 한 번 반복되도록
// 정점 셰이더의 texScale에 size / tileMeters를 넘겨, 상자 크기가 달라도 질감이 늘어나지 않게 한다.
// texture == 0이면 일반 단색 DrawCube와 같다. 같은 texture로 이어 그리면 텍스처 바인딩을 생략한다.
void DrawTexturedCube(const glm::mat4 &parent, const glm::vec3 &position, const glm::vec3 &size, const glm::vec3 &color,
                      GLuint texture, float tileMeters = 3.0f);
// 조명을 받지 않고 색 그대로 그린다(useLighting = false. 균열 바닥의 불빛처럼 스스로 빛나는 면).
void DrawGlowCube(const glm::mat4 &parent, const glm::vec3 &position, const glm::vec3 &size, const glm::vec3 &color);
// BuildFloor로 만든 바닥 가운데 group 묶음을 floorTextures[textureIndex]를 입혀 지금 구간 행렬로 그린다.
void DrawFloor(int textureIndex, int group = 0);
// 마지막 DrawFloor 호출의 바닥 텍스처 번호(0=흙, 1=재, 2=풀밭). 절벽 질감 선택 보조에 쓴다.
int LastFloorTextureIndex();
// 반투명 육면체를 목록에 넣어 두기만 한다. 실제 그리기는 DrawTransparentObjects()에서 먼 것부터 한다.
// lit = false면 조명 없이 색 그대로 빛난다(불길 판처럼 스스로 빛나는 반투명).
void DrawTransparentCube(const glm::mat4 &parent, const glm::vec3 &position, const glm::vec3 &size,
                         const glm::vec3 &color, float alpha, bool lit = true);
// 텍스처를 입힌 반투명 사각형(물 평면)을 목록에 넣는다. corners는 규칙 좌표 네 꼭짓점(보이는 쪽에서 반시계 방향.
// 넣는 순간의 구간 행렬로 월드로 옮겨 기억한다),
// uvs는 각 꼭짓점의 텍스처 좌표. 그릴 때 정점 6개를 동적 버퍼에 다시 올린다(GL_DYNAMIC_DRAW). UV를 매 프레임
// 바꿔 넘기면 무늬가 흐른다.
// lit = false면 조명 없이 색 그대로(그림자·빛기둥·해), fogged = false면 안개를 섞지 않는다(멀리서도 보여야 하는 출구의 빛).
void DrawTransparentQuad(const glm::vec3 corners[4], const glm::vec2 uvs[4], GLuint texture, const glm::vec3 &color,
                         float alpha, bool lit = true, bool fogged = true);
// 하늘 배경 평면(실습31 배경 방식): 화면 좌표(NDC, -1 ~ 1)의 사각형에 텍스처를 입혀 rgba로 물들여 섞는다.
// 깊이 검사·쓰기를 끄고 그리므로 BeginScene 직후, 월드 물체보다 먼저 부른다. 그린 뒤 월드 행렬·상태를 되돌린다.
// uvs는 (min.x, min.y), (max.x, min.y), (max.x, max.y), (min.x, max.y) 꼭짓점 순서.
void DrawBackgroundQuad(const glm::vec2 &ndcMin, const glm::vec2 &ndcMax, const glm::vec2 uvs[4], GLuint texture,
                        const glm::vec4 &rgba);
// 불투명 물체를 모두 그린 뒤 호출한다. 카메라에서 먼 것부터 블렌딩으로 그리고, 그동안 깊이 쓰기를 끈다(실습31).
void DrawTransparentObjects();

// ── UI(2D) ──  좌표는 프레임버퍼 픽셀, 좌상단 원점.
// ── 뷰포트 분할(미니맵, 실습22) ──  좌표는 프레임버퍼 픽셀, 좌하단 원점(OpenGL 뷰포트 기준).
// glViewport와 glScissor를 같은 영역으로 잡고 시저 검사를 켠다. 이후 BeginScene의 glClear도 이 영역만 지운다.
void BeginViewport(int x, int y, int width, int height);
// 시저 검사를 끄고 뷰포트를 화면 전체로 되돌린다.
void EndViewport(int framebufferWidth, int framebufferHeight);

// 같은 셰이더로 useLighting = false, view = 단위행렬, projection = glm::ortho(0, w, h, 0, -1, 1)을 넘긴다.
void BeginUi(int framebufferWidth, int framebufferHeight);
void DrawRect(float x, float y, float width, float height, const glm::vec4 &rgba);
// 글자(UTF-8, 한글 가능). (x, y)는 정렬 기준점의 윗변, pixelHeight는 글자 높이. 그린 폭을 반환한다.
float DrawLabel(const std::string &text, float x, float y, float pixelHeight, const glm::vec4 &rgba,
                TextAlign align = TextAlign::Left);
// 계층 변환 UI(실습19의 부모 행렬 방식을 2D에 그대로): 판·글자를 기울이고 그 위의 못·글자를 판 기준 좌표로 붙인다.
// UiPivot = T(x, y) · R(angle, Z) · S(scale). 기울인 판의 가운데를 피벗으로 주면 판이 제자리에서 돈다.
glm::mat4 UiPivot(float x, float y, float angleDegrees, float scale = 1.0f);
// parent · T(x, y) · S(w, h)로 단위 사각형을 그린다. texture가 0이 아니면 그 그림을 입히고 rgba를 곱한다(알파 블렌딩).
void DrawUiRect(const glm::mat4 &parent, float x, float y, float width, float height, const glm::vec4 &rgba, GLuint texture = 0);
// parent 좌표계의 (x, y)에 글자를 그린다(정렬 기준점의 윗변). 그린 폭을 반환한다.
float DrawUiLabel(const glm::mat4 &parent, const std::string &text, float x, float y, float pixelHeight, const glm::vec4 &rgba,
                  TextAlign align = TextAlign::Left);
void EndUi();
