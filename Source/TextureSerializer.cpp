#include "TextureSerializer.h"
#include "ResourceManager.h"

#include <filesystem>
#include <fstream>
#include <cstdint>
#include <limits>
#include <system_error>
#include <cctype>

namespace fs = std::filesystem;

namespace
{
    // ============================================================
    // FORMAT
    // ============================================================

    constexpr char TEXTURE_MAGIC[8] =
    {
        'S', 'T', 'E', 'X', '0', '0', '0', '1'
    };

    constexpr uint32_t TEXTURE_FORMAT_VERSION = 1;


    // ============================================================
    // VALIDATE GUID
    // ============================================================

    bool IsValidGUID(const std::string& guid)
    {
        if (guid.size() != 36)
            return false;

        for (size_t i = 0; i < guid.size(); ++i)
        {
            if (i == 8 || i == 13 || i == 18 || i == 23)
            {
                if (guid[i] != '-')
                    return false;
            }
            else if (!std::isxdigit(
                static_cast<unsigned char>(guid[i])))
            {
                return false;
            }
        }

        return true;
    }


    // ============================================================
    // CALCULATE PIXEL DATA SIZE
    // ============================================================

    bool CalculatePixelDataSize(
        int width,
        int height,
        int channels,
        uint64_t& dataSize)
    {
        dataSize = 0;

        if (width <= 0 || height <= 0)
            return false;

        if (channels < 1 || channels > 4)
            return false;

        const uint64_t w = static_cast<uint64_t>(width);
        const uint64_t h = static_cast<uint64_t>(height);
        const uint64_t c = static_cast<uint64_t>(channels);

        const uint64_t maxValue =
            std::numeric_limits<uint64_t>::max();

        if (w > maxValue / h)
            return false;

        const uint64_t pixelCount = w * h;

        if (pixelCount > maxValue / c)
            return false;

        dataSize = pixelCount * c;

        if (dataSize > std::numeric_limits<size_t>::max())
            return false;

        return true;
    }


    // ============================================================
    // WRITE BYTES
    // ============================================================

    bool WriteBytes(
        std::ofstream& file,
        const void* data,
        size_t size)
    {
        if (size == 0)
            return true;

        if (size > static_cast<size_t>(
            std::numeric_limits<std::streamsize>::max()))
        {
            return false;
        }

        file.write(
            static_cast<const char*>(data),
            static_cast<std::streamsize>(size)
        );

        return file.good();
    }


    // ============================================================
    // WRITE VALUE
    // ============================================================

    template<typename T>
    bool WriteValue(
        std::ofstream& file,
        const T& value)
    {
        return WriteBytes(file, &value, sizeof(T));
    }


    // ============================================================
    // READ BYTES
    // ============================================================

    bool ReadBytes(
        std::ifstream& file,
        void* data,
        size_t size,
        uint64_t& remaining)
    {
        if (size == 0)
            return true;

        if (size > remaining)
            return false;

        if (size > static_cast<size_t>(
            (std::numeric_limits<std::streamsize>::max)()))
        {
            return false;
        }

        file.read(
            static_cast<char*>(data),
            static_cast<std::streamsize>(size)
        );

        if (!file.good())
            return false;

        remaining -= size;

        return true;
    }


    // ============================================================
    // READ VALUE
    // ============================================================

    template<typename T>
    bool ReadValue(
        std::ifstream& file,
        T& value,
        uint64_t& remaining)
    {
        return ReadBytes(
            file,
            &value,
            sizeof(T),
            remaining
        );
    }


    // ============================================================
    // GET TEXTURE BINARY PATH
    // ============================================================

    fs::path GetTextureBinaryPath(const std::string& guid)
    {
        return fs::path("Library")
            / "Textures"
            / guid.substr(0, 2)
            / (guid + ".texturebin");
    }
}


// ================================================================
// SAVE TEXTURE
// ================================================================

bool TextureSerializer::SaveTexture(
    const Texture& texture,
    const std::string& textureGUID,
    std::string& outputPath)
{
    outputPath.clear();

    // ------------------------------------------------------------
    // VALIDATE GUID
    // ------------------------------------------------------------

    if (!IsValidGUID(textureGUID))
        return false;


    // ------------------------------------------------------------
    // VALIDATE TEXTURE DATA
    // ------------------------------------------------------------

    uint64_t pixelDataSize = 0;

    if (!CalculatePixelDataSize(
        texture.width,
        texture.height,
        texture.channels,
        pixelDataSize))
    {
        return false;
    }

    if (texture.pixels.size() != pixelDataSize)
        return false;


    // ------------------------------------------------------------
    // CREATE LIBRARY DIRECTORY
    // ------------------------------------------------------------

    const fs::path finalPath =
        GetTextureBinaryPath(textureGUID);

    const fs::path directory =
        finalPath.parent_path();

    std::error_code error;

    fs::create_directories(directory, error);

    if (error)
        return false;


    // ------------------------------------------------------------
    // TEMPORARY FILE
    // ------------------------------------------------------------

    const fs::path temporaryPath =
        finalPath.string() + ".tmp";

    std::ofstream file(
        temporaryPath,
        std::ios::binary | std::ios::out | std::ios::trunc
    );

    if (!file.is_open())
        return false;


    // ------------------------------------------------------------
    // HEADER
    // ------------------------------------------------------------

    const uint32_t version = TEXTURE_FORMAT_VERSION;

    const uint32_t width =
        static_cast<uint32_t>(texture.width);

    const uint32_t height =
        static_cast<uint32_t>(texture.height);

    const uint32_t channels =
        static_cast<uint32_t>(texture.channels);

    bool success = true;

    success &= WriteBytes(
        file,
        TEXTURE_MAGIC,
        sizeof(TEXTURE_MAGIC)
    );

    success &= WriteValue(file, version);
    success &= WriteValue(file, width);
    success &= WriteValue(file, height);
    success &= WriteValue(file, channels);
    success &= WriteValue(file, pixelDataSize);


    // ------------------------------------------------------------
    // PIXEL DATA
    // ------------------------------------------------------------

    if (success)
    {
        success &= WriteBytes(
            file,
            texture.pixels.data(),
            texture.pixels.size()
        );
    }


    // ------------------------------------------------------------
    // CLOSE FILE
    // ------------------------------------------------------------

    file.flush();

    if (!file.good())
        success = false;

    file.close();

    if (!success)
    {
        fs::remove(temporaryPath, error);
        return false;
    }


    // ------------------------------------------------------------
    // REPLACE PREVIOUS FILE
    // ------------------------------------------------------------

    fs::remove(finalPath, error);
    error.clear();

    fs::rename(temporaryPath, finalPath, error);

    if (error)
    {
        fs::remove(temporaryPath, error);
        return false;
    }

    outputPath = finalPath.generic_string();

    return true;
}


