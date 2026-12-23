cmake_minimum_required(VERSION 3.16)
project(LexicalAnalyzer VERSION 2.0.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_library(lexer_core STATIC
    src/lexical.c
)
target_include_directories(lexer_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

if(MSVC)
    target_compile_options(lexer_core PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(lexer_core PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

add_executable(lexer
    src/main.c
)
target_link_libraries(lexer PRIVATE lexer_core)

if(MSVC)
    target_compile_options(lexer PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(lexer PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

enable_testing()

add_executable(test_lexer
    tests/test_lexer.c
)
target_link_libraries(test_lexer PRIVATE lexer_core)

if(MSVC)
    target_compile_options(test_lexer PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(test_lexer PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

add_test(
    NAME lexer_unit_and_integration_tests
    COMMAND test_lexer
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
)
