
#include <chrono>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

// Task 3 parameters
constexpr int THREAD_COUNT = 4;
constexpr int INCREMENTS_PER_THREAD = 200000;

// Shared counter
long long counter = 0;

// Mutex protects the shared counter
std::mutex counterMutex;

int main() {

    std::vector<std::thread> threads;

    const long long expected =
        THREAD_COUNT * INCREMENTS_PER_THREAD;

    auto start = std::chrono::steady_clock::now();

    // Create and start four threads.
    for (int i = 0; i < THREAD_COUNT; ++i) {

        threads.emplace_back([]() {

            // Each thread performs 200,000 increments.
            for (int j = 0;
                 j < INCREMENTS_PER_THREAD;
                 ++j) {

                // Lock the mutex before modifying the counter.
                std::lock_guard<std::mutex> lock(counterMutex);

                ++counter;
            }
        });
    }

    // Wait for all threads to finish.
    for (auto& thread : threads) {
        thread.join();
    }

    auto end = std::chrono::steady_clock::now();

    double elapsed =
        std::chrono::duration<double>(end - start).count();

    // Verify the final result.
    bool correct = (counter == expected);

    std::cout << "\nTASK 3: THREAD-SAFE COUNTER\n";

    std::cout << "Number of threads: "
              << THREAD_COUNT << '\n';

    std::cout << "Increments per thread: "
              << INCREMENTS_PER_THREAD << '\n';

    std::cout << "Expected counter: "
              << expected << '\n';

    std::cout << "Actual counter: "
              << counter << '\n';

    std::cout << "Elapsed time: "
              << elapsed << " seconds\n";

    std::cout << "Data integrity: "
              << (correct ? "PASS" : "FAIL") << '\n';

    return correct ? 0 : 1;
}
