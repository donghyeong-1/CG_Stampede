#include "render/Renderer.h"
#include "core/Config.h"

GLuint VAO = 0, VBO = 0;
DrawRange cubeRange{}, quadRange{}, floorRange{};
int drawCallCount = 0;

// 매 프레임 내용이 바뀌는 도형(흐르는 물 평면)용 버퍼. 그릴 때마다 glBufferData(GL_DYNAMIC_DRAW)로 다시 올린다(실습14~29).
static GLuint dynamicVAO = 0, dynamicVBO = 0;

static std::vector<Vertex> meshVertices; // VBO에 올린 정점 전체(육면체 → 사각형 → 바닥 순).
static glm::vec3 sceneViewPos(0.0f);     // 이번 장면의 카메라 위치(반투명 정렬 기준).
static glm::mat4 sceneView(1.0f), sceneProjection(1.0f); // 하늘 배경을 그린 뒤 되돌릴 월드 행렬.
static float sceneFogAmount = 0.6f;      // 이번 장면의 안개 최대 비율(안개 없이 그린 항목 뒤에 되돌린다).
static glm::mat4 worldBase(1.0f);        // 지금 구간 행렬(월드 물체의 모델 행렬 앞에 곱한다).
static WorldClip worldClip;              // 지금 구간에서 그릴 범위(enabled가 false면 거르지 않는다).
static DrawRange floorGroups[MAX_FLOOR_GROUPS]{}; // 바닥 묶음별 VBO 범위.
static GLuint activeTexture = 0;         // 현재 GL_TEXTURE0에 묶인 텍스처(같은 질감 연속 그리기 시 중복 바인딩 방지).
static bool activeUseTexture = false;    // 현재 셰이더의 useTexture 상태.
static bool activeTexScaleOn = false;    // 현재 셰이더의 texScale이 0이 아닌지 여부.
static int lastFloorTextureIndex = 0;    // 마지막 DrawFloor 호출의 바닥 번호(0~2).

// 반투명 물체 목록(육면체 또는 텍스처 사각형). 불투명 물체를 다 그린 뒤 먼 것부터 그린다.
struct TransparentItem
{
    bool isQuad;      // false: 육면체(model), true: 텍스처 사각형(quad, texture).
    glm::mat4 model;
    Vertex quad[6];
    GLuint texture;
    glm::vec3 color;
    float alpha;
    bool lit;         // false면 조명 없이 스스로 빛난다.
    bool fogged;      // false면 안개를 섞지 않는다(멀리서도 보여야 하는 출구의 빛).
    float distance;   // 카메라까지 거리(정렬 기준).
};
static constexpr int MAX_TRANSPARENT_ITEMS = 512;
static TransparentItem transparentItems[MAX_TRANSPARENT_ITEMS];
static int transparentCount = 0;

// ── 정점 만들기 ──
static void AddVertex(std::vector<Vertex> &vertices, const glm::vec3 &p, const glm::vec3 &n, float u, float v)
{
    vertices.push_back({p.x, p.y, p.z, n.x, n.y, n.z, u, v});
}

// 사각형 a-b-c-d(바깥에서 볼 때 반시계 방향)를 삼각형 2개로 넣는다. 법선은 두 변의 외적.
static void AddQuad(std::vector<Vertex> &vertices, const glm::vec3 &a, const glm::vec3 &b, const glm::vec3 &c,
                    const glm::vec3 &d, float uMax = 1.0f, float vMax = 1.0f)
{
    const glm::vec3 normal = glm::normalize(glm::cross(b - a, c - a));
    AddVertex(vertices, a, normal, 0, 0);
    AddVertex(vertices, b, normal, uMax, 0);
    AddVertex(vertices, c, normal, uMax, vMax);
    AddVertex(vertices, a, normal, 0, 0);
    AddVertex(vertices, c, normal, uMax, vMax);
    AddVertex(vertices, d, normal, 0, vMax);
}

