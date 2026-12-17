
#version 460 core

in vec2 TexCoord;
in vec3 Normal;
in vec3 FragPosition;

uniform sampler2D diffuseTexture;
uniform bool hasTexture;
uniform vec4 diffuseColor;

out vec4 FragColor;

void main()
{
    vec4 baseColor = diffuseColor;

    if (hasTexture)
    {
        baseColor *= texture(diffuseTexture, TexCoord);
    }

    vec3 normal = normalize(Normal);

    vec3 lightDirection = normalize(vec3(
        -0.5,
        -1.0,
        -0.3
    ));

    float diffuse = max(
        dot(normal, -lightDirection),
        0.0
    );

    float ambient = 0.25;

    float lighting = ambient + diffuse * 0.75;

    vec3 finalColor = baseColor.rgb * lighting;

    FragColor = vec4(finalColor, baseColor.a);
}
