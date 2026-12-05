#include <benchmark/benchmark.h>

#include <vector>
#include <list>

// Use https://godbolt.org/ to analyze assembly

// lldb ./cmake-build-release/experiments/prefetching/prefetching_benchmark
// breakpoint set -n "sequential_vec"
// run
// disassemble

// TODO: First test vector vs linked lists, and
// vs non sequential accesses (vec and linked list)

__attribute__((noinline))
long sequential_vec(std::vector<int>& arr, long n)
{
    long res = 0;
    for (int i = 0; i < n; ++i)
    {
        res += arr[i];
    }
    return res;
}

// TODO : Analyze function through Godbolt
__attribute__((noinline))
long nonsequential_vec(std::vector<int>& arr, long n)
{
    long res = 0;

    bool left = false;
    int i = 0;
    int j = 0;
    while (j < n)
    {
        res += arr[i];

        j = !left ? j : (j + 1);
        i = left ? j : (n - j - 1);

        left = !left;
    }
    return res;
}

long sequential_list(std::list<int>& list)
{
    long res = 0;
    auto it = list.begin();
    while (it != list.end())
    {
        res += *it;
        ++it;
    }
    return res;
}

int nonsequential_list(std::list<int>& list)
{
    long res = 0;

    auto l = list.begin();
    auto r = list.end();
    --r;

    bool left = false;
    auto& it = l;
    for (int i = 0; i < static_cast<int>(list.size()); ++i)
    {
        res += *it;
        it = left ? l++ : r--;
        left = !left;
    }
    return res;
}


constexpr long n = 10000000;

static void BENCHMARK_SEQUENTIAL_VEC(benchmark::State& state)
{
    std::vector<int> test = std::vector<int>(n, 1);

    int n = static_cast<int>(test.size());
    for (int i = 0; i < n; i += 2) { test[i] = 2; }
    for (auto _ : state)
    {
        benchmark::DoNotOptimize(test);
        auto result = sequential_vec(test, n);
        benchmark::DoNotOptimize(result);
    }
}

static void BENCHMARK_NONSEQUENTIAL_VEC(benchmark::State& state)
{
    std::vector<int> test = std::vector<int>(n, 1);

    int n = static_cast<int>(test.size());
    for (int i = 0; i < n; i += 2) { test[i] = 2; }
    for (auto _ : state)
    {
        benchmark::DoNotOptimize(test);
        auto result = nonsequential_vec(test, n);
        benchmark::DoNotOptimize(result);
    }
}

static void BENCHMARK_SEQUENTIAL_LIST(benchmark::State& state)
{
    std::list<int> test = std::list<int>(n, 1);

    auto it = test.begin();
    while (it != test.end())
    {
        *it = 2;
        ++it;
        if (it != test.end()) { ++it; }
    }
    for (auto _ : state)
    {
        benchmark::DoNotOptimize(test);
        auto result = sequential_list(test);
        benchmark::DoNotOptimize(result);
    }
}

static void BENCHMARK_NONSEQUENTIAL_LIST(benchmark::State& state)
{
    std::list<int> test = std::list<int>(n, 1);

    auto it = test.begin();
    while (it != test.end())
    {
        *it = 2;
        ++it;
        if (it != test.end()) { ++it; }
    }
    for (auto _ : state)
    {
        benchmark::DoNotOptimize(test);
        auto result = nonsequential_list(test);
        benchmark::DoNotOptimize(result);
    }
}

BENCHMARK(BENCHMARK_SEQUENTIAL_VEC);
BENCHMARK(BENCHMARK_NONSEQUENTIAL_VEC);
BENCHMARK(BENCHMARK_SEQUENTIAL_LIST);
BENCHMARK(BENCHMARK_NONSEQUENTIAL_LIST);

// TODO: Make size of vector/list change, see how discrepancy grows
// TODO: Do row vs column traversal for vector of vectors, also do this for list of lists