# The programs, by layers (bottom to top): util -> platform -> core -> app.
# A layer never includes a header of a layer above it. Every .cpp and .h of
# these folders is compiled (re-run CMake after adding or removing a file).
#
# One program for each version, since their engines share nothing of their
# own: a mistake in one never stops the other from building or running.
#   PopCommon            util + platform: the window, sound, pad, UserData
#   PrinceOfPersia       Prince of Persia for DOS: core/pop1dos + app/pop1dos
#   PrinceOfPersiaSNES   Prince of Persia for the Super Nintendo:
#                        core/pop1snes + app/pop1snes
#   PrinceOfPersiaFMTowns  Prince of Persia for the FM Towns:
#                        core/pop1towns + app/pop1towns
#   PrinceOfPersia2      Prince of Persia 2 for DOS: core/pop2dos + app/pop2dos
# The launcher (launcher/, below) is a separate program on top of platform.

# Every .cpp and .h of these folders
function(pop_sources out)
    set(files "")
    foreach(folder ${ARGN})
        file(GLOB_RECURSE folder_files CONFIGURE_DEPENDS "${folder}/*.cpp" "${folder}/*.h")
        source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${folder_files})
        list(APPEND files ${folder_files})
    endforeach()
    set(${out} ${files} PARENT_SCOPE)
endfunction()

