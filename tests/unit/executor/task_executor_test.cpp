#include "platform/executor/task_executor.h"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <future>
#include <mutex>
#include <stdexcept>
#include <thread>

namespace imagenote {
namespace {

constexpr std::chrono::seconds kTimeout(2);

void RecordMaximum(std::atomic<int>& maximum, int value) {
  int observed = maximum.load(std::memory_order_relaxed);
  while (value > observed &&
         !maximum.compare_exchange_weak(observed, value, std::memory_order_relaxed)) {
  }
}

// Single-use countdown whose Wait is bounded so a broken executor fails the
// test instead of hanging it.
class Latch {
 public:
  explicit Latch(std::size_t count) : count_(count) {
  }

  void CountDown() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (count_ == 0) {
      return;
    }
    --count_;
    if (count_ == 0) {
      condition_.notify_all();
    }
  }

  bool Wait() {
    std::unique_lock<std::mutex> lock(mutex_);
    return condition_.wait_for(lock, kTimeout, [this] { return count_ == 0; });
  }

 private:
  std::mutex mutex_;
  std::condition_variable condition_;
  std::size_t count_;
};

TEST(TaskExecutorTest, ConstructorRejectsZeroWorkerCount) {
  EXPECT_THROW(TaskExecutor(0, 1), std::invalid_argument);
}

TEST(TaskExecutorTest, ConstructorRejectsZeroQueueCapacity) {
  EXPECT_THROW(TaskExecutor(1, 0), std::invalid_argument);
}

TEST(TaskExecutorTest, SubmittedTasksExecute) {
  constexpr int kTaskCount = 4;
  TaskExecutor executor(2, 8);
  std::atomic<int> sum{0};
  std::atomic<int> finished{0};
  std::promise<void> done;
  std::shared_future<void> done_future = done.get_future().share();

  for (int i = 1; i <= kTaskCount; ++i) {
    EXPECT_TRUE(executor.Submit([&sum, &finished, &done, done_future, i] {
      sum.fetch_add(i);
      if (finished.fetch_add(1) + 1 == kTaskCount) {
        done.set_value();
      }
    }));
  }

  ASSERT_EQ(done_future.wait_for(kTimeout), std::future_status::ready);
  EXPECT_EQ(sum.load(), 10);

  executor.Shutdown();
  const TaskExecutor::Stats stats = executor.GetStats();
  EXPECT_EQ(stats.submitted, static_cast<std::uint64_t>(kTaskCount));
  EXPECT_EQ(stats.completed, static_cast<std::uint64_t>(kTaskCount));
}

TEST(TaskExecutorTest, RunAndWaitExecutesBeforeReturning) {
  TaskExecutor executor(1, 4);
  int value = 0;
  EXPECT_TRUE(executor.RunAndWait([&value] { value = 42; }));
  EXPECT_EQ(value, 42);

  EXPECT_TRUE(executor.RunAndWait([] { throw std::runtime_error("ignored"); }));
  EXPECT_EQ(executor.GetStats().completed, 2u);
  executor.Shutdown();
}

TEST(TaskExecutorTest, RunAndWaitRejectsWhenQueueIsFull) {
  TaskExecutor executor(1, 1);
  std::promise<void> running;
  std::future<void> running_future = running.get_future();
  std::promise<void> release;
  std::shared_future<void> release_future = release.get_future().share();

  EXPECT_TRUE(executor.Submit([&running, release_future] {
    running.set_value();
    release_future.wait_for(kTimeout);
  }));
  ASSERT_EQ(running_future.wait_for(kTimeout), std::future_status::ready);
  EXPECT_TRUE(executor.Submit([] {}));

  EXPECT_FALSE(executor.RunAndWait([] {}));
  release.set_value();
  executor.Shutdown();
}

TEST(TaskExecutorTest, ConcurrencyIsBoundedByWorkerCount) {
  constexpr std::size_t kWorkers = 2;
  constexpr int kTaskCount = 6;
  TaskExecutor executor(kWorkers, 8);
  std::atomic<int> concurrent{0};
  std::atomic<int> max_concurrent{0};
  std::atomic<int> finished{0};
  Latch all_started(kWorkers);
  std::promise<void> release;
  std::shared_future<void> release_future = release.get_future().share();
  std::promise<void> all_finished;
  std::shared_future<void> all_finished_future = all_finished.get_future().share();

  for (int i = 0; i < kTaskCount; ++i) {
    EXPECT_TRUE(executor.Submit([&, release_future, all_finished_future] {
      const int active = concurrent.fetch_add(1) + 1;
      RecordMaximum(max_concurrent, active);
      all_started.CountDown();
      release_future.wait_for(kTimeout);
      concurrent.fetch_sub(1);
      if (finished.fetch_add(1) + 1 == kTaskCount) {
        all_finished.set_value();
      }
    }));
  }

  ASSERT_TRUE(all_started.Wait());
  EXPECT_EQ(concurrent.load(), static_cast<int>(kWorkers));
  EXPECT_LE(max_concurrent.load(), static_cast<int>(kWorkers));

  release.set_value();
  ASSERT_EQ(all_finished_future.wait_for(kTimeout), std::future_status::ready);

  executor.Shutdown();
  EXPECT_EQ(max_concurrent.load(), static_cast<int>(kWorkers));
  EXPECT_LE(max_concurrent.load(), static_cast<int>(kWorkers));
}

TEST(TaskExecutorTest, FullQueueRejectsWithoutRunningTask) {
  TaskExecutor executor(1, 1);
  std::atomic<bool> rejected_ran{false};
  std::atomic<bool> queued_ran{false};
  std::promise<void> running_started;
  std::future<void> running_started_future = running_started.get_future();
  std::promise<void> release;
  std::shared_future<void> release_future = release.get_future().share();

  EXPECT_TRUE(executor.Submit([&running_started, release_future] {
    running_started.set_value();
    release_future.wait_for(kTimeout);
  }));
  ASSERT_EQ(running_started_future.wait_for(kTimeout), std::future_status::ready);

  EXPECT_TRUE(executor.Submit([&queued_ran] { queued_ran.store(true); }));
  EXPECT_FALSE(executor.Submit([&rejected_ran] { rejected_ran.store(true); }));

  TaskExecutor::Stats stats = executor.GetStats();
  EXPECT_EQ(stats.workers, 1u);
  EXPECT_EQ(stats.submitted, 2u);
  EXPECT_EQ(stats.completed, 0u);
  EXPECT_EQ(stats.rejected, 1u);
  EXPECT_EQ(stats.queued, 1u);
  EXPECT_FALSE(rejected_ran.load());

  release.set_value();
  executor.Shutdown();

  EXPECT_TRUE(queued_ran.load());
  EXPECT_FALSE(rejected_ran.load());

  stats = executor.GetStats();
  EXPECT_EQ(stats.submitted, 2u);
  EXPECT_EQ(stats.completed, 2u);
  EXPECT_EQ(stats.rejected, 1u);
  EXPECT_EQ(stats.queued, 0u);
}

TEST(TaskExecutorTest, ShutdownDrainsQueuedTasksAndRejectsNewWork) {
  TaskExecutor executor(1, 4);
  std::atomic<int> drained{0};
  std::atomic<bool> rejected_ran{false};
  std::promise<void> first_started;
  std::future<void> first_started_future = first_started.get_future();
  std::promise<void> release;
  std::shared_future<void> release_future = release.get_future().share();

  EXPECT_TRUE(executor.Submit([&first_started, release_future] {
    first_started.set_value();
    release_future.wait_for(kTimeout);
  }));
  ASSERT_EQ(first_started_future.wait_for(kTimeout), std::future_status::ready);

  EXPECT_TRUE(executor.Submit([&drained] { drained.fetch_add(1); }));
  EXPECT_TRUE(executor.Submit([&drained] { drained.fetch_add(1); }));

  std::thread shutdown_thread([&executor] { executor.Shutdown(); });
  release.set_value();
  shutdown_thread.join();

  EXPECT_EQ(drained.load(), 2);
  EXPECT_FALSE(executor.Submit([&rejected_ran] { rejected_ran.store(true); }));
  EXPECT_FALSE(rejected_ran.load());

  executor.Shutdown();  // Double Shutdown is a safe no-op.

  const TaskExecutor::Stats stats = executor.GetStats();
  EXPECT_EQ(stats.workers, 1u);
  EXPECT_EQ(stats.submitted, 3u);
  EXPECT_EQ(stats.completed, 3u);
  EXPECT_EQ(stats.rejected, 1u);
  EXPECT_EQ(stats.queued, 0u);
}

TEST(TaskExecutorTest, StatsReportWorkersAndQueuedTasks) {
  constexpr std::size_t kWorkers = 2;
  TaskExecutor executor(kWorkers, 4);
  Latch both_started(kWorkers);
  std::promise<void> gate;
  std::shared_future<void> gate_future = gate.get_future().share();

  for (std::size_t i = 0; i < kWorkers; ++i) {
    EXPECT_TRUE(executor.Submit([&both_started, gate_future] {
      both_started.CountDown();
      gate_future.wait_for(kTimeout);
    }));
  }
  ASSERT_TRUE(both_started.Wait());

  EXPECT_TRUE(executor.Submit([] {}));
  EXPECT_TRUE(executor.Submit([] {}));

  const TaskExecutor::Stats queued_stats = executor.GetStats();
  EXPECT_EQ(queued_stats.workers, kWorkers);
  EXPECT_EQ(queued_stats.submitted, 4u);
  EXPECT_EQ(queued_stats.completed, 0u);
  EXPECT_EQ(queued_stats.rejected, 0u);
  EXPECT_EQ(queued_stats.queued, 2u);

  gate.set_value();
  executor.Shutdown();

  const TaskExecutor::Stats drained_stats = executor.GetStats();
  EXPECT_EQ(drained_stats.workers, kWorkers);
  EXPECT_EQ(drained_stats.submitted, 4u);
  EXPECT_EQ(drained_stats.completed, 4u);
  EXPECT_EQ(drained_stats.rejected, 0u);
  EXPECT_EQ(drained_stats.queued, 0u);
}

TEST(TaskExecutorTest, TaskExceptionsDoNotStopWorkers) {
  TaskExecutor executor(1, 4);
  std::atomic<int> after_exception{0};
  std::promise<void> signal;
  std::future<void> signal_future = signal.get_future();

  EXPECT_TRUE(executor.Submit([] { throw std::runtime_error("task failed"); }));
  EXPECT_TRUE(executor.Submit([&after_exception, &signal] {
    after_exception.fetch_add(1);
    signal.set_value();
  }));

  ASSERT_EQ(signal_future.wait_for(kTimeout), std::future_status::ready);
  executor.Shutdown();

  EXPECT_EQ(after_exception.load(), 1);
  const TaskExecutor::Stats stats = executor.GetStats();
  EXPECT_EQ(stats.submitted, 2u);
  EXPECT_EQ(stats.completed, 2u);
  EXPECT_EQ(stats.rejected, 0u);
}

TEST(TaskExecutorTest, DestructorExecutesQueuedTasks) {
  std::atomic<int> executed{0};
  {
    TaskExecutor executor(2, 8);
    for (int i = 0; i < 8; ++i) {
      EXPECT_TRUE(executor.Submit([&executed] { executed.fetch_add(1); }));
    }
  }
  EXPECT_EQ(executed.load(), 8);
}

}  // namespace
}  // namespace imagenote
