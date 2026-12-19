// ============================================================
// INCLUDES
// ============================================================
#include <SDL3/SDL.h>
#include "Render.h"
#include "Log.h"
#include "Engine.h"
#include "Window.h"

#include "Scene/Scene.h"
#include "Scene/GameObject.h"
#include "Components/MeshRenderer.h"
#include "Components/Transform.h"
#include <string>
#include "ResourceManager.h"
#include "Components/TextureComponent.h"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "Components/CameraComponent.h"
#include "Scene/AABB.h"

#include <array>
#include <functional>
#include <cmath>
#include <algorithm>
#include <vector>
namespace
{
    struct FrustumPlane
    {
        glm::vec3 normal;
        float distance;
    };

    using Frustum = std::array<FrustumPlane, 6>;

    Frustum ExtractFrustum(const glm::mat4& viewProjection)
    {
        // GLM utiliza matrices column-major.
        const glm::vec4 row0(
            viewProjection[0][0],
            viewProjection[1][0],
            viewProjection[2][0],
            viewProjection[3][0]
        );

        const glm::vec4 row1(
            viewProjection[0][1],
            viewProjection[1][1],
            viewProjection[2][1],
            viewProjection[3][1]
        );

        const glm::vec4 row2(
            viewProjection[0][2],
            viewProjection[1][2],
            viewProjection[2][2],
            viewProjection[3][2]
        );

        const glm::vec4 row3(
            viewProjection[0][3],
            viewProjection[1][3],
            viewProjection[2][3],
            viewProjection[3][3]
        );

        const std::array<glm::vec4, 6> rawPlanes = {
            row3 + row0, // Left
            row3 - row0, // Right
            row3 + row1, // Bottom
            row3 - row1, // Top
            row3 + row2, // Near
            row3 - row2  // Far
        };

        Frustum frustum;

        for (std::size_t i = 0; i < rawPlanes.size(); ++i)
        {
            const glm::vec3 normal(rawPlanes[i]);

            const float length = glm::length(normal);

            if (length <= 0.000001f)
            {
                frustum[i].normal = glm::vec3(0.0f);
                frustum[i].distance = 0.0f;
                continue;
            }

            frustum[i].normal = normal / length;
            frustum[i].distance = rawPlanes[i].w / length;
        }

        return frustum;
    }

    bool IsAABBOutsideFrustum(
        const AABB& bounds,
        const Frustum& frustum)
    {
        if (!bounds.valid)
            return false;

        const auto corners = bounds.GetCorners();

        for (const FrustumPlane& plane : frustum)
        {
            bool allOutside = true;

            for (const glm::vec3& corner : corners)
            {
                const float distance =
                    glm::dot(plane.normal, corner) +
                    plane.distance;

                if (distance >= 0.0f)
                {
                    allOutside = false;
                    break;
                }
            }

            if (allOutside)
                return true;
        }

        return false;
    }
}

#ifdef _DEBUG
static void __stdcall OpenGLErrorFunction(GLenum source, GLenum type, GLuint id, GLenum severity, GLsizei length, const GLchar* message, const void* userParam)
{
    const char* tmp_source = "", * tmp_type = "", * tmp_severity = "";
    switch (source) {
    case GL_DEBUG_SOURCE_API: tmp_source = "API"; break;
    case GL_DEBUG_SOURCE_WINDOW_SYSTEM: tmp_source = "Window System"; break;
    case GL_DEBUG_SOURCE_SHADER_COMPILER: tmp_source = "Shader Compiler"; break;
    case GL_DEBUG_SOURCE_THIRD_PARTY: tmp_source = "Third Party"; break;
    case GL_DEBUG_SOURCE_APPLICATION: tmp_source = "Application"; break;
    case GL_DEBUG_SOURCE_OTHER: tmp_source = "Other"; break;
    };
    switch (type) {
    case GL_DEBUG_TYPE_ERROR: tmp_type = "Error"; break;
    case GL_DEBUG_TYPE_DEPRECATED_BEHAVIOR: tmp_type = "Deprecated Behaviour"; break;
    case GL_DEBUG_TYPE_UNDEFINED_BEHAVIOR: tmp_type = "Undefined Behaviour"; break;
    case GL_DEBUG_TYPE_PORTABILITY: tmp_type = "Portability"; break;
    case GL_DEBUG_TYPE_PERFORMANCE: tmp_type = "Performance"; break;
    case GL_DEBUG_TYPE_MARKER: tmp_type = "Marker"; break;
    case GL_DEBUG_TYPE_PUSH_GROUP: tmp_type = "Push Group"; break;
    case GL_DEBUG_TYPE_POP_GROUP: tmp_type = "Pop Group"; break;
    case GL_DEBUG_TYPE_OTHER: tmp_type = "Other"; break;
    };
    switch (severity) {
    case GL_DEBUG_SEVERITY_HIGH: tmp_severity = "high"; break;
    case GL_DEBUG_SEVERITY_MEDIUM: tmp_severity = "medium"; break;
    case GL_DEBUG_SEVERITY_LOW: tmp_severity = "low"; break;
    case GL_DEBUG_SEVERITY_NOTIFICATION: tmp_severity = "notification"; break;
    };
    if (severity == GL_DEBUG_SEVERITY_HIGH || severity == GL_DEBUG_SEVERITY_MEDIUM)
        LOG("<Source:%s> <Type:%s> <Severity:%s> <ID:%d> <Message:%s>\n", tmp_source, tmp_type, tmp_severity, id, message);
}
#endif // _DEBUG




// ============================================================
// CONSTANTES
// ============================================================

#define CHECKERS_WIDTH 64
#define CHECKERS_HEIGHT 64


// ============================================================
// CONSTRUCTOR / DESTRUCTOR
// ============================================================

// Constructor
Render::Render() : Module()
{
    name = "render";
}

// Destructor
Render::~Render()
{
}


// ============================================================
// AWAKE
// Inicialización de OpenGL, geometría, shaders y textura
// ============================================================

// Called before render is available
bool Render::Awake()
{
    LOG("Render::Awake");
    LOG("Initializing OpenGL");

    bool ret = true;


    // --------------------------------------------------------
    // Inicialización de GLAD
    // --------------------------------------------------------

    int version = gladLoadGLLoader(
        reinterpret_cast<GLADloadproc>(SDL_GL_GetProcAddress)
    );

    if (version == 0)
    {
        LOG("Error loading the GLAD library");
        return false;
    }

    LOG("GLAD initialized successfully");

    // ========================================================
    // OPENGL DEBUG OUTPUT
    // ========================================================

#ifdef _DEBUG

    if (GLAD_GL_VERSION_4_3)
    {
        glEnable(GL_DEBUG_OUTPUT);
        glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);

        glDebugMessageCallback(
            OpenGLErrorFunction,
            nullptr
        );

        glDebugMessageControl(
            GL_DONT_CARE,
            GL_DONT_CARE,
            GL_DONT_CARE,
            0,
            nullptr,
            GL_TRUE
        );

        glDebugMessageControl(
            GL_DONT_CARE,
            GL_DONT_CARE,
            GL_DEBUG_SEVERITY_NOTIFICATION,
            0,
            nullptr,
            GL_FALSE
        );

        LOG("OpenGL Debug Output enabled");
    }
    else
    {
        LOG("OpenGL Debug Output not supported");
    }

#endif

    // --------------------------------------------------------
    // Información de OpenGL
    // --------------------------------------------------------

    LOG("Vendor: %s", glGetString(GL_VENDOR));
    LOG("Renderer: %s", glGetString(GL_RENDERER));
    LOG("OpenGL version supported: %s", glGetString(GL_VERSION));
    LOG("GLSL: %s", glGetString(GL_SHADING_LANGUAGE_VERSION));


    // --------------------------------------------------------
    // Configuración inicial de OpenGL
    // --------------------------------------------------------

    glClearColor(0.f, 0.f, 0.f, 1.f);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);

    // ========================================================
    // SHADERS
    // ========================================================

    std::string vertexSource =
        LoadShaderSource("Assets/Shaders/default.vert");

    std::string fragmentSource =
        LoadShaderSource("Assets/Shaders/default.frag");


    // --------------------------------------------------------
    // Compilar Vertex Shader
    // --------------------------------------------------------

    GLuint vertexShader =
        CompileShader(
            GL_VERTEX_SHADER,
            vertexSource.c_str()
        );


    // --------------------------------------------------------
    // Compilar Fragment Shader
    // --------------------------------------------------------

    GLuint fragmentShader =
        CompileShader(
            GL_FRAGMENT_SHADER,
            fragmentSource.c_str()
        );


    // --------------------------------------------------------
    // Crear Shader Program
    // --------------------------------------------------------

    shaderProgram = glCreateProgram();

    glAttachShader(shaderProgram, vertexShader);
    glAttachShader(shaderProgram, fragmentShader);

    glLinkProgram(shaderProgram);


    // --------------------------------------------------------
    // Comprobar Link
    // --------------------------------------------------------

    GLint success = 0;

    glGetProgramiv(
        shaderProgram,
        GL_LINK_STATUS,
        &success
    );

    if (success == GL_FALSE)
    {
        LOG("Error linking shader program");
        ret = false;
    }


    // --------------------------------------------------------
    // Liberar shaders
    // --------------------------------------------------------

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    glBindVertexArray(0);

    //Shader Grid
    std::string gridVertexSource =
        LoadShaderSource("Assets/Shaders/grid.vert");

    std::string gridFragmentSource =
        LoadShaderSource("Assets/Shaders/grid.frag");

    GLuint gridVertexShader = CompileShader(
        GL_VERTEX_SHADER,
        gridVertexSource.c_str()
    );

    GLuint gridFragmentShader = CompileShader(
        GL_FRAGMENT_SHADER,
        gridFragmentSource.c_str()
    );

    if (gridVertexShader == 0 || gridFragmentShader == 0)
    {
        LOG("Failed to compile grid shaders");

        if (gridVertexShader != 0)
            glDeleteShader(gridVertexShader);

        if (gridFragmentShader != 0)
            glDeleteShader(gridFragmentShader);

        return false;
    }

    gridShaderProgram = glCreateProgram();

    glAttachShader(gridShaderProgram, gridVertexShader);
    glAttachShader(gridShaderProgram, gridFragmentShader);

    glLinkProgram(gridShaderProgram);

    GLint successs = GL_FALSE;

    glGetProgramiv(
        gridShaderProgram,
        GL_LINK_STATUS,
        &successs
    );

    glDeleteShader(gridVertexShader);
    glDeleteShader(gridFragmentShader);

    if (successs == GL_FALSE)
    {
        LOG("Failed to link grid shader");
        return false;
    }

    // ========================================================
// DEBUG SHADER
// ========================================================

    std::string debugVertexSource =
        LoadShaderSource("Assets/Shaders/debug.vert");

    std::string debugFragmentSource =
        LoadShaderSource("Assets/Shaders/debug.frag");

    // --------------------------------------------------------
    // Compilar Vertex Shader
    // --------------------------------------------------------

    GLuint debugVertexShader = CompileShader(
        GL_VERTEX_SHADER,
        debugVertexSource.c_str()
    );

    // --------------------------------------------------------
    // Compilar Fragment Shader
    // --------------------------------------------------------

    GLuint debugFragmentShader = CompileShader(
        GL_FRAGMENT_SHADER,
        debugFragmentSource.c_str()
    );

    if (debugVertexShader == 0 || debugFragmentShader == 0)
    {
        LOG("Failed to compile debug shaders");

        if (debugVertexShader != 0)
            glDeleteShader(debugVertexShader);

        if (debugFragmentShader != 0)
            glDeleteShader(debugFragmentShader);

        return false;
    }

    // --------------------------------------------------------
    // Crear Shader Program
    // --------------------------------------------------------

    debugShaderProgram = glCreateProgram();

    glAttachShader(debugShaderProgram, debugVertexShader);
    glAttachShader(debugShaderProgram, debugFragmentShader);

    glLinkProgram(debugShaderProgram);

    // --------------------------------------------------------
    // Comprobar Link
    // --------------------------------------------------------

    GLint debugSuccess = GL_FALSE;

    glGetProgramiv(
        debugShaderProgram,
        GL_LINK_STATUS,
        &debugSuccess
    );

    // --------------------------------------------------------
    // Liberar shaders
    // --------------------------------------------------------

    glDeleteShader(debugVertexShader);
    glDeleteShader(debugFragmentShader);

    if (debugSuccess == GL_FALSE)
    {
        LOG("Failed to link debug shader");

        glDeleteProgram(debugShaderProgram);
        debugShaderProgram = 0;

        return false;
    }

    LOG("Debug shader initialized successfully");

    CreateGrid();
    CreateCheckerboardTexture();
    
    normalShaderProgram = CompileNormalShader();

    if (normalShaderProgram == 0)
    {
        LOG("Could not initialize normal shader");
        return false;
    }

    selectionOutlineShaderProgram =
        CompileSelectionOutlineShader();

    if (selectionOutlineShaderProgram == 0)
    {
        LOG("Could not initialize selection outline shader");
        return false;
    }

    //// ========================================================
    //// FIN AWAKE
    //// ========================================================

    if (!CreateSceneFramebuffer(1280, 720))
    {
        LOG("Failed to create scene framebuffer");
        return false;
    }

    if (!CreateGameFramebuffer(1280, 720))
    {
        LOG("ERROR: Could not create Game framebuffer");
        return false;
    }

    return ret;
}


