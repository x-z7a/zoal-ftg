cmake_minimum_required(VERSION 3.24)

project(zoal_ftg
    VERSION 0.1.0
    DESCRIPTION "Follow the greens for X-Plane plugins"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# A host that adds this with add_subdirectory gets the library alone.
option(ZOAL_FTG_BUILD_LIBRARY "Build the zoal_ftg static library (needs the X-Plane SDK)" ON)
option(ZOAL_FTG_BUILD_EXAMPLE "Build the example plugin" ${PROJECT_IS_TOP_LEVEL})
option(ZOAL_FTG_BUILD_TESTS "Build the SDK-free unit tests" ${PROJECT_IS_TOP_LEVEL})
set(ZOAL_FTG_XPLANE_SDK "${CMAKE_CURRENT_SOURCE_DIR}/sdk" CACHE PATH "Path to the X-Plane SDK root")

find_package(Threads REQUIRED)

if(MSVC)
    set(ZOAL_FTG_WARNINGS /W4 /permissive-)
else()
    set(ZOAL_FTG_WARNINGS -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion)
endif()

# The geometry and apt.dat reading, with no SDK, so it is tested without the
# sim. An object library: zoal_ftg is one archive with this inside.
add_library(zoal_ftg_core OBJECT
    src/core/centerlines.cpp
    src/core/lead_on_lights.cpp
    src/core/scenery.cpp
)
target_include_directories(zoal_ftg_core PUBLIC include src)
target_compile_options(zoal_ftg_core PRIVATE ${ZOAL_FTG_WARNINGS})
set_target_properties(zoal_ftg_core PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_VISIBILITY_PRESET hidden)

if(ZOAL_FTG_BUILD_LIBRARY)
    include(cmake/XPlaneSDK.cmake)

    add_library(zoal_ftg STATIC
        src/xplane/follow_the_greens.cpp
        $<TARGET_OBJECTS:zoal_ftg_core>
    )
    add_library(zoal_ftg::zoal_ftg ALIAS zoal_ftg)
    target_include_directories(zoal_ftg PUBLIC include PRIVATE src)
    target_link_libraries(zoal_ftg PUBLIC Threads::Threads ${ZOAL_FTG_XPLANE_LIBRARIES})
    target_compile_options(zoal_ftg PRIVATE ${ZOAL_FTG_WARNINGS})
    set_target_properties(zoal_ftg PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_VISIBILITY_PRESET hidden)

    # How this repo's own targets see the SDK; a host brings its own.
    add_library(zoal_ftg_sdk INTERFACE)
    target_include_directories(zoal_ftg_sdk SYSTEM INTERFACE ${ZOAL_FTG_XPLANE_INCLUDE_DIRS})
    target_compile_definitions(zoal_ftg_sdk INTERFACE
        XPLM200=1 XPLM210=1 XPLM300=1 XPLM301=1 XPLM303=1 XPLM400=1
        APL=$<BOOL:${APPLE}>
        IBM=$<BOOL:${WIN32}>
        LIN=$<AND:$<BOOL:${UNIX}>,$<NOT:$<BOOL:${APPLE}>>>
    )
    target_link_libraries(zoal_ftg PRIVATE $<BUILD_INTERFACE:zoal_ftg_sdk>)
endif()

if(ZOAL_FTG_BUILD_EXAMPLE)
    if(NOT ZOAL_FTG_BUILD_LIBRARY)
        message(FATAL_ERROR "ZOAL_FTG_BUILD_EXAMPLE needs ZOAL_FTG_BUILD_LIBRARY")
    endif()
    add_subdirectory(examples/xplane_atc)
endif()

if(ZOAL_FTG_BUILD_TESTS)
    enable_testing()
    foreach(_test atc_log centerlines lead_on_lights scenery)
        add_executable(zoal_ftg_${_test}_test tests/${_test}_test.cpp)
        target_link_libraries(zoal_ftg_${_test}_test PRIVATE zoal_ftg_core)
        target_compile_options(zoal_ftg_${_test}_test PRIVATE ${ZOAL_FTG_WARNINGS})
        add_test(NAME ${_test} COMMAND zoal_ftg_${_test}_test)
    endforeach()

    # The example's log reader, which has no SDK in it either.
    target_sources(zoal_ftg_atc_log_test PRIVATE examples/xplane_atc/atc_log.cpp)
    target_include_directories(zoal_ftg_atc_log_test PRIVATE examples/xplane_atc)
    target_compile_definitions(zoal_ftg_atc_log_test PRIVATE
        ZOAL_FTG_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/tests/data")
endif()
