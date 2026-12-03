// 글자 출력. 배민 주아 글꼴(assets/fonts, AddFontResourceExW)을 Windows GDI로 문자열을 비트맵에 그린 뒤 OpenGL 텍스처(흰색 + 알파, RGBA)로 올려 UI 사각형에 입힌다.
// 한글을 포함한 UTF-8 문자열을 쓸 수 있다. 같은 (문자열, 크기)는 저장해 두고 다시 만들지 않는다.
#pragma once
#include "core/Platform.h"

struct TextTexture
{
    GLuint texture = 0;
    int width = 0, height = 0; // 픽셀.
};

// (문자열, 글자 높이)에 해당하는 글자 텍스처. 처음 요청하면 만든다.
const TextTexture &GetTextTexture(const std::string &utf8, int pixelHeight);
void DeleteTextTextures();
