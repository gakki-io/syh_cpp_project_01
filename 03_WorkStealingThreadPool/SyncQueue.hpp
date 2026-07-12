#pragma once
#include <deque>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <chrono>

template <typename Task>
class SyncQueue {
private:
	std::deque<Task> m_queue;
	size_t m_queue_capacity;
	std::mutex m_mutex;
	std::condition_variable m_cv_not_empty;
	std::condition_variable m_cv_not_full;
	std::atomic<bool> m_is_stop;
public:
	SyncQueue(size_t maxSize) :m_queue_capacity(maxSize), m_is_stop(false) {}

	SyncQueue(SyncQueue&& other) noexcept
		: m_queue(std::move(other.m_queue)),
		m_queue_capacity(other.m_queue_capacity),
		m_is_stop(other.m_is_stop.load()){}

	// 生产者
	bool Push_task(const Task& task)
	{
		std::unique_lock<std::mutex> locker(m_mutex);
		while (!m_is_stop && IsFull())
		{
			m_cv_not_full.wait(locker);
		}
		if (m_is_stop) return false;
		m_queue.push_back(task);
		m_cv_not_empty.notify_one();
		return true;
	}

	bool Push_task(Task&& task)
	{
		std::unique_lock<std::mutex> locker(m_mutex);
		while (!m_is_stop && IsFull())
		{
			m_cv_not_full.wait(locker);
		}
		if (m_is_stop) return false;
		m_queue.push_back(std::move(task));
		m_cv_not_empty.notify_one();
		return true;
	}

	// 消费者：取出任务，返回是否成功（false 表示已停止且无任务）
	bool Pop_task(Task& task)
	{
		std::unique_lock<std::mutex> locker(m_mutex);
		while (!m_is_stop && IsEmpty())
		{
			m_cv_not_empty.wait(locker);
		}
		if (m_is_stop && IsEmpty()) return false;
		task = std::move(m_queue.front());
		m_queue.pop_front();
		m_cv_not_full.notify_one();
		return true;
	}

	// 带超时的获取任务
	bool Pop_task(Task& task, std::chrono::milliseconds timeout)
	{
		std::unique_lock<std::mutex> locker(m_mutex);

		bool result = m_cv_not_empty.wait_for(locker, timeout, [this]() { return m_is_stop || !IsEmpty(); });

		if (m_is_stop && IsEmpty()) return false;

		if (!result && IsEmpty()) return false;

		task = std::move(m_queue.front());
		m_queue.pop_front();
		m_cv_not_full.notify_one();
		return true;
	}

	// 非线程安全判空
	bool IsEmpty()
	{
		return m_queue.empty();
	}

	// 非线程安全判满
	bool IsFull()
	{
		return m_queue.size() >= m_queue_capacity;
	}

	// 非线程安全获取元素个数
	size_t GetSize()
	{
		return m_queue.size();
	}

	// 非线程安全获取元素容量
	size_t GetCapacity()
	{
		return m_queue_capacity;
	}

	void Stop()
	{
		std::lock_guard<std::mutex> locker(m_mutex);
		m_is_stop = true;
		m_cv_not_empty.notify_all();
		m_cv_not_full.notify_all();
	}

	~SyncQueue() {}
};