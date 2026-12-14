
cmake_minimum_required(VERSION 3.10)

project(SuperEngine CXX)

option(
    SUPERENGINE_GAME_MODE
    "Build without the editor"
    OFF
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(SDL3 CONFIG REQUIRED)
find_package(glad CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(DevIL REQUIRED)
find_package(assimp CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)

add_executable(SuperEngine
    Source/Main.cpp
    Source/Engine.cpp
    Source/Input.cpp
    Source/Log.cpp
    Source/Window.cpp
    Source/Render.cpp
    Source/Editor.cpp
    Source/Camera.cpp
    Source/ResourceManager.cpp
    Source/AssetDatabase.cpp
    Source/MeshSerializer.cpp
    Source/ModelImporter.cpp
    Source/TextureSerializer.cpp
    Source/TimeManager.cpp
    Source/Scene/Scene.cpp
    Source/Scene/GameObject.cpp
    Source/Scene/Component.cpp
    Source/Scene/Octree.cpp
    Source/Components/Transform.cpp
    Source/Components/MeshRenderer.cpp
    Source/Components/TextureComponent.cpp
    Source/Components/CameraComponent.cpp
		
    Include/Engine.h
    Include/Input.h
    Include/Log.h
    Include/Module.h
    Include/Window.h
    Include/Render.h
    Include/Editor.h
    Include/Camera.h
    Include/ResourceManager.h
    Include/AssetDatabase.h
    Include/MeshSerializer.h
    Include/TextureSerializer.h
    Include/TimeManager.h
    Include/ModelImporter.h
    Include/Mesh.h
    Include/Scene/Scene.h
    Include/Scene/GameObject.h
    Include/Scene/Component.h
    Include/Scene/AABB.h
    Include/Scene/Octree.h
    Include/Components/Transform.h
    Include/Components/MeshRenderer.h
    Include/Components/TextureComponent.h
    Include/Components/CameraComponent.h

)

target_include_directories(SuperEngine PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/Include
)
target_compile_definitions(SuperEngine PRIVATE
    SUPERENGINE_PROJECT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}"
)
if(SUPERENGINE_GAME_MODE)
    target_compile_definitions(SuperEngine PRIVATE
        SUPERENGINE_GAME_MODE=1
    )
endif()

target_link_libraries(SuperEngine PRIVATE
    SDL3::SDL3
    glad::glad
    imgui::imgui
    glm::glm
    DevIL::IL
    DevIL::ILU
    assimp::assimp
    nlohmann_json::nlohmann_json
)

add_custom_command(TARGET SuperEngine POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_CURRENT_SOURCE_DIR}/Assets
    $<TARGET_FILE_DIR:SuperEngine>/Assets
)
