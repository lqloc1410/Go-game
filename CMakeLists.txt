cmake_minimum_required(VERSION 3.16)
project(GoGame LANGUAGES CXX)

# AI-assisted: see AI168
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Threads REQUIRED)

option(GO_USE_SYSTEM_SFML "Prefer pre-installed SFML over FetchContent" OFF)

# AI-assisted: see AI156
# On Linux/macOS, reuse an already-installed SFML 2.x if available (e.g. Homebrew sfml@2 or apt libsfml-dev).
# On Windows, default to FetchContent for reproducible static builds without manual setup.
if(UNIX OR GO_USE_SYSTEM_SFML)
    if(APPLE)
        if(EXISTS "/opt/homebrew/opt/sfml@2")
            list(APPEND CMAKE_PREFIX_PATH "/opt/homebrew/opt/sfml@2")
        elseif(EXISTS "/usr/local/opt/sfml@2")
            list(APPEND CMAKE_PREFIX_PATH "/usr/local/opt/sfml@2")
        endif()
    endif()
    find_package(SFML 2.5 COMPONENTS graphics window system audio QUIET)
endif()

if(NOT SFML_FOUND)
    include(FetchContent)
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
    set(SFML_BUILD_NETWORK OFF CACHE BOOL "" FORCE)

    # SFML 2.6.1 bundles extlibs for Windows and macOS, not Linux.
    if(UNIX AND NOT APPLE)
        set(SFML_USE_SYSTEM_DEPS ON CACHE BOOL "Use system dependencies for SFML")
    else()
        option(SFML_USE_SYSTEM_DEPS "Use system dependencies for SFML" OFF)
    endif()

    FetchContent_Declare(SFML
        GIT_REPOSITORY https://github.com/SFML/SFML.git
        GIT_TAG 2.6.1
    )

    if(SFML_USE_SYSTEM_DEPS)
        list(APPEND CMAKE_IGNORE_PATH
            "${CMAKE_BINARY_DIR}/_deps/sfml-src/extlibs/headers"
            "${CMAKE_BINARY_DIR}/_deps/sfml-src/extlibs/libs-mingw/x64"
            "${CMAKE_BINARY_DIR}/_deps/sfml-src/extlibs/libs-mingw/x86"
        )

        set(SFML_DEPENDENCY_CACHE_VARS
            FLAC_INCLUDE_DIR FLAC_LIBRARY
            FREETYPE_INCLUDE_DIR_ft2build FREETYPE_INCLUDE_DIR_freetype2 FREETYPE_LIBRARY
            OGG_INCLUDE_DIR OGG_LIBRARY
            OPENAL_INCLUDE_DIR OPENAL_LIBRARY
            VORBIS_INCLUDE_DIR VORBIS_LIBRARY VORBISFILE_LIBRARY VORBISENC_LIBRARY
        )

        foreach(SFML_DEPENDENCY_VAR IN LISTS SFML_DEPENDENCY_CACHE_VARS)
            if("${${SFML_DEPENDENCY_VAR}}" MATCHES "extlibs")
                unset(${SFML_DEPENDENCY_VAR} CACHE)
            endif()
        endforeach()
    endif()

    FetchContent_MakeAvailable(SFML)
endif()

# AI-assisted: see AI112, AI156, AI168
option(GO_NATIVE "Compile with -march=native (fast, but only runs on this CPU)" ON)
if(MINGW)
    option(GO_LTO "Link-time optimization in Release builds" OFF)
else()
    option(GO_LTO "Link-time optimization in Release builds" ON)
endif()

include(CheckCXXCompilerFlag)
if(GO_NATIVE)
    check_cxx_compiler_flag("-march=native" COMPILER_SUPPORTS_MARCH_NATIVE)
endif()

include(CheckIPOSupported)
check_ipo_supported(RESULT IPO_OK OUTPUT IPO_MSG LANGUAGES CXX)
if(GO_LTO AND NOT IPO_OK)
    message(WARNING "LTO not supported by this toolchain: ${IPO_MSG}")
endif()

function(go_optimize target)
    if(GO_NATIVE AND COMPILER_SUPPORTS_MARCH_NATIVE)
        target_compile_options(${target} PRIVATE -march=native)
    endif()
    if(GO_LTO AND IPO_OK)
        set_property(TARGET ${target} PROPERTY INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
    endif()
endfunction()

# AI-assisted: see AI18, AI144, AI161
set(SOURCES
    src/mode/gameSession.cpp
    src/ui/fonts.cpp
    src/ui/hudView.cpp
    src/ui/board.cpp
    src/GameLogic.cpp
    src/ui/audio.cpp
    src/ui/button.cpp
    src/ui/menu.cpp
    src/Game.cpp
    src/GameParser.cpp
    src/AI.cpp
    src/ui/theme.cpp
    src/ui/savedview.cpp 
    src/ui/filedialog.cpp 
    src/ui/savestore.cpp
    src/ui/pref.cpp
    src/ui/settingsview.cpp 
)

add_library(GoCore STATIC ${SOURCES}
    src/ui/pref.cpp)
go_optimize(GoCore)
target_include_directories(GoCore PUBLIC include)
target_link_libraries(GoCore PUBLIC
    sfml-graphics
    sfml-window
    sfml-system
    sfml-audio
    Threads::Threads
)
# AI-assisted: see AI148
target_compile_definitions(GoCore PRIVATE GO_PROJECT_ROOT="${CMAKE_SOURCE_DIR}")

function(add_go_program e)
    # AI-assisted: see AI18, AI57, AI112, AI156, AI167
    add_executable(${e} src/${e}.cpp)
    target_link_libraries(${e} PRIVATE GoCore)

    add_custom_command(TARGET ${e} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/assets"
            "$<TARGET_FILE_DIR:${e}>/assets"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/lookup-tables"
            "$<TARGET_FILE_DIR:${e}>/lookup-tables"
    )

    if(WIN32)
        if(DEFINED sfml_SOURCE_DIR)
            if(CMAKE_SIZEOF_VOID_P EQUAL 8)
                set(_openal_arch "x64")
            else()
                set(_openal_arch "x86")
            endif()
            set(_openal_dll "${sfml_SOURCE_DIR}/extlibs/bin/${_openal_arch}/openal32.dll")
            if(EXISTS "${_openal_dll}")
                add_custom_command(TARGET ${e} POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        "${_openal_dll}"
                        "$<TARGET_FILE_DIR:${e}>"
                )
            endif()
        endif()

        if(MINGW)
            get_filename_component(MINGW_BIN "${CMAKE_CXX_COMPILER}" DIRECTORY)
            if(EXISTS "${MINGW_BIN}/libwinpthread-1.dll")
                add_custom_command(TARGET ${e} POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        "${MINGW_BIN}/libwinpthread-1.dll"
                        "$<TARGET_FILE_DIR:${e}>"
                )
            endif()
            target_link_options(${e} PRIVATE -static-libgcc -static-libstdc++)
        endif()
    elseif(APPLE AND DEFINED sfml_SOURCE_DIR AND NOT SFML_USE_SYSTEM_DEPS)
        set_target_properties(${e} PROPERTIES
            BUILD_RPATH "${sfml_SOURCE_DIR}/extlibs/libs-osx/Frameworks"
        )
    endif()

    go_optimize(${e})
endfunction()

add_go_program(main)
