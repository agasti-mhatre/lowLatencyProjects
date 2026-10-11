#include <benchmark/benchmark.h>

#include <thread>
#include <mutex>
#include <atomic>
#include <vector>

#include <iostream>

// Use https://godbolt.org/ to analyze assembly

// lldb ./cmake-build-release/experiments/atomics/atomics_benchmark
// disassemble --frame --mixed -> see line-by-line breakdown

// breakpoint set -n "mutex_increment"
int mutex_increment(int n)
{
    int x = 0; // image lookup -v -f atomics_benchmark.cpp -l 12
    std::mutex mut;
    auto inc = [&mut, &x](int n)
    {
        for (int i = 0; i < n; ++i)
        {
            std::lock_guard<std::mutex> lock_guard(mut);
            ++x;
        }
    };

    std::thread one{ inc, n };
    std::thread two{inc,  n };

    one.join();
    two.join();

    return x;
}

int atomic_increment(int n)
{
    std::atomic<int> x = 0;
    auto inc = [&x](int n)
    {
        for (int i = 0; i < n; ++i)
        {
            ++x; // bl std::__atomic_base<int>::operator++()
        }
    };

    std::thread one{inc, n};
    std::thread two{inc, n};

    one.join();
    two.join();

    return x;
}

int cas_strong_increment(int n)
{
    std::atomic<int> x = 0;
    auto inc = [&x](int n)
    {
        int i = 0;
        while (i < n)
        {
            int expected = x.load();
            i += x.compare_exchange_strong(expected, expected + 1);
        }
    };

    std::thread one{inc, n};
    std::thread two{inc, n};

    one.join();
    two.join();

    return x;
}

int cas_weak_increment(int n)
{
    std::atomic<int> x = 0;
    auto inc = [&x](int n)
    {
        int i = 0;
        while (i < n)
        {
            int expected = x.load();
            i += x.compare_exchange_weak(expected, expected + 1);
        }
    };

    std::thread one{inc, n};
    std::thread two{inc, n};

    one.join();
    two.join();

    return x;
}

constexpr int n = 500;

static void BENCHMARK_MUTEX(benchmark::State& state)
{
    for (auto _ : state)
    {
        benchmark::DoNotOptimize(n);
        auto result = mutex_increment(n);
        benchmark::DoNotOptimize(result);
    }
}

static void BENCHMARK_ATOMIC(benchmark::State& state)
{
    for (auto _ : state)
    {
        benchmark::DoNotOptimize(n);
        auto result = atomic_increment(n);
        benchmark::DoNotOptimize(result);
    }
}

static void BENCHMARK_CAS_STRONG(benchmark::State& state)
{
    for (auto _ : state)
    {
        benchmark::DoNotOptimize(n);
        auto result = cas_strong_increment(n);
        benchmark::DoNotOptimize(result);
    }
}

static void BENCHMARK_CAS_WEAK(benchmark::State& state)
{
    for (auto _ : state)
    {
        benchmark::DoNotOptimize(n);
        auto result = cas_weak_increment(n);
        benchmark::DoNotOptimize(result);
    }
}

// BENCHMARK(BENCHMARK_MUTEX);
// BENCHMARK(BENCHMARK_ATOMIC);
// BENCHMARK(BENCHMARK_CAS_STRONG);
// BENCHMARK(BENCHMARK_CAS_WEAK);

/*
---------------------------------------------------------------
Benchmark                     Time             CPU   Iterations
---------------------------------------------------------------
BENCHMARK_MUTEX           39337 ns        12121 ns        57116
BENCHMARK_ATOMIC          16660 ns        11409 ns        57746
BENCHMARK_CAS_STRONG      23008 ns        10632 ns        65092
BENCHMARK_CAS_WEAK        22926 ns        10616 ns        65309

 - CAS is slower because it is conditional, unlike the basic atomic example
where fetch_add is carried out unconditionally.
 */

///-----HIGH CONTENTION EXPERIMENTS-----///

__attribute__((noinline))
int single_thread_add(int n)
{
    int i = 0;
    while (i < n) {++i;}
    return i;
}

int mutex_increment_high_cont(int num_threads, int n)
{
    int x = 0;
    std::mutex mut;
    auto inc = [&mut, &x](int n)
    {
        while (x < n)
        {
            std::lock_guard<std::mutex> lock_guard(mut);
            ++x;
        }
    };

    std::vector<std::thread> threadpool;
    threadpool.reserve(num_threads);

    for (int i = 0; i < num_threads; ++i)
    {
        threadpool.emplace_back(inc, n);
    }

    for (int i = 0; i < num_threads; ++i)
    {
        threadpool[i].join();
    }

    return x;
}