// ================================================================
// LOAD TEXTURE
// ================================================================

bool TextureSerializer::LoadTexture(
    const std::string& textureGUID,
    Texture& texture,
    std::string& inputPath)
{
    texture = Texture{};
    inputPath.clear();

    // ------------------------------------------------------------
    // VALIDATE GUID
    // ------------------------------------------------------------

    if (!IsValidGUID(textureGUID))
        return false;


    // ------------------------------------------------------------
    // OPEN BINARY
    // ------------------------------------------------------------

    const fs::path binaryPath =
        GetTextureBinaryPath(textureGUID);

    std::ifstream file(
        binaryPath,
        std::ios::binary | std::ios::in
    );

    if (!file.is_open())
        return false;


    // ------------------------------------------------------------
    // GET FILE SIZE
    // ------------------------------------------------------------

    std::error_code error;

    const uintmax_t fileSize =
        fs::file_size(binaryPath, error);

    if (error)
        return false;

    if (fileSize > std::numeric_limits<uint64_t>::max())
        return false;

    uint64_t remaining =
        static_cast<uint64_t>(fileSize);


    // ------------------------------------------------------------
    // READ HEADER MAGIC
    // ------------------------------------------------------------

    char magic[sizeof(TEXTURE_MAGIC)]{};

    if (!ReadBytes(
        file,
        magic,
        sizeof(magic),
        remaining))
    {
        return false;
    }

    if (std::memcmp(
        magic,
        TEXTURE_MAGIC,
        sizeof(TEXTURE_MAGIC)) != 0)
    {
        return false;
    }


    // ------------------------------------------------------------
    // READ HEADER DATA
    // ------------------------------------------------------------

    uint32_t version = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t channels = 0;
    uint64_t storedPixelDataSize = 0;

    if (!ReadValue(file, version, remaining) ||
        !ReadValue(file, width, remaining) ||
        !ReadValue(file, height, remaining) ||
        !ReadValue(file, channels, remaining) ||
        !ReadValue(file, storedPixelDataSize, remaining))
    {
        return false;
    }


    // ------------------------------------------------------------
    // VALIDATE FORMAT VERSION
    // ------------------------------------------------------------

    if (version != TEXTURE_FORMAT_VERSION)
        return false;


    // ------------------------------------------------------------
    // VALIDATE DIMENSIONS
    // ------------------------------------------------------------

    if (width == 0 || height == 0)
        return false;

    if (width > static_cast<uint32_t>(
        std::numeric_limits<int>::max()))
    {
        return false;
    }

    if (height > static_cast<uint32_t>(
        std::numeric_limits<int>::max()))
    {
        return false;
    }

    if (channels < 1 || channels > 4)
        return false;


    // ------------------------------------------------------------
    // VALIDATE PIXEL DATA SIZE
    // ------------------------------------------------------------

    uint64_t expectedPixelDataSize = 0;

    if (!CalculatePixelDataSize(
        static_cast<int>(width),
        static_cast<int>(height),
        static_cast<int>(channels),
        expectedPixelDataSize))
    {
        return false;
    }

    if (storedPixelDataSize != expectedPixelDataSize)
        return false;

    if (remaining != storedPixelDataSize)
        return false;


    // ------------------------------------------------------------
    // READ PIXELS
    // ------------------------------------------------------------

    Texture loadedTexture;

    loadedTexture.width = static_cast<int>(width);
    loadedTexture.height = static_cast<int>(height);
    loadedTexture.channels = static_cast<int>(channels);

    loadedTexture.pixels.resize(
        static_cast<size_t>(storedPixelDataSize)
    );

    if (!ReadBytes(
        file,
        loadedTexture.pixels.data(),
        loadedTexture.pixels.size(),
        remaining))
    {
        return false;
    }

    if (remaining != 0)
        return false;


    // ------------------------------------------------------------
    // SUCCESS
    // ------------------------------------------------------------

    texture = std::move(loadedTexture);
    inputPath = binaryPath.generic_string();

    return true;
}