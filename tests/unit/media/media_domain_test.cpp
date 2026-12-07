#include <gtest/gtest.h>

#include <string>

#include "modules/media/domain/image_format.h"
#include "shared/error.h"

namespace imagenote {
namespace media {
namespace {

TEST(ImageFormatTest, DetectsSupportedMagicBytes) {
  const std::string jpeg("\xff\xd8\xff\xe0", 4);
  const std::string png("\x89PNG\r\n\x1a\n", 8);
  const std::string gif = "GIF89a";
  std::string webp = "RIFF";
  webp.append(4, '\0');
  webp += "WEBP";

  ASSERT_TRUE(DetectImageFormat(jpeg).ok());
  EXPECT_EQ(DetectImageFormat(jpeg).value(), ImageFormat::kJpeg);
  EXPECT_EQ(DetectImageFormat(png).value(), ImageFormat::kPng);
  EXPECT_EQ(DetectImageFormat(gif).value(), ImageFormat::kGif);
  EXPECT_EQ(DetectImageFormat(webp).value(), ImageFormat::kWebp);

  const auto invalid = DetectImageFormat("not an image");
  ASSERT_FALSE(invalid.ok());
  EXPECT_EQ(invalid.error().code, ErrorCode::kInvalidArgument);
}

TEST(ImageFormatTest, MatchesMimeAndFilename) {
  EXPECT_TRUE(MatchesMimeType(ImageFormat::kJpeg, "image/jpeg"));
  EXPECT_TRUE(MatchesMimeType(ImageFormat::kJpeg, "IMAGE/JPEG; charset=binary"));
  EXPECT_FALSE(MatchesMimeType(ImageFormat::kPng, "image/jpeg"));

  EXPECT_TRUE(MatchesFilename(ImageFormat::kJpeg, "photo.jpg"));
  EXPECT_TRUE(MatchesFilename(ImageFormat::kJpeg, "photo.JPEG"));
  EXPECT_TRUE(MatchesFilename(ImageFormat::kPng, "photo.png"));
  EXPECT_FALSE(MatchesFilename(ImageFormat::kPng, "photo.jpg"));
  EXPECT_FALSE(MatchesFilename(ImageFormat::kPng, "photo"));
  EXPECT_TRUE(MatchesFilename(ImageFormat::kWebp, "/tmp/photo.webp"));
}

}  // namespace
}  // namespace media
}  // namespace imagenote