// 중심이 원점이고 한 변이 1인 육면체(실습30 BuildCube). 면마다 반시계 방향이라 바깥 법선이 된다.
static DrawRange BuildCube(std::vector<Vertex> &vertices)
{
    const glm::vec3 points[]{
        {-.5f, -.5f, -.5f}, {.5f, -.5f, -.5f}, {.5f, .5f, -.5f}, {-.5f, .5f, -.5f},
        {-.5f, -.5f, .5f},  {.5f, -.5f, .5f},  {.5f, .5f, .5f},  {-.5f, .5f, .5f}};
    const int indices[][4]{{4, 5, 6, 7}, {5, 1, 2, 6}, {1, 0, 3, 2}, {0, 4, 7, 3}, {7, 6, 2, 3}, {0, 1, 5, 4}};
    DrawRange range{static_cast<GLint>(vertices.size()), 36};
    for (const auto &f : indices)
    {
        AddQuad(vertices, points[f[0]], points[f[1]], points[f[2]], points[f[3]]);
    }
    return range;
}

// UI용 단위 사각형 (0,0)~(1,1), z = 0. UV도 (0,0)~(1,1)이라 화면 위쪽(y = 0)이 v = 0이다.
static DrawRange BuildQuad(std::vector<Vertex> &vertices)
{
    DrawRange range{static_cast<GLint>(vertices.size()), 6};
    AddQuad(vertices, {0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0});
    return range;
}

static void UploadVertices()
{
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(meshVertices.size() * sizeof(Vertex)),
                 meshVertices.data(), GL_STATIC_DRAW);
}

void InitBuffer()
{
    meshVertices.clear();
    cubeRange = BuildCube(meshVertices);
    quadRange = BuildQuad(meshVertices);
    floorRange = {static_cast<GLint>(meshVertices.size()), 0}; // 바닥은 BuildFloor에서 채운다.

    glGenVertexArrays(1, &VAO);
    glBindVertexArray(VAO);
    glGenBuffers(1, &VBO);
    UploadVertices();
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void *>(offsetof(Vertex, nx)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void *>(offsetof(Vertex, u)));
    glEnableVertexAttribArray(2);

    // 동적 버퍼: 정점 형식은 같고, 데이터는 그릴 때 올린다.
    glGenVertexArrays(1, &dynamicVAO);
    glBindVertexArray(dynamicVAO);
    glGenBuffers(1, &dynamicVBO);
    glBindBuffer(GL_ARRAY_BUFFER, dynamicVBO);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void *>(offsetof(Vertex, nx)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void *>(offsetof(Vertex, u)));
    glEnableVertexAttribArray(2);
    glBindVertexArray(VAO);
}

// 바닥 조각 하나(위에서 볼 때 반시계 방향). UV = 규칙 좌표 (x, z) / 타일 길이.
static void AddFloorPiece(const FloorPiece &piece, float halfWidth)
{
    float u0 = -halfWidth / FLOOR_TILE_METERS, u1 = halfWidth / FLOOR_TILE_METERS;
    float v0 = piece.zStart / FLOOR_TILE_METERS, v1 = piece.zEnd / FLOOR_TILE_METERS;
    const glm::vec3 up(0, 1, 0);
    const glm::vec3 a(-halfWidth, 0, piece.zStart), b(-halfWidth, 0, piece.zEnd);
    const glm::vec3 c(halfWidth, 0, piece.zEnd), d(halfWidth, 0, piece.zStart);
    AddVertex(meshVertices, a, up, u0, v0);
    AddVertex(meshVertices, b, up, u0, v1);
    AddVertex(meshVertices, c, up, u1, v1);
    AddVertex(meshVertices, a, up, u0, v0);
    AddVertex(meshVertices, c, up, u1, v1);
    AddVertex(meshVertices, d, up, u1, v0);
}

