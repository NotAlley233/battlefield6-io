add_executable(bf6io_rebuild WIN32
    src/main.cpp
    src/overlay.cpp
    src/data_service.cpp
    src/ltq_backend.cpp
    src/settings_store.cpp
    src/colors.cpp
    app.manifest
)

target_include_directories(bf6io_rebuild PRIVATE include)
target_link_libraries(bf6io_rebuild PRIVATE
    bf6io_core
    bf6io_driver
    bf6io_inject
    imgui
    d3d11
    dxgi
    dcomp
    dwmapi
    shell32
)

if(MSVC)
    target_compile_options(bf6io_rebuild PRIVATE /W4 /permissive- /EHsc /utf-8)
    set_target_properties(bf6io_rebuild PROPERTIES LINK_FLAGS "/MANIFESTUAC:\"level='requireAdministrator' uiAccess='false'\"")
endif()

add_custom_command(TARGET bf6io_rebuild POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/driver/LtqDrv.sys
        $<TARGET_FILE_DIR:bf6io_rebuild>/LtqDrv.sys
)
