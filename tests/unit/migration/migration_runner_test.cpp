#include "platform/migration/migration_runner.h"

#include <gtest/gtest.h>

#include <chrono>
#include <string>

#include "platform/logging/logger.h"
#include "support/fake_clock.h"
#include "support/fake_log_sink.h"
#include "support/fake_migration_store.h"
#include "support/temp_dir.h"

namespace imagenote {
namespace {

StructuredLogger MakeLogger(FakeLogSink& sink, FakeClock& clock) {
  return StructuredLogger(LogLevel::kInfo, sink, clock);
}

TEST(MigrationRunnerTest, AppliesPendingMigrationsAndReleasesLock) {
  TempDir dir;
  dir.WriteFile("0001_first.up.sql", "SELECT 1");
  dir.WriteFile("0002_second.up.sql", "SELECT 2");

  FakeMigrationStore store;
  FakeLogSink sink;
  FakeClock clock;
  auto logger = MakeLogger(sink, clock);
  MigrationRunner runner(store, logger);

  const Status result = runner.Up(dir.path());
  ASSERT_TRUE(result.ok()) << result.error().detail;
  ASSERT_EQ(store.applied.size(), 2u);
  EXPECT_EQ(store.applied[0].version, 1u);
  EXPECT_EQ(store.applied[1].version, 2u);
  EXPECT_FALSE(store.lock_held);
}

TEST(MigrationRunnerTest, SecondUpIsNoOp) {
  TempDir dir;
  dir.WriteFile("0001_first.up.sql", "SELECT 1");

  FakeMigrationStore store;
  FakeLogSink sink;
  FakeClock clock;
  auto logger = MakeLogger(sink, clock);
  MigrationRunner runner(store, logger);

  ASSERT_TRUE(runner.Up(dir.path()).ok());
  ASSERT_EQ(store.applied.size(), 1u);
  ASSERT_TRUE(runner.Up(dir.path()).ok());
  EXPECT_EQ(store.applied.size(), 1u);
}

TEST(MigrationRunnerTest, RejectsChangedChecksumBeforeApplying) {
  TempDir dir;
  dir.WriteFile("0001_first.up.sql", "SELECT 1");

  FakeMigrationStore store;
  FakeLogSink sink;
  FakeClock clock;
  auto logger = MakeLogger(sink, clock);
  MigrationRunner runner(store, logger);
  ASSERT_TRUE(runner.Up(dir.path()).ok());

  dir.WriteFile("0001_first.up.sql", "SELECT 999");
  dir.WriteFile("0002_second.up.sql", "SELECT 2");
  const Status result = runner.Up(dir.path());
  EXPECT_FALSE(result.ok());
  EXPECT_EQ(store.applied.size(), 1u);
  EXPECT_FALSE(store.lock_held);
}

TEST(MigrationRunnerTest, RejectsAppliedMigrationWithoutFile) {
  TempDir dir;
  dir.WriteFile("0001_first.up.sql", "SELECT 1");

  FakeMigrationStore store;
  store.applied.push_back(AppliedMigration{99, "missing", "deadbeef"});
  FakeLogSink sink;
  FakeClock clock;
  auto logger = MakeLogger(sink, clock);
  MigrationRunner runner(store, logger);

  const Status result = runner.Up(dir.path());
  EXPECT_FALSE(result.ok());
  EXPECT_FALSE(store.lock_held);
}

TEST(MigrationRunnerTest, DoesNotApplyWhenLockIsUnavailable) {
  TempDir dir;
  dir.WriteFile("0001_first.up.sql", "SELECT 1");

  FakeMigrationStore store;
  store.lock_available = false;
  FakeLogSink sink;
  FakeClock clock;
  auto logger = MakeLogger(sink, clock);
  MigrationRunner runner(store, logger);

  const Status result = runner.Up(dir.path());
  EXPECT_FALSE(result.ok());
  EXPECT_TRUE(store.applied.empty());
}

TEST(MigrationRunnerTest, StopsAndReleasesLockOnApplyFailure) {
  TempDir dir;
  dir.WriteFile("0001_first.up.sql", "SELECT 1");

  FakeMigrationStore store;
  store.fail_apply = true;
  FakeLogSink sink;
  FakeClock clock;
  auto logger = MakeLogger(sink, clock);
  MigrationRunner runner(store, logger);

  const Status result = runner.Up(dir.path());
  EXPECT_FALSE(result.ok());
  EXPECT_TRUE(store.applied.empty());
  EXPECT_FALSE(store.lock_held);
}

TEST(MigrationRunnerTest, ReportListsPendingWithoutApplying) {
  TempDir dir;
  dir.WriteFile("0001_first.up.sql", "SELECT 1");

  FakeMigrationStore store;
  FakeLogSink sink;
  FakeClock clock;
  auto logger = MakeLogger(sink, clock);
  MigrationRunner runner(store, logger);

  ASSERT_TRUE(runner.Report(dir.path()).ok());
  EXPECT_TRUE(store.applied.empty());
  EXPECT_NE(sink.Lines().front().find("migration_pending"), std::string::npos);
}

}  // namespace
}  // namespace imagenote
