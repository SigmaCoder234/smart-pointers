if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/benchmark_runner.cpp")
    message(FATAL_ERROR
        "SMART_POINTERS_BUILD_BENCHMARKS=ON, but benchmarks/benchmark_runner.cpp is missing")
endif()

add_executable(benchmark_runner benchmark_runner.cpp escape.cpp)
target_link_libraries(benchmark_runner PRIVATE
    smart_pointers
    project_sanitizers
)
enable_project_warnings(benchmark_runner)
copy_sanitizer_runtime(benchmark_runner)
