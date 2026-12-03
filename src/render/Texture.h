// [장수현] 텍스처. 실습30의 stb_image + InitTexture 방식으로 바닥 그림 3종과 물 그림을 읽는다(assets/textures/).
// 파일이 없으면 코드로 만든 체크 무늬로 대신한다. 그림은 tools/make_ground_texture.py로 만든다.
#pragma once
#include "core/Platform.h"

// 바닥 텍스처 번호(StageDef::floorTexture): 0 = 흙, 1 = 재 덮인 땅, 2 = 젖은 풀밭.
constexpr int FLOOR_TEXTURE_COUNT = 3;

extern GLuint floorTextures[FLOOR_TEXTURE_COUNT];
extern GLuint waterTexture;

// 바닥·물 텍스처를 만든다(GL_REPEAT, mipmap). 그림을 읽지 못해도 체크 무늬로 대신하므로 항상 텍스처가 생긴다.
void InitTexture();
