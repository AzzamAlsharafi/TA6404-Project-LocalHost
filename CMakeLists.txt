cmake_minimum_required(VERSION 3.20)
project(LocalHost_Phase2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(phase2_index STATIC
    src/trie_insert.cpp
    src/trie_query.cpp
    src/trie_delete.cpp
    src/trie_metrics.cpp
    src/radix_insert.cpp
    src/radix_query.cpp
    src/radix_delete.cpp
    src/radix_metrics.cpp
)
target_include_directories(phase2_index PUBLIC include)

add_library(phase2_experiment_support STATIC
    src/experiment_data.cpp
    src/experiment_benchmark.cpp
    src/experiment_analysis.cpp
)
target_include_directories(phase2_experiment_support PUBLIC include PRIVATE src)
target_link_libraries(phase2_experiment_support PUBLIC phase2_index)

add_executable(phase2_experiment src/experiment.cpp)
target_include_directories(phase2_experiment PRIVATE src)
target_link_libraries(phase2_experiment PRIVATE phase2_experiment_support)

add_executable(phase2_tests tests/test_core.cpp)
target_link_libraries(phase2_tests PRIVATE phase2_index)

add_executable(phase2_real_data
    src/real_data.cpp
    src/real_data_io.cpp
    src/real_data_qac.cpp
    src/real_data_wordlist.cpp
)
target_include_directories(phase2_real_data PRIVATE src)
target_link_libraries(phase2_real_data PRIVATE phase2_index)

add_executable(phase2_structure_checks tests/test_structure_invariants.cpp)
target_link_libraries(phase2_structure_checks PRIVATE phase2_index)

add_executable(phase2_acceptance tests/test_acceptance.cpp)
target_link_libraries(phase2_acceptance PRIVATE phase2_index)
add_executable(sibling_rank_validation tests/test_sibling_rank.cpp)
target_link_libraries(sibling_rank_validation PRIVATE phase2_index)

add_executable(peak_memory benchmarks/peak_memory.cpp)
target_link_libraries(peak_memory PRIVATE phase2_index)
add_executable(sibling_benchmark benchmarks/sibling_benchmark.cpp)
target_link_libraries(sibling_benchmark PRIVATE phase2_index)

add_executable(local_lab app/main.cpp src/real_data_io.cpp src/real_data_wordlist.cpp)
target_include_directories(local_lab PRIVATE src)
target_link_libraries(local_lab PRIVATE phase2_experiment_support)

set(EXAMPLE_TARGETS
    trie_insert
    trie_queries
    trie_delete
    radix_compression
    radix_prefix_split
    radix_branching
    radix_delete_merge
    operation_counts
    structure_comparison
    sibling_scan
    qac_demo
)

foreach(target IN LISTS EXAMPLE_TARGETS)
    add_executable(${target} examples/${target}.cpp)
    target_link_libraries(${target} PRIVATE phase2_index)
endforeach()

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set(ALL_TARGETS local_lab phase2_index phase2_experiment_support phase2_experiment
        phase2_tests phase2_real_data phase2_structure_checks phase2_acceptance sibling_rank_validation sibling_benchmark peak_memory ${EXAMPLE_TARGETS})
    foreach(target IN LISTS ALL_TARGETS)
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
        target_compile_options(${target} PRIVATE
            $<$<CONFIG:Release>:-O2>
            $<$<CONFIG:Debug>:-O0>
            $<$<CONFIG:Debug>:-g>)
    endforeach()
elseif(MSVC)
    foreach(target IN ITEMS local_lab phase2_index phase2_experiment_support phase2_experiment phase2_tests phase2_real_data phase2_structure_checks phase2_acceptance sibling_rank_validation sibling_benchmark peak_memory ${EXAMPLE_TARGETS})
        target_compile_options(${target} PRIVATE /utf-8)
    endforeach()
endif()

enable_testing()
add_test(NAME core_correctness COMMAND phase2_tests)
add_test(NAME experiment_pipeline_self_test COMMAND phase2_experiment --mode self-test --input "${CMAKE_CURRENT_SOURCE_DIR}/results")
add_test(NAME real_data_adapter_self_test COMMAND phase2_real_data --mode self-test)
add_test(NAME structure_invariants COMMAND phase2_structure_checks)

add_test(NAME focused_acceptance COMMAND phase2_acceptance)
add_test(NAME sibling_rank_validation COMMAND sibling_rank_validation "${CMAKE_CURRENT_BINARY_DIR}/sibling_rank_validation.csv")
