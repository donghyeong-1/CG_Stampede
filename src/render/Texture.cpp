#include "render/Texture.h"

#define STB_IMAGE_IMPLEMENTATION // 이미지 로더 구현은 이 CPP 한 곳에 둔다.
#define STBI_WINDOWS_UTF8        // 한글이 포함된 경로도 읽는다.
#include <stb_image.h>           // 꺾쇠로 포함해 외부 헤더로 취급(우리 코드가 아니므로 경고를 끈다).

GLuint floorTextures[FLOOR_TEXTURE_COUNT]{};
GLuint waterTexture = 0;

static const char *FLOOR_TEXTURE_FILES[FLOOR_TEXTURE_COUNT]{
    "assets/textures/ground.bmp",       // 0: 갈라진 마른 흙.
    "assets/textures/ground_ash.bmp",   // 1: 재 덮인 땅.
    "assets/textures/ground_grass.bmp", // 2: 젖은 풀밭.
};
static const char *WATER_TEXTURE_FILE = "assets/textures/water.bmp";

// 반복(GL_REPEAT)과 mipmap 필터. 바닥은 멀리까지 이어지므로 먼 곳의 무늬가 지글거리지 않게 mipmap을 쓴다.
static void SetRepeatMipmap()
{
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
}

// 그림 파일을 읽어 texture에 올린다(실습30 LoadTexture). 실패하면 원인을 출력하고 false.
static bool LoadTexture(GLuint texture, const char *fileName)
{
    int width = 0, height = 0;
    std::string path = AssetPath(fileName).u8string();
    unsigned char *pixels = stbi_load(path.c_str(), &width, &height, nullptr, STBI_rgb_alpha);
    if (!pixels)
    {
        std::cerr << fileName << ": " << stbi_failure_reason() << '\n';
        return false;
    }
    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4); // RGBA 한 픽셀 = 4바이트라 행이 항상 4의 배수.
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    SetRepeatMipmap();
    stbi_image_free(pixels);
    return true;
}

// 그림이 없을 때 쓰는 체크 무늬(cells × cells 칸).
static void MakeCheckerTexture(GLuint texture, int size, int cells, const glm::vec3 &colorA, const glm::vec3 &colorB)
{
    std::vector<unsigned char> pixels(static_cast<size_t>(size) * size * 3);
    for (int y = 0; y < size; ++y)
    {
        for (int x = 0; x < size; ++x)
        {
            bool odd = ((x * cells / size) + (y * cells / size)) % 2 != 0;
            const glm::vec3 &c = odd ? colorA : colorB;
            size_t i = (static_cast<size_t>(y) * size + x) * 3;
            pixels[i] = static_cast<unsigned char>(c.r * 255);
            pixels[i + 1] = static_cast<unsigned char>(c.g * 255);
            pixels[i + 2] = static_cast<unsigned char>(c.b * 255);
        }
    }
    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, size, size, 0, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
    SetRepeatMipmap();
}

void InitTexture()
{
    stbi_set_flip_vertically_on_load(1); // 이미지 첫 행은 위쪽, UV의 v=0은 아래쪽.
    glActiveTexture(GL_TEXTURE0);
    glGenTextures(FLOOR_TEXTURE_COUNT, floorTextures);
    for (int i = 0; i < FLOOR_TEXTURE_COUNT; ++i)
    {
        if (!LoadTexture(floorTextures[i], FLOOR_TEXTURE_FILES[i]))
        {
            MakeCheckerTexture(floorTextures[i], 256, 8, {0.85f, 0.7f, 0.5f}, {0.7f, 0.55f, 0.38f});
        }
    }
    glGenTextures(1, &waterTexture);
    if (!LoadTexture(waterTexture, WATER_TEXTURE_FILE))
    {
        MakeCheckerTexture(waterTexture, 256, 8, {0.2f, 0.45f, 0.6f}, {0.15f, 0.35f, 0.5f});
    }
}