// ============================================================
// START
// ============================================================

// Called before the first frame
bool Render::Start()
{
    LOG("Render::Start");

    // Los meshes se subirán a GPU cuando ResourceManager
    // los tenga cargados y Render los necesite.

    modelMeshes.clear();

    return true;
}
// ============================================================
// UPLOAD MESH
// Copia un Mesh de CPU a VRAM
// ============================================================

MeshGPU Render::UploadMesh(const Mesh& mesh)
{
    MeshGPU gpuMesh;

    // Material
    gpuMesh.diffuseColor = mesh.diffuseColor;
    gpuMesh.textureID = 0;
    gpuMesh.num_indices = mesh.num_indices;


    // ========================================================
    // BUILD GPU VERTEX BUFFER
    // GPU layout:
    // Position XYZ
    // Normal XYZ
    // UV
    // Total: 8 floats per vertex.
    // ========================================================

    std::vector<float> gpuVertices;

    gpuVertices.reserve(
        static_cast<size_t>(mesh.num_vertices) * 8
    );

    std::vector<glm::vec3> generatedNormals;

    if (mesh.normals == nullptr)
    {
        generatedNormals.assign(
            mesh.num_vertices,
            glm::vec3(0.0f)
        );

        for (GLuint i = 0; i + 2 < mesh.num_indices; i += 3)
        {
            const GLuint i0 = mesh.indices[i];
            const GLuint i1 = mesh.indices[i + 1];
            const GLuint i2 = mesh.indices[i + 2];

            if (i0 >= mesh.num_vertices ||
                i1 >= mesh.num_vertices ||
                i2 >= mesh.num_vertices)
            {
                continue;
            }

            const glm::vec3 p0(
                mesh.vertices[i0 * 5],
                mesh.vertices[i0 * 5 + 1],
                mesh.vertices[i0 * 5 + 2]
            );

            const glm::vec3 p1(
                mesh.vertices[i1 * 5],
                mesh.vertices[i1 * 5 + 1],
                mesh.vertices[i1 * 5 + 2]
            );

            const glm::vec3 p2(
                mesh.vertices[i2 * 5],
                mesh.vertices[i2 * 5 + 1],
                mesh.vertices[i2 * 5 + 2]
            );

            const glm::vec3 normal =
                glm::cross(p1 - p0, p2 - p0);

            generatedNormals[i0] += normal;
            generatedNormals[i1] += normal;
            generatedNormals[i2] += normal;
        }
    }

    for (GLuint i = 0; i < mesh.num_vertices; ++i)
    {
        const size_t positionOffset =
            static_cast<size_t>(i) * 5;

        glm::vec3 normal;

        if (mesh.normals != nullptr)
        {
            normal = glm::vec3(
                mesh.normals[i * 3],
                mesh.normals[i * 3 + 1],
                mesh.normals[i * 3 + 2]
            );
        }
        else
        {
            normal = generatedNormals[i];
        }

        if (glm::dot(normal, normal) < 0.000001f)
            normal = glm::vec3(0.0f, 1.0f, 0.0f);
        else
            normal = glm::normalize(normal);

        gpuVertices.push_back(mesh.vertices[positionOffset + 0]);
        gpuVertices.push_back(mesh.vertices[positionOffset + 1]);
        gpuVertices.push_back(mesh.vertices[positionOffset + 2]);

        gpuVertices.push_back(normal.x);
        gpuVertices.push_back(normal.y);
        gpuVertices.push_back(normal.z);

        gpuVertices.push_back(mesh.vertices[positionOffset + 3]);
        gpuVertices.push_back(mesh.vertices[positionOffset + 4]);
    }

    // ========================================================
    // VAO
    // ========================================================

    glGenVertexArrays(1, &gpuMesh.VAO);
    glBindVertexArray(gpuMesh.VAO);

    // ========================================================
    // VBO
    // ========================================================

    glGenBuffers(1, &gpuMesh.VBO);
    glBindBuffer(GL_ARRAY_BUFFER, gpuMesh.VBO);

    glBufferData(
        GL_ARRAY_BUFFER,
        gpuVertices.size() * sizeof(float),
        gpuVertices.data(),
        GL_STATIC_DRAW
    );

    // ========================================================
    // EBO
    // ========================================================

    glGenBuffers(1, &gpuMesh.EBO);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpuMesh.EBO);

    glBufferData(
        GL_ELEMENT_ARRAY_BUFFER,
        mesh.num_indices * sizeof(GLuint),
        mesh.indices,
        GL_STATIC_DRAW
    );

    const GLsizei stride = 8 * sizeof(float);

    // Position XYZ - location 0.
    glVertexAttribPointer(
        0,
        3,
        GL_FLOAT,
        GL_FALSE,
        stride,
        (void*)0
    );

    glEnableVertexAttribArray(0);

    // Normal XYZ - location 1.
    glVertexAttribPointer(
        1,
        3,
        GL_FLOAT,
        GL_FALSE,
        stride,
        (void*)(3 * sizeof(float))
    );

    glEnableVertexAttribArray(1);

    // UV - location 2.
    glVertexAttribPointer(
        2,
        2,
        GL_FLOAT,
        GL_FALSE,
        stride,
        (void*)(6 * sizeof(float))
    );

    glEnableVertexAttribArray(2);


    gpuMesh.textureID = 0;

    if (mesh.diffuseTexture.empty())
    {
        LOG("No texture assigned to imported mesh");
    }
    else
    {
        // 1. Comprobar si la textura ya está cargada
        auto it = textureCache.find(mesh.diffuseTexture);

        if (it != textureCache.end())
        {
            // Reutilizar textura existente
            gpuMesh.textureID = it->second.textureID;
            gpuMesh.textureWidth = it->second.width;
            gpuMesh.textureHeight = it->second.height;

            LOG(
                "Reusing cached texture: GUID=%s, ID=%u",
                mesh.diffuseTexture.c_str(),
                gpuMesh.textureID
            );
        }
        else
        {
            // 2. La textura todavía no está cargada: leerla de Library
            LOG(
                "Loading texture from Library: %s",
                mesh.diffuseTexture.c_str()
            );

            Texture texture;

            if (Engine::GetInstance().resourceManager->LoadTextureFromLibrary(
                mesh.diffuseTexture,
                texture))
            {
                // 3. Subirla a la GPU
                GLuint textureID = UploadTexture(
                    texture,
                    mesh.diffuseTexture
                );

                if (textureID != 0)
                {
                    gpuMesh.textureID = textureID;
                    gpuMesh.textureWidth = texture.width;
                    gpuMesh.textureHeight = texture.height;

                    // 4. Guardar en caché
                    CachedTexture cachedTexture;
                    cachedTexture.textureID = textureID;
                    cachedTexture.width = texture.width;
                    cachedTexture.height = texture.height;

                    textureCache.emplace(
                        mesh.diffuseTexture,
                        cachedTexture
                    );

                    LOG(
                        "Texture uploaded and cached: GUID=%s, ID=%u",
                        mesh.diffuseTexture.c_str(),
                        textureID
                    );
                }
                else
                {
                    LOG(
                        "ERROR: OpenGL could not create texture: %s",
                        mesh.diffuseTexture.c_str()
                    );
                }
            }
            else
            {
                LOG(
                    "Failed to load texture from Library: %s",
                    mesh.diffuseTexture.c_str()
                );
            }
        }
    }

    // ========================================================
    // GENERAR GEOMETRÍA DE NORMALES
    // ========================================================

    std::vector<float> faceNormalVertices;
    std::vector<float> vertexNormalVertices;

    std::vector<glm::vec3> accumulatedNormals(
        mesh.num_vertices,
        glm::vec3(0.0f)
    );

    auto AddNormalLine = [](
        std::vector<float>& output,
        const glm::vec3& origin,
        const glm::vec3& direction)
        {
            // Inicio de la línea
            output.insert(output.end(), {
                origin.x, origin.y, origin.z,
                direction.x, direction.y, direction.z,
                0.0f
                });

            // Final de la línea
            output.insert(output.end(), {
                origin.x, origin.y, origin.z,
                direction.x, direction.y, direction.z,
                1.0f
                });
        };

    for (GLuint i = 0; i + 2 < mesh.num_indices; i += 3)
    {
        GLuint i0 = mesh.indices[i];
        GLuint i1 = mesh.indices[i + 1];
        GLuint i2 = mesh.indices[i + 2];

        if (i0 >= mesh.num_vertices ||
            i1 >= mesh.num_vertices ||
            i2 >= mesh.num_vertices)
        {
            continue;
        }

        glm::vec3 p0(
            mesh.vertices[i0 * 5],
            mesh.vertices[i0 * 5 + 1],
            mesh.vertices[i0 * 5 + 2]
        );

        glm::vec3 p1(
            mesh.vertices[i1 * 5],
            mesh.vertices[i1 * 5 + 1],
            mesh.vertices[i1 * 5 + 2]
        );

        glm::vec3 p2(
            mesh.vertices[i2 * 5],
            mesh.vertices[i2 * 5 + 1],
            mesh.vertices[i2 * 5 + 2]
        );

        glm::vec3 faceNormal =
            glm::cross(p1 - p0, p2 - p0);

        float normalLengthSquared =
            glm::dot(faceNormal, faceNormal);

        // Ignorar triángulos degenerados
        if (normalLengthSquared < 0.000001f)
            continue;

        glm::vec3 normalizedFaceNormal =
            glm::normalize(faceNormal);

        // Normal de cara: una por triángulo
        glm::vec3 center = (p0 + p1 + p2) / 3.0f;

        AddNormalLine(
            faceNormalVertices,
            center,
            normalizedFaceNormal
        );

        // Acumular para calcular las normales de vértice
        accumulatedNormals[i0] += faceNormal;
        accumulatedNormals[i1] += faceNormal;
        accumulatedNormals[i2] += faceNormal;
    }

    // ========================================================
    // NORMALES DE VÉRTICE
    // ========================================================

    for (GLuint i = 0; i < mesh.num_vertices; ++i)
    {
        glm::vec3 normal = accumulatedNormals[i];

        if (glm::dot(normal, normal) < 0.000001f)
            continue;

        normal = glm::normalize(normal);

        glm::vec3 position(
            mesh.vertices[i * 5],
            mesh.vertices[i * 5 + 1],
            mesh.vertices[i * 5 + 2]
        );

        AddNormalLine(
            vertexNormalVertices,
            position,
            normal
        );
    }

    // ========================================================
// GEOMETRÍA PARA SELECTION OUTLINE
// ========================================================

    std::vector<float> outlineVertices;

    outlineVertices.reserve(
        mesh.num_indices * 6
    );

    for (GLuint i = 0; i + 2 < mesh.num_indices; i += 3)
    {
        const GLuint indices[3] =
        {
            mesh.indices[i],
            mesh.indices[i + 1],
            mesh.indices[i + 2]
        };

        for (GLuint index : indices)
        {
            if (index >= mesh.num_vertices)
                continue;

            glm::vec3 position(
                mesh.vertices[index * 5],
                mesh.vertices[index * 5 + 1],
                mesh.vertices[index * 5 + 2]
            );

            glm::vec3 normal = accumulatedNormals[index];

            if (glm::dot(normal, normal) < 0.000001f)
                continue;

            normal = glm::normalize(normal);

            outlineVertices.insert(
                outlineVertices.end(),
                {
                    position.x, position.y, position.z,
                    normal.x, normal.y, normal.z
                }
            );
        }
    }

    // ========================================================
    // CREAR VAO Y VBO DE LAS NORMALES
    // ========================================================

    auto CreateNormalBuffers = [](
        const std::vector<float>& vertices,
        GLuint& vao,
        GLuint& vbo,
        GLsizei& vertexCount)
        {
            if (vertices.empty())
                return;

            vertexCount = static_cast<GLsizei>(
                vertices.size() / 7
                );

            glGenVertexArrays(1, &vao);
            glGenBuffers(1, &vbo);

            glBindVertexArray(vao);
            glBindBuffer(GL_ARRAY_BUFFER, vbo);

            glBufferData(
                GL_ARRAY_BUFFER,
                vertices.size() * sizeof(float),
                vertices.data(),
                GL_STATIC_DRAW
            );

            GLsizei stride = 7 * sizeof(float);

            // Origen
            glVertexAttribPointer(
                0, 3, GL_FLOAT, GL_FALSE,
                stride, (void*)0
            );
            glEnableVertexAttribArray(0);

            // Dirección
            glVertexAttribPointer(
                1, 3, GL_FLOAT, GL_FALSE,
                stride, (void*)(3 * sizeof(float))
            );
            glEnableVertexAttribArray(1);

            // Extremo (0 o 1)
            glVertexAttribPointer(
                2, 1, GL_FLOAT, GL_FALSE,
                stride, (void*)(6 * sizeof(float))
            );
            glEnableVertexAttribArray(2);

            glBindVertexArray(0);
            glBindBuffer(GL_ARRAY_BUFFER, 0);
        };

    CreateNormalBuffers(
        faceNormalVertices,
        gpuMesh.faceNormalVAO,
        gpuMesh.faceNormalVBO,
        gpuMesh.faceNormalVertexCount
    );

    CreateNormalBuffers(
        vertexNormalVertices,
        gpuMesh.vertexNormalVAO,
        gpuMesh.vertexNormalVBO,
        gpuMesh.vertexNormalVertexCount
    );

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    LOG(
        "GPU material: R=%.2f G=%.2f B=%.2f, texture=%u",
        gpuMesh.diffuseColor.r,
        gpuMesh.diffuseColor.g,
        gpuMesh.diffuseColor.b,
        gpuMesh.textureID
    );

    // ========================================================