void BuildFloor(const std::vector<FloorPiece> &pieces, float halfWidth)
{
    meshVertices.resize(static_cast<size_t>(floorRange.first)); // 이전 바닥을 지운다.
    // 묶음 번호 순서로 정점을 모은다. 묶음 하나가 VBO의 연속된 범위가 되어 glDrawArrays 한 번으로 그려진다.
    for (int group = 0; group < MAX_FLOOR_GROUPS; ++group)
    {
        floorGroups[group].first = static_cast<GLint>(meshVertices.size());
        for (const FloorPiece &piece : pieces)
        {
            if (piece.group == group && piece.zEnd > piece.zStart) { AddFloorPiece(piece, halfWidth); }
        }
        floorGroups[group].count = static_cast<GLsizei>(meshVertices.size()) - floorGroups[group].first;
    }
    floorRange.count = static_cast<GLsizei>(meshVertices.size()) - floorRange.first;
    UploadVertices();
}

void DeleteShaderBuffer()
{
    DeleteTextTextures();
    glDeleteTextures(FLOOR_TEXTURE_COUNT, floorTextures);
    glDeleteTextures(1, &waterTexture);
    glDeleteTextures(UI_IMAGE_COUNT, uiTextures);
    glDeleteTextures(SKY_IMAGE_COUNT, skyTextures);
    glDeleteTextures(WORLD_TEXTURE_COUNT, worldTextures);
    glDeleteBuffers(1, &dynamicVBO);
    glDeleteVertexArrays(1, &dynamicVAO);
    glDeleteBuffers(1, &VBO);
    glDeleteVertexArrays(1, &VAO);
    glDeleteProgram(shaderProgramID);
    waterTexture = dynamicVBO = dynamicVAO = VBO = VAO = shaderProgramID = 0;
    for (GLuint &texture : floorTextures)
    {
        texture = 0;
    }
    for (GLuint &texture : worldTextures)
    {
        texture = 0;
    }
    activeTexture = 0;
    activeUseTexture = false;
    activeTexScaleOn = false;
}

