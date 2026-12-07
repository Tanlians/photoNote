#include "modules/identity/infrastructure/openssl_password_hasher.h"

#include <openssl/crypto.h>
#include <openssl/evp.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "modules/identity/infrastructure/base64url.h"
#include "shared/error.h"

namespace imagenote {
namespace identity {
namespace {

constexpr std::size_t kSaltBytes = 16;
constexpr std::size_t kHashBytes = 32;
constexpr std::uint32_t kMinIterations = 1000;
constexpr std::uint32_t kMaxIterations = 10000000;
constexpr std::string_view kAlgorithm = "pbkdf2-sha256";

Error HashError(std::string detail) {
  return Error{ErrorCode::kInternal, "password hashing failed", std::move(detail), ""};
}

Error Exhausted() {
  return Error{ErrorCode::kResourceExhausted, "password hashing is busy", "", ""};
}

bool Derive(std::string_view password, const std::vector<unsigned char>& salt,
            std::uint32_t iterations, std::vector<unsigned char>* output) {
  if (password.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()) ||
      salt.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
    return false;
  }
  output->assign(kHashBytes, 0);
  return PKCS5_PBKDF2_HMAC(password.data(), static_cast<int>(password.size()), salt.data(),
                           static_cast<int>(salt.size()), static_cast<int>(iterations),
                           EVP_sha256(), static_cast<int>(output->size()), output->data()) == 1;
}

Result<std::vector<unsigned char>> DecodeField(std::string_view text, std::size_t min_bytes,
                                               std::size_t max_bytes) {
  auto decoded = internal::DecodeBase64Url(text);
  if (!decoded.ok()) {
    return Result<std::vector<unsigned char>>::Err(decoded.error());
  }
  const std::string& bytes = decoded.value();
  if (bytes.size() < min_bytes || bytes.size() > max_bytes) {
    return Result<std::vector<unsigned char>>::Err(
        HashError("encoded hash field has an invalid length"));
  }
  return Result<std::vector<unsigned char>>::Ok(
      std::vector<unsigned char>(bytes.begin(), bytes.end()));
}

}  // namespace

OpenSslPasswordHasher::OpenSslPasswordHasher(TaskExecutor& executor, IRandom& random,
                                             std::uint32_t iterations)
    : executor_(executor), random_(random), iterations_(iterations) {
}

Result<std::string> OpenSslPasswordHasher::Hash(std::string_view password) {
  if (iterations_ < kMinIterations || iterations_ > kMaxIterations) {
    return Result<std::string>::Err(HashError("invalid PBKDF2 iteration count"));
  }
  auto salt_bytes = random_.Bytes(kSaltBytes);
  if (!salt_bytes.ok()) {
    return Result<std::string>::Err(salt_bytes.error());
  }
  const std::string salt = std::move(salt_bytes).value();
  const std::string password_copy(password);

  std::optional<std::string> encoded;
  std::optional<Error> failure;
  const bool completed = executor_.RunAndWait([&] {
    std::vector<unsigned char> derived;
    const std::vector<unsigned char> salt_vec(salt.begin(), salt.end());
    if (!Derive(password_copy, salt_vec, iterations_, &derived)) {
      failure = HashError("PBKDF2 derivation failed");
      return;
    }
    encoded = std::string(kAlgorithm) + "$" + std::to_string(iterations_) + "$" +
              internal::EncodeBase64Url(salt) + "$" +
              internal::EncodeBase64Url(
                  std::string_view(reinterpret_cast<const char*>(derived.data()), derived.size()));
  });
  if (!completed) {
    return Result<std::string>::Err(Exhausted());
  }
  if (failure.has_value()) {
    return Result<std::string>::Err(std::move(*failure));
  }
  if (!encoded.has_value() || encoded->size() > 255) {
    return Result<std::string>::Err(HashError("encoded hash is invalid"));
  }
  return Result<std::string>::Ok(std::move(*encoded));
}

Result<bool> OpenSslPasswordHasher::Verify(std::string_view password,
                                           std::string_view encoded_hash) {
  const std::size_t first = encoded_hash.find('$');
  const std::size_t second =
      first == std::string_view::npos ? std::string_view::npos : encoded_hash.find('$', first + 1);
  const std::size_t third = second == std::string_view::npos ? std::string_view::npos
                                                             : encoded_hash.find('$', second + 1);
  if (first == std::string_view::npos || second == std::string_view::npos ||
      third == std::string_view::npos ||
      encoded_hash.find('$', third + 1) != std::string_view::npos ||
      encoded_hash.substr(0, first) != kAlgorithm) {
    return Result<bool>::Ok(false);
  }

  std::uint64_t parsed_iterations = 0;
  const std::string iteration_text(encoded_hash.substr(first + 1, second - first - 1));
  try {
    std::size_t consumed = 0;
    parsed_iterations = std::stoull(iteration_text, &consumed);
    if (consumed != iteration_text.size()) {
      return Result<bool>::Ok(false);
    }
  } catch (...) {
    return Result<bool>::Ok(false);
  }
  if (parsed_iterations < kMinIterations || parsed_iterations > kMaxIterations) {
    return Result<bool>::Ok(false);
  }

  auto salt = DecodeField(encoded_hash.substr(second + 1, third - second - 1), 8, 64);
  if (!salt.ok()) {
    return Result<bool>::Ok(false);
  }
  auto expected = DecodeField(encoded_hash.substr(third + 1), 16, 64);
  if (!expected.ok()) {
    return Result<bool>::Ok(false);
  }

  const std::string password_copy(password);
  const auto iterations = static_cast<std::uint32_t>(parsed_iterations);
  std::optional<bool> matches;
  std::optional<Error> failure;
  const bool completed = executor_.RunAndWait([&] {
    std::vector<unsigned char> derived;
    if (!Derive(password_copy, salt.value(), iterations, &derived)) {
      failure = HashError("PBKDF2 derivation failed");
      return;
    }
    matches = derived.size() == expected.value().size() &&
              CRYPTO_memcmp(derived.data(), expected.value().data(), derived.size()) == 0;
  });
  if (!completed) {
    return Result<bool>::Err(Exhausted());
  }
  if (failure.has_value()) {
    return Result<bool>::Err(std::move(*failure));
  }
  return Result<bool>::Ok(matches.value_or(false));
}

}  // namespace identity
}  // namespace imagenote
