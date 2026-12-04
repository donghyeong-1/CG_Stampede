// [장수현] 셰이더 읽기·컴파일·링크. 실습14·26의 filetobuf → MakeShader → make_vertexShaders /
// make_fragmentShaders → make_shaderProgram 흐름 그대로이며, uniform 위치는 링크 직후 한 번 조회해 구조체에 저장한다.
#pragma once
#include "core/Platform.h"

// shaders/vertex.glsl, shaders/fragment.glsl의 uniform 위치(실습26 LightingUniforms에 텍스처·알파·안개·불빛을 더했다).
struct Uniforms
{
    GLint model, view, projection;
    GLint viewPos, lightPos, lightColor, objectColor, useLighting;
    GLint useTexture, outTexture, alpha, texScale;
    GLint ambientStrength, shininess, specularStrength;
    GLint fogColor, fogAmount, fogStart, fogRange;
    GLint fireCount, firePos, fireColor; // 배열은 첫 원소(firePos[0])의 위치. glUniform3fv(위치, 개수, …)로 한 번에 넘긴다.
};

extern GLuint shaderProgramID, vertexShader, fragmentShader;
extern Uniforms uniforms;

std::string filetobuf(const char *name);              // 파일 전체를 문자열로 읽는다(없으면 빈 문자열).
GLuint MakeShader(GLenum type, const char *fileName); // 컴파일 실패 시 로그를 std::cerr에 출력하고 0.
void make_vertexShaders();
void make_fragmentShaders();
GLuint make_shaderProgram(); // 링크 후 uniform 위치를 uniforms에 채운다. 실패하면 0.