// ── 월드(3D) ──
void BeginScene(const glm::mat4 &view, const glm::mat4 &projection, const glm::vec3 &viewPos, const Light &light,
                const glm::vec3 &background)
{
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    glDisable(GL_BLEND);
    glClearColor(background.r, background.g, background.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glUseProgram(shaderProgramID);
    glBindVertexArray(VAO);
    glUniformMatrix4fv(uniforms.view, 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(uniforms.projection, 1, GL_FALSE, glm::value_ptr(projection));
    glUniform3fv(uniforms.viewPos, 1, glm::value_ptr(viewPos));
    glUniform3fv(uniforms.lightPos, 1, glm::value_ptr(light.position));
    glUniform3fv(uniforms.lightColor, 1, glm::value_ptr(light.color));
    glUniform1f(uniforms.ambientStrength, light.ambient);
    glUniform1f(uniforms.shininess, SHININESS);
    glUniform1f(uniforms.specularStrength, SPECULAR_STRENGTH);
    glUniform3fv(uniforms.fogColor, 1, glm::value_ptr(light.fogColor));
    glUniform1f(uniforms.fogAmount, light.fogMax);
    glUniform1f(uniforms.fogStart, light.fogStart);
    glUniform1f(uniforms.fogRange, std::max(light.fogRange, 0.01f));
    // 불빛 배열: 위치·색 배열을 첫 원소 위치에 개수만큼 한 번에 넘긴다.
    int fireCount = std::clamp(light.fireCount, 0, MAX_FIRE_LIGHTS);
    glUniform1i(uniforms.fireCount, fireCount);
    if (fireCount > 0)
    {
        glUniform3fv(uniforms.firePos, fireCount, glm::value_ptr(light.firePos[0]));
        glUniform3fv(uniforms.fireColor, fireCount, glm::value_ptr(light.fireColor[0]));
    }
    glUniform1f(uniforms.alpha, 1.0f);
    glUniform1i(uniforms.useTexture, 0);
    glUniform3f(uniforms.texScale, 0.0f, 0.0f, 0.0f);
    activeTexture = 0;
    activeUseTexture = false;
    activeTexScaleOn = false;
    sceneViewPos = viewPos;
    sceneView = view;
    sceneProjection = projection;
    sceneFogAmount = light.fogMax;
    transparentCount = 0;
    worldBase = glm::mat4(1.0f);
    worldClip = WorldClip{};
}

// ── 구간 행렬 ──
void SetWorldBase(const glm::mat4 &base)
{
    worldBase = base;
    worldClip.enabled = false;
}

void SetWorldClip(const WorldClip &clip)
{
    worldClip = clip;
}

const glm::mat4 &WorldBase()
{
    return worldBase;
}

bool WorldClipAllows(const WorldClip &clip, const glm::mat4 &base, const glm::vec3 &local)
{
    if (!clip.enabled) { return true; }
    if (local.z < clip.zMin || local.z >= clip.zMax) { return false; } // 다른 구간의 물체.
    if (local.x < clip.xMin || local.x >= clip.xMax) { return false; }
    if (clip.bandCount == 0) { return true; }
    // 월드로 옮긴 뒤(구간 행렬), 다른 구간의 역행렬로 그 구간의 규칙 좌표로 바꿔 그 길 띠 안인지 본다.
    glm::vec4 world = base * glm::vec4(local, 1.0f);
    for (int i = 0; i < clip.bandCount; ++i)
    {
        glm::vec3 other = glm::vec3(clip.bandInverse[i] * world);
        if (std::abs(other.x) < clip.bandHalfWidth && other.z >= clip.bandZMin[i] && other.z < clip.bandZMax[i]) { return false; }
    }
    return true;
}

// 모델 행렬·색·조명 여부를 넘기고 VBO의 range 부분을 그린다(실습26 DrawVertices).
static void DrawShape(const DrawRange &range, const glm::mat4 &model, const glm::vec3 &color, bool lit)
{
    glUniformMatrix4fv(uniforms.model, 1, GL_FALSE, glm::value_ptr(model));
    glUniform3fv(uniforms.objectColor, 1, glm::value_ptr(color));
    glUniform1i(uniforms.useLighting, lit ? 1 : 0);
    glDrawArrays(GL_TRIANGLES, range.first, range.count);
    ++drawCallCount;
}

static glm::mat4 CubeModel(const glm::mat4 &parent, const glm::vec3 &position, const glm::vec3 &size)
{
    // 오른쪽부터 적용: 단위 육면체를 size로 늘리고(S) → position으로 옮기고(T) → 부모 좌표계에 붙인다.
    return parent * glm::translate(glm::mat4(1.0f), position) * glm::scale(glm::mat4(1.0f), size);
}

// 텍스처 바인딩·useTexture 상태를 바꿀 때만 OpenGL을 호출한다(같은 질감의 상자를 이어 그릴 때 바인딩 횟수 최소화).
static void UseTextureState(GLuint texture)
{
    if (texture != 0)
    {
        if (activeTexture != texture)
        {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, texture);
            activeTexture = texture;
        }
        if (!activeUseTexture)
        {
            glUniform1i(uniforms.useTexture, 1);
            activeUseTexture = true;
        }
    }
    else if (activeUseTexture)
    {
        glUniform1i(uniforms.useTexture, 0);
        activeUseTexture = false;
    }
}

static void SetTexScaleState(const glm::vec3 &scale)
{
    if (scale.x > 0.0f)
    {
        glUniform3fv(uniforms.texScale, 1, glm::value_ptr(scale));
        activeTexScaleOn = true;
    }
    else if (activeTexScaleOn)
    {
        glUniform3f(uniforms.texScale, 0.0f, 0.0f, 0.0f);
        activeTexScaleOn = false;
    }
}

// 월드 상자 하나: 규칙 좌표의 모델 행렬을 만들고, 이 구간에서 그릴 것이면 구간 행렬을 앞에 곱해 그린다.
static void DrawWorldCube(const glm::mat4 &parent, const glm::vec3 &position, const glm::vec3 &size, const glm::vec3 &color, bool lit)
{
    glm::mat4 model = CubeModel(parent, position, size);
    if (!WorldClipAllows(worldClip, worldBase, glm::vec3(model[3]))) { return; } // model[3] = 상자 가운데(규칙 좌표).
    UseTextureState(0);
    SetTexScaleState(glm::vec3(0.0f));
    // 오른쪽부터 적용: 규칙 좌표의 상자(model) → 구간 행렬로 꺾인 길의 월드 좌표.
    DrawShape(cubeRange, worldBase * model, color, lit);
}

void DrawCube(const glm::mat4 &parent, const glm::vec3 &position, const glm::vec3 &size, const glm::vec3 &color)
{
    DrawWorldCube(parent, position, size, color, true);
}

void DrawTexturedCube(const glm::mat4 &parent, const glm::vec3 &position, const glm::vec3 &size, const glm::vec3 &color,
                      GLuint texture, float tileMeters)
{
    if (texture == 0)
    {
        DrawWorldCube(parent, position, size, color, true);
        return;
    }
    glm::mat4 model = CubeModel(parent, position, size);
    if (!WorldClipAllows(worldClip, worldBase, glm::vec3(model[3]))) { return; }
    // 상자의 실제 월드 크기(size)를 tileMeters로 나눈 값을 texScale로 넘긴다.
    // 정점 셰이더가 각 면의 법선 축에 맞춰 UV를 반복시키므로, 크기가 다른 상자에서도 무늬가 늘어나지 않는다.
    float tile = std::max(tileMeters, 0.05f);
    glm::vec3 scale(std::max(std::abs(size.x) / tile, 0.01f),
                    std::max(std::abs(size.y) / tile, 0.01f),
                    std::max(std::abs(size.z) / tile, 0.01f));
    UseTextureState(texture);
    SetTexScaleState(scale);
    DrawShape(cubeRange, worldBase * model, color, true);
}

void DrawGlowCube(const glm::mat4 &parent, const glm::vec3 &position, const glm::vec3 &size, const glm::vec3 &color)
{
    DrawWorldCube(parent, position, size, color, false);
}

void DrawFloor(int textureIndex, int group)
{
    lastFloorTextureIndex = std::clamp(textureIndex, 0, FLOOR_TEXTURE_COUNT - 1);
    const DrawRange &range = floorGroups[std::clamp(group, 0, MAX_FLOOR_GROUPS - 1)];
    if (range.count <= 0)
    {
        return;
    }
    UseTextureState(floorTextures[lastFloorTextureIndex]);
    SetTexScaleState(glm::vec3(0.0f));
    DrawShape(range, worldBase, glm::vec3(1.0f), true); // 정점은 규칙 좌표이므로 구간 행렬만 곱한다.
    UseTextureState(0);
}

int LastFloorTextureIndex()
{
    return lastFloorTextureIndex;
}

static void AddTransparent(const TransparentItem &item)
{
    if (transparentCount < MAX_TRANSPARENT_ITEMS)
    {
        transparentItems[transparentCount++] = item;
    }
}

void DrawTransparentCube(const glm::mat4 &parent, const glm::vec3 &position, const glm::vec3 &size,
                         const glm::vec3 &color, float alpha, bool lit)
{
    TransparentItem item{};
    item.isQuad = false;
    item.model = CubeModel(parent, position, size);
    if (!WorldClipAllows(worldClip, worldBase, glm::vec3(item.model[3]))) { return; }
    item.model = worldBase * item.model; // 넣는 순간의 구간 행렬을 곱해 월드 행렬로 기억한다.
    item.color = color;
    item.alpha = alpha;
    item.lit = lit;
    item.fogged = true;
    item.distance = glm::length(glm::vec3(item.model[3]) - sceneViewPos); // model[3] = 육면체 중심의 월드 위치.
    AddTransparent(item);
}

void DrawTransparentQuad(const glm::vec3 corners[4], const glm::vec2 uvs[4], GLuint texture, const glm::vec3 &color,
                         float alpha, bool lit, bool fogged)
{
    glm::vec3 localCenter = (corners[0] + corners[1] + corners[2] + corners[3]) * 0.25f;
    if (!WorldClipAllows(worldClip, worldBase, localCenter)) { return; }
    // 꼭짓점을 넣는 순간의 구간 행렬로 월드 좌표로 옮겨 둔다(나중에 그릴 때는 구간 행렬이 바뀌어 있을 수 있다).
    glm::vec3 world[4];
    for (int i = 0; i < 4; ++i) { world[i] = glm::vec3(worldBase * glm::vec4(corners[i], 1.0f)); }
    TransparentItem item{};
    item.isQuad = true;
    item.model = glm::mat4(1.0f); // 꼭짓점이 이미 월드 좌표다.
    const glm::vec3 normal = glm::normalize(glm::cross(world[1] - world[0], world[2] - world[0]));
    const int order[6]{0, 1, 2, 0, 2, 3}; // 사각형 = 삼각형 2개.
    for (int i = 0; i < 6; ++i)
    {
        const glm::vec3 &p = world[order[i]];
        const glm::vec2 &uv = uvs[order[i]];
        item.quad[i] = {p.x, p.y, p.z, normal.x, normal.y, normal.z, uv.x, uv.y};
    }
    item.texture = texture;
    item.color = color;
    item.alpha = alpha;
    item.lit = lit;
    item.fogged = fogged;
    glm::vec3 center = (world[0] + world[1] + world[2] + world[3]) * 0.25f;
    item.distance = glm::length(center - sceneViewPos); // 먼 것부터 정렬하는 거리는 월드 좌표로 잰다.
    AddTransparent(item);
}

// 텍스처 사각형 하나: 정점 6개를 동적 버퍼에 올리고 그린다(실습26 DrawVertices와 같은 GL_DYNAMIC_DRAW 방식).
static void DrawQuadItem(const TransparentItem &item)
{
    glBindVertexArray(dynamicVAO);
    glBindBuffer(GL_ARRAY_BUFFER, dynamicVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(item.quad), item.quad, GL_DYNAMIC_DRAW);
    UseTextureState(item.texture);
    SetTexScaleState(glm::vec3(0.0f));
    if (!item.fogged) { glUniform1f(uniforms.fogAmount, 0.0f); }
    DrawShape({0, 6}, item.model, item.color, item.lit);
    if (!item.fogged) { glUniform1f(uniforms.fogAmount, sceneFogAmount); }
    UseTextureState(0);
    glBindVertexArray(VAO);
}

void DrawBackgroundQuad(const glm::vec2 &ndcMin, const glm::vec2 &ndcMax, const glm::vec2 uvs[4], GLuint texture,
                        const glm::vec4 &rgba)
{
    // 실습31의 배경 평면: 깊이 검사·쓰기를 끄고 맨 먼저 그리므로 뒤에 그리는 월드 물체가 항상 위에 덮인다.
    // view·projection을 단위행렬로 두면 정점 좌표가 곧 화면 좌표(NDC, -1 ~ 1)다.
    const glm::mat4 identity(1.0f);
    glUniformMatrix4fv(uniforms.view, 1, GL_FALSE, glm::value_ptr(identity));
    glUniformMatrix4fv(uniforms.projection, 1, GL_FALSE, glm::value_ptr(identity));
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUniform1f(uniforms.fogAmount, 0.0f);
    glUniform1f(uniforms.alpha, rgba.a);

    const glm::vec3 corners[4]{{ndcMin.x, ndcMin.y, 0.0f}, {ndcMax.x, ndcMin.y, 0.0f}, {ndcMax.x, ndcMax.y, 0.0f}, {ndcMin.x, ndcMax.y, 0.0f}};
    TransparentItem item{};
    item.model = identity;
    const int order[6]{0, 1, 2, 0, 2, 3};
    for (int i = 0; i < 6; ++i)
    {
        const glm::vec3 &p = corners[order[i]];
        item.quad[i] = {p.x, p.y, p.z, 0.0f, 0.0f, 1.0f, uvs[order[i]].x, uvs[order[i]].y};
    }
    item.texture = texture;
    item.color = glm::vec3(rgba);
    item.lit = false;
    item.fogged = true; // 안개는 위에서 이미 껐다.
    DrawQuadItem(item);

    // 월드 그리기 상태로 되돌린다.
    glUniform1f(uniforms.alpha, 1.0f);
    glUniform1f(uniforms.fogAmount, sceneFogAmount);
    glUniformMatrix4fv(uniforms.view, 1, GL_FALSE, glm::value_ptr(sceneView));
    glUniformMatrix4fv(uniforms.projection, 1, GL_FALSE, glm::value_ptr(sceneProjection));
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
}

void DrawTransparentObjects()
{
    if (transparentCount == 0)
    {
        return;
    }
    // 먼 것부터 그려야 뒤에 있는 반투명 물체 위에 앞의 것이 섞인다.
    std::sort(transparentItems, transparentItems + transparentCount,
              [](const TransparentItem &a, const TransparentItem &b) { return a.distance > b.distance; });
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE); // 반투명 물체끼리 서로 가리지 않도록 깊이 쓰기를 끈다(깊이 검사는 그대로).
    for (int i = 0; i < transparentCount; ++i)
    {
        const TransparentItem &item = transparentItems[i];
        glUniform1f(uniforms.alpha, item.alpha);
        if (item.isQuad)
        {
            glDisable(GL_CULL_FACE); // 얇은 평면은 앞뒤가 따로 없다.
            DrawQuadItem(item);
            glEnable(GL_CULL_FACE);
            continue;
        }
        // 볼록한 육면체: 뒷면을 먼저, 앞면을 나중에 그린다(실습31).
        UseTextureState(0);
        SetTexScaleState(glm::vec3(0.0f));
        glCullFace(GL_FRONT);
        DrawShape(cubeRange, item.model, item.color, item.lit);
        glCullFace(GL_BACK);
        DrawShape(cubeRange, item.model, item.color, item.lit);
    }
    glUniform1f(uniforms.alpha, 1.0f);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    transparentCount = 0;
}