// CREAR BUFFERS DEL OUTLINE
// ========================================================

    if (!outlineVertices.empty())
    {
        gpuMesh.outlineVertexCount =
            static_cast<GLsizei>(outlineVertices.size() / 6);

        glGenVertexArrays(1, &gpuMesh.outlineVAO);
        glGenBuffers(1, &gpuMesh.outlineVBO);

        glBindVertexArray(gpuMesh.outlineVAO);

        glBindBuffer(GL_ARRAY_BUFFER, gpuMesh.outlineVBO);

        glBufferData(
            GL_ARRAY_BUFFER,
            outlineVertices.size() * sizeof(float),
            outlineVertices.data(),
            GL_STATIC_DRAW
        );

        const GLsizei stride = 6 * sizeof(float);

        // Position
        glVertexAttribPointer(
            0,
            3,
            GL_FLOAT,
            GL_FALSE,
            stride,
            nullptr
        );

        glEnableVertexAttribArray(0);

        // Normal
        glVertexAttribPointer(
            1,
            3,
            GL_FLOAT,
            GL_FALSE,
            stride,
            reinterpret_cast<void*>(3 * sizeof(float))
        );

        glEnableVertexAttribArray(1);

        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    return gpuMesh;
}
// ============================================================
// DRAW MESH
// ============================================================

void Render::DrawMesh(const MeshGPU& mesh)
{
    glBindVertexArray(mesh.VAO);

    glDrawElements(
        GL_TRIANGLES,
        mesh.num_indices,
        GL_UNSIGNED_INT,
        nullptr
    );

    glBindVertexArray(0);
}

// ============================================================
// DELETE MESH
// Libera los recursos OpenGL de un mesh
// ============================================================

void Render::DeleteMesh(MeshGPU& mesh)
{
    if (mesh.EBO != 0)
    {
        glDeleteBuffers(
            1,
            &mesh.EBO
        );

        mesh.EBO = 0;
    }


    if (mesh.VBO != 0)
    {
        glDeleteBuffers(
            1,
            &mesh.VBO
        );

        mesh.VBO = 0;
    }


    if (mesh.VAO != 0)
    {
        glDeleteVertexArrays(
            1,
            &mesh.VAO
        );

        mesh.VAO = 0;
    }

    mesh.num_indices = 0;

    // Face normals
    if (mesh.faceNormalVBO != 0)
    {
        glDeleteBuffers(1, &mesh.faceNormalVBO);
        mesh.faceNormalVBO = 0;
    }

    if (mesh.faceNormalVAO != 0)
    {
        glDeleteVertexArrays(1, &mesh.faceNormalVAO);
        mesh.faceNormalVAO = 0;
    }

    // Vertex normals
    if (mesh.vertexNormalVBO != 0)
    {
        glDeleteBuffers(1, &mesh.vertexNormalVBO);
        mesh.vertexNormalVBO = 0;
    }

    if (mesh.vertexNormalVAO != 0)
    {
        glDeleteVertexArrays(1, &mesh.vertexNormalVAO);
        mesh.vertexNormalVAO = 0;
    }

    // Selection outline

    if (mesh.outlineVBO != 0)
    {
        glDeleteBuffers(1, &mesh.outlineVBO);
        mesh.outlineVBO = 0;
    }

    if (mesh.outlineVAO != 0)
    {
        glDeleteVertexArrays(1, &mesh.outlineVAO);
        mesh.outlineVAO = 0;
    }

    mesh.outlineVertexCount = 0;
    mesh.faceNormalVertexCount = 0;
    mesh.vertexNormalVertexCount = 0;

}

GLuint Render::UploadTexture(
    const Texture& texture,
    const std::string& textureGUID)
{
    GLuint id = 0;

    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);

    GLint minFilter = GL_LINEAR_MIPMAP_LINEAR;
    GLint magFilter = GL_LINEAR;

    GLint wrapMode = GL_REPEAT;

    if (!textureGUID.empty())
    {
        auto& resourceManager =
            *Engine::GetInstance().resourceManager;

        const AssetInfo* asset =
            resourceManager.GetAssetDatabase().FindByGUID(
                textureGUID
            );

        if (asset != nullptr)
        {
            auto filtering =
                asset->importOptions.find("option.filtering");

            if (filtering != asset->importOptions.end())
            {
                if (filtering->second == "nearest")
                {
                    minFilter = GL_NEAREST;
                    magFilter = GL_NEAREST;
                }
                else if (filtering->second == "linear")
                {
                    minFilter = GL_LINEAR;
                    magFilter = GL_LINEAR;
                }
                else if (filtering->second == "trilinear")
                {
                    minFilter = GL_LINEAR_MIPMAP_LINEAR;
                    magFilter = GL_LINEAR;
                }
            }

            auto wrapping =
                asset->importOptions.find("option.wrapping");

            if (wrapping != asset->importOptions.end())
            {
                if (wrapping->second == "clamp")
                    wrapMode = GL_CLAMP_TO_EDGE;
                else if (wrapping->second == "mirrored_repeat")
                    wrapMode = GL_MIRRORED_REPEAT;
                else
                    wrapMode = GL_REPEAT;
            }
        }
    }

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_MIN_FILTER,
        minFilter
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_MAG_FILTER,
        magFilter
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_S,
        wrapMode
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_T,
        wrapMode
    );

    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RGBA8,
        texture.width,
        texture.height,
        0,
        GL_RGBA,
        GL_UNSIGNED_BYTE,
        texture.pixels.data()
    );

    // Solo necesitamos mipmaps para filtros que los utilizan.
    if (minFilter == GL_LINEAR_MIPMAP_LINEAR)
        glGenerateMipmap(GL_TEXTURE_2D);

    glBindTexture(GL_TEXTURE_2D, 0);

    return id;
}

// ============================================================
// GET OR LOAD OVERRIDE TEXTURE
// ============================================================

GLuint Render::GetOrLoadOverrideTexture(
    const std::string& textureGUID)
{
    if (textureGUID.empty())
        return 0;

    // 1. Comprobar si ya está cargada.
    auto it = textureOverrides.find(textureGUID);

    if (it != textureOverrides.end())
        return it->second.textureID;

    // 2. Comprobar ResourceManager.
    auto& engine = Engine::GetInstance();

    if (engine.resourceManager == nullptr)
        return 0;

    // 3. Cargar la textura desde Library usando su GUID.
    Texture texture;

    if (!engine.resourceManager->LoadTextureFromLibrary(
        textureGUID,
        texture))
    {
        LOG(
            "Failed to load texture from Library: %s",
            textureGUID.c_str()
        );

        return 0;
    }

    // 4. Subir la textura a OpenGL.
    GLuint textureID = UploadTexture(texture);

    if (textureID == 0)
        return 0;

    // 5. Guardar en caché.
    TextureOverride overrideData;

    overrideData.textureID = textureID;
    overrideData.width = texture.width;
    overrideData.height = texture.height;

    textureOverrides.emplace(textureGUID, overrideData);

    LOG(
        "Texture loaded from Library: %s (%d x %d)",
        textureGUID.c_str(),
        texture.width,
        texture.height
    );

    return textureID;
}

// ============================================================
// PRE UPDATE
// Limpieza del framebuffer
// ============================================================

// Called before each loop iteration
bool Render::PreUpdate()
{
    bool ret = true;

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    return ret;
}


// ============================================================
// UPDATE
// ============================================================

// Called each loop iteration
bool Render::Update(float dt)
{
    return true;
}

// ============================================================
// POST UPDATE
// Renderizado del cubo
// ============================================================


