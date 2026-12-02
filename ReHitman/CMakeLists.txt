cmake_minimum_required(VERSION 4.0)
project(ReHitmanProject)
enable_testing()

set(CMAKE_CXX_STANDARD 20)

add_definitions(-D_CRT_SECURE_NO_WARNINGS=1) #MSVS Stuff

# Original game's D3DX runtime: the shader pipeline must run through the
# era-correct HLSL front-end (d3dx9_27). The June 2010 SDK's d3dx9_43 rejects
# the game's .fx sources (e.g. error X3017 on the out-parameter truncation in
# Glow00/13.fx), so linking d3dx9/d3dx9d is not an option.
set(GLACIER_D3DX9_27_DLL "${CMAKE_CURRENT_SOURCE_DIR}/ReHitman/assets/d3dx9_27.dll" CACHE FILEPATH "Original game d3dx9_27.dll used for the D3DX imports")
if(NOT EXISTS "${GLACIER_D3DX9_27_DLL}")
    message(FATAL_ERROR "[ReHitman] d3dx9_27.dll not found at \"${GLACIER_D3DX9_27_DLL}\" - copy it from the original game install (set GLACIER_D3DX9_27_DLL to override).")
endif()

add_subdirectory(Modules/fmt)
add_subdirectory(Modules/spdlog)
add_subdirectory(Modules/ImGui)
add_subdirectory(Modules/HF)
add_subdirectory(Modules/gtest)
add_subdirectory(Modules/zlib)
add_subdirectory(Modules/stlport)
add_subdirectory(Modules/jpeg-6b)
add_subdirectory(Modules/BinkVideoInterface)
add_subdirectory(Modules/Quazal)

add_subdirectory(BuildInfo)
add_subdirectory(Glacier)
add_subdirectory(BloodMoney)
add_subdirectory(ScriptInterface)
add_subdirectory(ReHitman)
add_subdirectory(ScriptCS)

set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)
