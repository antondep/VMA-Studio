cmake_minimum_required(VERSION 3.20)
project(StaticAnalyzer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(LLVM REQUIRED CONFIG)
find_package(Clang REQUIRED CONFIG)

message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION}")
message(STATUS "Using LLVMConfig.cmake in: ${LLVM_DIR}")

include_directories(${LLVM_INCLUDE_DIRS} ${CLANG_INCLUDE_DIRS} include)
add_definitions(${LLVM_DEFINITIONS})

if(NOT LLVM_ENABLE_RTTI)
    add_compile_options(-fno-rtti)
endif()

add_executable(analyzer
    src/parser.cpp
    src/diagnostics.cpp
    src/utils.cpp
    src/rules/expressions.cpp
    src/rules/conditions.cpp
    src/rules/loops.cpp
    src/rules/switch.cpp
    src/rules/statements.cpp
    src/rules/memory.cpp
    src/rules/declarations.cpp
    src/rules/exceptions.cpp 
    src/rules/containers.cpp 
    src/rules/types.cpp
)

# Built-in Clang headers (stddef.h, stdarg.h, ...)
set(ANALYZER_CLANG_RESOURCE_DIR "${LLVM_LIBRARY_DIR}/clang/${LLVM_VERSION_MAJOR}")
if(EXISTS "${ANALYZER_CLANG_RESOURCE_DIR}")
    target_compile_definitions(analyzer PRIVATE
        ANALYZER_CLANG_RESOURCE_DIR="${ANALYZER_CLANG_RESOURCE_DIR}")
endif()

target_link_libraries(analyzer PRIVATE
    clangTooling
    clangFrontend
    clangAST
    clangLex
    clangBasic
)