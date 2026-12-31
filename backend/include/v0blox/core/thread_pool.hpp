#pragma once

#include <condition_variable>
#include <functional>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

namespace v0blox {

// Fixed-size worker pool. Request handlers (including CPU-heavy Argon2 hashing)
// run here so the network event loop stays responsive.
class ThreadPool {
 public:
  explicit ThreadPool(std::size_t numThreads);
  ~ThreadPool();

  ThreadPool(const ThreadPool&) = delete;
  ThreadPool& operator=(const ThreadPool&) = delete;

  void enqueue(std::function<void()> task);
  // Stops accepting work, drains queued tasks, joins workers. Idempotent.
  void shutdown();
  std::size_t size() const { return workers_.size(); }

 private:
  void workerLoop();

  std::vector<std::thread> workers_;
  std::queue<std::function<void()>> tasks_;
  std::mutex mutex_;
  std::condition_variable cv_;
  bool stopping_ = false;
};

}  // namespace v0blox
