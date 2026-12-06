add_library(bf6io_inject STATIC
    src/payload.cpp
    src/injector.cpp
)

target_include_directories(bf6io_inject PUBLIC include)
target_link_libraries(bf6io_inject PUBLIC bf6io_core bf6io_driver)

if(MSVC)
    target_compile_options(bf6io_inject PRIVATE /W4 /permissive- /EHsc /utf-8)
endif()

add_executable(bf6io_payload_tests tests/test_payload.cpp)
target_link_libraries(bf6io_payload_tests PRIVATE bf6io_inject)
if(MSVC)
    target_compile_options(bf6io_payload_tests PRIVATE /utf-8)
endif()

add_test(NAME bf6io_payload_tests COMMAND bf6io_payload_tests)
