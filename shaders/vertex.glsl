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

void main()
{
    gl_Position = projection * view * model * vec4(vPos, 1.0);
    FragPos = vec3(model * vec4(vPos, 1.0));

    // 비균일 스케일에서도 법선을 표면에 수직으로 유지한다.
    Normal = mat3(transpose(inverse(model))) * vNormal;
    TexCoord = vTexCoord;
}