bool Render::PostUpdate()
{
    // ========================================================
    // SINCRONIZAR MESHES CPU -> GPU
    // ========================================================

    auto& engine = Engine::GetInstance();

#ifndef SUPERENGINE_GAME_MODE
    static bool renderingGamePass = false;
#else
    const bool renderingGamePass = true;
#endif

    if (engine.resourceManager == nullptr)
    {
        LOG("ERROR: ResourceManager is null");
        return false;
    }

    const std::vector<Mesh>& cpuMeshes =
        engine.resourceManager->GetMeshes();

    // Mantener los índices CPU y GPU alineados.
    while (modelMeshes.size() < cpuMeshes.size())
    {
        const std::size_t meshIndex = modelMeshes.size();

        MeshGPU gpuMesh = UploadMesh(cpuMeshes[meshIndex]);

        modelMeshes.push_back(gpuMesh);

        LOG(
            "Mesh uploaded to GPU. CPU index: %zu | GPU index: %zu",
            meshIndex,
            modelMeshes.size() - 1
        );
    }

    // ========================================================
    // ESCENA Y FRAMEBUFFER
    // ========================================================

    auto scene = engine.scene;

    if (renderingGamePass)
        BindGameFramebuffer();
    else
        BindSceneFramebuffer();

    // ========================================================
    // OCTREE BAKE (SOLO AL ACTIVAR DEBUG DRAW)
    // ========================================================

    if (debugDrawOctree && !wasDebugDrawOctree)
    {
        if (scene != nullptr)
        {
            LOG("Debug Draw Octree enabled. Baking octree...");
            scene->RebuildOctree();
        }
    }

    wasDebugDrawOctree = debugDrawOctree;

    // ========================================================
    // MODO DE RENDERIZADO
    // ========================================================

    const bool useSceneCamera = renderingGamePass;

    // ========================================================
    // BUSCAR CÁMARAS DE LA ESCENA
    // ========================================================

    CameraComponent* activeCamera = nullptr;
    std::vector<CameraComponent*> sceneCameras;

    if (scene != nullptr)
    {
        std::function<void(GameObject&)> FindCameras;

        FindCameras = [&](GameObject& object)
            {
                if (!object.IsActive())
                    return;

                for (const auto& component : object.GetComponents())
                {
                    if (!component ||
                        component->GetType() != ComponentType::Camera ||
                        !component->IsActive())
                    {
                        continue;
                    }

                    auto* camera =
                        static_cast<CameraComponent*>(component.get());

                    sceneCameras.push_back(camera);

                    // Solo la cámara seleccionada es Main Camera.
                    if (object.GetUID() == scene->GetMainCameraUID())
                    {
                        activeCamera = camera;
                    }
                }

                // Buscar también en los hijos.
                for (const auto& child : object.GetChildren())
                {
                    if (child)
                        FindCameras(*child);
                }
            };

        for (const auto& root : scene->GetRootObjects())
        {
            if (root)
                FindCameras(*root);
        }
    }

    // ========================================================
    // ACTUALIZAR ASPECT RATIO DE LAS CÁMARAS
    // ========================================================

    const int currentWidth = renderingGamePass
        ? gameWidth
        : sceneWidth;

    const int currentHeight = renderingGamePass
        ? gameHeight
        : sceneHeight;

    const float aspectRatio =
        static_cast<float>(currentWidth) /
        static_cast<float>((std::max)(currentHeight, 1));

    for (CameraComponent* camera : sceneCameras)
    {
        if (camera)
            camera->SetAspectRatio(aspectRatio);
    }

    // ========================================================
    // OBTENER VIEW Y PROJECTION
    // ========================================================

    glm::mat4 view(1.0f);
    glm::mat4 projection(1.0f);

    const bool useSceneCameraForRendering =
        useSceneCamera && activeCamera != nullptr;

    if (useSceneCameraForRendering)
    {
        // Cámara principal de la escena.
        view = activeCamera->GetViewMatrix();
        projection = activeCamera->GetProjectionMatrix();
    }
    else if (!renderingGamePass && sceneCamera != nullptr)
    {
        // Cámara externa asignada al Render.
        view = sceneCamera->GetViewMatrix();
        projection = sceneCamera->GetProjectionMatrix();
    }
    else if (!useSceneCamera)
    {
        // Cámara del editor.
        engine.editorCamera.SetAspectRatio(
            static_cast<float>(sceneWidth),
            static_cast<float>(sceneHeight)
        );

        view = engine.editorCamera.GetViewMatrix();
        projection = engine.editorCamera.GetProjectionMatrix();
    }
    else
    {
        const std::string warningText =
            "No active camera available";

        bool warningAlreadyLogged = false;

        const auto& messages = Logger::GetMessages();

        for (const std::string& message : messages)
        {
            if (message.find(warningText) != std::string::npos)
            {
                warningAlreadyLogged = true;
                break;
            }
        }

        if (!warningAlreadyLogged)
        {
            LOG("WARNING: No active camera available");
        }

        if (renderingGamePass)
            UnbindGameFramebuffer();
        else
            UnbindSceneFramebuffer();

        return true;
    }

    // ========================================================
    // FRUSTUMS DE CULLING Y DEBUG
    // ========================================================

    std::vector<Frustum> cullingFrustums;
    std::vector<Frustum> debugFrustums;

    for (CameraComponent* camera : sceneCameras)
    {
        if (camera == nullptr)
            continue;

        const Frustum frustum = ExtractFrustum(
            camera->GetProjectionMatrix() *
            camera->GetViewMatrix()
        );

        // Culling acumulativo: basta con estar dentro
        // de uno de los frustums habilitados.
        if (camera->IsFrustumCullingEnabled())
        {
            cullingFrustums.push_back(frustum);
        }

        // Las AABBs se colorean solo respecto a Main Camera.
        if (camera == activeCamera)
        {
            debugFrustums.push_back(frustum);
        }
    }

    // ----------------------------------------------------
     // VISUALIZACIÓN DE LOS VOLÚMENES DE TODAS LAS CÁMARAS
     // SOLO EN SCENE VIEW
     // ----------------------------------------------------

    if (!renderingGamePass)
    {
        for (CameraComponent* camera : sceneCameras)
        {
            if (camera == nullptr)
                continue;

            DrawFrustum(
                *camera,
                aspectRatio,
                projection * view
            );
        }
    }

    // ========================================================
    // GRID
    // ========================================================

    if (!renderingGamePass)
    {
        DrawGrid(view, projection);
    }

    // ========================================================
    // SHADER DEL MODELO
    // ========================================================

    glUseProgram(shaderProgram);

    const GLint mvpLoc =
        glGetUniformLocation(shaderProgram, "mvp");

    const GLint modelLoc =
        glGetUniformLocation(shaderProgram, "model");

    const GLint hasTextureLoc =
        glGetUniformLocation(shaderProgram, "hasTexture");

    const GLint textureLoc =
        glGetUniformLocation(shaderProgram, "diffuseTexture");

    const GLint colorLoc =
        glGetUniformLocation(shaderProgram, "diffuseColor");

    glUniform1i(textureLoc, 0);

    // ========================================================
    // ESCENA
    // ========================================================

    if (scene != nullptr)
    {
        std::vector<const AABB*> debugAABBs;

        // ----------------------------------------------------
        // COMPROBAR SI UNA AABB INTERSECTA ALGÚN FRUSTUM
        // ----------------------------------------------------

        auto intersectsAnyFrustum = [&](const AABB& bounds)
            {
                if (!bounds.valid)
                    return false;

                for (const Frustum& frustum : cullingFrustums)
                {
                    if (!IsAABBOutsideFrustum(bounds, frustum))
                        return true;
                }

                return false;
            };

        // ----------------------------------------------------
        // PREPARAR CULLING MEDIANTE OCTREE
        // ----------------------------------------------------

        std::unordered_set<GameObject*> octreeVisibleObjects;

        const bool useOctreeCulling =
            !cullingFrustums.empty() &&
            scene->GetOctree().IsCreated();

        if (useOctreeCulling)
        {
            std::vector<GameObject*> visibleObjects;

            scene->GetOctree().Query(
                intersectsAnyFrustum,
                visibleObjects
            );

            for (GameObject* object : visibleObjects)
            {
                if (object != nullptr)
                    octreeVisibleObjects.insert(object);
            }
        }

        // ----------------------------------------------------
        // LAMBDA RECURSIVA PARA DIBUJAR GAMEOBJECTS
        // ----------------------------------------------------

        std::function<void(GameObject&)> DrawGameObject;

        DrawGameObject = [&](GameObject& object)
            {
                if (!object.IsActive())
                    return;

                // ------------------------------------------------
                // RECOGER AABB PARA DEBUG (SOLO EDICIÓN)
                // ------------------------------------------------

                if (!useSceneCamera &&
                    showAABBs &&
                    object.GetWorldAABB().valid)
                {
                    debugAABBs.push_back(&object.GetWorldAABB());
                }

                // ------------------------------------------------
                // OBTENER COMPONENTES
                // ------------------------------------------------

                Component* transformComponent =
                    object.GetComponent(ComponentType::Transform);

                Component* rendererComponent =
                    object.GetComponent(ComponentType::MeshRenderer);

                Component* textureComponent =
                    object.GetComponent(ComponentType::Texture);

                // ------------------------------------------------
                // DETERMINAR SI DEBEMOS DIBUJAR ESTE OBJETO
                // ------------------------------------------------

                bool shouldDrawObject = true;

                if (!cullingFrustums.empty() &&
                    rendererComponent != nullptr)
                {
                    const AABB& bounds = object.GetOwnWorldAABB();

                    if (bounds.valid)
                    {
                        if (object.IsStatic() && useOctreeCulling)
                        {
                            // Los objetos estáticos utilizan el Octree.
                            shouldDrawObject =
                                octreeVisibleObjects.find(&object) !=
                                octreeVisibleObjects.end();
                        }
                        else
                        {
                            // Los objetos dinámicos utilizan comprobación directa.
                            shouldDrawObject =
                                intersectsAnyFrustum(bounds);
                        }
                    }
                }

                // ------------------------------------------------
                // DIBUJAR MESH
                // ------------------------------------------------

                if (shouldDrawObject &&
                    transformComponent != nullptr &&
                    rendererComponent != nullptr)
                {
                    auto* transform =
                        static_cast<Transform*>(transformComponent);

                    auto* meshRenderer =
                        static_cast<MeshRenderer*>(rendererComponent);

                    const std::size_t index =
                        meshRenderer->GetMeshIndex();

                    if (meshRenderer->IsActive() &&
                        meshRenderer->HasMesh() &&
                        index < modelMeshes.size())
                    {
                        const MeshGPU& gpuMesh = modelMeshes[index];

                        // ----------------------------------------
                        // MATRIZ DEL OBJETO
                        // ----------------------------------------

                        const glm::mat4 model =
                            transform->GetWorldMatrix();

                        const glm::mat4 mvp =
                            projection * view * model;

                        glUniformMatrix4fv(
                            mvpLoc,
                            1,
                            GL_FALSE,
                            glm::value_ptr(mvp)
                        );

                        glUniformMatrix4fv(
                            modelLoc,
                            1,
                            GL_FALSE,
                            glm::value_ptr(model)
                        );

                        // ----------------------------------------
                        // MATERIAL
                        // ----------------------------------------

                        GLuint textureID = gpuMesh.textureID;

                        bool hasCustomTexture = false;

                        // ----------------------------------------
                        // TEXTURE COMPONENT
                        // ----------------------------------------

                        if (textureComponent != nullptr)
                        {
                            auto* texture =
                                static_cast<TextureComponent*>(textureComponent);

                            const std::string& textureGUID =
                                texture->GetTextureGUID();

                            if (!textureGUID.empty())
                            {
                                GLuint overrideID =
                                    GetOrLoadOverrideTexture(textureGUID);

                                if (overrideID != 0)
                                {
                                    textureID = overrideID;
                                    hasCustomTexture = true;
                                }
                            }
                        }

                        // ----------------------------------------
                        // CHECKERBOARD
                        // ----------------------------------------

                        // La textura personalizada tiene prioridad.
                        if (!hasCustomTexture &&
                            meshRenderer->GetUseCheckerboard())
                        {
                            textureID = checkerboardTexture;
                        }

                        glUniform4fv(
                            colorLoc,
                            1,
                            glm::value_ptr(gpuMesh.diffuseColor)
                        );

                        glUniform1i(
                            hasTextureLoc,
                            textureID != 0 ? GL_TRUE : GL_FALSE
                        );

                        glActiveTexture(GL_TEXTURE0);
                        glBindTexture(GL_TEXTURE_2D, textureID);

                        DrawMesh(gpuMesh);

                        // ----------------------------------------
                        // DEBUG DE NORMALES
                        // ----------------------------------------

                        if (meshRenderer->GetShowFaceNormals())
                        {
                            DrawNormals(
                                gpuMesh,
                                projection * view,
                                model,
                                true
                            );
                        }

                        if (meshRenderer->GetShowVertexNormals())
                        {
                            DrawNormals(
                                gpuMesh,
                                projection * view,
                                model,
                                false
                            );
                        }
                    }
                }

                // ------------------------------------------------
                // DIBUJAR HIJOS
                // ------------------------------------------------
                // No depende de shouldDrawObject: los hijos pueden
                // seguir siendo visibles aunque el padre no lo sea.

                for (const auto& child : object.GetChildren())
                {
                    if (child)
                        DrawGameObject(*child);
                }
            };

        // ====================================================
        // RECORRER OBJETOS RAÍZ
        // ====================================================

        for (const auto& object : scene->GetRootObjects())
        {
            if (object)
                DrawGameObject(*object);
        }

        // ========================================================
        // DEBUG VISUALIZATION (EDITOR ONLY)
        // ========================================================

        if (!useSceneCamera)
        {
            const GLboolean depthTestEnabled =
                glIsEnabled(GL_DEPTH_TEST);

            glDisable(GL_DEPTH_TEST);

            // ----------------------------------------------------
            // AABBs
            // ----------------------------------------------------

            for (const AABB* bounds : debugAABBs)
            {
                bool insideMainCameraFrustum = false;

                for (const Frustum& frustum : debugFrustums)
                {
                    if (!IsAABBOutsideFrustum(*bounds, frustum))
                    {
                        insideMainCameraFrustum = true;
                        break;
                    }
                }

                const glm::vec4 color = debugFrustums.empty()
                    ? glm::vec4(1.0f, 0.8f, 0.2f, 1.0f)
                    : insideMainCameraFrustum
                    ? glm::vec4(0.15f, 1.0f, 0.25f, 1.0f)
                    : glm::vec4(1.0f, 0.15f, 0.15f, 1.0f);

                DrawAABB(
                    *bounds,
                    projection * view,
                    color
                );
            }

            // ----------------------------------------------------
            // OCTREE DEBUG DRAW
            // ----------------------------------------------------

            if (debugDrawOctree &&
                scene->GetOctree().IsCreated())
            {
                std::vector<AABB> octreeBounds;

                scene->GetOctree().GetDebugBounds(octreeBounds);

                const glm::vec4 octreeColor(
                    0.1f,
                    0.8f,
                    1.0f,
                    1.0f
                );

                for (const AABB& bounds : octreeBounds)
                {
                    DrawAABB(
                        bounds,
                        projection * view,
                        octreeColor
                    );
                }
            }

            // ----------------------------------------------------
            // FRUSTUMS DE LAS CÁMARAS
            // ----------------------------------------------------

            if (!renderingGamePass)
            {
                for (CameraComponent* camera : sceneCameras)
                {
                    if (camera == nullptr)
                        continue;

                    DrawFrustum(
                        *camera,
                        aspectRatio,
                        projection * view
                    );
                }
            }

            // ----------------------------------------------------
            // SELECTION OUTLINE
            // ----------------------------------------------------

            if (selectedObject != nullptr)
            {
                DrawSelectionOutline(
                    selectedObject,
                    view,
                    projection
                );
            }

            // Restaurar estado de profundidad.
            if (depthTestEnabled)
                glEnable(GL_DEPTH_TEST);
        }
    }

    // ========================================================
    // LIMPIEZA
    // ========================================================

    glBindTexture(GL_TEXTURE_2D, 0);
    glBindVertexArray(0);
    glUseProgram(0);

#ifdef SUPERENGINE_GAME_MODE

    int windowWidth = 1;
    int windowHeight = 1;

    SDL_GetWindowSizeInPixels(
        Engine::GetInstance().window->GetWindow(),
        &windowWidth,
        &windowHeight
    );

    glBindFramebuffer(GL_READ_FRAMEBUFFER, sceneFBO);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);

    glBlitFramebuffer(
        0, 0,
        sceneWidth, sceneHeight,
        0, 0,
        windowWidth, windowHeight,
        GL_COLOR_BUFFER_BIT,
        GL_LINEAR
    );

#endif

    if (renderingGamePass)
        UnbindGameFramebuffer();
    else
        UnbindSceneFramebuffer();

#ifndef SUPERENGINE_GAME_MODE

    // Después de renderizar Scene, renderizar también Game.
    if (!renderingGamePass)
    {
        renderingGamePass = true;

        const bool gamePassResult = PostUpdate();

        renderingGamePass = false;

        if (!gamePassResult)
            return false;
    }

#endif

    return true;

    return true;
}



// ============================================================
// COMPILE SHADER
// ============================================================

GLuint Render::CompileShader(GLenum type, const char* source)
{
    GLuint shader = glCreateShader(type);

    glShaderSource(
        shader,
        1,
        &source,
        nullptr
    );

    glCompileShader(shader);


    // --------------------------------------------------------
    // Comprobar compilación
    // --------------------------------------------------------

    GLint success = 0;

    glGetShaderiv(
        shader,
        GL_COMPILE_STATUS,
        &success
    );

    if (success == GL_FALSE)
    {
        GLint logLength = 0;

        glGetShaderiv(
            shader,
            GL_INFO_LOG_LENGTH,
            &logLength
        );

        glDeleteShader(shader);

        return 0;
    }


    return shader;
}


// ============================================================
// LOAD SHADER SOURCE
// ============================================================

std::string Render::LoadShaderSource(const char* path)
{
    std::ifstream file(path);


    // --------------------------------------------------------
    // Comprobar archivo
    // --------------------------------------------------------

    if (!file.is_open())
    {
        LOG("Could not open shader file: %s", path);

        return "";
    }


    // --------------------------------------------------------
    // Leer contenido
    // --------------------------------------------------------

    std::stringstream buffer;

    buffer << file.rdbuf();


    return buffer.str();
}


