// [장수현] 텍스처. 실습30의 stb_image + InitTexture 방식으로 바닥 그림(assets/textures/ground.bmp)을 읽는다.
// 파일이 없으면 코드로 만든 체크 무늬로 대신한다.
#pragma once
#include "core/Platform.h"

extern GLuint floorTexture;

// 바닥 텍스처를 만든다(GL_REPEAT, mipmap). 그림을 읽지 못해도 체크 무늬로 대신하므로 항상 텍스처가 생긴다.
void InitTexture();
