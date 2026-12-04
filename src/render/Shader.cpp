#include "render/Shader.h"

GLuint shaderProgramID = 0, vertexShader = 0, fragmentShader = 0;
Uniforms uniforms{};

std::string filetobuf(const char *name)
{
    std::ifstream file(AssetPath(name), std::ios::binary);
    if (!file)
    {
        return {};
    }
    return std::string(std::istreambuf_iterator<char>(file), {});
}

GLuint MakeShader(GLenum type, const char *fileName)
{
    std::string text = filetobuf(fileName);
    if (text.empty())
    {
        return 0;
    }
    const char *source = text.c_str();
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint success = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (success != GL_TRUE)
    {
        char log[4096]{};
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        std::cerr << fileName << ": " << log << '\n';
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

void make_vertexShaders()
{
    vertexShader = MakeShader(GL_VERTEX_SHADER, "shaders/vertex.glsl");
}

void make_fragmentShaders()
{
    fragmentShader = MakeShader(GL_FRAGMENT_SHADER, "shaders/fragment.glsl");
}

// uniform 위치를 조회한다. 셰이더에 없거나 쓰이지 않아 최적화로 빠졌으면 -1이므로 알린다.
static GLint UniformLocation(GLuint program, const char *name)
{
    GLint location = glGetUniformLocation(program, name);
    if (location < 0)
    {
        std::cerr << "uniform missing: " << name << '\n';
    }
    return location;
}

GLuint make_shaderProgram()
{
    if (!vertexShader || !fragmentShader)
    {
        glDeleteShader(vertexShader);
        glDeleteShader(fragmentShader);
        return 0;
    }
    GLuint program = glCreateProgram();
    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);
    glLinkProgram(program);
    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);
    GLint success = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (success != GL_TRUE)
    {
        char log[4096]{};
        glGetProgramInfoLog(program, sizeof(log), nullptr, log);
        std::cerr << "Program link failed: " << log << '\n';
        glDeleteProgram(program);
        return 0;
    }

    uniforms.model = UniformLocation(program, "model");
    uniforms.view = UniformLocation(program, "view");
    uniforms.projection = UniformLocation(program, "projection");
    uniforms.viewPos = UniformLocation(program, "viewPos");
    uniforms.lightPos = UniformLocation(program, "lightPos");
    uniforms.lightColor = UniformLocation(program, "lightColor");
    uniforms.objectColor = UniformLocation(program, "objectColor");
    uniforms.useLighting = UniformLocation(program, "useLighting");
    uniforms.useTexture = UniformLocation(program, "useTexture");
    uniforms.outTexture = UniformLocation(program, "outTexture");
    uniforms.alpha = UniformLocation(program, "alpha");
    uniforms.texScale = UniformLocation(program, "texScale");
    uniforms.ambientStrength = UniformLocation(program, "ambientStrength");
    uniforms.shininess = UniformLocation(program, "shininess");
    uniforms.specularStrength = UniformLocation(program, "specularStrength");
    uniforms.fogColor = UniformLocation(program, "fogColor");
    uniforms.fogAmount = UniformLocation(program, "fogAmount");
    uniforms.fogStart = UniformLocation(program, "fogStart");
    uniforms.fogRange = UniformLocation(program, "fogRange");
    uniforms.fireCount = UniformLocation(program, "fireCount");
    uniforms.firePos = UniformLocation(program, "firePos");
    uniforms.fireColor = UniformLocation(program, "fireColor");

    glUseProgram(program);
    glUniform1i(uniforms.outTexture, 0); // sampler2D가 읽을 텍스처 유닛은 GL_TEXTURE0.
    return program;
}