// ── 뷰포트 분할(실습22) ──
void BeginViewport(int x, int y, int width, int height)
{
    // glClear는 glViewport의 영향을 받지 않는다. 영역만 지우려면 시저를 함께 설정한다(실습22 DrawBox).
    glViewport(x, y, width, height);
    glScissor(x, y, width, height);
    glEnable(GL_SCISSOR_TEST);
}

void EndViewport(int framebufferWidth, int framebufferHeight)
{
    glDisable(GL_SCISSOR_TEST);
    glViewport(0, 0, framebufferWidth, framebufferHeight);
}

// ── UI(2D) ──
void BeginUi(int framebufferWidth, int framebufferHeight)
{
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(shaderProgramID);
    glBindVertexArray(VAO);
    // 픽셀 좌표(좌상단 원점) → NDC. bottom/top을 뒤집어 y가 아래로 증가하게 한다.
    glm::mat4 projection = glm::ortho(0.0f, static_cast<float>(framebufferWidth),
                                      static_cast<float>(framebufferHeight), 0.0f, -1.0f, 1.0f);
    glm::mat4 view(1.0f);
    glUniformMatrix4fv(uniforms.view, 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(uniforms.projection, 1, GL_FALSE, glm::value_ptr(projection));
    glUniform1i(uniforms.useLighting, 0);
    glUniform1i(uniforms.useTexture, 0);
    glUniform3f(uniforms.texScale, 0.0f, 0.0f, 0.0f);
    activeTexture = 0;
    activeUseTexture = false;
    activeTexScaleOn = false;
    glUniform1f(uniforms.fogAmount, 0.0f);
}

// 단위 사각형을 parent 좌표계의 (x, y)에 width × height 크기로 그린다.
static void DrawUiQuad(const glm::mat4 &parent, float x, float y, float width, float height, const glm::vec4 &rgba)
{
    // 오른쪽부터 적용: 단위 사각형을 픽셀 크기로 늘리고(S) → 부모 안의 위치로 옮기고(T) → 부모(T·R)에 붙인다.
    glm::mat4 model = parent * glm::translate(glm::mat4(1.0f), glm::vec3(x, y, 0.0f)) *
                      glm::scale(glm::mat4(1.0f), glm::vec3(width, height, 1.0f));
    glUniformMatrix4fv(uniforms.model, 1, GL_FALSE, glm::value_ptr(model));
    glUniform3fv(uniforms.objectColor, 1, glm::value_ptr(glm::vec3(rgba)));
    glUniform1f(uniforms.alpha, rgba.a);
    glDrawArrays(GL_TRIANGLES, quadRange.first, quadRange.count);
    ++drawCallCount;
}

void DrawRect(float x, float y, float width, float height, const glm::vec4 &rgba)
{
    DrawUiQuad(glm::mat4(1.0f), x, y, width, height, rgba);
}

glm::mat4 UiPivot(float x, float y, float angleDegrees, float scale)
{
    // 피벗 (x, y)로 옮긴 뒤(T) 화면 평면(Z축)에서 돌리고(R) 키운다(S). 자식은 피벗 기준 좌표로 그린다.
    return glm::translate(glm::mat4(1.0f), glm::vec3(x, y, 0.0f)) *
           glm::rotate(glm::mat4(1.0f), glm::radians(angleDegrees), glm::vec3(0.0f, 0.0f, 1.0f)) *
           glm::scale(glm::mat4(1.0f), glm::vec3(scale, scale, 1.0f));
}

void DrawUiRect(const glm::mat4 &parent, float x, float y, float width, float height, const glm::vec4 &rgba, GLuint texture)
{
    UseTextureState(texture);
    DrawUiQuad(parent, x, y, width, height, rgba);
    if (texture) { UseTextureState(0); }
}

float DrawUiLabel(const glm::mat4 &parent, const std::string &text, float x, float y, float pixelHeight, const glm::vec4 &rgba,
                  TextAlign align)
{
    if (text.empty()) { return 0.0f; }
    const TextTexture &label = GetTextTexture(text, static_cast<int>(std::lround(pixelHeight)));
    if (!label.texture) { return 0.0f; }
    float width = static_cast<float>(label.width), height = static_cast<float>(label.height);
    if (align == TextAlign::Center) { x -= width * 0.5f; }
    if (align == TextAlign::Right) { x -= width; }
    DrawUiRect(parent, x, y, width, height, rgba, label.texture);
    return width;
}

float DrawLabel(const std::string &text, float x, float y, float pixelHeight, const glm::vec4 &rgba, TextAlign align)
{
    if (text.empty())
    {
        return 0.0f;
    }
    const TextTexture &label = GetTextTexture(text, static_cast<int>(std::lround(pixelHeight)));
    if (!label.texture)
    {
        return 0.0f;
    }
    float width = static_cast<float>(label.width), height = static_cast<float>(label.height);
    if (align == TextAlign::Center)
    {
        x -= width * 0.5f;
    }
    if (align == TextAlign::Right)
    {
        x -= width;
    }
    UseTextureState(label.texture);
    DrawUiQuad(glm::mat4(1.0f), std::floor(x), std::floor(y), width, height, rgba); // 픽셀에 맞춰 글자를 또렷하게.
    UseTextureState(0);
    return width;
}

void EndUi()
{
    glUniform1f(uniforms.alpha, 1.0f);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
}
