cmake_minimum_required(VERSION 3.16)

project(TCCF
    VERSION 1.0
    LANGUAGES C
)

add_library(tccf STATIC
    src/lib/tccf.c
)

target_include_directories(tccf PUBLIC
    src/include
)

add_executable(tccf_example
    example/main.c
)

target_link_libraries(tccf_example PRIVATE tccf)
