#pragma once

#include <string>

struct Texture;

class TextureSerializer
{
public:

    // Guarda una textura en un único archivo binario.
    static bool SaveTexture(
        const Texture& texture,
        const std::string& textureGUID,
        std::string& outputPath
    );

    // Carga una textura desde su archivo binario en Library.
    static bool LoadTexture(
        const std::string& textureGUID,
        Texture& texture,
        std::string& inputPath
    );
};