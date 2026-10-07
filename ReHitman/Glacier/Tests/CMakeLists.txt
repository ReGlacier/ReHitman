cmake_minimum_required(VERSION 4.0)
project(BloodMoney)
set(CMAKE_CXX_STANDARD 20)

enable_testing()
file(GLOB_RECURSE GLACIER_TEST_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/source/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/source/*.h)


add_executable(GlacierTests
    ${GLACIER_TEST_SOURCES}
    $<TARGET_OBJECTS:GlacierTestRegistrars>
)
target_include_directories(GlacierTests PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

# Absolute location of the bundled test data so tests do not depend on the
# process working directory (CI / IDE runs).
target_compile_definitions(GlacierTests PUBLIC
    GLACIER_TESTS_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
)


target_link_libraries(GlacierTests PUBLIC G1::TestCore gtest gtest_main zlib)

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
