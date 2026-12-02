
#include "Components/TextureComponent.h"

#include <utility>

TextureComponent::TextureComponent(GameObject* owner)
    : Component(owner, ComponentType::Texture)
{
}

void TextureComponent::SetTexture(
    const std::string& path,
    GLuint id,
    int textureWidth,
    int textureHeight)
{
    texturePath = path;
    textureID = id;
    width = textureWidth;
    height = textureHeight;
}

void TextureComponent::ClearTexture()
{
    texturePath.clear();
    textureGUID.clear();
    textureID = 0;
    width = 0;
    height = 0;
}

const std::string& TextureComponent::GetTexturePath() const
{
    return texturePath;
}

GLuint TextureComponent::GetTextureID() const
{
    return textureID;
}

int TextureComponent::GetWidth() const
{
    return width;
}

int TextureComponent::GetHeight() const
{
    return height;
}

bool TextureComponent::HasTexture() const
{
    return textureID != 0;
}

void TextureComponent::SetTextureGUID(const std::string& guid)
{
    textureGUID = guid;
}

const std::string& TextureComponent::GetTextureGUID() const
{
    return textureGUID;
}

nlohmann::json TextureComponent::Serialize() const
{
    nlohmann::json data = Component::Serialize();

    data["TextureGUID"] = textureGUID;

    return data;
}

bool TextureComponent::Deserialize(const nlohmann::json& data)
{
    if (!data.is_object())
        return false;

    if (data.contains("TextureGUID") &&
        !data["TextureGUID"].is_string())
    {
        return false;
    }

    if (!Component::Deserialize(data))
        return false;

    textureGUID = data.value("TextureGUID", std::string());

    // El ID de OpenGL se resolverá posteriormente.
    textureID = 0;
    width = 0;
    height = 0;
    texturePath.clear();

    return true;
}
