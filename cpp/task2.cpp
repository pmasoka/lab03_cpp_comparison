
#include <chrono>
#include <condition_variable>
#include <deque>
#include <iostream>
#include <mutex>
#include <set>
#include <thread>
#include <utility>
#include <vector>

// Task 2 parameters
constexpr int QUEUE_CAPACITY = 1024;
constexpr int PRODUCERS = 2;
constexpr int CONSUMERS = 2;
constexpr int ITEMS_PER_PRODUCER = 5000;

// An item contains the producer ID and item number.
// The stop flag identifies a termination marker.
struct Item {
    int producerId;
    int itemNumber;
    bool stop = false;
};

// A bounded, thread-safe multi-producer,
// multi-consumer queue.
class BoundedQueue {
private:
    std::deque<Item> queue;
    std::mutex mutex;
    std::condition_variable notEmpty;
    std::condition_variable notFull;

public:
    // Add an item. Wait if the queue is full.
    void push(const Item& item) {
        std::unique_lock<std::mutex> lock(mutex);

        notFull.wait(lock, [this]() {
            return queue.size() < QUEUE_CAPACITY;
        });

        queue.push_back(item);

        lock.unlock();
        notEmpty.notify_one();
    }

    // Remove an item. Wait if the queue is empty.
    Item pop() {
        std::unique_lock<std::mutex> lock(mutex);

        notEmpty.wait(lock, [this]() {
            return !queue.empty();
        });

        Item item = queue.front();
        queue.pop_front();

        lock.unlock();
        notFull.notify_one();

        return item;
    }
};

int main() {
    BoundedQueue queue;

    // Stores unique items received by consumers.
    std::set<std::pair<int, int>> seen;
    std::mutex seenMutex;

    std::vector<std::thread> producers;
    std::vector<std::thread> consumers;

    const int expectedItems =
        PRODUCERS * ITEMS_PER_PRODUCER;

    auto start = std::chrono::steady_clock::now();

    // Consumer function.
    auto consumerFunction = [&]() {
        while (true) {
            Item item = queue.pop();

            // Stop when a termination marker is received.
            if (item.stop) {
                break;
            }

            // Safely record the received item.
            std::lock_guard<std::mutex> lock(seenMutex);

            seen.insert({
                item.producerId,
                item.itemNumber
            });
        }
    };

    // Start the consumers.
    for (int i = 0; i < CONSUMERS; ++i) {
        consumers.emplace_back(consumerFunction);
    }

    // Start the producers.
    for (int producerId = 0;
         producerId < PRODUCERS;
         ++producerId) {

        producers.emplace_back([&, producerId]() {

            for (int i = 0;
                 i < ITEMS_PER_PRODUCER;
                 ++i) {

                Item item{
                    producerId,
                    i,
                    false
                };

                queue.push(item);
            }
        });
    }

    // Wait until all producers finish.
    for (auto& producer : producers) {
        producer.join();
    }

    // Send one termination marker to each consumer.
    for (int i = 0; i < CONSUMERS; ++i) {
        queue.push({-1, -1, true});
    }

    // Wait until all consumers finish.
    for (auto& consumer : consumers) {
        consumer.join();
    }

    auto end = std::chrono::steady_clock::now();

    double elapsed =
        std::chrono::duration<double>(end - start).count();

    // Verify that all expected items were received.
    bool correct = (seen.size() == expectedItems);

    if (correct) {
        for (int producerId = 0;
             producerId < PRODUCERS;
             ++producerId) {

            for (int i = 0;
                 i < ITEMS_PER_PRODUCER;
                 ++i) {

                if (seen.find({producerId, i}) == seen.end()) {
                    correct = false;
                    break;
                }
            }

            if (!correct) {
                break;
            }
        }
    }

    // Display results.
    std::cout << "\nTASK 2: BOUNDED MPMC QUEUE\n";

    std::cout << "Queue capacity: "
              << QUEUE_CAPACITY << '\n';

    std::cout << "Producers: "
              << PRODUCERS << '\n';

    std::cout << "Consumers: "
              << CONSUMERS << '\n';

    std::cout << "Items per producer: "
              << ITEMS_PER_PRODUCER << '\n';

    std::cout << "Expected items: "
              << expectedItems << '\n';

    std::cout << "Received unique items: "
              << seen.size() << '\n';

    std::cout << "Elapsed time: "
              << elapsed << " seconds\n";

    std::cout << "Data integrity: "
              << (correct ? "PASS" : "FAIL") << '\n';

    return correct ? 0 : 1;
}
