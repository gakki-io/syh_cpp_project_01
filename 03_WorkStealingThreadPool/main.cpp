#include <iostream>
#include <atomic>
#include <thread>
#include <chrono>
#include <vector>
#include <functional>
#include "WorkStealingThreadPool.hpp" 

// ==========================================
// Helper Macros for Test Results
// ==========================================
#define TEST_PASS(msg) std::cout << "[PASS] " << msg << std::endl
#define TEST_FAIL(msg) std::cerr << "[FAIL] " << msg << std::endl

// ==========================================
// Test 1: Basic Task Execution & Random Distribution
// ==========================================
void TestBasicExecution()
{
    std::cout << "\n[Test 1] Running: Basic Execution & Random Distribution..." << std::endl;

    const size_t THREAD_NUM = 4;
    std::atomic<int> task_counter{ 0 };
    const int total_tasks = 100;

    {
        WorkStealingThreadPool pool(1024, THREAD_NUM);

        // Submit 100 tasks. Random distribution should spread them across 4 queues.
        for (int i = 0; i < total_tasks; ++i) {
            pool.submit([&task_counter]() {
                ++task_counter;
                });
        }
    }
    // Destructor triggers shutdown(), blocking until all 100 tasks are finished.

    // Verify results
    if (task_counter.load() == total_tasks) {
        TEST_PASS("All tasks executed successfully via random distribution.");
    }
    else {
        TEST_FAIL("Task execution failed. Expected: " + std::to_string(total_tasks) +
            ", Actual: " + std::to_string(task_counter.load()));
    }
}

// ==========================================
// Test 2: Work Stealing Mechanism (Imbalanced Load)
// ==========================================
void TestWorkStealing()
{
    std::cout << "\n[Test 2] Running: Work Stealing Mechanism..." << std::endl;

    // Use only 2 threads to make stealing easier to observe.
    // Thread 0 has its own queue, Thread 1 has its own queue.
    std::atomic<int> executed_count{ 0 };
    const int heavy_tasks = 20;

    {
        WorkStealingThreadPool pool(1024, 2);

        // Submit tasks. Due to random distribution, some threads might get more tasks.
        // If one thread finishes early, it MUST steal from the other to finish all tasks.
        for (int i = 0; i < heavy_tasks; ++i) {
            pool.submit([&executed_count]() {
                // Simulate some workload
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
                ++executed_count;
                });
        }
    }
    // Destructor waits for all tasks (including stolen ones) to complete.

    if (executed_count.load() == heavy_tasks) {
        TEST_PASS("Work stealing mechanism functioned correctly.");
    }
    else {
        TEST_FAIL("Work stealing failed. Tasks were lost or not executed.");
    }
}

// ==========================================
// Test 3: Exception Safety (Task Throwing Exception)
// ==========================================
void TestExceptionSafety()
{
    std::cout << "\n[Test 3] Running: Exception Safety..." << std::endl;

    std::atomic<int> normal_task_count{ 0 };
    const int total_normal_tasks = 50;

    {
        WorkStealingThreadPool pool(1024, 4);

        // Submit a task that throws an exception
        pool.submit([]() {
            throw std::runtime_error("Intentional test exception");
            });

        // Submit normal tasks to ensure the thread pool is still alive
        for (int i = 0; i < total_normal_tasks; ++i) {
            pool.submit([&normal_task_count]() {
                ++normal_task_count;
                });
        }
    }
    // Destructor waits. The throwing task should be caught by try-catch in WorkerLoop.

    if (normal_task_count.load() == total_normal_tasks) {
        TEST_PASS("Thread pool survived a task exception and processed remaining tasks.");
    }
    else {
        TEST_FAIL("Thread pool crashed or stopped after a task threw an exception.");
    }
}

// ==========================================
// Test 4: Graceful Shutdown & Destructor
// ==========================================
void TestGracefulShutdown()
{
    std::cout << "\n[Test 4] Running: Graceful Shutdown & Destructor..." << std::endl;

    std::atomic<int> completed{ 0 };
    const int task_count = 30;

    {
        WorkStealingThreadPool pool(1024, 4);

        for (int i = 0; i < task_count; ++i) {
            pool.submit([&completed]() {
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
                ++completed;
                });
        }

        // No manual sleep here! We rely entirely on the destructor.
    }
    // When pool goes out of scope, shutdown() is called.
    // It sets m_is_running = false, stops all queues, and joins all threads.

    if (completed.load() == task_count) {
        TEST_PASS("Graceful shutdown successful. All tasks completed before destruction.");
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
    std::cout << "   WorkStealingThreadPool Unit Test Suite" << std::endl;
    std::cout << "==========================================" << std::endl;

    try {
        TestBasicExecution();
        TestWorkStealing();
        TestExceptionSafety();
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