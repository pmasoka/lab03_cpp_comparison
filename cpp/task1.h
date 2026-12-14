#ifndef TASK1_H
#define TASK1_H

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
#include <utility>
#include <vector>

struct Task {
    std::function<void()> function;
    int priority;
    std::string name;

    Task(std::function<void()> fn, int p, std::string taskName)
        : function(std::move(fn)),
          priority(p),
          name(std::move(taskName)) {}
};

struct Worker {
    int id;
    std::deque<Task> localQueue;
    std::thread thread;

    explicit Worker(int workerId) : id(workerId) {}
};

class WorkStealingPool {
private:
    using Clock = std::chrono::steady_clock;

    struct DelayedTask {
        Clock::time_point readyTime;
        std::size_t sequence;
        Task task;
    };

    struct DelayedCompare {
        bool operator()(const DelayedTask& a,
                        const DelayedTask& b) const {
            if (a.readyTime != b.readyTime) {
                return a.readyTime > b.readyTime;
            }
            return a.sequence > b.sequence;
        }
    };

    struct ReadyTask {
        std::size_t sequence;
        Task task;
    };

    struct ReadyCompare {
        bool operator()(const ReadyTask& a,
                        const ReadyTask& b) const {
            if (a.task.priority != b.task.priority) {
                return a.task.priority > b.task.priority;
            }
            return a.sequence > b.sequence;
        }
    };

    int minWorkers;
    int maxWorkers;

    mutable std::mutex mutex;
    std::condition_variable condition;

    std::vector<std::unique_ptr<Worker>> workers;

    std::priority_queue<
        ReadyTask,
        std::vector<ReadyTask>,
        ReadyCompare
    > globalReady;

    std::priority_queue<
        DelayedTask,
        std::vector<DelayedTask>,
        DelayedCompare
    > delayedTasks;

    std::size_t sequence = 0;
    std::size_t pending = 0;
    std::size_t completed = 0;
    std::size_t steals = 0;

    std::vector<std::exception_ptr> errors;

    bool closed = false;
    std::size_t victimCursor = 0;

    void addWorkerLocked();
    void maybeGrowLocked();
    void releaseDueTasksLocked();

    bool takeTaskLocked(Worker& worker, Task& task);
    void workerLoop(Worker& worker);

public:
    WorkStealingPool(int minimumWorkers, int maximumWorkers);

    ~WorkStealingPool();

    void submit(
        std::function<void()> function,
        int priority = 1,
        double delaySeconds = 0.0,
        std::string name = "task"
    );

    void spawnLocal(
    std::function<void()> function,
    int priority = 1,
    std::string name = "local task"
);

    void waitUntilFinished();

    std::size_t getCompleted() const;
    std::size_t getSteals() const;
    std::size_t getWorkerCount() const;
};

#endif

