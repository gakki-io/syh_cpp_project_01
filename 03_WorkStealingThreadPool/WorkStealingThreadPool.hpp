#pragma once
#include "SyncQueue.hpp"
#include <thread>
#include <memory>
#include <vector>
#include <functional>
#include <random>      
#include <atomic>      

class WorkStealingThreadPool {
public:
	using Task = std::function<void(void)>;
private:
	std::vector<SyncQueue<Task>> m_syncQueueGroup;
	std::vector<std::unique_ptr<std::thread>> m_threadGroup;
	std::atomic<bool> m_is_running;

	void WorkerLoop()
	{
		size_t myIndex = 0;
		for (size_t i = 0; i < m_threadGroup.size(); ++i) 
		{
			if (m_threadGroup[i]->get_id() == std::this_thread::get_id())
			{
				myIndex = i;
				break;
			}
		}

		Task task;
		while (m_is_running.load())
		{
			// 优先从本地队列获取任务（使用短超时，避免忙等待消耗过多CPU，同时能快速响应 shutdown）
			if (m_syncQueueGroup[myIndex].Pop_task(task, std::chrono::milliseconds(5)))
			{				
				try {
					task();
				}
				catch (...) {
					// 捕获任务内部可能抛出的任何异常，防止线程意外终止
					// 在实际生产环境中，这里可以加入日志记录
				}
				continue; 
			}

			if (TryStealOtherTask(myIndex, task))
			{
				try {
					task();
				}
				catch (...) {
					// 忽略异常，保持线程存活
				}
			}

			// 如果本地没任务且也没偷到任务，循环会自然继续，再次尝试获取本地任务
		}

		// 当 m_is_running 变为 false 后，清空本地队列中剩余的任务
		while (m_syncQueueGroup[myIndex].Pop_task(task, std::chrono::milliseconds(0)))
		{
			try {
				task();
			}
			catch (...) {
				
			}
		}
	}

public:
	WorkStealingThreadPool(size_t queue_maxSize = 1024, size_t threadNum = std::thread::hardware_concurrency())
		: m_is_running(true)
	{
		size_t actualThreadNum = (threadNum == 0 ? 1u : threadNum);
		m_syncQueueGroup.reserve(actualThreadNum);
		m_threadGroup.reserve(actualThreadNum);

		for (size_t i = 0; i < actualThreadNum; ++i)
		{
			m_syncQueueGroup.emplace_back(static_cast<size_t>(queue_maxSize));
		}

		for (size_t i = 0; i < actualThreadNum; ++i)
		{
			m_threadGroup.emplace_back(std::make_unique<std::thread>(&WorkStealingThreadPool::WorkerLoop, this));
		}
	}

	WorkStealingThreadPool(const WorkStealingThreadPool&) = delete;
	WorkStealingThreadPool& operator=(const WorkStealingThreadPool&) = delete;
	WorkStealingThreadPool(WorkStealingThreadPool&&) = delete;
	WorkStealingThreadPool& operator=(WorkStealingThreadPool&&) = delete;

	template<typename F>
	bool submit(F&& f)
	{
		if (!m_is_running.load()) return false;
		Task task(std::forward<F>(f));
		static thread_local std::mt19937 generator(std::hash<std::thread::id>{}(std::this_thread::get_id()));
		std::uniform_int_distribution<size_t> distribution(0, m_syncQueueGroup.size() - 1);
		size_t targetIndex = distribution(generator);
		return m_syncQueueGroup[targetIndex].Push_task(std::move(task));
	}

	bool TryStealOtherTask(size_t myIndex, Task& task)
	{
		size_t count = m_syncQueueGroup.size();
		
		// 简单的线性扫描窃取。
		// 在生产环境中，通常会随机选择起始点以避免热点，但这里为了保持逻辑简洁使用线性遍历。
		for (size_t i = 0; i < count; ++i)
		{
			if (i == myIndex) continue; // 跳过自己

			// 尝试非阻塞获取（利用超时为0的特性）如果队列有任务，立即拿走；如果没有，不阻塞，立刻看下一个
			if (m_syncQueueGroup[i].Pop_task(task, std::chrono::milliseconds(0))) 
			{
				return true;
			}
		}
		return false;
	}

	void shutdown()
	{
		m_is_running.store(false);

		for (auto& q : m_syncQueueGroup) 
		{
			q.Stop();
		}

		for (auto& t : m_threadGroup) 
		{
			if (t && t->joinable()) 
			{
				t->join();
			}
		}
	}

	~WorkStealingThreadPool()
	{
		shutdown();
	}
};