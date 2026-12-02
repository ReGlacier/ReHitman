cmake_minimum_required(VERSION 4.0)
project(BloodMoney)
set(CMAKE_CXX_STANDARD 20)

enable_testing()
file(GLOB_RECURSE GLACIER_TEST_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/source/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/source/*.h)


add_executable(GlacierTests ${GLACIER_TEST_SOURCES})
target_include_directories(GlacierTests PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_sources(GlacierTests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../ScriptInterface/source/SI_Audio.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../ScriptInterface/source/SI_ZHM3Actor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../ScriptInterface/source/SI_Guardquartercontroller.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../ScriptInterface/source/SI_Common.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../ScriptInterface/source/SI_ZLink.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../ScriptInterface/source/SI_Zhm3Boid.cpp
)
target_include_directories(GlacierTests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../ScriptInterface/include
)

# Absolute location of the bundled test data so tests do not depend on the
# process working directory (CI / IDE runs).
target_compile_definitions(GlacierTests PUBLIC
    GLACIER_TESTS_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
)

# Test the rebuilt module in isolation; never overwrite user-supplied game DLLs.
add_dependencies(GlacierTests Hideout)
target_compile_definitions(GlacierTests PRIVATE
    GLACIER_TESTS_HIDEOUT_DLL_PATH="$<TARGET_FILE:Hideout>"
)


target_link_libraries(GlacierTests PUBLIC
    "$<LINK_LIBRARY:WHOLE_ARCHIVE,GlacierTest>"
    gtest
    gtest_main
    zlib
)

include(GoogleTest)
gtest_discover_tests(GlacierTests
    TEST_PREFIX Glacier.
    PROPERTIES LABELS Glacier
)

# GlacierTests imports d3dx9_27.dll through G1::TestCore - keep a copy next to
# the test executable (the dll is not part of the system runtime).
add_custom_command(TARGET GlacierTests POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${GLACIER_D3DX9_27_DLL}" "$<TARGET_FILE_DIR:GlacierTests>"
    COMMENT "Copying d3dx9_27.dll next to GlacierTests.exe"
    VERBATIM
)
