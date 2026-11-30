cmake_minimum_required(VERSION 3.25)

project(SmartPointersLab LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(SMART_POINTERS_BUILD_TESTS "Build GoogleTest-based tests" ON)
option(SMART_POINTERS_BUILD_CONTAINER_REGRESSIONS "Build reproducers for known failures in unchanged Sequence containers" OFF)
option(SMART_POINTERS_BUILD_BENCHMARKS "Build chrono benchmarks" OFF)
option(SMART_POINTERS_ENABLE_SANITIZERS "Enable available sanitizers (ASan on MSVC; ASan and UBSan on GCC/Clang)" OFF)

add_library(project_sanitizers INTERFACE)

if(SMART_POINTERS_ENABLE_SANITIZERS)
    if(MSVC)
        target_compile_options(project_sanitizers INTERFACE
            /fsanitize=address
            /Zi
        )
        target_link_options(project_sanitizers INTERFACE
            /INCREMENTAL:NO
        )
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(project_sanitizers INTERFACE
            -fsanitize=address,undefined
            -fno-omit-frame-pointer
            -fno-sanitize-recover=all
        )
        target_link_options(project_sanitizers INTERFACE
            -fsanitize=address,undefined
            -fno-omit-frame-pointer
            -fno-sanitize-recover=all
        )
    else()
        message(FATAL_ERROR
            "Sanitizers are not configured for compiler: ${CMAKE_CXX_COMPILER_ID}")
    endif()
endif()

function(copy_sanitizer_runtime target_name)
    if(NOT SMART_POINTERS_ENABLE_SANITIZERS OR NOT MSVC)
        return()
    endif()

    if(CMAKE_SIZEOF_VOID_P EQUAL 4)
        set(runtime_name clang_rt.asan_dynamic-i386.dll)
    else()
        set(runtime_name clang_rt.asan_dynamic-x86_64.dll)
    endif()

    get_filename_component(compiler_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
    set(runtime_path "${compiler_dir}/${runtime_name}")
    if(NOT EXISTS "${runtime_path}")
        message(FATAL_ERROR "AddressSanitizer runtime not found: ${runtime_path}")
    endif()

    add_custom_command(TARGET ${target_name} POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${runtime_path}" "$<TARGET_FILE_DIR:${target_name}>"
        VERBATIM
    )
endfunction()

add_library(smart_pointers INTERFACE)
target_include_directories(smart_pointers INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

function(enable_project_warnings target_name)
    if(MSVC)
        target_compile_options(${target_name} PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(${target_name} PRIVATE
            -Wall
            -Wextra
            -Wpedantic
        )
    endif()
endfunction()

if(SMART_POINTERS_BUILD_TESTS)
    include(FetchContent)
    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.zip
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
    if(SMART_POINTERS_ENABLE_SANITIZERS)
        foreach(gtest_target IN ITEMS gtest gtest_main gmock gmock_main)
            target_compile_options(${gtest_target} PRIVATE
                $<TARGET_PROPERTY:project_sanitizers,INTERFACE_COMPILE_OPTIONS>
            )
        endforeach()
    endif()
    enable_testing()
endif()

add_executable(smart_pointers_app src/main.cpp)
target_link_libraries(smart_pointers_app PRIVATE
    smart_pointers
    project_sanitizers
)
enable_project_warnings(smart_pointers_app)
copy_sanitizer_runtime(smart_pointers_app)

if(SMART_POINTERS_BUILD_TESTS)
    add_subdirectory(tests)
endif()

if(SMART_POINTERS_BUILD_BENCHMARKS)
    add_subdirectory(benchmarks)
endif()
