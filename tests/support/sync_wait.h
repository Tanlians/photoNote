#ifndef IMAGENOTE_TESTS_SUPPORT_SYNC_WAIT_H_
#define IMAGENOTE_TESTS_SUPPORT_SYNC_WAIT_H_

#include <functional>
#include <future>
#include <utility>

#include "shared/result.h"

namespace imagenote {

// Bridges an asynchronous Result<T> callback to a blocking wait on a test
// thread. Not for bthread use.
template <typename T>
class SyncWait {
 public:
  SyncWait() : future_(promise_.get_future()) {
  }

  std::function<void(Result<T>)> Callback() {
    return [this](Result<T> result) { promise_.set_value(std::move(result)); };
  }

  Result<T> Get() {
    return future_.get();
  }

 private:
  std::promise<Result<T>> promise_;
  std::future<Result<T>> future_;
};

class StatusWait {
 public:
  StatusWait() : future_(promise_.get_future()) {
  }

  std::function<void(Status)> Callback() {
    return [this](Status status) { promise_.set_value(std::move(status)); };
  }

  Status Get() {
    return future_.get();
  }

 private:
  std::promise<Status> promise_;
  std::future<Status> future_;
};

}  // namespace imagenote

#endif  // IMAGENOTE_TESTS_SUPPORT_SYNC_WAIT_H_
