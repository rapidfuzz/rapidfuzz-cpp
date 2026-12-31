find_package(Catch2 QUIET)
if (Catch2_FOUND)
    message("Using system supplied version of Catch2")
else()
    message("Using FetchContent to load Catch2")
    include(FetchContent)
    FetchContent_Declare(
        Catch2
        GIT_REPOSITORY  https://github.com/catchorg/Catch2.git
        GIT_TAG         v2.13.10
    )
    FetchContent_MakeAvailable(Catch2)
    set(Catch2_VERSION "2.13.10")
endif()

if (RAPIDFUZZ_ENABLE_LINTERS)
    # include aminya & jason turner's C++ best practices recommended cmake project utilities
    message("Enable Linters on test build")
    include(FetchContent)

    if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.20)
        FetchContent_Declare(_project_options URL https://github.com/aminya/project_options/archive/refs/tags/v0.26.2.zip)
    else()
        FetchContent_Declare(_project_options URL https://github.com/aminya/project_options/archive/refs/tags/v0.25.2.zip)
    endif()
    FetchContent_MakeAvailable(_project_options)
    include(${_project_options_SOURCE_DIR}/Index.cmake)

    project_options(
            # ENABLE_CACHE
            # ENABLE_CONAN
            WARNINGS_AS_ERRORS
            # ENABLE_CPPCHECK
            # ENABLE_CLANG_TIDY
            # ENABLE_INCLUDE_WHAT_YOU_USE
            # ENABLE_COVERAGE
            # ENABLE_PCH
            # PCH_HEADERS <Eigen/Dense> <fmt/core.h> <vector> <utility> <string> <string_view>
            # ENABLE_DOXYGEN
            # ENABLE_IPO
            # ENABLE_USER_LINKER
            # ENABLE_BUILD_WITH_TIME_TRACE
            # ENABLE_UNITY
            # ENABLE_SANITIZER_ADDRESS
            # ENABLE_SANITIZER_LEAK
            # ENABLE_SANITIZER_UNDEFINED_BEHAVIOR
            # ENABLE_SANITIZER_THREAD
            # ENABLE_SANITIZER_MEMORY
            # CLANG_WARNINGS "-Weverything"
    )
endif()

# Catch2 v2 uses __COUNTER__, which newer clang flags as a C2y extension.
# -Wno-c2y-extensions only works when it comes after -Wpedantic, which is part of project_warnings.
add_library(rapidfuzz_test_warnings INTERFACE)
if (CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(rapidfuzz_test_warnings INTERFACE -Wno-unknown-warning-option -Wno-c2y-extensions)
endif()

add_library(rapidfuzz_test_sanitizers INTERFACE)
if (RAPIDFUZZ_ENABLE_SANITIZERS)
    if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        set(RAPIDFUZZ_SANITIZER_FLAGS -fsanitize=address,undefined -fno-sanitize-recover=all
                                      -fno-omit-frame-pointer)
        target_compile_options(rapidfuzz_test_sanitizers INTERFACE ${RAPIDFUZZ_SANITIZER_FLAGS})
        target_link_libraries(rapidfuzz_test_sanitizers INTERFACE ${RAPIDFUZZ_SANITIZER_FLAGS})
    elseif (MSVC)
        target_compile_options(rapidfuzz_test_sanitizers INTERFACE /fsanitize=address)
    else()
        message(FATAL_ERROR "RAPIDFUZZ_ENABLE_SANITIZERS is not supported for ${CMAKE_CXX_COMPILER_ID}")
    endif()
endif()

function(rapidfuzz_configure_test test)
    target_link_libraries(test_${test} PRIVATE rapidfuzz_test_sanitizers)
    if (RAPIDFUZZ_ENABLE_SANITIZERS)
        set_tests_properties(${test} PROPERTIES ENVIRONMENT
            "ASAN_OPTIONS=detect_leaks=1:strict_string_checks=1:detect_stack_use_after_return=1;UBSAN_OPTIONS=print_stacktrace=1")
    endif()
endfunction()

function(rapidfuzz_add_test test)
    if(Catch2_VERSION VERSION_LESS "3.0")
        add_executable(test_${test} tests-main.cpp tests-${test}.cpp)
        target_link_libraries(test_${test} PRIVATE Catch2::Catch2)
        target_compile_definitions(test_${test} PRIVATE CATCH2_VERSION=2)
    else()
        add_executable(test_${test} tests-${test}.cpp)
        target_link_libraries(test_${test} PRIVATE Catch2::Catch2WithMain)
        target_compile_definitions(test_${test} PRIVATE CATCH2_VERSION=3)
    endif()

    target_link_libraries(test_${test} PRIVATE ${PROJECT_NAME})
    if (RAPIDFUZZ_ENABLE_LINTERS)
        # has to be linked after project_warnings, so its flags come after -Wpedantic
        target_link_libraries(test_${test} PRIVATE project_warnings rapidfuzz_test_warnings)
    endif()
    add_test(NAME ${test} COMMAND test_${test})
    set_tests_properties(${test} PROPERTIES TIMEOUT 7200)
    rapidfuzz_configure_test(${test})
endfunction()

rapidfuzz_add_test(fuzz)
rapidfuzz_add_test(common)

add_subdirectory(distance)
