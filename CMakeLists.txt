cmake_minimum_required(VERSION 3.10)

project(analyser
        VERSION 1.0
        DESCRIPTION "Power Quality Waveform Analyser"
        LANGUAGES C)

# Brief mandates C99
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# Enable warnings on GCC and Clang. MSVC uses /W4 instead.
if(CMAKE_C_COMPILER_ID STREQUAL "GNU" OR CMAKE_C_COMPILER_ID MATCHES "Clang")
    add_compile_options(-Wall -Wextra -pedantic)
elseif(MSVC)
    add_compile_options(/W4)
endif()

# Single executable target combining all source files.
add_executable(analyser
        main.c
        io.c
        waveform.c)

# Link the math library on systems that require it explicitly (Linux, macOS).
# Windows MSVC links the math library automatically.
if(NOT WIN32)
    target_link_libraries(analyser PRIVATE m)
endif()