int atomic_increment_high_cont(int num_threads, int n)
{
    std::atomic<int> x = 0;
    auto inc = [&x](int n)
    {
        while (x.load() < n)
        {
            ++x;
        }
    };

    std::vector<std::thread> threadpool;
    threadpool.reserve(num_threads);

    for (int i = 0; i < num_threads; ++i)
    {
        threadpool.emplace_back(inc, n);
    }

    for (int i = 0; i < num_threads; ++i)
    {
        threadpool[i].join();
    }

    return x;
}

int cas_strong_increment_high_cont(int num_threads, int n)
{
    std::atomic<int> x = 0;
    auto inc = [&x](int n)
    {
        int expected = 0;
        while (expected < n)
        {
            expected = x.load();
            int i = x.compare_exchange_strong(expected, expected + 1);
            expected += i;
        }
    };

    std::vector<std::thread> threadpool;
    threadpool.reserve(num_threads);

    for (int i = 0; i < num_threads; ++i)
    {
        threadpool.emplace_back(inc, n);
    }

    for (int i = 0; i < num_threads; ++i)
    {
        threadpool[i].join();
    }

    return x;
}

int cas_weak_increment_high_cont(int num_threads, int n)
{
    std::atomic<int> x = 0;
    auto inc = [&x](int n)
    {
        int expected = 0;
        while (expected < n)
        {
            expected = x.load();
            int i = x.compare_exchange_weak(expected, expected + 1);
            expected += i;
        }
    };

    std::vector<std::thread> threadpool;
    threadpool.reserve(num_threads);

    for (int i = 0; i < num_threads; ++i)
    {
        threadpool.emplace_back(inc, n);
    }

    for (int i = 0; i < num_threads; ++i)
    {
        threadpool[i].join();
    }

    return x;
}

__attribute__((noinline))
static void BENCHMARK_SINGLE_THREAD_ADD(benchmark::State& state)
{
    unsigned long n = static_cast<unsigned long>(state.range(0));
    for (auto _ : state)
    {
        benchmark::DoNotOptimize(n);
        auto result = single_thread_add(n);
        benchmark::DoNotOptimize(result);
    }
}

static void BENCHMARK_MUTEX_HIGH_CONT(benchmark::State& state)
{
    int num_threads = static_cast<int>(state.range(0));
    unsigned long n = static_cast<unsigned long>(state.range(1));
    for (auto _ : state)
    {
        benchmark::DoNotOptimize(num_threads);
        benchmark::DoNotOptimize(n);
        auto result = mutex_increment_high_cont(num_threads, n);
        benchmark::DoNotOptimize(result);
    }
}

static void BENCHMARK_ATOMIC_HIGH_CONT(benchmark::State& state)
{
    int num_threads = static_cast<int>(state.range(0));
    unsigned long n = static_cast<unsigned long>(state.range(1));
    for (auto _ : state)
    {
        benchmark::DoNotOptimize(num_threads);
        benchmark::DoNotOptimize(n);
        auto result = atomic_increment_high_cont(num_threads, n);
        benchmark::DoNotOptimize(result);
    }
}

static void BENCHMARK_CAS_STRONG_INCREMENT_HIGH_CONT(benchmark::State& state)
{
    int num_threads = static_cast<int>(state.range(0));
    unsigned long n = static_cast<unsigned long>(state.range(1));
    for (auto _ : state)
    {
        benchmark::DoNotOptimize(num_threads);
        benchmark::DoNotOptimize(n);
        auto result = cas_strong_increment_high_cont(num_threads, n);
        benchmark::DoNotOptimize(result);
    }
}

static void BENCHMARK_CAS_WEAK_INCREMENT_HIGH_CONT(benchmark::State& state)
{
    int num_threads = static_cast<int>(state.range(0));
    unsigned long n = static_cast<unsigned long>(state.range(1));
    for (auto _ : state)
    {
        benchmark::DoNotOptimize(num_threads);
        benchmark::DoNotOptimize(n);
        auto result = cas_weak_increment_high_cont(num_threads, n);
        benchmark::DoNotOptimize(result);
    }
}

BENCHMARK(BENCHMARK_SINGLE_THREAD_ADD)->Arg(10000);

