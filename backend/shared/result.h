#ifndef IMAGENOTE_SHARED_RESULT_H_
#define IMAGENOTE_SHARED_RESULT_H_

#include <optional>
#include <type_traits>
#include <utility>
#include <variant>

#include "shared/error.h"

namespace imagenote {

// Value-or-error return type. Business failures are represented as Error
// values; callers must not rely on exceptions for control flow. Result is
// movable and supports move-only T, such as std::unique_ptr.
template <typename T>
class Result {
 public:
  static_assert(!std::is_same_v<T, Error>, "Result<T> requires T to differ from Error");

  static Result Ok(T value) {
    return Result(std::move(value));
  }
  static Result Err(Error error) {
    return Result(std::move(error));
  }

  bool ok() const {
    return std::holds_alternative<T>(value_);
  }

  // Precondition: ok() is true.
  const T& value() const& {
    return std::get<T>(value_);
  }
  T&& value() && {
    return std::get<T>(std::move(value_));
  }

  // Precondition: ok() is false.
  const Error& error() const {
    return std::get<Error>(value_);
  }

 private:
  explicit Result(T value) : value_(std::move(value)) {
  }
  explicit Result(Error error) : value_(std::move(error)) {
  }

  std::variant<T, Error> value_;
};

// Error-only result for operations that have no value.
class Status {
 public:
  Status() = default;

  static Status Ok() {
    return Status();
  }
  static Status Err(Error error) {
    return Status(std::move(error));
  }

  bool ok() const {
    return !error_.has_value();
  }

  // Precondition: ok() is false.
  const Error& error() const {
    return *error_;
  }

 private:
  explicit Status(Error error) : error_(std::move(error)) {
  }

  std::optional<Error> error_;
};

}  // namespace imagenote

#endif  // IMAGENOTE_SHARED_RESULT_H_
