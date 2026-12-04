#include "render/Texture.h"

#define STB_IMAGE_IMPLEMENTATION // 이미지 로더 구현은 이 CPP 한 곳에 둔다.
#define STBI_WINDOWS_UTF8        // 한글이 포함된 경로도 읽는다.
#include <stb_image.h>           // 꺾쇠로 포함해 외부 헤더로 취급(우리 코드가 아니므로 경고를 끈다).

GLuint floorTextures[FLOOR_TEXTURE_COUNT]{};
GLuint waterTexture = 0;
GLuint uiTextures[UI_IMAGE_COUNT]{};
GLuint skyTextures[SKY_IMAGE_COUNT]{};
GLuint worldTextures[WORLD_TEXTURE_COUNT]{};

static const char *WORLD_TEXTURE_FILES[WORLD_TEXTURE_COUNT]{
    "assets/textures/world/wall_canyon.png",
    "assets/textures/world/wall_forest.png",
    "assets/textures/world/wall_river.png",
    "assets/textures/world/coat_gazelle.png",
    "assets/textures/world/coat_bison.png",
    "assets/textures/world/coat_elephant.png",
    "assets/textures/world/coat_hippo.png",
    "assets/textures/world/rock_obstacle.png",
    "assets/textures/world/log_bark.png",
};

static const char *SKY_IMAGE_FILES[SKY_IMAGE_COUNT]{
    "sky_gradient.png", "clouds.png", "sun.png", "moon.png", "shadow.png", "beam.png",
};

static const char *UI_IMAGE_FILES[UI_IMAGE_COUNT]{
    "plank_light.png", "plank_dark.png", "board_light.png", "board_dark.png", "paper.png", "rope.png", "chain.png",
    "heart.png", "heart_empty.png", "paw.png", "nail.png", "flag.png", "hourglass.png",
    "key.png", "monkey.png", "icon_crack.png", "icon_rock.png", "icon_fire.png", "icon_river.png", "arrow.png",
    "animal_gazelle.png", "animal_bison.png", "animal_elephant.png", "animal_hippo.png", "shade_v.png", "shade_h.png",
    "rabbit.png", "rabbit_oops.png", "speech_tail.png", "check.png", "mouse.png", "dot.png", "ring.png",
    "monkey_guide.png", "monkey_oops.png",
    "baby_gazelle_cry.png", "baby_gazelle_smile.png", "baby_bison_cry.png", "baby_bison_smile.png",
    "baby_elephant_cry.png", "baby_elephant_smile.png", "baby_hippo_cry.png", "baby_hippo_smile.png",
    "bubble.png",
    "aim_ring.png", "aim_ring_thin.png", "sign_danger.png", "sign_safe.png",
    "baby_lion_cry.png", "baby_lion_smile.png", "baby_zebra_cry.png", "baby_zebra_smile.png", "baby_giraffe_cry.png",
    "baby_giraffe_smile.png", "baby_rhino_cry.png", "baby_rhino_smile.png", "baby_meerkat_cry.png", "baby_meerkat_smile.png",
    "speaker.png",
};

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

// UI 그림 하나를 읽는다. 화면 좌표는 위가 v = 0이라 뒤집지 않고 올리고, 가장자리는 늘이지 않는다(CLAMP_TO_EDGE).
// 그림이 화면에서 작게 줄어 그려지므로 mipmap으로 가장자리가 지글거리지 않게 한다. 실패하면 흰 1×1(색만 보임).
static void LoadUiTexture(GLuint texture, const char *fileName)
{
    std::string relative = std::string("assets/textures/ui/") + fileName;
    int width = 0, height = 0;
    unsigned char *pixels = stbi_load(AssetPath(relative.c_str()).u8string().c_str(), &width, &height, nullptr, STBI_rgb_alpha);
    const unsigned char white[4]{255, 255, 255, 255};
    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    if (pixels) { glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels); }
    else
    {
        std::cerr << relative << ": " << stbi_failure_reason() << '\n';
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
    }
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    if (pixels) { stbi_image_free(pixels); }
}

// 하늘·빛 그림 하나를 읽는다. 구름 띠만 가로로 반복(GL_REPEAT)하고 나머지는 가장자리를 늘인다(CLAMP_TO_EDGE):
// 그라데이션은 v가 0~1을 넘으면 끝 색을 그대로 쓰고, 그림자·해·빛기둥은 가장자리가 투명한 채로 끝나야 한다.
// 실패하면 흰 1×1(색만 보인다).
static void LoadSkyTexture(GLuint texture, const char *fileName, bool repeatU)
{
    std::string relative = std::string("assets/textures/sky/") + fileName;
    int width = 0, height = 0;
    unsigned char *pixels = stbi_load(AssetPath(relative.c_str()).u8string().c_str(), &width, &height, nullptr, STBI_rgb_alpha);
    const unsigned char white[4]{255, 255, 255, 255};
    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    if (pixels) { glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels); }
    else
    {
        std::cerr << relative << ": " << stbi_failure_reason() << '\n';
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
    }
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, repeatU ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    if (pixels) { stbi_image_free(pixels); }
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
    stbi_set_flip_vertically_on_load(0); // UI 그림은 첫 행이 화면 위쪽(v = 0)과 맞으므로 뒤집지 않는다.
    glGenTextures(UI_IMAGE_COUNT, uiTextures);
    for (int i = 0; i < UI_IMAGE_COUNT; ++i) { LoadUiTexture(uiTextures[i], UI_IMAGE_FILES[i]); }
    stbi_set_flip_vertically_on_load(1);
    glGenTextures(SKY_IMAGE_COUNT, skyTextures); // 하늘·빛 그림은 v = 1이 그림의 위쪽(뒤집어 읽는다).
    for (int i = 0; i < SKY_IMAGE_COUNT; ++i) { LoadSkyTexture(skyTextures[i], SKY_IMAGE_FILES[i], i == static_cast<int>(SkyImage::Clouds)); }
    // 월드 상자(절벽 등) 질감: 반복·mipmap으로 올린다. 실패하면 흰 1×1(objectColor 그대로 단색).
    glGenTextures(WORLD_TEXTURE_COUNT, worldTextures);
    const unsigned char white[4]{255, 255, 255, 255};
    for (int i = 0; i < WORLD_TEXTURE_COUNT; ++i)
    {
        if (!LoadTexture(worldTextures[i], WORLD_TEXTURE_FILES[i]))
        {
            glBindTexture(GL_TEXTURE_2D, worldTextures[i]);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
            SetRepeatMipmap();
        }
    }
}
