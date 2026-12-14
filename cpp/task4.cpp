
#include <algorithm>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <thread>
#include <vector>

// Task 4 parameters
constexpr int N = 600000;
constexpr int REPEATS = 5;
constexpr int MAX_WORKERS = 4;

using Clock = std::chrono::steady_clock;

// Perform the same CPU workload as the Python implementation.
long long calculateRange(int start, int end) {
    long long total = 0;

    for (int i = start; i < end; ++i) {
        total += ((i * 17) ^ (i >> 3)) % 997;
    }

    return total;
}

// Sequential implementation.
long long sequentialWork(int n) {
    return calculateRange(0, n);
}

// Parallel implementation using multiple threads.
long long parallelWork(int n, int workers) {

    std::vector<std::thread> threads;
    std::vector<long long> partialResults(workers, 0);

    int chunk = n / workers;

    for (int i = 0; i < workers; ++i) {

        int start = i * chunk;

        int end = (i == workers - 1)
            ? n
            : (i + 1) * chunk;

        threads.emplace_back([&, i, start, end]() {
            partialResults[i] = calculateRange(start, end);
        });
    }

    // Wait for all threads to finish.
    for (auto& thread : threads) {
        thread.join();
    }

    // Combine the partial results.
    return std::accumulate(
        partialResults.begin(),
        partialResults.end(),
        0LL
    );
}

// Calculate the median of five execution times.
double calculateMedian(std::vector<double> times) {

    std::sort(times.begin(), times.end());

    return times[times.size() / 2];
}

// Measure the execution time of a function.
template <typename Function>
double measureTime(Function function) {

    auto start = Clock::now();

    function();

    auto end = Clock::now();

    return std::chrono::duration<double>(
        end - start
    ).count();
}

int main() {

    std::cout << std::fixed << std::setprecision(6);

    std::cout << "\nTASK 4: SEQUENTIAL AND PARALLEL BENCHMARK\n";

    // Sequential benchmark.
    std::vector<double> sequentialTimes;
    long long sequentialResult = 0;

    for (int i = 0; i < REPEATS; ++i) {

        double elapsed = measureTime([&]() {
            sequentialResult = sequentialWork(N);
        });

        sequentialTimes.push_back(elapsed);
    }

    double sequentialMedian =
        calculateMedian(sequentialTimes);

    std::cout << "\nWorkload size: " << N << '\n';
    std::cout << "Number of repetitions: " << REPEATS << '\n';

    std::cout << "Sequential median: "
              << sequentialMedian << " seconds\n";

    std::cout << "Sequential result: "
              << sequentialResult << '\n';

    std::cout << "\nPARALLEL RESULTS\n";

    std::cout
        << "Workers\tMedian (s)\tSpeedup\t\tEfficiency\tCorrect\n";

    // Test parallel execution with 1 to 4 workers.
    for (int workers = 1; workers <= MAX_WORKERS; ++workers) {

        std::vector<double> parallelTimes;
        long long parallelResult = 0;

        for (int i = 0; i < REPEATS; ++i) {

            double elapsed = measureTime([&]() {
                parallelResult = parallelWork(N, workers);
            });

            parallelTimes.push_back(elapsed);
        }

        double parallelMedian =
            calculateMedian(parallelTimes);

        // Verify that both implementations produce the same result.
        bool correct = (parallelResult == sequentialResult);

        if (!correct) {
            throw std::runtime_error(
                "Parallel result differs from sequential result"
            );
        }

        // Calculate speedup and efficiency.
        double speedup =
            sequentialMedian / parallelMedian;

        double efficiency =
            speedup / workers;

        std::cout
            << workers << '\t'
            << parallelMedian << '\t'
            << speedup << '\t'
            << efficiency << '\t'
            << (correct ? "PASS" : "FAIL")
            << '\n';
    }

    std::cout << "\nAll parallel results match the sequential result.\n";

    return 0;
}
