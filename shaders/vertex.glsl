#version 330 core
// 정점 셰이더 하나로 월드(원근 투영)와 UI(직교 투영)를 함께 그린다(실습26 vertex.glsl + 텍스처 좌표).
layout (location = 0) in vec3 vPos;
layout (location = 1) in vec3 vNormal;
layout (location = 2) in vec2 vTexCoord;

out vec3 FragPos;
out vec3 Normal;
out vec2 TexCoord;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform vec3 texScale; // (0,0,0)이면 정점 UV 그대로. 0보다 크면 육면체 각 면의 월드 크기(m / 타일 길이)로 UV를 반복시킨다.

void main()
{
    gl_Position = projection * view * model * vec4(vPos, 1.0);
    FragPos = vec3(model * vec4(vPos, 1.0));

    // 비균일 스케일에서도 법선을 표면에 수직으로 유지한다.
    Normal = mat3(transpose(inverse(model))) * vNormal;
    if (texScale.x > 0.0)
    {
        // 단위 육면체(BuildCube)의 면 법선에 따라 그 면의 가로(u)·세로(v) 길이를 고른다:
        // ±Y 면은 (X, Z), ±X 면은 (Z, Y), ±Z 면은 (X, Y).
        vec2 faceScale = abs(vNormal.y) > 0.5 ? texScale.xz : (abs(vNormal.x) > 0.5 ? texScale.zy : texScale.xy);
        TexCoord = vTexCoord * faceScale;
    }
    else
    {
        TexCoord = vTexCoord;
    }
}
