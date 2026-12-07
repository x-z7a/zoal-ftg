add_library(zoal_ftg_example MODULE
    atc_source.cpp
    plugin.cpp
)
target_link_libraries(zoal_ftg_example PRIVATE zoal_ftg::zoal_ftg zoal_ftg_sdk)
target_compile_options(zoal_ftg_example PRIVATE ${ZOAL_FTG_WARNINGS})

if(APPLE)
    set(_platform mac_x64)
elseif(WIN32)
    set(_platform win_x64)
else()
    set(_platform lin_x64)
endif()

# The build tree holds the plugin folder as X-Plane wants it, ready to copy.
set(_plugin_dir "${CMAKE_BINARY_DIR}/zoal-ftg-example")
set_target_properties(zoal_ftg_example PROPERTIES
    PREFIX ""
    OUTPUT_NAME "zoal-ftg-example"
    SUFFIX ".xpl"
    CXX_VISIBILITY_PRESET hidden
    LIBRARY_OUTPUT_DIRECTORY "${_plugin_dir}/$<1:${_platform}>"
)
add_custom_command(TARGET zoal_ftg_example POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${PROJECT_SOURCE_DIR}/resources/objects" "${_plugin_dir}/objects"
)

# X-Plane loads the .xpl directly: no MinGW runtime DLLs beside it.
if(MINGW)
    target_link_options(zoal_ftg_example PRIVATE -static-libgcc -static-libstdc++ -static)
endif()
