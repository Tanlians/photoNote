#ifndef IMAGENOTE_PLATFORM_EXECUTOR_TASK_EXECUTOR_H_
#define IMAGENOTE_PLATFORM_EXECUTOR_TASK_EXECUTOR_H_

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace imagenote {

// Fixed-size pool of real worker threads for blocking work such as file I/O.
// It deliberately does not use bthreads, so a task may block its worker.
//
// The pending-task queue is bounded. Submit returns false and runs nothing
// when the executor is stopped or the queue is full.
//
// Shutdown is idempotent and safe to call concurrently with Submit. It rejects
// new tasks, drains tasks whose Submit already returned true, and then ends the
// workers. Shutdown must not be called from a task running on this executor,
// and concurrent calls to Shutdown or the destructor are not supported. The
// destructor calls Shutdown.
class TaskExecutor final {
 public:
  // Throws std::invalid_argument when worker_count or queue_capacity is zero.
  TaskExecutor(std::size_t worker_count, std::size_t queue_capacity);

  ~TaskExecutor();

  TaskExecutor(const TaskExecutor&) = delete;
  TaskExecutor& operator=(const TaskExecutor&) = delete;

  // Queues task for asynchronous execution. Returns false without running the
  // task if the executor is stopped or the bounded queue is full.
  bool Submit(std::function<void()> task);

  // Runs task on this executor and waits for completion. When called from a
  // bthread the wait yields the underlying pthread; from a normal thread it
  // blocks that thread. Returns false if the executor is stopped or its queue
  // is full. Must not be called from a task running on this executor (deadlock).
  bool RunAndWait(std::function<void()> task);

  // Idempotent. Stops accepting tasks, drains accepted tasks, and joins all
  // workers. Must not be called from a worker task.
  void Shutdown();

  struct Stats {
    std::uint64_t submitted = 0;
    std::uint64_t completed = 0;
    std::uint64_t rejected = 0;
    std::size_t queued = 0;
    std::size_t workers = 0;
  };

  // Thread-safe snapshot. queued is the current queue length and workers is
  // the configured pool size. completed counts tasks that finished, including
  // tasks that threw an exception.
  Stats GetStats() const;

 private:
  void WorkerLoop();

  const std::size_t worker_count_;
  const std::size_t queue_capacity_;

  mutable std::mutex mutex_;
  std::condition_variable task_available_;
  std::deque<std::function<void()>> tasks_;
  std::vector<std::thread> workers_;
  bool stopped_ = false;
  std::uint64_t submitted_ = 0;
  std::uint64_t completed_ = 0;
  std::uint64_t rejected_ = 0;
};

}  // namespace imagenote

#endif  // IMAGENOTE_PLATFORM_EXECUTOR_TASK_EXECUTOR_H_
