cmake_minimum_required(VERSION 4.0)
project(BloodMoney LANGUAGES C CXX ASM_MASM)
set(CMAKE_CXX_STANDARD 20)

# Glacier options
option(GLACIER_IN_EDITOR "Enable editor mode" OFF)

if(NOT TARGET Ogg::ogg)
    set(INSTALL_DOCS OFF CACHE BOOL "" FORCE)
    set(INSTALL_PKG_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
    set(INSTALL_CMAKE_PACKAGE_MODULE OFF CACHE BOOL "" FORCE)
    add_subdirectory(
        ${CMAKE_CURRENT_SOURCE_DIR}/../Modules/libogg-1.3.6
        ${CMAKE_CURRENT_BINARY_DIR}/libogg
    )
endif()

if(NOT TARGET vorbis)
    set(OGG_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../Modules/libogg-1.3.6/include CACHE PATH "" FORCE)
    set(OGG_LIBRARY ogg CACHE STRING "" FORCE)
    add_subdirectory(
        ${CMAKE_CURRENT_SOURCE_DIR}/../Modules/libvorbis-1.3.7
        ${CMAKE_CURRENT_BINARY_DIR}/libvorbis
    )
endif()

file(GLOB_RECURSE GLACIER_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/source/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/source/*.h
)
# Registrar discovery below reads source contents, so changing a registration
# macro in an existing file must also trigger CMake regeneration.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${GLACIER_SOURCES})

set(GLACIER_ASM_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/source/EventBase/ScriptCoroutineScheduler.asm
)

# Common dependencies (put all dependencies here!)
set(GLACIER_COMMON_LIBS
    PRIVATE
        zlib
        jpeg
        vorbis
    PUBLIC
        HF::Core
        stlport
        BinkVideoInterface
        Quazal
        BuildInfo
)

set(GLACIER_COMMON_INCLUDE_DIRS)

# Windows specific dependencies
if(WIN32)
    if(DEFINED ENV{DXSDK_DIR})
        file(TO_CMAKE_PATH "$ENV{DXSDK_DIR}" DXSDK_DIR_PATH)

        set(DXSDK_INCLUDE_DIR "${DXSDK_DIR_PATH}/Include")

        if(CMAKE_CL_64)
            set(DXSDK_LIB_DIR "${DXSDK_DIR_PATH}/Lib/x64")
        else()
            set(DXSDK_LIB_DIR "${DXSDK_DIR_PATH}/Lib/x86")
        endif()
    else()
        # Fallback to the vcpkg "directxsdk" port layout: headers live in the
        # "directxsdk" include subdirectory, libs are split into lib/ and debug/lib/.
        find_path(DXSDK_INCLUDE_DIR NAMES d3dx9.h PATH_SUFFIXES directxsdk)
        find_library(DXSDK_D3DX9_RELEASE_LIB NAMES d3dx9)
        find_library(DXSDK_D3DX9_DEBUG_LIB NAMES d3dx9d)

        set(DXSDK_LIB_DIR)
        foreach(DXSDK_LIB "${DXSDK_D3DX9_RELEASE_LIB}" "${DXSDK_D3DX9_DEBUG_LIB}")
            if(DXSDK_LIB)
                get_filename_component(DXSDK_LIB_PATH "${DXSDK_LIB}" DIRECTORY)
                list(APPEND DXSDK_LIB_DIR "${DXSDK_LIB_PATH}")
            endif()
        endforeach()

        if(DXSDK_LIB_DIR)
            list(REMOVE_DUPLICATES DXSDK_LIB_DIR)
        endif()
    endif()

    if(NOT DXSDK_INCLUDE_DIR)
        message(FATAL_ERROR "[Glacier] DirectX SDK was not found. Install the legacy DirectX SDK (DXSDK_DIR) or the vcpkg 'directxsdk' port.")
    endif()

    list(
        APPEND GLACIER_COMMON_LIBS
        PUBLIC
            # DirectX 9. D3DX is NOT linked here: Glacier/source/Render/
            # D3DX27Shim.cpp resolves the entry points from the original game's
            # d3dx9_27.dll at runtime (the era-27 HLSL front-end is required to
            # compile the game's shaders; see GLACIER_D3DX9_27_DLL in the
            # top-level file).
            d3d9
            # DirectInput8
            dinput8
            dxguid
            # DirectSound
            dsound
    )

    message(STATUS "[Glacier] DXSDK_DIR from ENV: $ENV{DXSDK_DIR}")
    message(STATUS "[Glacier] DXSDK include dir: ${DXSDK_INCLUDE_DIR}")
    message(STATUS "[Glacier] DXSDK lib dir(s): ${DXSDK_LIB_DIR}")
    message(STATUS "[Glacier] d3dx9_27.dll: ${GLACIER_D3DX9_27_DLL}")
endif()

if(MSVC)
    set(CMAKE_ASM_MASM_FLAGS "/c /coff")
endif()

set(GLACIER_ALL_SOURCES ${GLACIER_SOURCES} ${GLACIER_ASM_SOURCES})

option(REHITMAN_BUILD_TESTS "Build ReHitman tests" ON)

# Game target
# Material registration still lives in the exe until its TU can be moved here.
list(FILTER GLACIER_ALL_SOURCES EXCLUDE REGEX "ZRenderMaterialClassesD3D\\.cpp$")

# MSVC does not extract a static-library member solely for its CRT initializer.
# Discover every geom registrar TU from the normal registration macros and put
# those objects directly into final binaries. Adding another reversed class
# requires no CMake update: using the standard macro is enough.
set(GLACIER_REGISTRAR_SOURCES)
foreach(source_file IN LISTS GLACIER_SOURCES)
    file(READ "${source_file}" source_contents)
    if(source_contents MATCHES "DECLARE_GEOM_CLASS_(IMPL|PURE_IMPL)[ \\t\\r\\n]*\\(" OR
       source_contents MATCHES "REGISTER_GLACIER_GEOM_(CLASS|BASE_CLASS|PURE_CLASS)[ \\t\\r\\n]*\\(")
        list(APPEND GLACIER_REGISTRAR_SOURCES "${source_file}")
    endif()
endforeach()

set(GLACIER_ARCHIVE_SOURCES ${GLACIER_ALL_SOURCES})
list(REMOVE_ITEM GLACIER_ARCHIVE_SOURCES ${GLACIER_REGISTRAR_SOURCES})

add_library(GlacierRegistrars OBJECT ${GLACIER_REGISTRAR_SOURCES})
add_library(Glacier STATIC
    ${GLACIER_ARCHIVE_SOURCES}
    $<TARGET_OBJECTS:GlacierRegistrars>
)
add_library(G1::Core ALIAS Glacier)

foreach(glacier_target GlacierRegistrars Glacier)
    target_include_directories(${glacier_target} PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../Modules/BinkVideoInterface
        $<$<BOOL:${DXSDK_INCLUDE_DIR}>:${DXSDK_INCLUDE_DIR}>
    )
endforeach()

foreach(glacier_target GlacierRegistrars Glacier)
    if(DXSDK_LIB_DIR)
        target_link_directories(${glacier_target} PUBLIC ${DXSDK_LIB_DIR})
    endif()
    target_link_libraries(${glacier_target} ${GLACIER_COMMON_LIBS})
    target_compile_definitions(${glacier_target} PUBLIC
        DIRECTINPUT_VERSION=0x0800
        $<$<CONFIG:Debug>:
            REHITMAN_USE_REAL_ZASSERT
            REHITMAN_DEBUG_BUILD
            REHITMAN_WITH_DEBUG_DRAW
        >
        INEDITOR=$<IF:$<BOOL:${GLACIER_IN_EDITOR}>,1,0>
    )
endforeach()

# Test target: mirror the production split, but compile both halves with the
# test assertion/runtime definitions.
if(REHITMAN_BUILD_TESTS)
    add_library(GlacierTestRegistrars OBJECT ${GLACIER_REGISTRAR_SOURCES})
    add_library(GlacierTest STATIC
        ${GLACIER_ARCHIVE_SOURCES}
        $<TARGET_OBJECTS:GlacierTestRegistrars>
    )
    add_library(G1::TestCore ALIAS GlacierTest)

    foreach(test_target GlacierTestRegistrars GlacierTest)
        target_include_directories(${test_target} PUBLIC
            ${CMAKE_CURRENT_SOURCE_DIR}/include
            ${CMAKE_CURRENT_SOURCE_DIR}/../Modules/BinkVideoInterface
            $<$<BOOL:${DXSDK_INCLUDE_DIR}>:${DXSDK_INCLUDE_DIR}>
        )
        if(DXSDK_LIB_DIR)
            target_link_directories(${test_target} PUBLIC ${DXSDK_LIB_DIR})
        endif()
        target_link_libraries(${test_target} ${GLACIER_COMMON_LIBS})
        target_compile_definitions(${test_target} PUBLIC
            REHITMAN_TESTS
            DIRECTINPUT_VERSION=0x0800
            INEDITOR=$<IF:$<BOOL:${GLACIER_IN_EDITOR}>,1,0>
        )
    endforeach()
endif()

# Fixes for raw asm
if(MSVC)
    set(GLACIER_ASM_TARGETS Glacier)
    if(TARGET GlacierTest)
        list(APPEND GLACIER_ASM_TARGETS GlacierTest)
    endif()

    foreach(target_name ${GLACIER_ASM_TARGETS})
        foreach(config_name ${CMAKE_CONFIGURATION_TYPES})
            file(MAKE_DIRECTORY
                ${CMAKE_CURRENT_BINARY_DIR}/${target_name}.dir/${config_name}/source/EventBase
            )
        endforeach()
    endforeach()
endif()

foreach(asm_file ${GLACIER_ASM_SOURCES})
    get_filename_component(asm_name ${asm_file} NAME_WE)
    set_source_files_properties(${asm_file} PROPERTIES
        COMPILE_FLAGS "/Fo\"$(IntDir)${asm_name}.obj\""
    )
endforeach()


if(REHITMAN_BUILD_TESTS)
    add_subdirectory(Tests)
endif()
