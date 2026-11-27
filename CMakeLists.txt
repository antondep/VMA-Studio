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
    if(MSVC)
        add_compile_options(/GR-)
    else()
        add_compile_options(-fno-rtti)
    endif()
endif()

add_executable(analyzer
    src/parser.cpp
    src/diagnostics.cpp
    src/rules/rule501.cpp
    src/rules/rule502.cpp
    src/rules/rule517.cpp
    src/rules/rule523.cpp
    src/rules/rule533.cpp
    src/rules/rule534.cpp
    src/rules/rule560.cpp
    src/rules/rule570.cpp
    src/rules/rule593.cpp
    src/rules/rule606.cpp
    src/rules/rule621.cpp
    src/rules/rule654.cpp
)

set(ANALYZER_CLANG_RESOURCE_DIR "${LLVM_LIBRARY_DIR}/clang/${LLVM_VERSION_MAJOR}")
if(EXISTS "${ANALYZER_CLANG_RESOURCE_DIR}")
    target_compile_definitions(analyzer PRIVATE
        ANALYZER_CLANG_RESOURCE_DIR="${ANALYZER_CLANG_RESOURCE_DIR}")
    message(STATUS "Clang resource dir: ${ANALYZER_CLANG_RESOURCE_DIR}")
endif()

target_link_libraries(analyzer PRIVATE
    clangTooling
    clangFrontend
    clangAST
    clangLex
    clangBasic
)