pop_sources(COMMON_SOURCES util platform)
add_library(PopCommon STATIC ${COMMON_SOURCES})
# Headers are included by their layer: #include "platform/window.h"
target_include_directories(PopCommon PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(PopCommon PUBLIC SDL3::SDL3-static PRIVATE xBRZ)

pop_sources(DOS_SOURCES core/pop1dos app/pop1dos)
# The collection's icon, in every program (Windows: its resources)
if(WIN32)
    set(ICON_RESOURCE "${CMAKE_CURRENT_SOURCE_DIR}/icon.rc")
endif()

add_executable(PrinceOfPersia WIN32 ${DOS_SOURCES} ${ICON_RESOURCE})
target_link_libraries(PrinceOfPersia PRIVATE PopCommon NukedOPL3)

pop_sources(SNES_SOURCES core/pop1snes app/pop1snes)
add_executable(PrinceOfPersiaSNES WIN32 ${SNES_SOURCES} ${ICON_RESOURCE})
target_link_libraries(PrinceOfPersiaSNES PRIVATE PopCommon)

pop_sources(TOWNS_SOURCES core/pop1towns app/pop1towns)
add_executable(PrinceOfPersiaFMTowns WIN32 ${TOWNS_SOURCES} ${ICON_RESOURCE})
target_link_libraries(PrinceOfPersiaFMTowns PRIVATE PopCommon NukedOPN2)

pop_sources(POP2_SOURCES core/pop2dos app/pop2dos)
add_executable(PrinceOfPersia2 WIN32 ${POP2_SOURCES} ${ICON_RESOURCE})
target_link_libraries(PrinceOfPersia2 PRIVATE PopCommon NukedOPL3)

# The translations (languages/ of the project) go next to the program, in
# its Languages folder: copied on every build, so that a text changed
# without touching the code reaches the game too. The whole folder, so that
# a new language file needs no new run of CMake
add_custom_target(CopyLanguages
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/languages"
            "$<TARGET_FILE_DIR:PrinceOfPersia>/Languages"
    COMMENT "Copying the translations")
add_dependencies(PrinceOfPersia CopyLanguages)
add_dependencies(PrinceOfPersiaSNES CopyLanguages)
add_dependencies(PrinceOfPersia2 CopyLanguages)
add_dependencies(PrinceOfPersiaFMTowns CopyLanguages)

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
# The same for the Super Nintendo's: the folder of the ROM
set(POP1_SNES_FOLDER "" CACHE PATH "ROM folder used when debugging the Super Nintendo version from Visual Studio")
if(POP1_SNES_FOLDER)
    set_target_properties(PrinceOfPersiaSNES PROPERTIES
        VS_DEBUGGER_COMMAND_ARGUMENTS "--game-folder \"${POP1_SNES_FOLDER}\"")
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

add_executable(Launcher WIN32 ${LAUNCHER_SOURCES} "${LAUNCHER_ASSET_CODE}" ${ICON_RESOURCE}
    platform/userData.cpp platform/userData.h platform/windowIcon.cpp platform/windowIcon.h
    util/crc32.cpp util/crc32.h util/cdImage.cpp util/cdImage.h
    "${IMGUI_DIR}/imgui.cpp" "${IMGUI_DIR}/imgui_draw.cpp" "${IMGUI_DIR}/imgui_tables.cpp"
    "${IMGUI_DIR}/imgui_widgets.cpp" "${IMGUI_DIR}/backends/imgui_impl_sdl3.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_sdlrenderer3.cpp")
target_include_directories(Launcher PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${LAUNCHER_DIR}" "${IMGUI_DIR}"
    "${IMGUI_DIR}/backends")
target_link_libraries(Launcher PRIVATE SDL3::SDL3-static)
target_compile_definitions(Launcher PRIVATE POP_VERSION="${POP_VERSION}")
# The names of the package's Languages files, for the launcher to see that
# none is missing (an update by a launcher before 0.0.5 left that folder old)
file(GLOB POP_LANGUAGE_PATHS CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/languages/*")
set(POP_LANGUAGE_NAMES "")
foreach(path ${POP_LANGUAGE_PATHS})
    get_filename_component(name "${path}" NAME)
    list(APPEND POP_LANGUAGE_NAMES "${name}")
endforeach()
string(REPLACE ";" "," POP_LANGUAGE_FILES "${POP_LANGUAGE_NAMES}")
target_compile_definitions(Launcher PRIVATE POP_LANGUAGE_FILES="${POP_LANGUAGE_FILES}")
if(MSVC)
    target_compile_definitions(Launcher PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
# Building it builds the games next to it, so it always starts them as they are
add_dependencies(Launcher PrinceOfPersia PrinceOfPersiaSNES PrinceOfPersiaFMTowns PrinceOfPersia2)
set_target_properties(Launcher PROPERTIES VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:Launcher>")
set_property(DIRECTORY "${CMAKE_SOURCE_DIR}" PROPERTY VS_STARTUP_PROJECT Launcher)
if(POP1_GAME_FOLDER)
    set_target_properties(Launcher PROPERTIES VS_DEBUGGER_COMMAND_ARGUMENTS "--game-folder \"${POP1_GAME_FOLDER}\"")
endif()

if(POP1_DEV_TOOLS)
    set(DEV_TOOLS 1)
else()
    set(DEV_TOOLS 0)
endif()
foreach(target PrinceOfPersia PrinceOfPersiaSNES PrinceOfPersiaFMTowns PrinceOfPersia2 Launcher)
    target_compile_definitions(${target} PRIVATE POP1_DEV_TOOLS=${DEV_TOOLS})
endforeach()

# Android: an app is one program, libmain.so (SDL's Java side starts it), so
# the launcher and the four games go into one library with android/ as its
# entry (android/androidMain.cpp; each main.cpp renames its main there).
# android/app/build.gradle builds only this target
if(ANDROID)
    file(GLOB ANDROID_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/android/*.cpp")
    add_library(PopAndroid SHARED ${ANDROID_SOURCES} ${DOS_SOURCES} ${SNES_SOURCES} ${TOWNS_SOURCES} ${POP2_SOURCES}
        ${LAUNCHER_SOURCES} "${LAUNCHER_ASSET_CODE}"
        "${IMGUI_DIR}/imgui.cpp" "${IMGUI_DIR}/imgui_draw.cpp" "${IMGUI_DIR}/imgui_tables.cpp"
        "${IMGUI_DIR}/imgui_widgets.cpp" "${IMGUI_DIR}/backends/imgui_impl_sdl3.cpp"
        "${IMGUI_DIR}/backends/imgui_impl_sdlrenderer3.cpp")
    set_target_properties(PopAndroid PROPERTIES OUTPUT_NAME main)
    target_include_directories(PopAndroid PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${LAUNCHER_DIR}" "${IMGUI_DIR}"
        "${IMGUI_DIR}/backends")
    target_link_libraries(PopAndroid PRIVATE PopCommon NukedOPL3 NukedOPN2 android log)
    target_compile_definitions(PopAndroid PRIVATE POP_VERSION="${POP_VERSION}"
        POP_LANGUAGE_FILES="${POP_LANGUAGE_FILES}" POP1_DEV_TOOLS=${DEV_TOOLS})
endif()
