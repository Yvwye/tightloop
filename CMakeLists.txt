cmake_minimum_required(VERSION 3.20)
project(TightLoop LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(tightloop
    src/app/main.cpp
    src/platform/Window.h
    src/platform/Win32Window.cpp
    src/platform/Gl.h
    src/platform/Gl.cpp
    src/core/FrameArena.h
    src/core/Log.h
    src/core/Math.h
    src/core/Engine.h
    src/core/Engine.cpp
    src/physics/CharacterController.h
    src/physics/CharacterController.cpp
    src/render/Renderer.h
    src/render/Renderer.cpp
    src/render/ViewModel.h
    src/render/ViewModel.cpp
    src/gameplay/Greybox.h
    src/gameplay/Greybox.cpp
    src/gameplay/WeaponSystem.h
    src/gameplay/WeaponSystem.cpp
    src/profile/Profiler.h
    src/profile/Profiler.cpp
)

target_include_directories(tightloop PRIVATE src)

if(MSVC)
    target_compile_options(tightloop PRIVATE /W4 /WX /permissive-)
else()
    target_compile_options(tightloop PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

if(WIN32)
    target_link_libraries(tightloop PRIVATE opengl32 user32 gdi32)
endif()
