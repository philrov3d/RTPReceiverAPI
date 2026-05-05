#ifndef DWE_CORE_CAMERA_THREAD_SAFE_QUEUE_H_
#define DWE_CORE_CAMERA_THREAD_SAFE_QUEUE_H_

#include <condition_variable>
#include <mutex>
#include <queue>

namespace dwe
{

  template <typename T>
  class ThreadSafeQueue
  {
  public:
    explicit ThreadSafeQueue(unsigned int max_size = 1) : max_size_(max_size) {}

    // Push a value to the queue
    // If too many have been pushed to the queue, drop the earliest
    void Push(T value)
    {
      std::scoped_lock lock{m_mutex};
      m_queue.push(std::move(value));
      if (max_size_ > 0 && m_queue.size() > max_size_)
      {
        m_queue.pop();
      }
      m_cond.notify_one();
      if (shared_condition_)
      {
        // Propagate notification to listeners
        shared_condition_->notify_all();
      }
    }

    void SetCondition(std::shared_ptr<std::condition_variable> cv)
    {
      shared_condition_ = cv;
    }

    // Blocking pop
    T Pop()
    {
      std::unique_lock<std::mutex> lock(m_mutex);
      m_cond.wait(lock, [this]
                  { return !m_queue.empty(); });
      T value = std::move(m_queue.front());
      m_queue.pop();
      return value;
    }

    std::shared_ptr<std::condition_variable> condition()
    {
      return shared_condition_;
    }

    unsigned int size() const
    {
      std::lock_guard<std::mutex> lk(m_mutex);
      return m_queue.size();
    }

    inline bool ready() const
    {
      std::lock_guard<std::mutex> lk(m_mutex);
      return !m_queue.empty();
    }

  private:
    std::queue<T> m_queue;
    mutable std::mutex m_mutex;
    std::condition_variable m_cond;
    std::shared_ptr<std::condition_variable> shared_condition_;
    unsigned int max_size_;
  };

} // namespace dwe

#endif // DWE_CORE_CAMERA_THREAD_SAFE_QUEUE_H_
