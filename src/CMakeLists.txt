# The program, by layers (bottom to top): util -> platform -> core -> app.
# A layer never includes a header of a layer above it. Every .cpp and .h of
# these folders is compiled (re-run CMake after adding or removing a file).
# The launcher (launcher/, below) is a separate program on top of platform.

set(LAYERS util platform core app)

set(SOURCES "")
foreach(layer ${LAYERS})
    file(GLOB_RECURSE layer_files CONFIGURE_DEPENDS "${layer}/*.cpp" "${layer}/*.h")
    source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${layer_files})
    list(APPEND SOURCES ${layer_files})
endforeach()

add_executable(PrinceOfPersia WIN32 ${SOURCES})
# Headers are included by their layer: #include "platform/window.h"
target_include_directories(PrinceOfPersia PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(PrinceOfPersia PRIVATE SDL3::SDL3-static NukedOPL3)

# The translations (languages/ of the project) go next to the program, in
# its Languages folder: copied on every build, so that a text changed
# without touching the code reaches the game too. The whole folder, so that
# a new language file needs no new run of CMake
add_custom_target(CopyLanguages
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/languages"
            "$<TARGET_FILE_DIR:PrinceOfPersia>/Languages"
    COMMENT "Copying the translations")
add_dependencies(PrinceOfPersia CopyLanguages)

# Tools for development: the tests (--test-...) of the game and the
# launcher, and starting the game at any level, room or place (--level,
# --room, --start). Off for the players' builds (the releases):
#   cmake ... -DPOP1_DEV_TOOLS=OFF
# The original's own cheat word ("improved") is in both.
option(POP1_DEV_TOOLS "Tests and start options for development" ON)

# Folder of the game's files, given to the program when it is started from
# Visual Studio (F5): cmake -DPOP1_GAME_FOLDER=D:/path/to/the/game ...
set(POP1_GAME_FOLDER "" CACHE PATH "Game folder used when debugging from Visual Studio")
if(POP1_GAME_FOLDER)
    set_target_properties(PrinceOfPersia PROPERTIES
        VS_DEBUGGER_COMMAND_ARGUMENTS "--game-folder \"${POP1_GAME_FOLDER}\" improved")
endif()

# Launcher.exe: the window before the games (the games and their versions,
# the folder of the player's copy checked file by file, the game's language,
# updates of the collection). Dear ImGui drawn with SDL's renderer, on top of
# platform/ (it never includes core/ or app/: it asks the game itself for what
# it needs, such as the title screen's picture)
set(IMGUI_DIR "${THIRD_PARTY}/imgui")
set(LAUNCHER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/launcher")
set(LAUNCHER_ASSETS "${LAUNCHER_DIR}/assets/fonts/Inter-Regular.ttf" "${LAUNCHER_DIR}/assets/fonts/Inter-SemiBold.ttf"
                    "${LAUNCHER_DIR}/assets/fonts/Cinzel-Bold.ttf")
string(REPLACE ";" "," LAUNCHER_ASSET_LIST "${LAUNCHER_ASSETS}")
set(LAUNCHER_ASSET_CODE "${CMAKE_CURRENT_BINARY_DIR}/launcherAssets.cpp")
add_custom_command(
    OUTPUT "${LAUNCHER_ASSET_CODE}"
    COMMAND ${CMAKE_COMMAND} "-DFILES=${LAUNCHER_ASSET_LIST}" "-DOUTPUT=${LAUNCHER_ASSET_CODE}"
            -P "${LAUNCHER_DIR}/embedFiles.cmake"
    DEPENDS ${LAUNCHER_ASSETS} "${LAUNCHER_DIR}/embedFiles.cmake"
    COMMENT "Embedding the launcher's fonts")
file(GLOB LAUNCHER_SOURCES CONFIGURE_DEPENDS "${LAUNCHER_DIR}/*.cpp" "${LAUNCHER_DIR}/*.h")
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${LAUNCHER_SOURCES})
# The version of this build, shown by the launcher and compared with the
# newest release (a release build sets it; "dev" never looks for updates)
set(POP_VERSION "dev" CACHE STRING "Version of this build (release tag without v)")

add_executable(Launcher WIN32 ${LAUNCHER_SOURCES} "${LAUNCHER_ASSET_CODE}" platform/userData.cpp platform/userData.h
    "${IMGUI_DIR}/imgui.cpp" "${IMGUI_DIR}/imgui_draw.cpp" "${IMGUI_DIR}/imgui_tables.cpp"
    "${IMGUI_DIR}/imgui_widgets.cpp" "${IMGUI_DIR}/backends/imgui_impl_sdl3.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_sdlrenderer3.cpp")
target_include_directories(Launcher PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${LAUNCHER_DIR}" "${IMGUI_DIR}"
    "${IMGUI_DIR}/backends")
target_link_libraries(Launcher PRIVATE SDL3::SDL3-static)
target_compile_definitions(Launcher PRIVATE POP_VERSION="${POP_VERSION}")
if(MSVC)
    target_compile_definitions(Launcher PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
# Building it builds the game next to it, so it always starts the game as it is
add_dependencies(Launcher PrinceOfPersia)
set_target_properties(Launcher PROPERTIES VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:Launcher>")
set_property(DIRECTORY "${CMAKE_SOURCE_DIR}" PROPERTY VS_STARTUP_PROJECT Launcher)
if(POP1_GAME_FOLDER)
    set_target_properties(Launcher PROPERTIES VS_DEBUGGER_COMMAND_ARGUMENTS "--game-folder \"${POP1_GAME_FOLDER}\"")
endif()

if(POP1_DEV_TOOLS)
    target_compile_definitions(PrinceOfPersia PRIVATE POP1_DEV_TOOLS=1)
    target_compile_definitions(Launcher PRIVATE POP1_DEV_TOOLS=1)
else()
    target_compile_definitions(PrinceOfPersia PRIVATE POP1_DEV_TOOLS=0)
    target_compile_definitions(Launcher PRIVATE POP1_DEV_TOOLS=0)
endif()
