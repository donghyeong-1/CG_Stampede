// [장수현] 텍스처. 실습30의 stb_image + InitTexture 방식으로 바닥 그림 3종과 물 그림을 읽는다(assets/textures/).
// 파일이 없으면 코드로 만든 체크 무늬로 대신한다. 그림은 tools/make_ground_texture.py로 만든다.
#pragma once
#include "core/Platform.h"

// 바닥 텍스처 번호(StageDef::floorTexture): 0 = 흙, 1 = 재 덮인 땅, 2 = 젖은 풀밭.
constexpr int FLOOR_TEXTURE_COUNT = 3;

extern GLuint floorTextures[FLOOR_TEXTURE_COUNT];
extern GLuint waterTexture;

// UI 그림(tools/make_ui_textures.py가 만든 assets/textures/ui/*.png, 알파 포함). 순서는 UI_IMAGE_FILES와 같다.
enum class UiImage
{
    PlankLight, PlankDark, BoardLight, BoardDark, Paper, Rope, Chain,
    Star, StarEmpty, Heart, HeartEmpty, Paw, Nail, Flag, Hourglass, Key, Monkey,
    IconCrack, IconRock, IconFire, IconRiver, Arrow,
    AnimalGazelle, AnimalBison, AnimalElephant, AnimalHippo, ShadeV, ShadeH,
    Rabbit, RabbitOops, SpeechTail, Check, Mouse, Dot, Ring, Count
};
constexpr int UI_IMAGE_COUNT = static_cast<int>(UiImage::Count);
extern GLuint uiTextures[UI_IMAGE_COUNT];
inline GLuint UiTexture(UiImage image) { return uiTextures[static_cast<int>(image)]; }

// 바닥·물 텍스처를 만든다(GL_REPEAT, mipmap). 그림을 읽지 못해도 체크 무늬로 대신하므로 항상 텍스처가 생긴다.
void InitTexture();
