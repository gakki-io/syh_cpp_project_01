#pragma once
#include "SyncQueue.hpp"
#include <thread>
#include <memory>
#include <vector>
#include <functional>

class FixedThreadPool {
public:
	using Task = std::function<void(void)>;
private:
	std::vector<std::unique_ptr<std::thread>> m_threadGroup;
	SyncQueue<Task> m_syncQueue;
	std::atomic<bool> m_is_running;

	void WorkerLoop()
	{
		Task task;
		while (m_syncQueue.Pop_task(task))
		{
			try {
				if (task) task();
			}
			catch (...) {
				// 忽略任务内部异常，保持线程存活
			}
		}
	}

public:
	FixedThreadPool(size_t queue_maxSize = 1024, size_t threadNum = std::thread::hardware_concurrency()) :
		m_syncQueue(queue_maxSize), m_is_running(true)
	{
		for (size_t i = 0; i < (threadNum == 0 ? 1u : threadNum); ++i)
		{
			m_threadGroup.emplace_back(std::make_unique<std::thread>(&FixedThreadPool::WorkerLoop, this));
		}
	}

	FixedThreadPool(const FixedThreadPool& Other) = delete;
	FixedThreadPool& operator=(const FixedThreadPool& Other) = delete;
	FixedThreadPool(FixedThreadPool&& Other) = delete;
	FixedThreadPool& operator=(FixedThreadPool&& Other) = delete;

	template<typename F>
	bool submit(F&& f)
	{
		return m_syncQueue.Push_task(std::forward<F>(f));
	}

	~FixedThreadPool()
	{
		m_syncQueue.Stop();
		m_is_running = false;
		for (auto& t : m_threadGroup)
		{
			if (t && t->joinable()) t->join();
		}
		m_threadGroup.clear();
	}
};