cmake_minimum_required(VERSION 4.0)
project(BloodMoney)

set(CMAKE_CXX_STANDARD 20)

# Glacier and BloodMoney form a single module: both source trees are compiled into the one
# `Glacier` static library. Only the namespaces remain split (Glacier = engine, Hitman = game),
# so either half may call into the other.
file(GLOB_RECURSE HITMAN_BM_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/source/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/source/*.c
)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${HITMAN_BM_SOURCES})

# Extend the automatic registrar object target with game-side geom classes.
set(HITMAN_BM_REGISTRAR_SOURCES)
foreach(source_file IN LISTS HITMAN_BM_SOURCES)
    file(READ "${source_file}" source_contents)
    if(source_contents MATCHES "DECLARE_GEOM_CLASS_(IMPL|PURE_IMPL)[ \\t\\r\\n]*\\(" OR
       source_contents MATCHES "REGISTER_GLACIER_GEOM_(CLASS|BASE_CLASS|PURE_CLASS)[ \\t\\r\\n]*\\(")
        list(APPEND HITMAN_BM_REGISTRAR_SOURCES "${source_file}")
    endif()
endforeach()

set(HITMAN_BM_ARCHIVE_SOURCES ${HITMAN_BM_SOURCES})
list(REMOVE_ITEM HITMAN_BM_ARCHIVE_SOURCES ${HITMAN_BM_REGISTRAR_SOURCES})
target_sources(GlacierRegistrars PRIVATE ${HITMAN_BM_REGISTRAR_SOURCES})
target_sources(Glacier PRIVATE ${HITMAN_BM_ARCHIVE_SOURCES})
target_include_directories(GlacierRegistrars PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_include_directories(Glacier PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

# The test build mirrors the same registrar/archive split.
if(TARGET GlacierTest)
    target_sources(GlacierTestRegistrars PRIVATE ${HITMAN_BM_REGISTRAR_SOURCES})
    target_sources(GlacierTest PRIVATE ${HITMAN_BM_ARCHIVE_SOURCES})
    target_include_directories(GlacierTestRegistrars PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_include_directories(GlacierTest PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
endif()

# Kept as aliases so existing link statements keep resolving to the merged module.
add_library(BloodMoney ALIAS Glacier)
add_library(Hitman ALIAS Glacier)
