#version 330 core
// 실습26의 Phong 조명 식에 텍스처(실습30)·알파(실습31)·안개를 더한 프래그먼트 셰이더.
in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoord;
out vec4 FragColor;

uniform vec3 lightPos;
uniform vec3 lightColor;
uniform vec3 objectColor;
uniform vec3 viewPos;
uniform bool useLighting;      // false: 조명 없이 색 그대로(스스로 빛나는 면, UI).
uniform bool useTexture;       // true: 텍스처 색을 objectColor에 곱한다(바닥, 글자).
uniform sampler2D outTexture;
uniform float alpha;           // 불투명도. 텍스처 알파와 곱한다.
uniform float ambientStrength;
uniform float shininess;
uniform vec3 fogColor;
uniform float fogAmount;       // 가장 먼 곳에서 안개색이 섞이는 최대 비율(0이면 안개 없음).

void main()
{
    vec4 texel = vec4(1.0);
    if (useTexture)
    {
        texel = texture(outTexture, TexCoord);
    }
    vec3 color = objectColor * texel.rgb;

    vec3 result = color;
    if (useLighting)
    {
        // 주변광
        vec3 ambient = ambientStrength * lightColor;

        // 산란 반사
        vec3 normalVector = normalize(Normal);
        vec3 lightDir = normalize(lightPos - FragPos);
        float diffuseLight = max(dot(normalVector, lightDir), 0.0);
        vec3 diffuse = diffuseLight * lightColor;

        // 거울 반사
        vec3 viewDir = normalize(viewPos - FragPos);
        vec3 reflectDir = reflect(-lightDir, normalVector);
        float specularLight = max(dot(viewDir, reflectDir), 0.0);
        specularLight = pow(specularLight, shininess);
        vec3 specular = specularLight * lightColor;

        result = (ambient + diffuse + specular) * color;
    }

    // 안개: 카메라에서 25m부터 멀어질수록 fogColor를 섞는다.
    float fog = clamp((distance(viewPos, FragPos) - 25.0) / 70.0, 0.0, fogAmount);
    result = mix(result, fogColor, fog);
    FragColor = vec4(result, texel.a * alpha);
}