BENCHMARK(BENCHMARK_MUTEX_HIGH_CONT)->Args({2, 10000});
BENCHMARK(BENCHMARK_MUTEX_HIGH_CONT)->Args({4, 10000});
BENCHMARK(BENCHMARK_MUTEX_HIGH_CONT)->Args({6, 10000});
BENCHMARK(BENCHMARK_MUTEX_HIGH_CONT)->Args({8, 10000});

BENCHMARK(BENCHMARK_ATOMIC_HIGH_CONT)->Args({2, 10000});
BENCHMARK(BENCHMARK_ATOMIC_HIGH_CONT)->Args({4, 10000});
BENCHMARK(BENCHMARK_ATOMIC_HIGH_CONT)->Args({6, 10000});
BENCHMARK(BENCHMARK_ATOMIC_HIGH_CONT)->Args({8, 10000});

BENCHMARK(BENCHMARK_CAS_STRONG_INCREMENT_HIGH_CONT)->Args({2, 10000});
BENCHMARK(BENCHMARK_CAS_STRONG_INCREMENT_HIGH_CONT)->Args({4, 10000});
BENCHMARK(BENCHMARK_CAS_STRONG_INCREMENT_HIGH_CONT)->Args({6, 10000});
BENCHMARK(BENCHMARK_CAS_STRONG_INCREMENT_HIGH_CONT)->Args({8, 10000});

BENCHMARK(BENCHMARK_CAS_WEAK_INCREMENT_HIGH_CONT)->Args({2, 10000});
BENCHMARK(BENCHMARK_CAS_WEAK_INCREMENT_HIGH_CONT)->Args({4, 10000});
BENCHMARK(BENCHMARK_CAS_WEAK_INCREMENT_HIGH_CONT)->Args({6, 10000});
BENCHMARK(BENCHMARK_CAS_WEAK_INCREMENT_HIGH_CONT)->Args({8, 10000});

/*
-------------------------------------------------------------------------------------------
Benchmark                                                 Time             CPU   Iterations
-------------------------------------------------------------------------------------------
BENCHMARK_SINGLE_THREAD_ADD/10000                      2304 ns         2303 ns       296616

BENCHMARK_MUTEX_HIGH_CONT/2/10000                    756011 ns        17483 ns        10000
BENCHMARK_MUTEX_HIGH_CONT/4/10000                    346646 ns        33106 ns        10000
BENCHMARK_MUTEX_HIGH_CONT/6/10000                    233800 ns        41119 ns        13415
BENCHMARK_MUTEX_HIGH_CONT/8/10000                    229925 ns        51795 ns        13555

BENCHMARK_ATOMIC_HIGH_CONT/2/10000                    60493 ns        12122 ns        60909
BENCHMARK_ATOMIC_HIGH_CONT/4/10000                   130336 ns        25055 ns        26299
BENCHMARK_ATOMIC_HIGH_CONT/6/10000                   127003 ns        35964 ns        19206
BENCHMARK_ATOMIC_HIGH_CONT/8/10000                   149026 ns        50522 ns        14747

BENCHMARK_CAS_STRONG_INCREMENT_HIGH_CONT/2/10000     171565 ns        14872 ns        51968
BENCHMARK_CAS_STRONG_INCREMENT_HIGH_CONT/4/10000     425069 ns        31692 ns        10000
BENCHMARK_CAS_STRONG_INCREMENT_HIGH_CONT/6/10000     739973 ns        50728 ns        13824
BENCHMARK_CAS_STRONG_INCREMENT_HIGH_CONT/8/10000    1368445 ns        71203 ns         9621

BENCHMARK_CAS_WEAK_INCREMENT_HIGH_CONT/2/10000       173568 ns        16097 ns        43365
BENCHMARK_CAS_WEAK_INCREMENT_HIGH_CONT/4/10000       404063 ns        33475 ns        10000
BENCHMARK_CAS_WEAK_INCREMENT_HIGH_CONT/6/10000       738038 ns        51342 ns        13320
BENCHMARK_CAS_WEAK_INCREMENT_HIGH_CONT/8/10000       941457 ns        67509 ns         9338

- CPU time increases with more threads, in all cases
- Mutex wall-to-wall time decreases as more threads are added
- Atomic operations increases wall-to-wall time with more threads. Higher contention = longer time

*/

// TODO: Do spin lock comparison
// TODO: Investigate CAS weak vs CAS strong memory ordering in godbolt
// TODO: Have to experiment with memory barriers at some point