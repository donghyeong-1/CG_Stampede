#version 330 core
// 실습26의 Phong 조명 식에 텍스처(실습30)·알파(실습31)·안개와 불빛(보조 점광원 여러 개)을 더한 프래그먼트 셰이더.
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
uniform float specularStrength; // 거울 반사 세기(실습26 셰이더의 specularStrength).
uniform vec3 fogColor;
uniform float fogAmount;       // 가장 먼 곳에서 안개색이 섞이는 최대 비율(0이면 안개 없음).
uniform float fogStart;        // 카메라에서 이 거리(m)부터 안개가 끼기 시작한다.
uniform float fogRange;        // 안개가 0에서 1까지 짙어지는 거리(m).

// 불빛: 가까운 불(불길 장벽·통나무·불타는 나무) 최대 MAX_FIRES개. 주 광원과 같은 산란 반사 식에 거리 감쇠를 곱해 더한다.
const int MAX_FIRES = 4;
const float FIRE_LIGHT_MAX = 0.6;   // 불빛의 합이 이 값을 넘지 않는다(동물·장애물의 고유색이 주황에 묻히지 않게).
uniform int fireCount;
uniform vec3 firePos[MAX_FIRES];
uniform vec3 fireColor[MAX_FIRES]; // 세기가 곱해진 색.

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
        vec3 specular = specularStrength * specularLight * lightColor;

        // 불빛(보조 점광원): 산란 반사만, 거리 감쇠 1 / (1 + 0.22d + 0.20d²)
        vec3 fireLight = vec3(0.0);
        for (int i = 0; i < fireCount; ++i)
        {
            vec3 toFire = firePos[i] - FragPos;
            float d = length(toFire);
            float fireDiffuse = max(dot(normalVector, toFire / max(d, 0.001)), 0.0);
            float attenuation = 1.0 / (1.0 + 0.22 * d + 0.20 * d * d);
            fireLight += fireDiffuse * attenuation * fireColor[i];
        }
        fireLight = min(fireLight, vec3(FIRE_LIGHT_MAX));

        result = (ambient + diffuse + specular + fireLight) * color;
    }

    // 안개: 카메라에서 fogStart부터 fogRange에 걸쳐 fogColor를 섞는다(가장 짙어도 fogAmount까지).
    float fog = clamp((distance(viewPos, FragPos) - fogStart) / fogRange, 0.0, fogAmount);
    result = mix(result, fogColor, fog);
    FragColor = vec4(result, texel.a * alpha);
}
