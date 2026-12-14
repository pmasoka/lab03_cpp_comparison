
#include "task1.h"

#include <atomic>
#include <chrono>
#include <iostream>
#include <mutex>
#include <random>
#include <functional>
#include <thread>

constexpr int K_ROOT_TILES = 48;
constexpr int TILE_SIZE = 256;

struct Statistics {
    int processed = 0;
    int cloudyProcessed = 0;
    double ndviChecksum = 0.0;
};

int main() {

    WorkStealingPool pool(1, 4);

    std::mt19937 rootRng(11);

    std::uniform_real_distribution<double> probability(0.0, 1.0);
    std::uniform_real_distribution<double> delayRange(0.2, 0.7);
    std::uniform_real_distribution<double> processingTime(0.001, 0.004);

    Statistics stats;
    std::mutex statsMutex;

    // Recursive function for processing satellite-image tiles.
    std::function<void(std::mt19937, int, bool)> processTile;

    processTile = [&](std::mt19937 rng, int depth, bool cloudy) {

        // Generate simulated red and near-infrared values.
        double red = probability(rng);
        double nir = probability(rng);

        // Calculate NDVI.
        double ndvi = (nir + red != 0.0)
            ? (nir - red) / (nir + red)
            : 0.0;

        // Simulate a short processing operation.
        std::this_thread::sleep_for(
            std::chrono::duration<double>(processingTime(rng))
        );

        // Update shared statistics safely.
        {
            std::lock_guard<std::mutex> lock(statsMutex);

            ++stats.processed;
            stats.cloudyProcessed += cloudy ? 1 : 0;
            stats.ndviChecksum += ndvi;
        }

        // Cloudy tiles generate 2-3 refinements up to depth 2.
        if (cloudy && depth < 2) {

            std::uniform_int_distribution<int> childCount(2, 3);

            int children = childCount(rng);

            for (int i = 0; i < children; ++i) {

                bool childCloudy =
                    (depth == 0 && i == 0) ||
                    probability(rng) < 0.25;

                std::mt19937 childRng(rng());

                // Generate a child task in this worker's local queue.
                pool.spawnLocal(
                    [&, childRng, depth, childCloudy]() mutable {
                        processTile(
                            childRng,
                            depth + 1,
                            childCloudy
                        );
                    },
                    childCloudy ? 0 : 1,
                    "refinement"
                );
            }
        }
    };

    auto start = std::chrono::steady_clock::now();

    // Submit the 48 root tiles.
    for (int i = 0; i < K_ROOT_TILES; ++i) {

        bool cloudy = probability(rootRng) < 0.40;

        double delay = 0.0;

        if (probability(rootRng) < 0.35) {
            delay = delayRange(rootRng);
        }

        std::mt19937 taskRng(11 * 1000 + i);

        pool.submit(
            [&, taskRng, cloudy]() mutable {
                processTile(taskRng, 0, cloudy);
            },
            cloudy ? 0 : 1,
            delay,
            "root-" + std::to_string(i)
        );
    }

    pool.waitUntilFinished();

    auto end = std::chrono::steady_clock::now();

    double elapsed =
        std::chrono::duration<double>(end - start).count();

    std::cout << "\nTASK 1: NDVI SATELLITE TILE PROCESSING\n";

    std::cout << "Root tiles: "
              << K_ROOT_TILES << std::endl;

    std::cout << "Tile size: "
              << TILE_SIZE << "x" << TILE_SIZE << std::endl;

    std::cout << "Processed tasks: "
              << stats.processed << std::endl;

    std::cout << "Cloudy tasks processed: "
              << stats.cloudyProcessed << std::endl;

    std::cout << "Completed tasks: "
              << pool.getCompleted() << std::endl;

    std::cout << "Workers used: "
              << pool.getWorkerCount() << std::endl;

    std::cout << "Successful steals: "
              << pool.getSteals() << std::endl;

    std::cout << "NDVI checksum: "
              << stats.ndviChecksum << std::endl;

    std::cout << "Elapsed time: "
              << elapsed << " seconds" << std::endl;

    return 0;
}