// ============================================================
// CLEAN UP
// Liberación de recursos de OpenGL
// ============================================================

// Called before quitting
bool Render::CleanUp()
{
    LOG("Render::CleanUp");

    bool ret = true;

    // --------------------------------------------------------
    // MODEL PREVIEW CLEANUP
    // --------------------------------------------------------

    ClearModelThumbnails();
    ClearModelPreview();

    ClearImportSettingsTexturePreview();

    if (previewDepthRBO != 0)
    {
        glDeleteRenderbuffers(1, &previewDepthRBO);
        previewDepthRBO = 0;
    }

    if (previewColorTexture != 0)
    {
        glDeleteTextures(1, &previewColorTexture);
        previewColorTexture = 0;
    }

    if (previewFBO != 0)
    {
        glDeleteFramebuffers(1, &previewFBO);
        previewFBO = 0;
    }


    // --------------------------------------------------------
    // Liberar VBO
    // --------------------------------------------------------

    glDeleteBuffers(1, &VBO);


    // --------------------------------------------------------
    // Liberar VAO
    // --------------------------------------------------------

    glDeleteVertexArrays(1, &VAO);

    if (gridVBO != 0)
    {
        glDeleteBuffers(1, &gridVBO);
        gridVBO = 0;
    }

    if (gridVAO != 0)
    {
        glDeleteVertexArrays(1, &gridVAO);
        gridVAO = 0;
    }

    if (gridShaderProgram != 0)
    {
        glDeleteProgram(gridShaderProgram);
        gridShaderProgram = 0;
    }

    if (debugShaderProgram != 0)
    {
        glDeleteProgram(debugShaderProgram);
        debugShaderProgram = 0;
    }
    // --------------------------------------------------------
    // Liberar Shader Program
    // --------------------------------------------------------

    glDeleteProgram(shaderProgram);

    if (textureID != 0)
    {
        glDeleteTextures(1, &textureID);
        textureID = 0;
    }

    for (MeshGPU& mesh : modelMeshes)
    {
        DeleteMesh(mesh);
    }

    modelMeshes.clear();

    // Liberar texturas originales compartidas desde Library
    for (auto& pair : textureCache)
    {
        if (pair.second.textureID != 0)
        {
            glDeleteTextures(
                1,
                &pair.second.textureID
            );
        }
    }

    textureCache.clear();

    UnbindSceneFramebuffer();

    if (sceneDepthRBO != 0)
    {
        glDeleteRenderbuffers(1, &sceneDepthRBO);
        sceneDepthRBO = 0;
    }

    if (sceneTexture != 0)
    {
        glDeleteTextures(1, &sceneTexture);
        sceneTexture = 0;
    }

    if (sceneFBO != 0)
    {
        glDeleteFramebuffers(1, &sceneFBO);
        sceneFBO = 0;
    }

    if (gameDepthRBO != 0)
    {
        glDeleteRenderbuffers(1, &gameDepthRBO);
        gameDepthRBO = 0;
    }

    if (gameTexture != 0)
    {
        glDeleteTextures(1, &gameTexture);
        gameTexture = 0;
    }

    if (gameFBO != 0)
    {
        glDeleteFramebuffers(1, &gameFBO);
        gameFBO = 0;
    }

    if (normalShaderProgram != 0)
    {
        glDeleteProgram(normalShaderProgram);
        normalShaderProgram = 0;
    }

    // --------------------------------------------------------
    // Liberar texturas asignadas manualmente
    // --------------------------------------------------------

    if (checkerboardTexture != 0)
    {
        glDeleteTextures(1, &checkerboardTexture);
        checkerboardTexture = 0;
    }

    for (auto& pair : textureOverrides)
    {
        if (pair.second.textureID != 0)
        {
            glDeleteTextures(
                1,
                &pair.second.textureID
            );
        }
    }

    textureOverrides.clear();

    if (aabbVBO != 0)
    {
        glDeleteBuffers(1, &aabbVBO);
        aabbVBO = 0;
    }

    if (aabbVAO != 0)
    {
        glDeleteVertexArrays(1, &aabbVAO);
        aabbVAO = 0;
    }

    if (selectionOutlineShaderProgram != 0)
    {
        glDeleteProgram(selectionOutlineShaderProgram);
        selectionOutlineShaderProgram = 0;
    }

    return ret;
}

void Render::CreateGrid()
{
    const int halfSize = 10;
    const float spacing = 1.0f;

    std::vector<glm::vec3> vertices;

    for (int i = -halfSize; i <= halfSize; ++i)
    {
        float p = i * spacing;

        // Líneas paralelas al eje X
        vertices.emplace_back(
            -halfSize * spacing, 0.0f, p);
        vertices.emplace_back(
            halfSize * spacing, 0.0f, p);

        // Líneas paralelas al eje Z
        vertices.emplace_back(
            p, 0.0f, -halfSize * spacing);
        vertices.emplace_back(
            p, 0.0f, halfSize * spacing);
    }

    gridVertexCount = static_cast<GLsizei>(
        vertices.size());

    glGenVertexArrays(1, &gridVAO);
    glGenBuffers(1, &gridVBO);

    glBindVertexArray(gridVAO);

    glBindBuffer(GL_ARRAY_BUFFER, gridVBO);

    glBufferData(
        GL_ARRAY_BUFFER,
        vertices.size() * sizeof(glm::vec3),
        vertices.data(),
        GL_STATIC_DRAW
    );

    glVertexAttribPointer(
        0,
        3,
        GL_FLOAT,
        GL_FALSE,
        sizeof(glm::vec3),
        (void*)0
    );

    glEnableVertexAttribArray(0);

    glBindVertexArray(0);
}

void Render::DrawGrid(const Camera& camera)
{
    DrawGrid(
        camera.GetViewMatrix(),
        camera.GetProjectionMatrix()
    );
}

void Render::DrawGrid(
    const glm::mat4& view,
    const glm::mat4& projection)
{
    glUseProgram(gridShaderProgram);

    const glm::mat4 mvp =
        projection * view;

    const GLint mvpLoc =
        glGetUniformLocation(gridShaderProgram, "mvp");

    glUniformMatrix4fv(
        mvpLoc,
        1,
        GL_FALSE,
        glm::value_ptr(mvp)
    );

    const GLint colorLoc =
        glGetUniformLocation(gridShaderProgram, "gridColor");

    glUniform4f(
        colorLoc,
        0.35f,
        0.35f,
        0.35f,
        1.0f
    );

    glBindVertexArray(gridVAO);

    glDrawArrays(
        GL_LINES,
        0,
        gridVertexCount
    );

    glBindVertexArray(0);
}

void Render::CreateMeshObjects(
    GameObject& parent,
    std::size_t firstMesh,
    std::size_t meshCount)
{
    LOG("CreateMeshObjects: parent=%s, firstMesh=%d, meshCount=%d",
        parent.GetName().c_str(),
        static_cast<int>(firstMesh),
        static_cast<int>(meshCount));

    for (std::size_t i = firstMesh;
        i < firstMesh + meshCount;
        ++i)
    {
        GameObject& object = parent.CreateChild(
            "Mesh_" + std::to_string(i));

        LOG("Created GameObject: %s",
            object.GetName().c_str());

        auto& renderer =
            static_cast<MeshRenderer&>(
                object.CreateComponent(
                    ComponentType::MeshRenderer));

        renderer.SetMeshIndex(i);

        LOG("MeshRenderer created: object=%s, meshIndex=%d",
            object.GetName().c_str(),
            static_cast<int>(renderer.GetMeshIndex()));

        LOG("HasMesh: %s",
            renderer.HasMesh() ? "true" : "false");
    }
}

bool Render::CreateSceneFramebuffer(int width, int height)
{
    width = std::max(width, 1);
    height = std::max(height, 1);

    sceneWidth = width;
    sceneHeight = height;

    // Framebuffer
    glGenFramebuffers(1, &sceneFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, sceneFBO);

    // Textura de color
    glGenTextures(1, &sceneTexture);
    glBindTexture(GL_TEXTURE_2D, sceneTexture);

    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RGBA8,
        width,
        height,
        0,
        GL_RGBA,
        GL_UNSIGNED_BYTE,
        nullptr
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_MIN_FILTER,
        GL_LINEAR
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_MAG_FILTER,
        GL_LINEAR
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_S,
        GL_CLAMP_TO_EDGE
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_T,
        GL_CLAMP_TO_EDGE
    );

    glFramebufferTexture2D(
        GL_FRAMEBUFFER,
        GL_COLOR_ATTACHMENT0,
        GL_TEXTURE_2D,
        sceneTexture,
        0
    );

    // Profundidad + stencil
    glGenRenderbuffers(1, &sceneDepthRBO);
    glBindRenderbuffer(
        GL_RENDERBUFFER,
        sceneDepthRBO
    );

    glRenderbufferStorage(
        GL_RENDERBUFFER,
        GL_DEPTH24_STENCIL8,
        width,
        height
    );

    glFramebufferRenderbuffer(
        GL_FRAMEBUFFER,
        GL_DEPTH_STENCIL_ATTACHMENT,
        GL_RENDERBUFFER,
        sceneDepthRBO
    );

    // Comprobar que el framebuffer es válido
    const GLenum status =
        glCheckFramebufferStatus(GL_FRAMEBUFFER);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);

    if (status != GL_FRAMEBUFFER_COMPLETE)
    {
        LOG("Scene framebuffer is incomplete: %u", status);
        return false;
    }

    LOG("Scene framebuffer created: %dx%d", width, height);

    return true;
}

bool Render::CreateGameFramebuffer(int width, int height)
{
    width = std::max(width, 1);
    height = std::max(height, 1);

    gameWidth = width;
    gameHeight = height;

    glGenFramebuffers(1, &gameFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, gameFBO);

    // Color texture
    glGenTextures(1, &gameTexture);
    glBindTexture(GL_TEXTURE_2D, gameTexture);

    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RGBA8,
        width,
        height,
        0,
        GL_RGBA,
        GL_UNSIGNED_BYTE,
        nullptr
    );

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glFramebufferTexture2D(
        GL_FRAMEBUFFER,
        GL_COLOR_ATTACHMENT0,
        GL_TEXTURE_2D,
        gameTexture,
        0
    );

    // Depth + stencil
    glGenRenderbuffers(1, &gameDepthRBO);
    glBindRenderbuffer(GL_RENDERBUFFER, gameDepthRBO);

    glRenderbufferStorage(
        GL_RENDERBUFFER,
        GL_DEPTH24_STENCIL8,
        width,
        height
    );

    glFramebufferRenderbuffer(
        GL_FRAMEBUFFER,
        GL_DEPTH_STENCIL_ATTACHMENT,
        GL_RENDERBUFFER,
        gameDepthRBO
    );

    const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);

    if (status != GL_FRAMEBUFFER_COMPLETE)
    {
        LOG("Game framebuffer is incomplete: %u", status);
        return false;
    }

    LOG("Game framebuffer created: %dx%d", width, height);

    return true;
}

void Render::ResizeSceneFramebuffer(int width, int height)
{
    width = std::max(width, 1);
    height = std::max(height, 1);

    if (width == sceneWidth && height == sceneHeight)
        return;

    sceneWidth = width;
    sceneHeight = height;

    // Redimensionar textura de color
    glBindTexture(GL_TEXTURE_2D, sceneTexture);

    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RGBA8,
        width,
        height,
        0,
        GL_RGBA,
        GL_UNSIGNED_BYTE,
        nullptr
    );

    // Redimensionar buffer de profundidad
    glBindRenderbuffer(GL_RENDERBUFFER, sceneDepthRBO);

    glRenderbufferStorage(
        GL_RENDERBUFFER,
        GL_DEPTH24_STENCIL8,
        width,
        height
    );

    glBindTexture(GL_TEXTURE_2D, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
}

void Render::ResizeGameFramebuffer(int width, int height)
{
    width = std::max(width, 1);
    height = std::max(height, 1);

    if (width == gameWidth && height == gameHeight)
        return;

    gameWidth = width;
    gameHeight = height;

    glBindTexture(GL_TEXTURE_2D, gameTexture);

    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RGBA8,
        width,
        height,
        0,
        GL_RGBA,
        GL_UNSIGNED_BYTE,
        nullptr
    );

    glBindRenderbuffer(GL_RENDERBUFFER, gameDepthRBO);

    glRenderbufferStorage(
        GL_RENDERBUFFER,
        GL_DEPTH24_STENCIL8,
        width,
        height
    );

    glBindTexture(GL_TEXTURE_2D, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
}

void Render::SetGameViewportSize(int width, int height)
{
    ResizeGameFramebuffer(width, height);
}

void Render::BindGameFramebuffer()
{
    glBindFramebuffer(GL_FRAMEBUFFER, gameFBO);

    glViewport(0, 0, gameWidth, gameHeight);

    glClearColor(0.08f, 0.08f, 0.08f, 1.0f);

    glClear(
        GL_COLOR_BUFFER_BIT |
        GL_DEPTH_BUFFER_BIT |
        GL_STENCIL_BUFFER_BIT
    );
}

