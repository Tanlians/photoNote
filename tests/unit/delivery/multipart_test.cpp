#include "delivery/http/multipart.h"

#include <gtest/gtest.h>

#include <string>

#include "shared/error.h"

namespace imagenote {
namespace {

std::string MakeBody() {
  const std::string png = std::string("\x89PNG\r\n\x1a\n", 8) + "payload";
  return "--BOUND\r\n"
         "Content-Disposition: form-data; name=\"file\"; filename=\"photo.png\"\r\n"
         "Content-Type: image/png\r\n"
         "\r\n" +
         png +
         "\r\n--BOUND\r\n"
         "Content-Disposition: form-data; name=\"caption\"\r\n"
         "\r\n"
         "hello\r\n"
         "--BOUND--\r\n";
}

TEST(MultipartTest, ParsesFileAndTextParts) {
  auto parts = ParseMultipartFormData("multipart/form-data; boundary=BOUND", MakeBody());
  ASSERT_TRUE(parts.ok()) << parts.error().detail;
  ASSERT_EQ(parts.value().size(), 2u);

  EXPECT_EQ(parts.value()[0].name, "file");
  EXPECT_EQ(parts.value()[0].filename, "photo.png");
  EXPECT_EQ(parts.value()[0].content_type, "image/png");
  EXPECT_EQ(parts.value()[0].data, std::string("\x89PNG\r\n\x1a\n", 8) + "payload");

  EXPECT_EQ(parts.value()[1].name, "caption");
  EXPECT_EQ(parts.value()[1].data, "hello");
}

TEST(MultipartTest, AcceptsQuotedBoundary) {
  auto parts = ParseMultipartFormData("multipart/form-data; boundary=\"BOUND\"", MakeBody());
  ASSERT_TRUE(parts.ok()) << parts.error().detail;
  ASSERT_EQ(parts.value().size(), 2u);
}

TEST(MultipartTest, RejectsMissingOrWrongBoundary) {
  auto missing = ParseMultipartFormData("multipart/form-data", MakeBody());
  EXPECT_FALSE(missing.ok());
  EXPECT_EQ(missing.error().code, ErrorCode::kInvalidArgument);

  auto wrong = ParseMultipartFormData("multipart/form-data; boundary=OTHER", MakeBody());
  EXPECT_FALSE(wrong.ok());
  EXPECT_EQ(wrong.error().code, ErrorCode::kInvalidArgument);

  auto not_multipart = ParseMultipartFormData("application/json", MakeBody());
  EXPECT_FALSE(not_multipart.ok());
}

TEST(MultipartTest, RejectsUnterminatedPart) {
  auto parts = ParseMultipartFormData(
      "multipart/form-data; boundary=BOUND",
      "--BOUND\r\nContent-Disposition: form-data; name=\"file\"\r\n\r\nmissing final");
  EXPECT_FALSE(parts.ok());
  EXPECT_EQ(parts.error().code, ErrorCode::kInvalidArgument);
}

}  // namespace
}  // namespace imagenote
