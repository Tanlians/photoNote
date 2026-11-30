#include "platform/logging/logger.h"

#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_set>
#include <vector>

#include "platform/logging/redaction.h"
#include "shared/logging.h"
#include "support/fake_clock.h"
#include "support/fake_log_sink.h"

namespace imagenote {
namespace {

std::chrono::system_clock::time_point FixedTime() {
  return std::chrono::system_clock::time_point{std::chrono::milliseconds{1796032800123LL}};
}

std::string ExtractField(std::string_view line, std::string_view key) {
  const std::string needle = std::string(key) + "=";
  const std::size_t position = line.find(needle);
  if (position == std::string_view::npos) {
    return {};
  }
  const std::size_t start = position + needle.size();
  const std::size_t end = line.find(' ', start);
  return std::string(line.substr(start, end == std::string_view::npos ? end : end - start));
}

bool HasRawControlCharacter(std::string_view line) {
  for (const unsigned char c : line) {
    if (c < 0x20 || c == 0x7f) {
      return true;
    }
  }
  return false;
}

TEST(StructuredLoggerTest, FormatsUtcTimestampAndFieldsOnOneLine) {
  FakeClock clock(FixedTime());
  FakeLogSink sink;
  StructuredLogger logger(LogLevel::kInfo, sink, clock);

  logger.Log(LogLevel::kInfo, "http_request",
             {{"method", "GET"}, {"status", "200"}, {"request_id", "req-123"}});

  const std::vector<std::string> lines = sink.Lines();
  ASSERT_EQ(lines.size(), 1u);
  EXPECT_EQ(lines[0],
            "2026-11-30T10:00:00.123Z level=info event=http_request method=GET "
            "status=200 request_id=req-123");
  EXPECT_FALSE(HasRawControlCharacter(lines[0]));
}

TEST(StructuredLoggerTest, EnabledHonorsMinimumLevel) {
  FakeClock clock(FixedTime());
  FakeLogSink sink;
  StructuredLogger logger(LogLevel::kWarn, sink, clock);

  EXPECT_FALSE(logger.Enabled(LogLevel::kDebug));
  EXPECT_FALSE(logger.Enabled(LogLevel::kInfo));
  EXPECT_TRUE(logger.Enabled(LogLevel::kWarn));
  EXPECT_TRUE(logger.Enabled(LogLevel::kError));

  logger.Log(LogLevel::kDebug, "debug_event");
  logger.Log(LogLevel::kInfo, "info_event");
  EXPECT_EQ(sink.Size(), 0u);

  logger.Log(LogLevel::kWarn, "warn_event");
  logger.Log(LogLevel::kError, "error_event");

  const std::vector<std::string> lines = sink.Lines();
  ASSERT_EQ(lines.size(), 2u);
  EXPECT_NE(lines[0].find("level=warn event=warn_event"), std::string::npos);
  EXPECT_NE(lines[1].find("level=error event=error_event"), std::string::npos);
}

TEST(StructuredLoggerTest, UsesExpectedLevelNames) {
  const std::pair<LogLevel, const char*> levels[] = {
      {LogLevel::kDebug, "debug"},
      {LogLevel::kInfo, "info"},
      {LogLevel::kWarn, "warn"},
      {LogLevel::kError, "error"},
  };

  for (const auto& entry : levels) {
    FakeClock clock(FixedTime());
    FakeLogSink sink;
    StructuredLogger logger(LogLevel::kDebug, sink, clock);
    logger.Log(entry.first, "event");
    const std::vector<std::string> lines = sink.Lines();
    ASSERT_EQ(lines.size(), 1u);
    EXPECT_NE(lines[0].find(std::string(" level=") + entry.second + " "), std::string::npos);
  }
}

TEST(StructuredLoggerTest, EscapesControlCharactersAndBackslashes) {
  FakeClock clock(FixedTime());
  FakeLogSink sink;
  StructuredLogger logger(LogLevel::kDebug, sink, clock);

  const std::string control = std::string("a") + '\x01' + 'b' + '\x7f';
  logger.Log(LogLevel::kInfo, "evt\nx",
             {{"newline", "a\nb"},
              {"cr", "a\rb"},
              {"tab", "a\tb"},
              {"control", control},
              {"backslash", "a\\b"}});

  const std::vector<std::string> lines = sink.Lines();
  ASSERT_EQ(lines.size(), 1u);
  const std::string& line = lines[0];
  EXPECT_EQ(line,
            "2026-11-30T10:00:00.123Z level=info event=evt\\nx newline=a\\nb "
            "cr=a\\rb tab=a\\tb control=a\\x01b\\x7f backslash=a\\\\b");
  EXPECT_FALSE(HasRawControlCharacter(line));
}

TEST(StructuredLoggerTest, RedactsSensitiveFieldKeysCaseInsensitively) {
  const char* sensitive_keys[] = {
      "password",     "Password",      "PASSWORD",      "token",         "TOKEN",   "access_token",
      "Access_Token", "refresh_token", "authorization", "Authorization", "cookie",  "Cookie",
      "set-cookie",   "Set-Cookie",    "secret",        "Secret",        "session", "Session",
  };

  for (const char* key : sensitive_keys) {
    SCOPED_TRACE(key);
    FakeClock clock(FixedTime());
    FakeLogSink sink;
    StructuredLogger logger(LogLevel::kInfo, sink, clock);

    logger.Log(LogLevel::kInfo, "login", {{key, "super-secret-value"}});
    const std::vector<std::string> lines = sink.Lines();
    ASSERT_EQ(lines.size(), 1u);
    EXPECT_NE(lines[0].find(std::string(key) + "=***"), std::string::npos);
    EXPECT_EQ(lines[0].find("super-secret-value"), std::string::npos);
  }
}

TEST(StructuredLoggerTest, LeavesNonSensitiveFieldsVisible) {
  FakeClock clock(FixedTime());
  FakeLogSink sink;
  StructuredLogger logger(LogLevel::kInfo, sink, clock);

  logger.Log(LogLevel::kInfo, "http_request",
             {{"method", "POST"}, {"status", "201"}, {"user", "alice"}});

  const std::vector<std::string> lines = sink.Lines();
  ASSERT_EQ(lines.size(), 1u);
  EXPECT_NE(lines[0].find("method=POST"), std::string::npos);
  EXPECT_NE(lines[0].find("status=201"), std::string::npos);
  EXPECT_NE(lines[0].find("user=alice"), std::string::npos);
}

TEST(RedactionTest, IsSensitiveKeyMatchesListedKeysCaseInsensitively) {
  EXPECT_TRUE(IsSensitiveKey("password"));
  EXPECT_TRUE(IsSensitiveKey("PASSWORD"));
  EXPECT_TRUE(IsSensitiveKey("token"));
  EXPECT_TRUE(IsSensitiveKey("Access_Token"));
  EXPECT_TRUE(IsSensitiveKey("refresh_token"));
  EXPECT_TRUE(IsSensitiveKey("authorization"));
  EXPECT_TRUE(IsSensitiveKey("cookie"));
  EXPECT_TRUE(IsSensitiveKey("set-cookie"));
  EXPECT_TRUE(IsSensitiveKey("secret"));
  EXPECT_TRUE(IsSensitiveKey("session"));

  EXPECT_FALSE(IsSensitiveKey("method"));
  EXPECT_FALSE(IsSensitiveKey("request_id"));
  EXPECT_FALSE(IsSensitiveKey("status"));
  EXPECT_FALSE(IsSensitiveKey(""));
}

TEST(RedactionTest, RedactValueMasksSensitiveValues) {
  EXPECT_EQ(RedactValue("password", "hunter2"), "***");
  EXPECT_EQ(RedactValue("Set-Cookie", "session=abc"), "***");
  EXPECT_EQ(RedactValue("Authorization", "Bearer abc"), "***");
  EXPECT_EQ(RedactValue("method", "GET"), "GET");
}

TEST(RedactionTest, EscapeLogValueEscapesControlBytes) {
  EXPECT_EQ(EscapeLogValue("plain"), "plain");
  EXPECT_EQ(EscapeLogValue("a\nb"), "a\\nb");
  EXPECT_EQ(EscapeLogValue("a\rb"), "a\\rb");
  EXPECT_EQ(EscapeLogValue("a\tb"), "a\\tb");
  EXPECT_EQ(EscapeLogValue(std::string("a") + '\x01' + 'b'), "a\\x01b");
  EXPECT_EQ(EscapeLogValue("a\\b"), "a\\\\b");
}

TEST(StructuredLoggerTest, ConcurrentWritesProduceCompleteNonInterleavedLines) {
  constexpr int kThreadCount = 4;
  constexpr int kLinesPerThread = 1000;

  FakeClock clock(FixedTime());
  FakeLogSink sink;
  StructuredLogger logger(LogLevel::kInfo, sink, clock);

  std::vector<std::thread> threads;
  threads.reserve(kThreadCount);
  for (int thread_index = 0; thread_index < kThreadCount; ++thread_index) {
    threads.emplace_back([&logger, thread_index]() {
      for (int line_index = 0; line_index < kLinesPerThread; ++line_index) {
        const std::string request_id =
            std::to_string(thread_index) + "-" + std::to_string(line_index);
        logger.Log(LogLevel::kInfo, "concurrent",
                   {{"request_id", request_id}, {"password", "super-secret-value"}});
      }
    });
  }
  for (std::thread& thread : threads) {
    thread.join();
  }

  const std::vector<std::string> lines = sink.Lines();
  ASSERT_EQ(lines.size(),
            static_cast<std::size_t>(kThreadCount) * static_cast<std::size_t>(kLinesPerThread));

  std::unordered_set<std::string> request_ids;
  request_ids.reserve(lines.size());
  for (const std::string& line : lines) {
    EXPECT_EQ(line.rfind("2026-11-30T10:00:00.123Z level=info event=concurrent ", 0), 0u);
    EXPECT_NE(line.find("password=***"), std::string::npos);
    EXPECT_EQ(line.find("super-secret-value"), std::string::npos);
    EXPECT_FALSE(HasRawControlCharacter(line));

    const std::size_t first_level = line.find("level=");
    ASSERT_NE(first_level, std::string::npos);
    EXPECT_EQ(line.find("level=", first_level + 1), std::string::npos);
    const std::size_t first_event = line.find("event=");
    ASSERT_NE(first_event, std::string::npos);
    EXPECT_EQ(line.find("event=", first_event + 1), std::string::npos);

    const std::string request_id = ExtractField(line, "request_id");
    ASSERT_FALSE(request_id.empty());
    EXPECT_TRUE(request_ids.insert(request_id).second) << request_id;
  }
  EXPECT_EQ(request_ids.size(), lines.size());
}

}  // namespace
}  // namespace imagenote
