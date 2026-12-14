#include "task1.h"

#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
    thread_local Worker* activeWorker = nullptr;
}

WorkStealingPool::WorkStealingPool(int minimumWorkers, int maximumWorkers)
    : minWorkers(minimumWorkers),
      maxWorkers(maximumWorkers) {

    if (minimumWorkers < 1 || maximumWorkers < minimumWorkers) {
        throw std::invalid_argument("Invalid worker count");
    }

    std::lock_guard<std::mutex> lock(mutex);

    for (int i = 0; i < minWorkers; ++i) {
        addWorkerLocked();
    }
}

WorkStealingPool::~WorkStealingPool() {
    try {
        waitUntilFinished();
    } catch (...) {
        // Prevent exceptions from escaping the destructor.
    }
}

void WorkStealingPool::addWorkerLocked() {
    int workerId = static_cast<int>(workers.size());

    auto worker = std::make_unique<Worker>(workerId);
    Worker* workerPtr = worker.get();

    workers.push_back(std::move(worker));

    workerPtr->thread = std::thread(
        [this, workerPtr]() {
            workerLoop(*workerPtr);
        }
    );
}

void WorkStealingPool::maybeGrowLocked() {
    if (workers.size() >= static_cast<std::size_t>(maxWorkers)) {
        return;
    }

    if (globalReady.size() > 2 * workers.size()) {
        addWorkerLocked();
    }
}

void WorkStealingPool::submit(
    std::function<void()> function,
    int priority,
    double delaySeconds,
    std::string name
) {
    if (!function) {
        throw std::invalid_argument("Task function cannot be empty");
    }

    if (delaySeconds < 0.0) {
        throw std::invalid_argument("Delay cannot be negative");
    }

    std::lock_guard<std::mutex> lock(mutex);

    if (closed) {
        throw std::runtime_error("Cannot submit tasks to a closed pool");
    }

    Task task(std::move(function), priority, std::move(name));

    ++pending;

    if (delaySeconds > 0.0) {
 delayedTasks.push({
    Clock::now() + std::chrono::duration_cast<Clock::duration>(
        std::chrono::duration<double>(delaySeconds)
    ),
    sequence++,
    std::move(task)
});
    } else {
        globalReady.push({
            sequence++,
            std::move(task)
        });

        maybeGrowLocked();
    }

    condition.notify_all();
}

void WorkStealingPool::spawnLocal(
    std::function<void()> function,
    int priority,
    std::string name
) {
    if (!function) {
        throw std::invalid_argument("Task function cannot be empty");
    }

    std::lock_guard<std::mutex> lock(mutex);

    if (closed) {
        throw std::runtime_error("Cannot spawn tasks in a closed pool");
    }

    Task task(std::move(function), priority, std::move(name));

    ++pending;

    // Check whether the current worker belongs to this pool.
    auto it = std::find_if(
        workers.begin(),
        workers.end(),
        [](const std::unique_ptr<Worker>& worker) {
            return worker.get() == activeWorker;
        }
    );

    if (activeWorker != nullptr && it != workers.end()) {
        // Add the task to the current worker's local queue.
        activeWorker->localQueue.push_back(std::move(task));
    } else {
        // If called outside a worker, use the global queue.
        globalReady.push({
            sequence++,
            std::move(task)
        });

        maybeGrowLocked();
    }

    condition.notify_all();
}

void WorkStealingPool::releaseDueTasksLocked() {
    auto now = Clock::now();

    while (!delayedTasks.empty() &&
           delayedTasks.top().readyTime <= now) {

        DelayedTask delayed = delayedTasks.top();
        delayedTasks.pop();

        globalReady.push({
            sequence++,
            std::move(delayed.task)
        });
    }

    maybeGrowLocked();
}

bool WorkStealingPool::takeTaskLocked(Worker& worker, Task& task) {

    // 1. Check the worker's own queue.
    auto& local = worker.localQueue;

    // Give priority to tasks with priority 0.
    auto priorityTask = std::find_if(
        local.begin(),
        local.end(),
        [](const Task& t) {
            return t.priority == 0;
        }
    );

    if (priorityTask != local.end()) {
        task = std::move(*priorityTask);
        local.erase(priorityTask);
        return true;
    }

    // Otherwise, take the newest local task (LIFO).
    if (!local.empty()) {
        task = std::move(local.back());
        local.pop_back();
        return true;
    }

    // 2. Try to steal a task from another worker.
    std::size_t workerCount = workers.size();

    for (std::size_t i = 0; i < workerCount; ++i) {
        std::size_t victimIndex =
            (victimCursor + i) % workerCount;

        Worker& victim = *workers[victimIndex];

        if (victim.id == worker.id || victim.localQueue.empty()) {
            continue;
        }

        auto& victimQueue = victim.localQueue;

        // Prefer priority 0 tasks when stealing.
        auto priorityTask = std::find_if(
            victimQueue.begin(),
            victimQueue.end(),
            [](const Task& t) {
                return t.priority == 0;
            }
        );

        if (priorityTask != victimQueue.end()) {
            task = std::move(*priorityTask);
            victimQueue.erase(priorityTask);
        } else {
            // Steal the oldest task (FIFO).
            task = std::move(victimQueue.front());
            victimQueue.pop_front();
        }

        ++steals;

        victimCursor = (victimIndex + 1) % workerCount;

        return true;
    }

    // 3. Check the global priority queue.
    if (!globalReady.empty()) {
        task = globalReady.top().task;
        globalReady.pop();
        return true;
    }

    return false;
}

void WorkStealingPool::workerLoop(Worker& worker) {
    activeWorker = &worker;

    std::unique_lock<std::mutex> lock(mutex);

    while (true) {
        releaseDueTasksLocked();

        Task task(
            []() {},
            1,
            "empty"
        );

        if (takeTaskLocked(worker, task)) {

            // Execute the task without holding the mutex.
            lock.unlock();

            try {
                task.function();
            } catch (...) {
                std::exception_ptr error = std::current_exception();

                lock.lock();
                errors.push_back(error);
                ++completed;
                --pending;
                condition.notify_all();

                continue;
            }

            // Update task statistics after execution.
            lock.lock();

            ++completed;
            --pending;

            condition.notify_all();

            continue;
        }

        // Exit when the pool is closed and all tasks are finished.
       if (closed && pending == 0) {
         activeWorker = nullptr;
        break;
        }

        // Wait until the next delayed task becomes ready.
        if (!delayedTasks.empty()) {
            auto nextReadyTime = delayedTasks.top().readyTime;

            condition.wait_until(lock, nextReadyTime);
        } else {
            // Wait for new tasks or another notification.
            condition.wait(lock);
        }
    }
}

void WorkStealingPool::waitUntilFinished() {
    std::unique_lock<std::mutex> lock(mutex);

    // Wait until every submitted task has finished.
    condition.wait(lock, [this]() {
        return pending == 0;
    });

    closed = true;

    condition.notify_all();

    lock.unlock();

    // Wait for all worker threads to exit.
    for (auto& worker : workers) {
        if (worker->thread.joinable()) {
            worker->thread.join();
        }
    }

    // Report the first task execution error, if any.
    if (!errors.empty()) {
        std::rethrow_exception(errors.front());
    }
}

std::size_t WorkStealingPool::getCompleted() const {
    std::lock_guard<std::mutex> lock(mutex);
    return completed;
}

std::size_t WorkStealingPool::getSteals() const {
    std::lock_guard<std::mutex> lock(mutex);
    return steals;
}

std::size_t WorkStealingPool::getWorkerCount() const {
    std::lock_guard<std::mutex> lock(mutex);
    return workers.size();
}
