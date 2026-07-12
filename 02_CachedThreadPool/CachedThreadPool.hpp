#pragma once
#include "SyncQueue.hpp"
#include <thread>
#include <memory>
#include <vector>
#include <functional>
using namespace std::chrono_literals;

class CachedThreadPool {
public:
	using Task = std::function<void(void)>;
private:
	std::vector<std::unique_ptr<std::thread>> m_threadGroup;
	std::mutex m_threadGroup_mutex;
	size_t m_min_threadNum;
	size_t m_max_threadNum;
	size_t m_cur_active_threadNum;
	std::chrono::milliseconds m_idleTimeout;
	SyncQueue<Task> m_syncQueue;
	std::atomic<bool> m_is_running;

	void WorkerLoop()
	{
		Task task;
		while (true)
		{
			if (m_syncQueue.Pop_task(task, m_idleTimeout))
			{
				try {
					if (task) task();
				}
				catch (...) {
					// 忽略任务内部异常，保持线程存活
				}
			}
			else
			{
				// 如果队列已经停止，直接退出线程 / 否则说明是超时了，尝试清理或退出当前线程
				if (!m_is_running.load())
				{
					break;
				}
				
				if (CleanTimeOutThread()) 
				{
					break; // 返回 true：说明是非核心线程，已被踢出，安全退出循环
				}
			}
		}
	}

public:
	CachedThreadPool(size_t minThreadNum = 1, size_t maxThreadNum = std::thread::hardware_concurrency(),
		std::chrono::milliseconds idleTimeOut = 3s, size_t queueMaxSize = 1024) :
		m_min_threadNum(minThreadNum), m_max_threadNum(maxThreadNum), 
		m_idleTimeout(idleTimeOut), m_syncQueue(queueMaxSize), m_is_running(true)
	{
		for (int i = 0; i < m_min_threadNum; ++i)
		{
			m_threadGroup.emplace_back(std::make_unique<std::thread>(&CachedThreadPool::WorkerLoop, this));
		}
		m_cur_active_threadNum = m_min_threadNum;
	}

	CachedThreadPool(const CachedThreadPool&) = delete;
	CachedThreadPool& operator=(const CachedThreadPool&) = delete;
	CachedThreadPool(CachedThreadPool&&) = delete;
	CachedThreadPool& operator=(CachedThreadPool&&) = delete;

	bool CleanTimeOutThread()
	{
		std::lock_guard<std::mutex> locker(m_threadGroup_mutex);

		if (m_cur_active_threadNum > m_min_threadNum)
		{
			--m_cur_active_threadNum;
			std::thread::id current_id = std::this_thread::get_id();
			for (auto it = m_threadGroup.begin(); it != m_threadGroup.end(); ++it)
			{
				if (*it && (*it)->get_id() == current_id)
				{
					(*it)->detach();
					m_threadGroup.erase(it);

					return true;
				}
			}
		}

		return false;
	}

	void TryAddThread()
	{
		std::lock_guard<std::mutex> locker(m_threadGroup_mutex);

		// 如果已经达到最大线程数，直接返回
		if (m_cur_active_threadNum >= m_max_threadNum) return;

		if (m_syncQueue.GetSize() >= m_syncQueue.GetCapacity() * 0.8)
		{
			m_threadGroup.emplace_back(std::make_unique<std::thread>(&CachedThreadPool::WorkerLoop, this));
			++m_cur_active_threadNum;
		}
	}

	template<typename F>
	bool sumbit(F&& f)
	{
		bool res = m_syncQueue.Push_task(std::forward<F>(f));
		TryAddThread();
		return res;
	}

	void shutdown()
	{
		m_is_running = false;
		m_syncQueue.Stop();
		std::lock_guard<std::mutex> locker(m_threadGroup_mutex);
		for (auto& t : m_threadGroup)
		{
			if (t && t->joinable())
			{
				t->join();
			}
		}
		m_threadGroup.clear();
		m_cur_active_threadNum = 0;
	}

	~CachedThreadPool()
	{
		shutdown();
	}
};