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
    src/core/Json.h
    src/core/Engine.h
    src/core/Engine.cpp
    src/physics/CharacterController.h
    src/physics/CharacterController.cpp
    src/render/Renderer.h
    src/render/Renderer.cpp
    src/render/ViewModel.h
    src/render/ViewModel.cpp
    src/render/BitmapFont.h
    src/save/SaveSystem.h
    src/save/SaveSystem.cpp
    src/gameplay/Greybox.h
    src/gameplay/Greybox.cpp
    src/gameplay/WeaponSystem.h
    src/gameplay/WeaponSystem.cpp
    src/gameplay/items/Items.h
    src/gameplay/items/Items.cpp
    src/gameplay/inventory/GridInventory.h
    src/gameplay/inventory/GridInventory.cpp
    src/gameplay/ai/Sentinel.h
    src/gameplay/ai/Sentinel.cpp
    src/gameplay/raid/RaidState.h
    src/gameplay/raid/RaidState.cpp
    src/gameplay/meta/MetaState.h
    src/gameplay/meta/MetaState.cpp
    src/profile/Profiler.h
    src/profile/Profiler.cpp
)

target_include_directories(tightloop PRIVATE src)
target_compile_definitions(tightloop PRIVATE NOMINMAX)

if(MSVC)
    target_compile_options(tightloop PRIVATE /W4 /WX /permissive-)
else()
    target_compile_options(tightloop PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

if(WIN32)
    target_link_libraries(tightloop PRIVATE opengl32 user32 gdi32)
endif()

enable_testing()
add_executable(tightloop_test
    tests/test_m3.cpp
    src/save/SaveSystem.cpp
    src/gameplay/items/Items.cpp
    src/gameplay/inventory/GridInventory.cpp
    src/gameplay/raid/RaidState.cpp
    src/gameplay/meta/MetaState.cpp
    src/gameplay/ai/Sentinel.cpp
    src/physics/CharacterController.cpp
    src/profile/Profiler.cpp
)
target_include_directories(tightloop_test PRIVATE src)
target_compile_definitions(tightloop_test PRIVATE NOMINMAX)
if(MSVC)
    target_compile_options(tightloop_test PRIVATE /W4 /WX /permissive-)
else()
    target_compile_options(tightloop_test PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()
if(WIN32)
    target_link_libraries(tightloop_test PRIVATE user32)
endif()
add_test(NAME m3_logic COMMAND tightloop_test)
set_tests_properties(m3_logic PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
