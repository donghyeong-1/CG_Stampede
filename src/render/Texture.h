// [장수현] 텍스처. 실습30의 stb_image + InitTexture 방식으로 바닥 그림 3종과 물 그림을 읽는다(assets/textures/).
// 파일이 없으면 코드로 만든 체크 무늬로 대신한다. 그림은 tools/make_ground_texture.py로 만든다.
#pragma once
#include "core/GameState.h"
#include "core/Platform.h"

// 바닥 텍스처 번호(StageDef::floorTexture): 0 = 흙, 1 = 재 덮인 땅, 2 = 젖은 풀밭.
constexpr int FLOOR_TEXTURE_COUNT = 3;

extern GLuint floorTextures[FLOOR_TEXTURE_COUNT];
extern GLuint waterTexture;

// UI 그림(tools/make_ui_textures.py가 만든 assets/textures/ui/*.png, 알파 포함). 순서는 UI_IMAGE_FILES와 같다.
enum class UiImage
{
    PlankLight, PlankDark, BoardLight, BoardDark, Paper, Rope, Chain,
    Heart, HeartEmpty, Paw, Nail, Flag, Hourglass, Key, Monkey,
    IconCrack, IconRock, IconFire, IconRiver, Arrow,
    AnimalGazelle, AnimalBison, AnimalElephant, AnimalHippo, ShadeV, ShadeH,
    Rabbit, RabbitOops, SpeechTail, Check, Mouse, Dot, Ring, MonkeyGuide, MonkeyOops,
    BabyGazelleCry, BabyGazelleSmile, BabyBisonCry, BabyBisonSmile,
    BabyElephantCry, BabyElephantSmile, BabyHippoCry, BabyHippoSmile, Bubble,
    AimRing, AimRingThin, SignDanger, SignSafe,
    BabyLionCry, BabyLionSmile, BabyZebraCry, BabyZebraSmile, BabyGiraffeCry, BabyGiraffeSmile,
    BabyRhinoCry, BabyRhinoSmile, BabyMeerkatCry, BabyMeerkatSmile,
    Speaker, // 소리 크기 판의 스피커(V7, 글자 없음).
    Count
};
constexpr int UI_IMAGE_COUNT = static_cast<int>(UiImage::Count);
extern GLuint uiTextures[UI_IMAGE_COUNT];
inline GLuint UiTexture(UiImage image) { return uiTextures[static_cast<int>(image)]; }

// 아기 종류 → 얼굴 그림 번호(우는 얼굴 / 웃는 얼굴). HUD·메뉴·결과 판·말풍선·갈림길 표지판이 모두 이 함수로 고른다.
// 앞 4종(가젤·들소·코끼리·하마)은 처음 그림 묶음(BabyGazelleCry부터), 새 5종은 UiImage 끝 묶음(BabyLionCry부터)이다.
inline int BabyFaceImage(BabyKind kind, bool smile)
{
    int k = std::clamp(static_cast<int>(kind), 0, BABY_KIND_COUNT - 1);
    int first = k < 4 ? static_cast<int>(UiImage::BabyGazelleCry) + k * 2 : static_cast<int>(UiImage::BabyLionCry) + (k - 4) * 2;
    return first + (smile ? 1 : 0);
}

// 하늘·빛 그림(tools/make_sky_textures.py가 만든 assets/textures/sky/*.png, 알파 포함). 순서는 SKY_IMAGE_FILES와 같다.
// Gradient: 하늘 그라데이션(흰색, 알파만), Clouds: 연기·구름 띠(가로 반복), Sun / Moon: 해·달 원반,
// Shadow: 둥근 그림자, Beam: 출구의 빛기둥.
enum class SkyImage { Gradient, Clouds, Sun, Moon, Shadow, Beam, Count };
constexpr int SKY_IMAGE_COUNT = static_cast<int>(SkyImage::Count);
extern GLuint skyTextures[SKY_IMAGE_COUNT];
inline GLuint SkyTexture(SkyImage image) { return skyTextures[static_cast<int>(image)]; }

// 월드 상자(절벽·동물·장애물) 질감(assets/textures/world/*.png, 반복·mipmap). 순서는 WORLD_TEXTURE_FILES와 같다.
enum class WorldTexture
{
    WallCanyon, WallForest, WallRiver,
    CoatGazelle, CoatBison, CoatElephant, CoatHippo,
    RockObstacle, LogBark, Count
};
constexpr int WORLD_TEXTURE_COUNT = static_cast<int>(WorldTexture::Count);
extern GLuint worldTextures[WORLD_TEXTURE_COUNT];
inline GLuint GetWorldTexture(WorldTexture tex) { return worldTextures[static_cast<int>(tex)]; }

// 바닥·물·UI·하늘·월드 텍스처를 만든다(GL_REPEAT, mipmap). 그림을 읽지 못해도 기본 무늬로 대신하므로 항상 텍스처가 생긴다.
void InitTexture();