void Render::UnbindGameFramebuffer()
{
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    int width = 1;
    int height = 1;

    SDL_GetWindowSizeInPixels(
        Engine::GetInstance().window->GetWindow(),
        &width,
        &height
    );

    glViewport(0, 0, width, height);
}

void Render::SetSceneViewportSize(int width, int height)
{
    ResizeSceneFramebuffer(width, height);
}
void Render::BindSceneFramebuffer()
{
    glBindFramebuffer(GL_FRAMEBUFFER, sceneFBO);

    glViewport(0, 0, sceneWidth, sceneHeight);

    glClearColor(0.12f, 0.12f, 0.14f, 1.0f);

    glClear(
        GL_COLOR_BUFFER_BIT |
        GL_DEPTH_BUFFER_BIT |
        GL_STENCIL_BUFFER_BIT
    );
}

GLuint Render::GetTexturePreview(
    const std::string& textureGUID)
{
    return GetOrLoadOverrideTexture(textureGUID);
}

void Render::UnbindSceneFramebuffer()
{
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // Restaura el viewport de la ventana SDL.
    // Sustituye estas dimensiones por las de tu módulo Window.
    int width = 1;
    int height = 1;

    SDL_GetWindowSizeInPixels(
        Engine::GetInstance().window->GetWindow(),
        &width,
        &height
    );

    glViewport(0, 0, width, height);
}

GLuint Render::CompileNormalShader()
{
    const char* vertexSource = R"(
        #version 330 core

        layout(location = 0) in vec3 aOrigin;
        layout(location = 1) in vec3 aDirection;
        layout(location = 2) in float aEndpoint;

        uniform mat4 viewProjection;
        uniform mat4 model;
        uniform mat3 normalMatrix;
        uniform float normalLength;

        void main()
        {
            vec3 worldOrigin =
                vec3(model * vec4(aOrigin, 1.0));

            vec3 worldDirection =
                normalize(normalMatrix * aDirection);

            vec3 worldPosition =
                worldOrigin +
                worldDirection * aEndpoint * normalLength;

            gl_Position =
                viewProjection * vec4(worldPosition, 1.0);
        }
    )";

    const char* fragmentSource = R"(
        #version 330 core

        out vec4 FragColor;

        uniform vec3 normalColor;

        void main()
        {
            FragColor = vec4(normalColor, 1.0);
        }
    )";

    GLuint vertexShader =
        CompileShader(GL_VERTEX_SHADER, vertexSource);

    GLuint fragmentShader =
        CompileShader(GL_FRAGMENT_SHADER, fragmentSource);

    if (vertexShader == 0 || fragmentShader == 0)
    {
        if (vertexShader != 0)
            glDeleteShader(vertexShader);

        if (fragmentShader != 0)
            glDeleteShader(fragmentShader);

        LOG("Failed to compile normal shaders");
        return 0;
    }

    GLuint program = glCreateProgram();

    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);

    glLinkProgram(program);

    GLint success = GL_FALSE;

    glGetProgramiv(program, GL_LINK_STATUS, &success);

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    if (success == GL_FALSE)
    {
        LOG("Failed to link normal shader");

        glDeleteProgram(program);
        return 0;
    }

    return program;
}

void Render::DrawNormals(
    const MeshGPU& mesh,
    const glm::mat4& viewProjection,
    const glm::mat4& model,
    bool faceNormals)
{
    if (normalShaderProgram == 0)
        return;

    GLuint vao = faceNormals
        ? mesh.faceNormalVAO
        : mesh.vertexNormalVAO;

    GLsizei count = faceNormals
        ? mesh.faceNormalVertexCount
        : mesh.vertexNormalVertexCount;

    if (vao == 0 || count == 0)
        return;

    GLint previousProgram = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &previousProgram);

    glUseProgram(normalShaderProgram);

    GLint vpLocation = glGetUniformLocation(
        normalShaderProgram, "viewProjection"
    );

    GLint modelLocation = glGetUniformLocation(
        normalShaderProgram, "model"
    );

    GLint normalMatrixLocation = glGetUniformLocation(
        normalShaderProgram, "normalMatrix"
    );

    GLint lengthLocation = glGetUniformLocation(
        normalShaderProgram, "normalLength"
    );

    GLint colorLocation = glGetUniformLocation(
        normalShaderProgram, "normalColor"
    );

    glm::mat3 normalMatrix = glm::transpose(
        glm::inverse(glm::mat3(model))
    );

    glUniformMatrix4fv(
        vpLocation, 1, GL_FALSE,
        glm::value_ptr(viewProjection)
    );

    glUniformMatrix4fv(
        modelLocation, 1, GL_FALSE,
        glm::value_ptr(model)
    );

    glUniformMatrix3fv(
        normalMatrixLocation, 1, GL_FALSE,
        glm::value_ptr(normalMatrix)
    );

    glUniform1f(lengthLocation, normalLength);

    glUniform3fv(
        colorLocation, 1,
        glm::value_ptr(normalColor)
    );

    glLineWidth(2.0f);

    glBindVertexArray(vao);

    glDrawArrays(
        GL_LINES,
        0,
        count
    );

    glBindVertexArray(0);

    glUseProgram(previousProgram);
}

void Render::CreateCheckerboardTexture()
{
    const int size = 64;
    const int cellSize = 8;

    unsigned char pixels[size * size * 4];

    for (int y = 0; y < size; ++y)
    {
        for (int x = 0; x < size; ++x)
        {
            const bool white = ((x / cellSize) + (y / cellSize)) % 2 == 0;

            const unsigned char color = white ? 255 : 0;

            const int index = (y * size + x) * 4;

            pixels[index + 0] = color;
            pixels[index + 1] = color;
            pixels[index + 2] = color;
            pixels[index + 3] = 255;
        }
    }

    glGenTextures(1, &checkerboardTexture);
    glBindTexture(GL_TEXTURE_2D, checkerboardTexture);

    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RGBA8,
        size,
        size,
        0,
        GL_RGBA,
        GL_UNSIGNED_BYTE,
        pixels
    );

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

    glBindTexture(GL_TEXTURE_2D, 0);
}

bool Render::GetOverrideTextureInfo(
    const std::string& textureGUID,
    int& width,
    int& height
) const
{
    auto it = textureOverrides.find(textureGUID);

    if (it == textureOverrides.end() ||
        it->second.failed)
    {
        return false;
    }

    width = it->second.width;
    height = it->second.height;

    return true;
}

void Render::SetCamera(const Camera* camera)
{
    sceneCamera = camera;
}



void Render::DrawAABB(
    const AABB& bounds,
    const glm::mat4& viewProjection,
    const glm::vec4& color)
{
    if (!bounds.valid || debugShaderProgram == 0)
        return;

    if (aabbVAO == 0 || aabbVBO == 0)
    {
        glGenVertexArrays(1, &aabbVAO);
        glGenBuffers(1, &aabbVBO);

        glBindVertexArray(aabbVAO);
        glBindBuffer(GL_ARRAY_BUFFER, aabbVBO);

        glEnableVertexAttribArray(0);
        glVertexAttribPointer(
            0, 3, GL_FLOAT, GL_FALSE,
            5 * sizeof(float), nullptr
        );

        glEnableVertexAttribArray(1);
        glVertexAttribPointer(
            1, 2, GL_FLOAT, GL_FALSE,
            5 * sizeof(float),
            reinterpret_cast<void*>(3 * sizeof(float))
        );

        glBindVertexArray(0);
    }

    const std::array<glm::vec3, 8> corners = {
        glm::vec3(bounds.min.x, bounds.min.y, bounds.min.z),
        glm::vec3(bounds.max.x, bounds.min.y, bounds.min.z),
        glm::vec3(bounds.max.x, bounds.max.y, bounds.min.z),
        glm::vec3(bounds.min.x, bounds.max.y, bounds.min.z),

        glm::vec3(bounds.min.x, bounds.min.y, bounds.max.z),
        glm::vec3(bounds.max.x, bounds.min.y, bounds.max.z),
        glm::vec3(bounds.max.x, bounds.max.y, bounds.max.z),
        glm::vec3(bounds.min.x, bounds.max.y, bounds.max.z)
    };

    static const unsigned int edges[] = {
        0, 1, 1, 2, 2, 3, 3, 0,
        4, 5, 5, 6, 6, 7, 7, 4,
        0, 4, 1, 5, 2, 6, 3, 7
    };

    std::vector<float> vertices;
    vertices.reserve(24 * 5);

    for (unsigned int index : edges)
    {
        const glm::vec3& p = corners[index];

        vertices.insert(vertices.end(), {
            p.x, p.y, p.z,
            0.0f, 0.0f
            });
    }

    // Utilizar el shader de debug.
    glUseProgram(debugShaderProgram);

    const GLint mvpLoc =
        glGetUniformLocation(debugShaderProgram, "mvp");

    const GLint colorLoc =
        glGetUniformLocation(debugShaderProgram, "debugColor");

    glUniformMatrix4fv(
        mvpLoc, 1, GL_FALSE,
        glm::value_ptr(viewProjection)
    );

    glUniform4fv(
        colorLoc, 1,
        glm::value_ptr(color)
    );

    glBindVertexArray(aabbVAO);
    glBindBuffer(GL_ARRAY_BUFFER, aabbVBO);

    glBufferData(
        GL_ARRAY_BUFFER,
        vertices.size() * sizeof(float),
        vertices.data(),
        GL_DYNAMIC_DRAW
    );

    glDrawArrays(GL_LINES, 0, 24);

    glBindVertexArray(0);
}




void Render::DrawFrustum(
    const CameraComponent& camera,
    float aspectRatio,
    const glm::mat4& viewProjection)
{
    if (aspectRatio <= 0.0f || debugShaderProgram == 0)
        return;

    if (aabbVAO == 0 || aabbVBO == 0)
    {
        glGenVertexArrays(1, &aabbVAO);
        glGenBuffers(1, &aabbVBO);

        glBindVertexArray(aabbVAO);
        glBindBuffer(GL_ARRAY_BUFFER, aabbVBO);

        glEnableVertexAttribArray(0);
        glVertexAttribPointer(
            0, 3, GL_FLOAT, GL_FALSE,
            5 * sizeof(float), nullptr
        );

        glEnableVertexAttribArray(1);
        glVertexAttribPointer(
            1, 2, GL_FLOAT, GL_FALSE,
            5 * sizeof(float),
            reinterpret_cast<void*>(3 * sizeof(float))
        );

        glBindVertexArray(0);
    }

    const glm::vec3 position = camera.GetWorldPosition();
    const glm::vec3 front = camera.GetWorldFront();

    glm::vec3 right = glm::cross(
        camera.GetWorldUp(),
        front
    );

    if (glm::length(right) < 0.0001f)
        return;

    right = glm::normalize(right);

    const glm::vec3 up = glm::normalize(
        glm::cross(front, right)
    );

    const float nearPlane = camera.GetNearPlane();
    const float farPlane = camera.GetFarPlane();

    const float horizontalRadians =
        glm::radians(camera.GetHorizontalFOV());

    const float verticalRadians =
        2.0f * std::atan(
            std::tan(horizontalRadians * 0.5f) /
            aspectRatio
        );

    const float tanHorizontal =
        std::tan(horizontalRadians * 0.5f);

    const float tanVertical =
        std::tan(verticalRadians * 0.5f);

    auto GetPlaneCorners =
        [&](float distance, std::array<glm::vec3, 4>& corners)
        {
            const glm::vec3 center =
                position + front * distance;

            const float halfWidth =
                tanHorizontal * distance;

            const float halfHeight =
                tanVertical * distance;

            corners[0] = center - right * halfWidth + up * halfHeight;
            corners[1] = center + right * halfWidth + up * halfHeight;
            corners[2] = center + right * halfWidth - up * halfHeight;
            corners[3] = center - right * halfWidth - up * halfHeight;
        };

    std::array<glm::vec3, 4> nearCorners;
    std::array<glm::vec3, 4> farCorners;

    GetPlaneCorners(nearPlane, nearCorners);
    GetPlaneCorners(farPlane, farCorners);

    const std::array<glm::vec3, 8> corners = {
        nearCorners[0], nearCorners[1],
        nearCorners[2], nearCorners[3],
        farCorners[0], farCorners[1],
        farCorners[2], farCorners[3]
    };

    static const unsigned int edges[] = {
        0, 1, 1, 2, 2, 3, 3, 0,
        4, 5, 5, 6, 6, 7, 7, 4,
        0, 4, 1, 5, 2, 6, 3, 7
    };

    std::vector<float> vertices;
    vertices.reserve(24 * 5);

    for (unsigned int index : edges)
    {
        const glm::vec3& p = corners[index];

        vertices.insert(vertices.end(), {
            p.x, p.y, p.z,
            0.0f, 0.0f
            });
    }

    glUseProgram(debugShaderProgram);

    const GLint mvpLoc =
        glGetUniformLocation(debugShaderProgram, "mvp");

    const GLint colorLoc =
        glGetUniformLocation(debugShaderProgram, "debugColor");

    glUniformMatrix4fv(
        mvpLoc, 1, GL_FALSE,
        glm::value_ptr(viewProjection)
    );

    const glm::vec4 edgeColor(0.1f, 0.9f, 1.0f, 1.0f);

    glUniform4fv(
        colorLoc, 1,
        glm::value_ptr(edgeColor)
    );

    const GLboolean depthTestEnabled = glIsEnabled(GL_DEPTH_TEST);

    GLboolean depthMask;
    glGetBooleanv(GL_DEPTH_WRITEMASK, &depthMask);

    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);

    glBindVertexArray(aabbVAO);
    glBindBuffer(GL_ARRAY_BUFFER, aabbVBO);

    glBufferData(
        GL_ARRAY_BUFFER,
        vertices.size() * sizeof(float),
        vertices.data(),
        GL_DYNAMIC_DRAW
    );

    glDrawArrays(GL_LINES, 0, 24);

    glBindVertexArray(0);

    glDepthMask(depthMask);

    if (depthTestEnabled)
        glEnable(GL_DEPTH_TEST);
    else
        glDisable(GL_DEPTH_TEST);
}

