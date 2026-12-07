#include "platform/executor/task_executor.h"

#include <bthread/countdown_event.h>

#include <stdexcept>
#include <utility>

namespace imagenote {

TaskExecutor::TaskExecutor(std::size_t worker_count, std::size_t queue_capacity)
    : worker_count_(worker_count), queue_capacity_(queue_capacity) {
  if (worker_count == 0) {
    throw std::invalid_argument("TaskExecutor requires at least one worker thread");
  }
  if (queue_capacity == 0) {
    throw std::invalid_argument("TaskExecutor requires a queue capacity of at least one");
  }

  workers_.reserve(worker_count);
  try {
    for (std::size_t i = 0; i < worker_count; ++i) {
      workers_.emplace_back([this] { WorkerLoop(); });
    }
  } catch (...) {
    // Never leak started threads if a later thread creation fails.
    {
      std::lock_guard<std::mutex> lock(mutex_);
      stopped_ = true;
    }
    task_available_.notify_all();
    for (std::thread& worker : workers_) {
      if (worker.joinable()) {
        worker.join();
      }
    }
    throw;
  }
}

TaskExecutor::~TaskExecutor() {
  Shutdown();
}

bool TaskExecutor::Submit(std::function<void()> task) {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (stopped_ || tasks_.size() >= queue_capacity_) {
      ++rejected_;
      return false;
    }
    tasks_.push_back(std::move(task));
    ++submitted_;
  }
  task_available_.notify_one();
  return true;
}

bool TaskExecutor::RunAndWait(std::function<void()> task) {
  bthread::CountdownEvent done(1);
  auto wrapper = [&task, &done]() {
    try {
      task();
    } catch (...) {
      // The caller owns error reporting; RunAndWait only guarantees completion.
    }
    done.signal();
  };
  if (!Submit(std::move(wrapper))) {
    return false;
  }
  done.wait();
  return true;
}

void TaskExecutor::Shutdown() {
  std::vector<std::thread> workers;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    stopped_ = true;
    workers.swap(workers_);
  }
  task_available_.notify_all();
  for (std::thread& worker : workers) {
    if (worker.joinable()) {
      worker.join();
    }
  }
}

void TaskExecutor::WorkerLoop() {
  for (;;) {
    std::function<void()> task;
    {
      std::unique_lock<std::mutex> lock(mutex_);
      task_available_.wait(lock, [this] { return stopped_ || !tasks_.empty(); });
      if (tasks_.empty()) {
        // Only reachable after Shutdown; all accepted tasks have been drained.
        return;
      }
      task = std::move(tasks_.front());
      tasks_.pop_front();
    }

    try {
      task();
    } catch (...) {
      // A failing task must not terminate its worker or the executor.
    }

    {
      std::lock_guard<std::mutex> lock(mutex_);
      ++completed_;
    }
  }
}

TaskExecutor::Stats TaskExecutor::GetStats() const {
  std::lock_guard<std::mutex> lock(mutex_);
  Stats stats;
  stats.submitted = submitted_;
  stats.completed = completed_;
  stats.rejected = rejected_;
  stats.queued = tasks_.size();
  stats.workers = worker_count_;
  return stats;
}

}  // namespace imagenote
