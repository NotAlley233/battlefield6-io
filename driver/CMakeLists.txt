add_library(bf6io_driver STATIC
    src/ltq_driver.cpp
)

target_include_directories(bf6io_driver PUBLIC include)

if(MSVC)
    target_compile_options(bf6io_driver PRIVATE /W4 /permissive- /EHsc /utf-8)
endif()

target_link_libraries(bf6io_driver PUBLIC bf6io_core PRIVATE advapi32)