GLuint Render::CompileSelectionOutlineShader()
{
    const char* vertexSource = R"(
        #version 330 core

        layout(location = 0) in vec3 aPosition;
        layout(location = 1) in vec3 aNormal;

        uniform mat4 model;
        uniform mat4 view;
        uniform mat4 projection;

        uniform vec2 viewportSize;
        uniform float outlineWidth;

        void main()
        {
            vec4 viewPosition =
                view * model * vec4(aPosition, 1.0);

            mat3 normalMatrix =
                transpose(inverse(mat3(view * model)));

            vec3 normalView =
                normalize(normalMatrix * aNormal);

            vec4 clipPosition =
                projection * viewPosition;

            vec4 projectedNormal =
                projection * vec4(normalView, 0.0);

            vec2 direction = projectedNormal.xy;

            float directionLength = length(direction);

            if (directionLength > 0.00001)
            {
                direction /= directionLength;

                clipPosition.xy +=
                    direction *
                    (outlineWidth * 2.0 / viewportSize) *
                    clipPosition.w;
            }

            gl_Position = clipPosition;
        }
    )";

    const char* fragmentSource = R"(
        #version 330 core

        out vec4 FragColor;

        void main()
        {
            FragColor = vec4(1.0, 0.45, 0.05, 1.0);
        }
    )";

    GLuint vertexShader =
        CompileShader(GL_VERTEX_SHADER, vertexSource);

    GLuint fragmentShader =
        CompileShader(GL_FRAGMENT_SHADER, fragmentSource);

    if (vertexShader == 0 || fragmentShader == 0)
    {
        if (vertexShader != 0)
            glDeleteShader(vertexShader);

        if (fragmentShader != 0)
            glDeleteShader(fragmentShader);

        return 0;
    }

    GLuint program = glCreateProgram();

    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);

    glLinkProgram(program);

    GLint success = GL_FALSE;

    glGetProgramiv(
        program,
        GL_LINK_STATUS,
        &success
    );

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    if (success == GL_FALSE)
    {
        glDeleteProgram(program);

        LOG("Failed to link selection outline shader");

        return 0;
    }

    return program;
}

void Render::DrawSelectionOutline(
    GameObject* object,
    const glm::mat4& view,
    const glm::mat4& projection)
{
    if (object == nullptr)
    {
        
        return;
    }

    if (!object->IsActive())
    {
        
        return;
    }

    if (selectionOutlineShaderProgram == 0)
    {
        
        return;
    }

    

    // Guardar algunos estados de OpenGL.
    const GLboolean previousStencil =
        glIsEnabled(GL_STENCIL_TEST);

    const GLboolean previousCull =
        glIsEnabled(GL_CULL_FACE);

    GLboolean previousDepthMask = GL_TRUE;
    GLboolean previousColorMask[4] =
    {
        GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE
    };

    GLint previousCullMode = GL_BACK;

    glGetBooleanv(GL_DEPTH_WRITEMASK, &previousDepthMask);
    glGetBooleanv(GL_COLOR_WRITEMASK, previousColorMask);
    glGetIntegerv(GL_CULL_FACE_MODE, &previousCullMode);

    const glm::mat4 viewProjection = projection * view;

    // ====================================================
    // PASADA 1: MARCAR LA GEOMETRÍA ORIGINAL EN STENCIL
    // ====================================================

    glEnable(GL_STENCIL_TEST);

    glStencilMask(0xFF);

    glStencilFunc(
        GL_ALWAYS,
        1,
        0xFF
    );

    glStencilOp(
        GL_KEEP,
        GL_KEEP,
        GL_REPLACE
    );

    glColorMask(
        GL_FALSE,
        GL_FALSE,
        GL_FALSE,
        GL_FALSE
    );

    glDepthMask(GL_FALSE);

    glUseProgram(shaderProgram);

    const GLint mvpLocation =
        glGetUniformLocation(shaderProgram, "mvp");

    std::function<void(GameObject&)> DrawOriginal;

    DrawOriginal = [&](GameObject& current)
        {
            if (!current.IsActive())
                return;

            Component* transformComponent =
                current.GetComponent(ComponentType::Transform);

            Component* rendererComponent =
                current.GetComponent(ComponentType::MeshRenderer);

            

            if (transformComponent != nullptr &&
                rendererComponent != nullptr)
            {
                auto* transform =
                    static_cast<Transform*>(transformComponent);

                auto* renderer =
                    static_cast<MeshRenderer*>(rendererComponent);

                const std::size_t meshIndex =
                    renderer->GetMeshIndex();

                if (renderer->IsActive() &&
                    renderer->HasMesh() &&
                    meshIndex < modelMeshes.size())
                {
                    

                    const glm::mat4 model =
                        transform->GetWorldMatrix();

                    const glm::mat4 mvp =
                        viewProjection * model;

                    glUniformMatrix4fv(
                        mvpLocation,
                        1,
                        GL_FALSE,
                        glm::value_ptr(mvp)
                    );

                    DrawMesh(modelMeshes[meshIndex]);
                }
            }

            for (const auto& child : current.GetChildren())
            {
                if (child)
                    DrawOriginal(*child);
            }
        };

    GLint previousDepthFunc = GL_LESS;
    glGetIntegerv(GL_DEPTH_FUNC, &previousDepthFunc);

    glDepthFunc(GL_LEQUAL);

    DrawOriginal(*object);

    glDepthFunc(previousDepthFunc);

    // ====================================================
    // PASADA 2: DIBUJAR LA GEOMETRÍA EXPANDIDA
    // ====================================================

    glColorMask(
        GL_TRUE,
        GL_TRUE,
        GL_TRUE,
        GL_TRUE
    );

    glStencilMask(0x00);

    glStencilFunc(
        GL_NOTEQUAL,
        1,
        0xFF
    );

    glStencilOp(
        GL_KEEP,
        GL_KEEP,
        GL_KEEP
    );

    glDepthMask(GL_FALSE);

    glEnable(GL_CULL_FACE);
    glCullFace(GL_FRONT);

    glUseProgram(selectionOutlineShaderProgram);

    const GLint modelLocation =
        glGetUniformLocation(
            selectionOutlineShaderProgram,
            "model"
        );

    const GLint viewLocation =
        glGetUniformLocation(
            selectionOutlineShaderProgram,
            "view"
        );

    const GLint projectionLocation =
        glGetUniformLocation(
            selectionOutlineShaderProgram,
            "projection"
        );

    const GLint viewportLocation =
        glGetUniformLocation(
            selectionOutlineShaderProgram,
            "viewportSize"
        );

    const GLint widthLocation =
        glGetUniformLocation(
            selectionOutlineShaderProgram,
            "outlineWidth"
        );

    glUniformMatrix4fv(
        viewLocation,
        1,
        GL_FALSE,
        glm::value_ptr(view)
    );

    glUniformMatrix4fv(
        projectionLocation,
        1,
        GL_FALSE,
        glm::value_ptr(projection)
    );

    glUniform2f(
        viewportLocation,
        static_cast<float>(sceneWidth),
        static_cast<float>(sceneHeight)
    );

    // Grosor del outline en píxeles.
    glUniform1f(widthLocation, 2.5f);

    std::function<void(GameObject&)> DrawExpanded;

    DrawExpanded = [&](GameObject& current)
        {
            if (!current.IsActive())
                return;

            Component* transformComponent =
                current.GetComponent(ComponentType::Transform);

            Component* rendererComponent =
                current.GetComponent(ComponentType::MeshRenderer);

            if (transformComponent != nullptr &&
                rendererComponent != nullptr)
            {
                auto* transform =
                    static_cast<Transform*>(transformComponent);

                auto* renderer =
                    static_cast<MeshRenderer*>(rendererComponent);

                const std::size_t meshIndex =
                    renderer->GetMeshIndex();

                if (renderer->IsActive() &&
                    renderer->HasMesh() &&
                    meshIndex < modelMeshes.size())
                {
                    const MeshGPU& mesh =
                        modelMeshes[meshIndex];
                    
                    if (mesh.outlineVAO != 0 &&
                        mesh.outlineVertexCount > 0)
                    {

                        const glm::mat4 model =
                            transform->GetWorldMatrix();

                        glUniformMatrix4fv(
                            modelLocation,
                            1,
                            GL_FALSE,
                            glm::value_ptr(model)
                        );
                        
                        glBindVertexArray(mesh.outlineVAO);

                        glDrawArrays(
                            GL_TRIANGLES,
                            0,
                            mesh.outlineVertexCount
                        );
                    }
                }
            }

            for (const auto& child : current.GetChildren())
            {
                if (child)
                    DrawExpanded(*child);
            }
        };

    DrawExpanded(*object);

    glBindVertexArray(0);

    // ====================================================
    // RESTAURAR ESTADOS
    // ====================================================

    glDepthMask(previousDepthMask);

    glColorMask(
        previousColorMask[0],
        previousColorMask[1],
        previousColorMask[2],
        previousColorMask[3]
    );

    glStencilMask(0xFF);

    if (previousStencil)
        glEnable(GL_STENCIL_TEST);
    else
        glDisable(GL_STENCIL_TEST);

    glCullFace(previousCullMode);

    if (previousCull)
        glEnable(GL_CULL_FACE);
    else
        glDisable(GL_CULL_FACE);

    glUseProgram(0);
}

void Render::InvalidateTexture(
    const std::string& textureGUID)
{
    auto it = textureCache.find(textureGUID);

    if (it == textureCache.end())
        return;

    if (it->second.textureID != 0)
    {
        glDeleteTextures(
            1,
            &it->second.textureID
        );
    }

    textureCache.erase(it);
}


void Render::InvalidateAssetPreview(
    const std::string& assetPath,
    const std::string& assetGUID)
{
    // --------------------------------------------------------
    // ELIMINAR TEXTURA DE PREVIEW
    // --------------------------------------------------------

    auto textureIt = textureOverrides.find(assetGUID);

    if (textureIt != textureOverrides.end())
    {
        if (textureIt->second.textureID != 0)
        {
            glDeleteTextures(
                1,
                &textureIt->second.textureID
            );
        }

        textureOverrides.erase(textureIt);
    }

    // --------------------------------------------------------
    // ELIMINAR TEXTURA CARGADA DESDE LIBRARY
    // --------------------------------------------------------

    InvalidateTexture(assetGUID);

    // --------------------------------------------------------
    // ELIMINAR MINIATURA 3D DEL MODELO
    // --------------------------------------------------------

    auto thumbnailIt = modelThumbnails.find(assetGUID);

    if (thumbnailIt != modelThumbnails.end())
    {
        if (thumbnailIt->second != 0)
        {
            glDeleteTextures(
                1,
                &thumbnailIt->second
            );
        }

        modelThumbnails.erase(thumbnailIt);
    }
}


// ============================================================
// CLEAR MODEL PREVIEW
// ============================================================

void Render::ClearModelPreview()
{
    for (MeshGPU& mesh : previewMeshes)
        DeleteMesh(mesh);

    previewMeshes.clear();

    previewCenter = glm::vec3(0.0f);
    previewRadius = 1.0f;
}

// ============================================================
// GET MODEL THUMBNAIL
// ============================================================

GLuint Render::GetModelThumbnail(
    const std::string& guid) const
{
    auto it = modelThumbnails.find(guid);

    if (it == modelThumbnails.end())
        return 0;

    return it->second;
}


// ============================================================
// CREATE MODEL THUMBNAIL
// ============================================================


GLuint Render::CreateModelThumbnail(
    const std::string& guid,
    int width,
    int height)
{
    if (guid.empty())
        return 0;

    auto it = modelThumbnails.find(guid);

    if (it != modelThumbnails.end())
        return it->second;

    // Renderizar el modelo en el framebuffer de preview.
    if (RenderModelPreview(width, height) == 0)
        return 0;

    GLuint thumbnailTexture = 0;

    glGenTextures(1, &thumbnailTexture);
    glBindTexture(GL_TEXTURE_2D, thumbnailTexture);

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_MIN_FILTER,
        GL_LINEAR
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_MAG_FILTER,
        GL_LINEAR
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_S,
        GL_CLAMP_TO_EDGE
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_T,
        GL_CLAMP_TO_EDGE
    );

    // IMPORTANTE:
    // Reservar almacenamiento para la textura destino.
    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RGBA8,
        width,
        height,
        0,
        GL_RGBA,
        GL_UNSIGNED_BYTE,
        nullptr
    );

    // Copiar el framebuffer a la textura independiente.
    glCopyImageSubData(
        previewColorTexture,
        GL_TEXTURE_2D,
        0,
        0, 0, 0,

        thumbnailTexture,
        GL_TEXTURE_2D,
        0,
        0, 0, 0,

        width,
        height,
        1
    );

    glBindTexture(GL_TEXTURE_2D, 0);

    modelThumbnails[guid] = thumbnailTexture;

    return thumbnailTexture;
}



