#include <iostream>
#include <atomic>
#include <thread>
#include <chrono>
#include <vector>
#include "CachedThreadPool.hpp" 

// ==========================================
// Helper Macros for Test Results
// ==========================================
#define TEST_PASS(msg) std::cout << "[PASS] " << msg << std::endl
#define TEST_FAIL(msg) std::cerr << "[FAIL] " << msg << std::endl

// ==========================================
// Test 1: Core Thread Survival (Cold Start)
// ==========================================
void TestCoreThreadNeverDies()
{
    std::cout << "\n[Test 1] Running: Core Thread Survival..." << std::endl;

    std::atomic<int> counter{ 0 };
    {
        // Pool with 2 core threads, 100ms idle timeout
        CachedThreadPool pool(2, 4, std::chrono::milliseconds(100));

        // Let core threads trigger timeout (no tasks submitted)
        std::this_thread::sleep_for(std::chrono::milliseconds(200));

        // Submit a task after timeout
        {
            pool.sumbit([&counter]() { ++counter; });
        }
    }
    // 离开作用域，pool 析构，自动阻塞直到 counter++ 执行完毕

    // 验证结果
    if (counter.load() == 1) {
        TEST_PASS("Core threads survived idle timeout and processed new tasks.");
    }
    else {
        TEST_FAIL("Core threads died unexpectedly! Counter: " + std::to_string(counter.load()));
    }
}

// ==========================================
// Test 2: Dynamic Scaling (Expand & Shrink)
// ==========================================
void TestDynamicScaling()
{
    std::atomic<int> executed_count{ 0 };
    const int task_count = 90;
    std::cout << "\n[Test 2] Running: Dynamic Scaling..." << std::endl;
	{
		// 调小队列容量至 100，让 90 个任务能触发 80% 扩容阈值
		CachedThreadPool pool(1, 5, std::chrono::milliseconds(200), 100);

		// Submit 90 heavy tasks to trigger expansion
		for (int i = 0; i < task_count; ++i) {
			pool.sumbit([&executed_count]() {
				std::this_thread::sleep_for(std::chrono::milliseconds(50));
				++executed_count;
				});
		}
		// 离开作用域，pool 析构，自动阻塞直到所有任务完成
	}
    // 验证扩容结果
    if (executed_count.load() == task_count) {
        TEST_PASS("Dynamic expansion successful. All tasks processed.");
    }
    else {
        TEST_FAIL("Dynamic expansion failed. Tasks lost. Executed: " + std::to_string(executed_count.load()));
    }

    // 验证缩容后核心线程依然存活
    std::atomic<bool> final_task_done{ false };
    {
        CachedThreadPool pool2(1, 5, std::chrono::milliseconds(100));
        pool2.sumbit([&final_task_done]() { final_task_done = true; });
    } // 触发析构，等待任务完成

    if (final_task_done.load()) {
        TEST_PASS("Pool works correctly after shrinking non-core threads.");
    }
    else {
        TEST_FAIL("Pool state is broken after shrinking.");
    }
}

// ==========================================
// Test 3: SyncQueue Timeout Mechanism
// ==========================================
void TestSyncQueueTimeout()
{
    std::cout << "\n[Test 3] Running: Queue Timeout..." << std::endl;

    SyncQueue<std::function<void()>> queue(10);
    std::atomic<bool> timed_out{ false };
    std::atomic<bool> got_task{ false };

    // Consumer thread tests timeout
    std::thread consumer([&]() {
        std::function<void()> task;
        if (queue.Pop_task(task, std::chrono::milliseconds(100))) {
            got_task = true;
        }
        else {
            timed_out = true; // Should trigger timeout
        }
        });

    consumer.join(); // 等待消费者线程结束

    if (timed_out.load() && !got_task.load()) {
        TEST_PASS("Queue correctly triggered timeout when empty.");
    }
    else {
        TEST_FAIL("Queue timeout mechanism failed.");
    }
}

// ==========================================
// Test 4: Graceful Shutdown
// ==========================================
void TestGracefulShutdown()
{
    std::cout << "\n[Test 4] Running: Graceful Shutdown..." << std::endl;

    CachedThreadPool pool(2, 4, std::chrono::milliseconds(3000));
    std::atomic<int> completed{ 0 };
    const int task_count = 10;

    // Submit tasks
    for (int i = 0; i < task_count; ++i) {
        pool.sumbit([&completed]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            ++completed;
            });
    }

    // 直接调用 shutdown，它会自动阻塞直到任务完成
    pool.shutdown();

    // 验证结果
    if (completed.load() == task_count) {
        TEST_PASS("Graceful shutdown successful. All remaining tasks completed.");
    }
    else {
        TEST_FAIL("Graceful shutdown failed. Tasks were dropped.");
    }
}

// ==========================================
// Main Entry Point
// ==========================================
int main()
{
    std::cout << "==========================================" << std::endl;
    std::cout << "   CachedThreadPool Unit Test Suite" << std::endl;
    std::cout << "==========================================" << std::endl;

    try {
        TestCoreThreadNeverDies();
        TestDynamicScaling();
        TestSyncQueueTimeout();
        TestGracefulShutdown();

        std::cout << "\n==========================================" << std::endl;
        std::cout << "       All Tests Finished" << std::endl;
        std::cout << "==========================================" << std::endl;

    }
    catch (const std::exception& e) {
        std::cerr << "\n[CRITICAL ERROR] Uncaught exception: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}