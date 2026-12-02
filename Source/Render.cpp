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

#include "Components/TextureComponent.h"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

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
    // VÉRTICES DEL CUBO
    // ========================================================

    /*float vertices[] =
    {
       -0.5f, -0.5f, 0.0f,
        0.5f, -0.5f, 0.0f,
        -0.5f,  0.5f, 0.0f,
        0.5f,  0.5f, 0.0f
    };*/

    float vertices[] =
    {
        // =========================
        // CARA TRASERA
        // =========================

        // Posición              // Color              // UV
        -0.5f, -0.5f, -0.5f,    1.0f, 0.0f, 0.0f,    0.0f, 0.0f,
         0.5f, -0.5f, -0.5f,    0.0f, 1.0f, 0.0f,    1.0f, 0.0f,
         0.5f,  0.5f, -0.5f,    0.0f, 0.0f, 1.0f,    1.0f, 1.0f,
        -0.5f,  0.5f, -0.5f,    1.0f, 1.0f, 0.0f,    0.0f, 1.0f,


        // =========================
        // CARA FRONTAL
        // =========================

        -0.5f, -0.5f,  0.5f,    1.0f, 0.0f, 1.0f,    0.0f, 0.0f,
         0.5f, -0.5f,  0.5f,    0.0f, 1.0f, 1.0f,    1.0f, 0.0f,
         0.5f,  0.5f,  0.5f,    1.0f, 1.0f, 1.0f,    1.0f, 1.0f,
        -0.5f,  0.5f,  0.5f,    0.5f, 0.5f, 0.5f,    0.0f, 1.0f,


        // =========================
        // CARA IZQUIERDA
        // =========================

        -0.5f, -0.5f,  0.5f,    1.0f, 0.0f, 1.0f,    0.0f, 0.0f,
        -0.5f,  0.5f,  0.5f,    0.5f, 0.5f, 0.5f,    1.0f, 0.0f,
        -0.5f,  0.5f, -0.5f,    1.0f, 1.0f, 0.0f,    1.0f, 1.0f,
        -0.5f, -0.5f, -0.5f,    1.0f, 0.0f, 0.0f,    0.0f, 1.0f,


        // =========================
        // CARA DERECHA
        // =========================

         0.5f, -0.5f, -0.5f,    0.0f, 1.0f, 0.0f,    0.0f, 0.0f,
         0.5f,  0.5f, -0.5f,    0.0f, 0.0f, 1.0f,    1.0f, 0.0f,
         0.5f,  0.5f,  0.5f,    1.0f, 1.0f, 1.0f,    1.0f, 1.0f,
         0.5f, -0.5f,  0.5f,    0.0f, 1.0f, 1.0f,    0.0f, 1.0f,


         // =========================
         // CARA ABAJO
         // =========================

         -0.5f, -0.5f, -0.5f,    1.0f, 0.0f, 0.0f,    0.0f, 0.0f,
          0.5f, -0.5f, -0.5f,    0.0f, 1.0f, 0.0f,    1.0f, 0.0f,
          0.5f, -0.5f,  0.5f,    0.0f, 1.0f, 1.0f,    1.0f, 1.0f,
         -0.5f, -0.5f,  0.5f,    1.0f, 0.0f, 1.0f,    0.0f, 1.0f,


         // =========================
         // CARA ARRIBA
         // =========================

         -0.5f,  0.5f, -0.5f,    1.0f, 1.0f, 0.0f,    0.0f, 0.0f,
          0.5f,  0.5f, -0.5f,    0.0f, 0.0f, 1.0f,    1.0f, 0.0f,
          0.5f,  0.5f,  0.5f,    1.0f, 1.0f, 1.0f,    1.0f, 1.0f,
         -0.5f,  0.5f,  0.5f,    0.5f, 0.5f, 0.5f,    0.0f, 1.0f
    };


    // ========================================================
    // ÍNDICES DEL CUBO
    // ========================================================

    // 36 Índices (6 caras * 2 triángulos * 3 vértices)
    unsigned int indices[] =
    {
        // =========================
        // CARA TRASERA (-Z)
        // =========================

        0, 2, 1,
        0, 3, 2,


        // =========================
        // CARA FRONTAL (+Z)
        // =========================

        4, 5, 6,
        4, 6, 7,


        // =========================
        // CARA IZQUIERDA (-X)
        // =========================

        8, 9, 10,
        8, 10, 11,


        // =========================
        // CARA DERECHA (+X)
        // =========================

        12, 13, 14,
        12, 14, 15,


        // =========================
        // CARA ABAJO (-Y)
        // =========================

        16, 17, 18,
        16, 18, 19,


        // =========================
        // CARA ARRIBA (+Y)
        // =========================

        20, 22, 21,
        20, 23, 22
    };


    // ========================================================
    // VAO
    // ========================================================

    glGenVertexArrays(1, &VAO);
    glBindVertexArray(VAO);


    // ========================================================
    // VBO
    // ========================================================

    glGenBuffers(1, &VBO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);

    glBufferData(
        GL_ARRAY_BUFFER,
        sizeof(vertices),
        vertices,
        GL_STATIC_DRAW
    );


    /*unsigned int indices[] = {
        0,1,2,2,1,3
    };*/


    // ========================================================
    // EBO / INDEX BUFFER
    // ========================================================

    GLuint iBuff;

    glGenBuffers(1, &iBuff);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, iBuff);

    glBufferData(
        GL_ELEMENT_ARRAY_BUFFER,
        sizeof(indices),
        indices,
        GL_STATIC_DRAW
    );


    // ========================================================
    // ATRIBUTOS DE VÉRTICES
    // ========================================================

    //glVertexAttribPointer(
    //    0,
    //    3, //Esto es el size del vector de vertex
    //    GL_FLOAT,
    //    GL_FALSE,
    //    6 * sizeof(float),
    //    (void*)0
    //);


    // --------------------------------------------------------
    // Stride
    // --------------------------------------------------------

    // Stride = 6 floats (3 para Posición + 3 para Color)
    GLsizei stride = 8 * sizeof(float);


    // --------------------------------------------------------
    // Atributo 0: Posición
    // --------------------------------------------------------

    // Atributo 0: Posición (location = 0)
    glVertexAttribPointer(
        0,
        3,
        GL_FLOAT,
        GL_FALSE,
        stride,
        (void*)0
    );

    glEnableVertexAttribArray(0);


    // --------------------------------------------------------
    // Atributo 1: Color
    // --------------------------------------------------------

    // Atributo 1: Color (location = 1) ---> AQUÍ ESTÁ EL CAMBIO <---
    glVertexAttribPointer(
        1,
        3,
        GL_FLOAT,
        GL_FALSE,
        stride,
        (void*)(3 * sizeof(float)) // Offset de 3 floats
    );

    glEnableVertexAttribArray(1);


    // --------------------------------------------------------
    // Atributo 2: Coordenadas UV
    // --------------------------------------------------------

    // Atributo 2: Coordenadas de textura (UV)
    glVertexAttribPointer(
        2,
        2,
        GL_FLOAT,
        GL_FALSE,
        stride,
        (void*)(6 * sizeof(float))
    );

    glEnableVertexAttribArray(2);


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

    CreateGrid();
    CreateCheckerboardTexture();
    
    normalShaderProgram = CompileNormalShader();

    if (normalShaderProgram == 0)
    {
        LOG("Could not initialize normal shader");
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

    return ret;
}


