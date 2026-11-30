add_executable(unit_tests
    test_container_integration.cpp
    test_pointer_types.cpp
    test_sequence.cpp
    test_subtyping.cpp
    test_unq_shrd.cpp
)

target_link_libraries(unit_tests PRIVATE
    smart_pointers
    project_sanitizers
    GTest::gtest_main
)
enable_project_warnings(unit_tests)
copy_sanitizer_runtime(unit_tests)

include(GoogleTest)
gtest_discover_tests(unit_tests)

# Эти проверки воспроизводят известные ошибки исходных контейнеров, которые не изменяем.
if(SMART_POINTERS_BUILD_CONTAINER_REGRESSIONS)
    message(WARNING "Container regressions are enabled: unchanged Sequence containers have known failures, including invalid memory access.")
    add_executable(container_regression_tests test_exception_safety.cpp)
    target_link_libraries(container_regression_tests PRIVATE
        smart_pointers project_sanitizers GTest::gtest_main
    )
    enable_project_warnings(container_regression_tests)
    copy_sanitizer_runtime(container_regression_tests)
    gtest_discover_tests(container_regression_tests TEST_PREFIX "ContainerRegression.")
endif()

# Отдельный процесс: здесь намеренно заменяется operator new для проверки bad_alloc.
add_executable(allocation_failure_tests test_allocation_failure.cpp)
target_link_libraries(allocation_failure_tests PRIVATE smart_pointers project_sanitizers)
enable_project_warnings(allocation_failure_tests)
copy_sanitizer_runtime(allocation_failure_tests)
add_test(NAME AllocationFailureTest COMMAND allocation_failure_tests)
