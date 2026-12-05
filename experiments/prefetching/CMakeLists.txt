project(MyBenchmark)

include(FetchContent)

FetchContent_Declare(
        googlebenchmark
        GIT_REPOSITORY https://github.com/google/benchmark.git
        GIT_TAG v1.9.4
)

set(BENCHMARK_ENABLE_TESTING OFF)

FetchContent_MakeAvailable(googlebenchmark)

add_executable(prefetching_benchmark prefetching_benchmark.cpp)

target_link_libraries(
        prefetching_benchmark
        benchmark::benchmark_main
)

target_compile_options(
        prefetching_benchmark PRIVATE
        -g
)