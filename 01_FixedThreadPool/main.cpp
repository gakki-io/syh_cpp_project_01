#include <iostream>
#include <atomic>
#include <thread>
#include <chrono>
#include <vector>
#include <stdexcept>
#include "FixedThreadPool.hpp" // 假设你的头文件名为这个

// ==========================================
// 辅助宏：用于打印测试结果
// ==========================================
#define TEST_PASS(msg) std::cout << "[通过] " << msg << std::endl
#define TEST_FAIL(msg) std::cerr << "[失败] " << msg << std::endl

// ==========================================
// 测试用例 1: 验证析构函数是否阻塞直到任务完成
// ==========================================
void TestDestructorMustWaitForAllTasks()
{
    std::cout << "\n[测试 1] 正在运行: 析构函数等待机制..." << std::endl;

    // 【关键修改】：使用 atomic 确保多线程安全
    // 且必须在任务内部进行累加，才能验证“执行”而非“提交”
    std::atomic<int> executed_count{ 0 };
    const int task_count = 50;

    {
        FixedThreadPool pool(100, 4);

        for (int i = 0; i < task_count; ++i) {
            pool.submit([&executed_count]() {
                // 模拟耗时操作，确保任务不会瞬间完成
                std::this_thread::sleep_for(std::chrono::milliseconds(10));

                // 【核心逻辑】：在任务内部执行 +1
                // 如果析构函数不等待，这里还没执行完主线程就继续了
                ++executed_count;
                });
        }

        // 注意：这里不要 sleep，直接让作用域结束触发析构
    }

    // 离开作用域后检查计数器
    if (executed_count.load() == task_count) {
        TEST_PASS("析构函数成功等待了所有任务完成 (Counter == 50)");
    }
    else {
        TEST_FAIL("析构函数未等待任务完成就退出了 (Counter != 50)");
    }
}

// ==========================================
// 测试用例 2: 验证异常处理机制
// ==========================================
void TestExceptionHandling()
{
    std::cout << "\n[测试 2] 正在运行: 异常处理机制..." << std::endl;

    try {
        FixedThreadPool pool(10, 2);

        // 提交一个必然抛出异常的任务
        pool.submit([]() {
            throw std::runtime_error("Test Exception");
            });

        // 提交一个正常任务，确保线程池没挂
        std::atomic<bool> normal_task_executed{ false };
        pool.submit([&normal_task_executed]() {
            normal_task_executed.store(true);
            });

        // 等待片刻让任务执行
        std::this_thread::sleep_for(std::chrono::milliseconds(100));

        if (normal_task_executed.load()) {
            TEST_PASS("线程池内的异常被成功捕获，程序未崩溃且后续任务正常执行");
        }
        else {
            TEST_FAIL("异常导致线程池停止工作");
        }

    }
    catch (...) {
        TEST_FAIL("异常泄漏到了主线程，线程池未正确捕获异常");
    }
}

// ==========================================
// 测试用例 3: 验证多线程数据安全 (修复之前的失败项)
// ==========================================
void TestConcurrentDataSafety()
{
    std::cout << "\n[测试 3] 正在运行: 多线程数据安全..." << std::endl;

    // 【关键修改】：必须使用 atomic，否则 4-8 个线程同时 ++ 必丢数据
    std::atomic<int> safe_counter{ 0 };
    const int task_count = 1000;

    {
        FixedThreadPool pool(task_count, 8); // 8个线程并发执行

        for (int i = 0; i < task_count; ++i) {
            pool.submit([&safe_counter]() {
                // 模拟极短的计算任务
                volatile int dummy = 0;
                for (int k = 0; k < 100; ++k) dummy += k;

                // 原子累加
                ++safe_counter;
                });
        }
    }

    if (safe_counter.load() == task_count) {
        TEST_PASS("并发累加结果正确，无数据竞争 (Counter == 1000)");
    }
    else {
        TEST_FAIL("并发累加结果错误，可能存在数据竞争 (Counter != 1000)");
    }
}

// ==========================================
// 测试用例 4: 验证多实例隔离性
// ==========================================
void TestMultipleInstances()
{
    std::cout << "\n[测试 4] 正在运行: 多实例隔离性..." << std::endl;

    std::atomic<int> counter_a{ 0 };
    std::atomic<int> counter_b{ 0 };

    {
        FixedThreadPool pool_a(10, 2);
        FixedThreadPool pool_b(10, 2);

        for (int i = 0; i < 20; ++i) {
            pool_a.submit([&counter_a]() {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
                ++counter_a;
                });
            pool_b.submit([&counter_b]() {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
                ++counter_b;
                });
        }
    }

    if (counter_a.load() == 20 && counter_b.load() == 20) {
        TEST_PASS("两个线程池独立运行且均完成任务");
    }
    else {
        TEST_FAIL("多实例运行时任务丢失或相互干扰");
    }
}

// ==========================================
// 主函数
// ==========================================
int main()
{
    std::cout << "==========================================" << std::endl;
    std::cout << "   FixedThreadPool 综合单元测试套件" << std::endl;
    std::cout << "==========================================" << std::endl;

    TestDestructorMustWaitForAllTasks();
    TestExceptionHandling();
    TestConcurrentDataSafety();
    TestMultipleInstances();

    std::cout << "\n==========================================" << std::endl;
    std::cout << "       所有测试执行完毕" << std::endl;
    std::cout << "==========================================" << std::endl;

    return 0;
}