// ============================================================
// CLEAR MODEL THUMBNAILS
// ============================================================

void Render::ClearModelThumbnails()
{
    for (auto& pair : modelThumbnails)
    {
        if (pair.second != 0)
        {
            glDeleteTextures(
                1,
                &pair.second
            );
        }
    }

    modelThumbnails.clear();
}

// ============================================================
// SET MODEL PREVIEW MESHES
// ============================================================

bool Render::SetModelPreviewMeshes(
    const std::vector<Mesh>& meshes)
{
    ClearModelPreview();

    if (meshes.empty())
    {
        LOG("Model preview: no meshes to display");
        return false;
    }

    glm::vec3 boundsMin(
        std::numeric_limits<float>::max()
    );

    glm::vec3 boundsMax(
        std::numeric_limits<float>::lowest()
    );

    // Calculate model bounds.
    for (const Mesh& mesh : meshes)
    {
        if (mesh.vertices == nullptr)
            continue;

        for (GLuint i = 0; i < mesh.num_vertices; ++i)
        {
            const glm::vec3 position(
                mesh.vertices[i * 5 + 0],
                mesh.vertices[i * 5 + 1],
                mesh.vertices[i * 5 + 2]
            );

            boundsMin = glm::min(boundsMin, position);
            boundsMax = glm::max(boundsMax, position);
        }
    }

    previewCenter = (boundsMin + boundsMax) * 0.5f;

    // Calculate radius.
    previewRadius = 0.0f;

    for (const Mesh& mesh : meshes)
    {
        if (mesh.vertices == nullptr)
            continue;

        for (GLuint i = 0; i < mesh.num_vertices; ++i)
        {
            const glm::vec3 position(
                mesh.vertices[i * 5 + 0],
                mesh.vertices[i * 5 + 1],
                mesh.vertices[i * 5 + 2]
            );

            previewRadius = (std::max)(
                previewRadius,
                glm::length(position - previewCenter)
                );
        }
    }

    if (previewRadius < 0.001f)
        previewRadius = 1.0f;

    // Upload preview meshes to GPU.
    for (const Mesh& mesh : meshes)
    {
        if (mesh.num_vertices == 0 ||
            mesh.num_indices == 0)
        {
            continue;
        }

        MeshGPU gpuMesh = UploadMesh(mesh);

        previewMeshes.push_back(gpuMesh);
    }

    LOG("Model preview loaded: %zu meshes",
        previewMeshes.size());

    return !previewMeshes.empty();
}


// ============================================================
// RENDER MODEL PREVIEW
// ============================================================

GLuint Render::RenderModelPreview(int width, int height)
{
    if (previewMeshes.empty())
        return 0;

    width = (std::max)(width, 1);
    height = (std::max)(height, 1);

    // --------------------------------------------------------
    // SAVE OPENGL STATE
    // --------------------------------------------------------

    GLint previousFramebuffer = 0;
    GLint previousViewport[4] = {};

    GLint previousProgram = 0;
    GLint previousVAO = 0;

    GLint previousActiveTexture = 0;
    GLint previousTexture = 0;

    glGetIntegerv(
        GL_FRAMEBUFFER_BINDING,
        &previousFramebuffer
    );

    glGetIntegerv(
        GL_VIEWPORT,
        previousViewport
    );

    glGetIntegerv(
        GL_CURRENT_PROGRAM,
        &previousProgram
    );

    glGetIntegerv(
        GL_VERTEX_ARRAY_BINDING,
        &previousVAO
    );

    glGetIntegerv(
        GL_ACTIVE_TEXTURE,
        &previousActiveTexture
    );

    glActiveTexture(GL_TEXTURE0);

    glGetIntegerv(
        GL_TEXTURE_BINDING_2D,
        &previousTexture
    );

    const GLboolean previousDepthTest =
        glIsEnabled(GL_DEPTH_TEST);

    const GLboolean previousCullFace =
        glIsEnabled(GL_CULL_FACE);

    // --------------------------------------------------------
    // CREATE FRAMEBUFFER IF NECESSARY
    // --------------------------------------------------------

    if (previewFBO == 0)
    {
        glGenFramebuffers(1, &previewFBO);

        glGenTextures(1, &previewColorTexture);

        glGenRenderbuffers(1, &previewDepthRBO);

        glBindFramebuffer(
            GL_FRAMEBUFFER,
            previewFBO
        );

        glBindTexture(
            GL_TEXTURE_2D,
            previewColorTexture
        );

        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_MIN_FILTER,
            GL_LINEAR
        );

        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_MAG_FILTER,
            GL_LINEAR
        );

        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_WRAP_S,
            GL_CLAMP_TO_EDGE
        );

        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_WRAP_T,
            GL_CLAMP_TO_EDGE
        );

        glFramebufferTexture2D(
            GL_FRAMEBUFFER,
            GL_COLOR_ATTACHMENT0,
            GL_TEXTURE_2D,
            previewColorTexture,
            0
        );

        glBindRenderbuffer(
            GL_RENDERBUFFER,
            previewDepthRBO
        );

        glFramebufferRenderbuffer(
            GL_FRAMEBUFFER,
            GL_DEPTH_ATTACHMENT,
            GL_RENDERBUFFER,
            previewDepthRBO
        );
    }

    // --------------------------------------------------------
    // RESIZE FRAMEBUFFER
    // --------------------------------------------------------

    if (previewWidth != width ||
        previewHeight != height)
    {
        previewWidth = width;
        previewHeight = height;

        glBindTexture(
            GL_TEXTURE_2D,
            previewColorTexture
        );

        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            GL_RGBA8,
            width,
            height,
            0,
            GL_RGBA,
            GL_UNSIGNED_BYTE,
            nullptr
        );

        glBindRenderbuffer(
            GL_RENDERBUFFER,
            previewDepthRBO
        );

        glRenderbufferStorage(
            GL_RENDERBUFFER,
            GL_DEPTH_COMPONENT24,
            width,
            height
        );
    }

    glBindFramebuffer(
        GL_FRAMEBUFFER,
        previewFBO
    );

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) !=
        GL_FRAMEBUFFER_COMPLETE)
    {
        LOG("ERROR: Model preview framebuffer incomplete");

        glBindFramebuffer(
            GL_FRAMEBUFFER,
            previousFramebuffer
        );

        glViewport(
            previousViewport[0],
            previousViewport[1],
            previousViewport[2],
            previousViewport[3]
        );

        glUseProgram(previousProgram);
        glBindVertexArray(previousVAO);

        glBindTexture(GL_TEXTURE_2D, previousTexture);
        glActiveTexture(previousActiveTexture);

        return 0;
    }

    glViewport(0, 0, width, height);

    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);

    glClearColor(
        0.16f,
        0.17f,
        0.20f,
        1.0f
    );

    glClear(
        GL_COLOR_BUFFER_BIT |
        GL_DEPTH_BUFFER_BIT
    );

    // --------------------------------------------------------
    // PREVIEW CAMERA
    // --------------------------------------------------------

    const float aspect =
        static_cast<float>(width) /
        static_cast<float>(height);

    const glm::vec3 cameraDirection =
        glm::normalize(glm::vec3(1.0f, 0.75f, 1.5f));

    const float cameraDistance =
        previewRadius * 3.0f;

    const glm::vec3 cameraPosition =
        previewCenter + cameraDirection * cameraDistance;

    const glm::mat4 view =
        glm::lookAt(
            cameraPosition,
            previewCenter,
            glm::vec3(0.0f, 1.0f, 0.0f)
        );

    const glm::mat4 projection =
        glm::perspective(
            glm::radians(45.0f),
            aspect,
            (std::max)(0.01f, previewRadius * 0.001f),
            cameraDistance + previewRadius * 10.0f
        );

    const glm::mat4 model =
        glm::scale(
            glm::translate(
                glm::mat4(1.0f),
                -previewCenter
            ),
            glm::vec3(1.0f)
        );

    // --------------------------------------------------------
    // DRAW MODEL
    // --------------------------------------------------------

    glUseProgram(shaderProgram);

    const GLint mvpLocation =
        glGetUniformLocation(shaderProgram, "mvp");

    const GLint modelLocation =
        glGetUniformLocation(shaderProgram, "model");

    const GLint hasTextureLocation =
        glGetUniformLocation(shaderProgram, "hasTexture");

    const GLint textureLocation =
        glGetUniformLocation(shaderProgram, "diffuseTexture");

    const GLint colorLocation =
        glGetUniformLocation(shaderProgram, "diffuseColor");

    glUniform1i(textureLocation, 0);

    for (const MeshGPU& mesh : previewMeshes)
    {
        const glm::mat4 mvp =
            projection * view * model;

        glUniformMatrix4fv(
            mvpLocation,
            1,
            GL_FALSE,
            glm::value_ptr(mvp)
        );

        glUniformMatrix4fv(
            modelLocation,
            1,
            GL_FALSE,
            glm::value_ptr(model)
        );

        glUniform4fv(
            colorLocation,
            1,
            glm::value_ptr(mesh.diffuseColor)
        );

        glUniform1i(
            hasTextureLocation,
            mesh.textureID != 0 ? GL_TRUE : GL_FALSE
        );

        glActiveTexture(GL_TEXTURE0);

        glBindTexture(
            GL_TEXTURE_2D,
            mesh.textureID
        );

        DrawMesh(mesh);
    }

    // --------------------------------------------------------
    // RESTORE OPENGL STATE
    // --------------------------------------------------------

    glBindTexture(
        GL_TEXTURE_2D,
        previousTexture
    );

    glActiveTexture(
        previousActiveTexture
    );

    glBindVertexArray(previousVAO);
    glUseProgram(previousProgram);

    glBindFramebuffer(
        GL_FRAMEBUFFER,
        previousFramebuffer
    );

    glViewport(
        previousViewport[0],
        previousViewport[1],
        previousViewport[2],
        previousViewport[3]
    );

    if (previousDepthTest)
        glEnable(GL_DEPTH_TEST);
    else
        glDisable(GL_DEPTH_TEST);

    if (previousCullFace)
        glEnable(GL_CULL_FACE);
    else
        glDisable(GL_CULL_FACE);

    return previewColorTexture;
}

// ============================================================
// IMPORT SETTINGS TEXTURE PREVIEW
// ============================================================

GLuint Render::UpdateImportSettingsTexturePreview(
    const Texture& texture,
    const std::string& filtering,
    const std::string& wrapping)
{
    if (texture.pixels.empty() ||
        texture.width <= 0 ||
        texture.height <= 0)
    {
        return 0;
    }

    // Eliminar la textura de preview anterior.
    ClearImportSettingsTexturePreview();

    glGenTextures(1, &importSettingsTexturePreview);

    glBindTexture(
        GL_TEXTURE_2D,
        importSettingsTexturePreview
    );

    // --------------------------------------------------------
    // FILTERING
    // --------------------------------------------------------

    GLint minFilter = GL_LINEAR_MIPMAP_LINEAR;
    GLint magFilter = GL_LINEAR;

    if (filtering == "nearest")
    {
        minFilter = GL_NEAREST;
        magFilter = GL_NEAREST;
    }
    else if (filtering == "linear")
    {
        minFilter = GL_LINEAR;
        magFilter = GL_LINEAR;
    }
    else if (filtering == "trilinear")
    {
        minFilter = GL_LINEAR_MIPMAP_LINEAR;
        magFilter = GL_LINEAR;
    }

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_MIN_FILTER,
        minFilter
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_MAG_FILTER,
        magFilter
    );

    // --------------------------------------------------------
    // WRAPPING
    // --------------------------------------------------------

    GLint wrapMode = GL_REPEAT;

    if (wrapping == "clamp")
    {
        wrapMode = GL_CLAMP_TO_EDGE;
    }
    else if (wrapping == "mirrored_repeat")
    {
        wrapMode = GL_MIRRORED_REPEAT;
    }

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_S,
        wrapMode
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_T,
        wrapMode
    );

    // --------------------------------------------------------
    // UPLOAD PIXELS
    // --------------------------------------------------------

    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RGBA8,
        texture.width,
        texture.height,
        0,
        GL_RGBA,
        GL_UNSIGNED_BYTE,
        texture.pixels.data()
    );

    if (minFilter == GL_LINEAR_MIPMAP_LINEAR)
    {
        glGenerateMipmap(GL_TEXTURE_2D);
    }

    glBindTexture(GL_TEXTURE_2D, 0);

    return importSettingsTexturePreview;
}


GLuint Render::GetImportSettingsTexturePreview() const
{
    return importSettingsTexturePreview;
}


void Render::ClearImportSettingsTexturePreview()
{
    if (importSettingsTexturePreview != 0)
    {
        glDeleteTextures(
            1,
            &importSettingsTexturePreview
        );

        importSettingsTexturePreview = 0;
    }
}