// ============================================================
// START
// ============================================================

// Called before the first frame
bool Render::Start()
{
    LOG("Render::Start");

    auto& resourceManager =
        *Engine::GetInstance().resourceManager;

    auto scene = Engine::GetInstance().scene;

    if (!scene)
    {
        LOG("ERROR: Scene is null");
        return false;
    }

    // --------------------------------------------------------
    // CARGAR MODELO DESDE LIBRARY
    // --------------------------------------------------------

    const std::string bakerHouseGUID =
        "b8311929-33ce-4fb6-aa98-742ff349f826";

    if (!resourceManager.LoadModelFromLibrary(
        bakerHouseGUID,
        "BakerHouse"))
    {
        LOG("ERROR: Failed to load BakerHouse from Library");
        return false;
    }

    // --------------------------------------------------------
    // OBTENER MESHES
    // --------------------------------------------------------

    const auto& meshes = resourceManager.GetMeshes();

    if (meshes.empty())
    {
        LOG("ERROR: Model contains no meshes");
        return false;
    }

    // --------------------------------------------------------
    // SUBIR MESHES A GPU
    // --------------------------------------------------------

    modelMeshes.clear();

    for (const Mesh& mesh : meshes)
    {
        modelMeshes.push_back(UploadMesh(mesh));
    }

    LOG(
        "Uploaded %d meshes to GPU from Library",
        static_cast<int>(modelMeshes.size())
    );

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

    // VAO
    glGenVertexArrays(1, &gpuMesh.VAO);
    glBindVertexArray(gpuMesh.VAO);

    // VBO
    glGenBuffers(1, &gpuMesh.VBO);
    glBindBuffer(GL_ARRAY_BUFFER, gpuMesh.VBO);

    glBufferData(
        GL_ARRAY_BUFFER,
        mesh.num_vertices * 5 * sizeof(float),
        mesh.vertices,
        GL_STATIC_DRAW
    );

    // EBO
    glGenBuffers(1, &gpuMesh.EBO);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpuMesh.EBO);

    glBufferData(
        GL_ELEMENT_ARRAY_BUFFER,
        mesh.num_indices * sizeof(GLuint),
        mesh.indices,
        GL_STATIC_DRAW
    );

    // Posición XYZ
    glVertexAttribPointer(
        0,
        3,
        GL_FLOAT,
        GL_FALSE,
        5 * sizeof(float),
        (void*)0
    );
    glEnableVertexAttribArray(0);

    // UV
    glVertexAttribPointer(
        2,
        2,
        GL_FLOAT,
        GL_FALSE,
        5 * sizeof(float),
        (void*)(3 * sizeof(float))
    );
    glEnableVertexAttribArray(2);

    gpuMesh.textureID = 0;

    if (mesh.diffuseTexture.empty())
    {
        LOG("No texture assigned to imported mesh");
    }
    else
    {
        LOG(
            "Loading original texture: %s",
            mesh.diffuseTexture.c_str());

        Texture texture;

        if (Engine::GetInstance().resourceManager->LoadTexture(
            mesh.diffuseTexture.c_str(),
            texture))
        {
            gpuMesh.textureID = UploadTexture(texture);
            gpuMesh.textureWidth = texture.width;
            gpuMesh.textureHeight = texture.height;

            LOG(
                "Original texture uploaded: %s, ID=%u",
                mesh.diffuseTexture.c_str(),
                gpuMesh.textureID);
        }
        else
        {
            LOG(
                "Failed to load original texture: %s",
                mesh.diffuseTexture.c_str());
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

    if (mesh.textureID != 0)
    {
        glDeleteTextures(
            1,
            &mesh.textureID
        );

        mesh.textureID = 0;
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

    mesh.faceNormalVertexCount = 0;
    mesh.vertexNormalVertexCount = 0;

}

GLuint Render::UploadTexture(const Texture& texture)
{
    GLuint id = 0;

    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);


    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_MIN_FILTER,
        GL_LINEAR_MIPMAP_LINEAR
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_MAG_FILTER,
        GL_LINEAR
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_S,
        GL_REPEAT
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_T,
        GL_REPEAT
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


    glGenerateMipmap(GL_TEXTURE_2D);

    glBindTexture(GL_TEXTURE_2D, 0);

    return id;
}

// ============================================================
// GET OR LOAD OVERRIDE TEXTURE
// ============================================================

GLuint Render::GetOrLoadOverrideTexture(
    const std::string& path)
{
    if (path.empty())
        return 0;

    // 1. Comprobar caché
    auto it = textureOverrides.find(path);

    if (it != textureOverrides.end())
        return it->second.textureID;

    // 2. Cargar imagen
    auto& resourceManager =
        *Engine::GetInstance().resourceManager;

    Texture texture;

    if (!resourceManager.LoadTexture(path.c_str(), texture))
    {
        LOG("Failed to load texture override: %s",
            path.c_str());

        return 0;
    }

    // 3. Subir a OpenGL
    GLuint textureID = UploadTexture(texture);

    if (textureID == 0)
        return 0;

    // 4. Guardar ID y dimensiones
    TextureOverride overrideData;

    overrideData.textureID = textureID;
    overrideData.width = texture.width;
    overrideData.height = texture.height;

    textureOverrides.emplace(path, overrideData);

    LOG(
        "Texture override loaded: %s (%d x %d)",
        path.c_str(),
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
    // ========================================================
    // BUSCAR EL GAMEOBJECT DE LA CASA
    // ========================================================

    auto scene = Engine::GetInstance().scene;

    if (scene == nullptr)
        return true;

    GameObject* house = nullptr;

    for (const auto& object : scene->GetRootObjects())
    {
        if (object->GetName() == "BakerHouse")
        {
            house = object.get();
            break;
        }
    }

    if (house == nullptr)
        return true;

    // ========================================================
    // OBTENER EL TRANSFORM
    // ========================================================

    Component* component =
        house->GetComponent(ComponentType::Transform);

    if (component == nullptr)
        return true;

    Transform* transform =
        static_cast<Transform*>(component);

    // ========================================================
    // LEER TECLADO
    // ========================================================

    const bool* keyboard = SDL_GetKeyboardState(nullptr);

    // Velocidad de movimiento en unidades por segundo.
    const float speed = 3.0f;

    glm::vec3 movement(0.0f);

    // Eje X
    if (keyboard[SDL_SCANCODE_LEFT])
        movement.x -= speed * dt;

    if (keyboard[SDL_SCANCODE_RIGHT])
        movement.x += speed * dt;

    // Eje Z
    if (keyboard[SDL_SCANCODE_UP])
        movement.z -= speed * dt;

    if (keyboard[SDL_SCANCODE_DOWN])
        movement.z += speed * dt;

    // Eje Y
    if (keyboard[SDL_SCANCODE_PAGEUP])
        movement.y += speed * dt;

    if (keyboard[SDL_SCANCODE_PAGEDOWN])
        movement.y -= speed * dt;

    // ========================================================
    // APLICAR MOVIMIENTO AL TRANSFORM
    // ========================================================

    if (movement.x != 0.0f ||
        movement.y != 0.0f ||
        movement.z != 0.0f)
    {
        glm::vec3 position = transform->GetPosition();

        position += movement;

        transform->SetPosition(position);
    }

    return true;
}

// ============================================================
// POST UPDATE
// Renderizado del cubo
// ============================================================

// Called after each loop iteration
bool Render::PostUpdate()
{
    if (sceneCamera == nullptr)
        return true;

    BindSceneFramebuffer();

    // ========================================================
    // CÁMARA
    // ========================================================

    const glm::mat4 view =
        sceneCamera->GetViewMatrix();

    const glm::mat4 projection =
        sceneCamera->GetProjectionMatrix();

    // ========================================================
    // GRID
    // ========================================================

    DrawGrid(*sceneCamera);

    // ========================================================
    // SHADER DEL MODELO
    // ========================================================

    glUseProgram(shaderProgram);


    const GLint mvpLoc =
        glGetUniformLocation(shaderProgram, "mvp");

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

    auto scene = Engine::GetInstance().scene;

    if (scene)
    {
        // Lambda recursiva para dibujar cada GameObject
        std::function<void(GameObject&)> DrawGameObject;

        DrawGameObject = [&](GameObject& object)
            {
                // ------------------------------------------------
                // Obtener Transform
                // ------------------------------------------------

                Component* transformComponent =
                    object.GetComponent(ComponentType::Transform);

                // ------------------------------------------------
                // Obtener MeshRenderer
                // ------------------------------------------------

                Component* rendererComponent =
                    object.GetComponent(ComponentType::MeshRenderer);

                
                if (transformComponent != nullptr &&
                    rendererComponent != nullptr)
                {
                    auto* transform =
                        static_cast<Transform*>(transformComponent);

                    auto* meshRenderer =
                        static_cast<MeshRenderer*>(rendererComponent);

                    const std::size_t index =
                        meshRenderer->GetMeshIndex();

                    if (meshRenderer->HasMesh() &&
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

                        // --------------------------------------------------------
                        // MATERIAL: OVERRIDE MANUAL O TEXTURA ORIGINAL DEL FBX
                        // --------------------------------------------------------

                        GLuint textureID = gpuMesh.textureID;

                        if (meshRenderer->HasTextureOverride())
                        {
                            GLuint overrideID = GetOrLoadOverrideTexture(
                                meshRenderer->GetTexturePath()
                            );

                            if (overrideID != 0)
                                textureID = overrideID;
                        }

                        if (meshRenderer->GetUseCheckerboard())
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

                for (const auto& child : object.GetChildren())
                {
                    DrawGameObject(*child);
                }
            };

        // ====================================================
        // RECORRER OBJETOS RAÍZ
        // ====================================================

        for (const auto& object : scene->GetRootObjects())
        {
            DrawGameObject(*object);
        }
    }

    // ========================================================
    // LIMPIEZA
    // ========================================================

    glBindTexture(GL_TEXTURE_2D, 0);
    glBindVertexArray(0);
    glUseProgram(0);

    UnbindSceneFramebuffer();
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

    textureOverrides.clear();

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
    glUseProgram(gridShaderProgram);

    const glm::mat4 view =
        camera.GetViewMatrix();

    const glm::mat4 projection =
        camera.GetProjectionMatrix();

    const glm::mat4 model =
        glm::mat4(1.0f);

    const glm::mat4 mvp =
        projection * view * model;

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

GLuint Render::GetTexturePreview(const std::string& path)
{
    return GetOrLoadOverrideTexture(path);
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
    const std::string& path,
    int& width,
    int& height
) const
{
    auto it = textureOverrides.find(path);

    if (it == textureOverrides.end())
        return false;

    width = it->second.width;
    height = it->second.height;

    return true;
}

void Render::SetCamera(const Camera* camera)
{
    sceneCamera = camera;
}
//Framebuffers para el imgui
//Utilizar stack/LIFO para gameObjects (DFS)
//Memoria cache lifo, mirar
//Guardar indices de gameobjects para evitar punteros apuntando a null al hacer reparenting
//Guardar indices a materiales para no cargar a memoria materiales repetidos
//Separar importers de save/load | Solo Engine necesita import