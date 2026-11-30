#include "platform/migration/migration_scanner.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <string>

#include "platform/crypto/sha256.h"
#include "support/temp_dir.h"

namespace imagenote {
namespace {

TEST(MigrationScannerTest, ScansAndSortsValidMigrations) {
  TempDir dir;
  dir.WriteFile("0002_second.up.sql", "SELECT 2");
  dir.WriteFile("0001_first.up.sql", "SELECT 1");

  const auto scanned = MigrationScanner::Scan(dir.path());
  ASSERT_TRUE(scanned.ok()) << scanned.error().detail;
  ASSERT_EQ(scanned.value().size(), 2u);
  EXPECT_EQ(scanned.value()[0].version, 1u);
  EXPECT_EQ(scanned.value()[0].name, "first");
  EXPECT_EQ(scanned.value()[0].sql, "SELECT 1");
  EXPECT_EQ(scanned.value()[0].checksum, Sha256Hex("SELECT 1"));
  EXPECT_EQ(scanned.value()[1].version, 2u);
  EXPECT_EQ(scanned.value()[1].name, "second");
}

TEST(MigrationScannerTest, EmptyDirectoryIsValid) {
  TempDir dir;
  const auto scanned = MigrationScanner::Scan(dir.path());
  ASSERT_TRUE(scanned.ok());
  EXPECT_TRUE(scanned.value().empty());
}

TEST(MigrationScannerTest, IgnoresFilesThatDoNotMatchNamingPattern) {
  TempDir dir;
  dir.WriteFile("README.md", "not a migration");
  dir.WriteFile("0001_bad.sql", "SELECT 1");
  dir.WriteFile("1_bad.up.sql", "SELECT 1");

  const auto scanned = MigrationScanner::Scan(dir.path());
  ASSERT_TRUE(scanned.ok());
  EXPECT_TRUE(scanned.value().empty());
}

TEST(MigrationScannerTest, RejectsDuplicateVersions) {
  TempDir dir;
  dir.WriteFile("0001_a.up.sql", "SELECT 1");
  dir.WriteFile("0001_b.up.sql", "SELECT 2");

  const auto scanned = MigrationScanner::Scan(dir.path());
  EXPECT_FALSE(scanned.ok());
}

TEST(MigrationScannerTest, RejectsSymlinks) {
  TempDir dir;
  const std::filesystem::path target = dir.WriteFile("target.sql", "SELECT 1");
  std::filesystem::create_symlink(target, dir.File("0001_link.up.sql"));

  const auto scanned = MigrationScanner::Scan(dir.path());
  EXPECT_FALSE(scanned.ok());
}

TEST(MigrationScannerTest, RejectsFilesLargerThanOneMegabyte) {
  TempDir dir;
  dir.WriteFile("0001_large.up.sql", std::string(1024 * 1024 + 1, 'x'));

  const auto scanned = MigrationScanner::Scan(dir.path());
  EXPECT_FALSE(scanned.ok());
}

TEST(MigrationScannerTest, RejectsMissingDirectory) {
  TempDir dir;
  const auto scanned = MigrationScanner::Scan(dir.File("missing"));
  EXPECT_FALSE(scanned.ok());
  EXPECT_EQ(scanned.error().code, ErrorCode::kInvalidArgument);
}

}  // namespace
}  // namespace imagenote
