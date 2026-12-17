
#version 460 core

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aTexCoord;

uniform mat4 mvp;
uniform mat4 model;

out vec2 TexCoord;
out vec3 Normal;
out vec3 FragPosition;

void main()
{
    vec4 worldPosition = model * vec4(aPos, 1.0);

    gl_Position = mvp * vec4(aPos, 1.0);

    FragPosition = worldPosition.xyz;

    Normal = mat3(transpose(inverse(model))) * aNormal;

    TexCoord = aTexCoord;
}
