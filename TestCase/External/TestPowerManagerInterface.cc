/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2026  <dx_65535@163.com>.
 *
 *  @file       : TestPowerManagerInterface.cc
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : External tests for PowerManagerInterface.
 *  @date       : 2026/12/07
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <array>
#include <atomic>
#include <cstdint>
#include <ctime>
#include <mutex>
#include <thread>
#include <vector>
#include <sys/wait.h>
#include <unistd.h>
#include "CommonTypeDefs.h"
#include "PowerManagerInterface.h"
#include "gtest/gtest.h"

namespace {

const size_t kCallbackCount = 4;
const uint32_t kCallbackEventTimeoutMs = 5000;
const uint32_t kStandbyCallbackTimeoutMs = 15000;
const uint32_t kSleepCallbackTimeoutMs = 6000;
std::mutex gCallbackEventMutex;
std::array<std::vector<int32_t>, kCallbackCount> gCallbackEvents;
std::atomic<int32_t> gCallbackCount(0);
std::atomic<int32_t> gCallbackPayloadErrors(0);

int64_t GetMonotonicMs() {
    struct timespec ts = {};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<int64_t>(ts.tv_sec) * 1000 + static_cast<int64_t>(ts.tv_nsec) / 1000000;
}

void RecordCallbackEvent(size_t callbackIndex, int32_t eventID) {
    std::lock_guard<std::mutex> lock(gCallbackEventMutex);
    gCallbackEvents[callbackIndex].push_back(eventID);
}

bool WaitForAllCallbacksEvent(int32_t eventID, std::array<size_t, kCallbackCount>& nextEventIndices,
                              uint32_t timeoutMs) {
    std::array<bool, kCallbackCount> received = {};
    const int64_t deadlineMs = GetMonotonicMs() + timeoutMs;

    while (GetMonotonicMs() < deadlineMs) {
        bool allReceived = true;
        {
            std::lock_guard<std::mutex> lock(gCallbackEventMutex);
            for (size_t callbackIndex = 0; callbackIndex < kCallbackCount; ++callbackIndex) {
                if (received[callbackIndex]) {
                    continue;
                }

                const std::vector<int32_t>& events = gCallbackEvents[callbackIndex];
                for (size_t eventIndex = nextEventIndices[callbackIndex]; eventIndex < events.size(); ++eventIndex) {
                    if (events[eventIndex] == eventID) {
                        nextEventIndices[callbackIndex] = eventIndex + 1;
                        received[callbackIndex] = true;
                        break;
                    }
                }

                allReceived = allReceived && received[callbackIndex];
            }
        }

        if (allReceived) {
            return true;
        }
        usleep(1000);
    }

    return false;
}

void TestPowerCallbackA(int32_t eventID, void* data, int32_t size) {
    if (data != nullptr || size != 0) {
        ++gCallbackPayloadErrors;
    }
    ++gCallbackCount;
    RecordCallbackEvent(0, eventID);
}

void TestPowerCallbackB(int32_t eventID, void*, int32_t) {
    RecordCallbackEvent(1, eventID);
}

void TestPowerCallbackC(int32_t eventID, void*, int32_t) {
    RecordCallbackEvent(2, eventID);
}

void TestPowerCallbackD(int32_t eventID, void*, int32_t) {
    RecordCallbackEvent(3, eventID);
}
} // namespace

class External_PowerManagerInterface : public ::testing::Test {
protected:
    void SetUp() override {
        mApi = PowerManagerInterface::GetInstance();
        ASSERT_NE(mApi, nullptr);
        mApi->Deinit();
        std::lock_guard<std::mutex> lock(gCallbackEventMutex);
        for (size_t callbackIndex = 0; callbackIndex < kCallbackCount; ++callbackIndex) {
            gCallbackEvents[callbackIndex].clear();
        }
        gCallbackCount = 0;
        gCallbackPayloadErrors = 0;
    }

    void TearDown() override {
        if (mApi != nullptr) {
            mApi->Deinit();
        }
    }

    PowerManagerInterface* mApi = nullptr;
};

// 用例说明：单例与生命周期操作可重复执行，确保用户多次初始化/反初始化场景稳定。
TEST_F(External_PowerManagerInterface, SingletonAndLifecycleStability) {
    PowerManagerInterface* instance1 = PowerManagerInterface::GetInstance();
    PowerManagerInterface* instance2 = PowerManagerInterface::GetInstance();
    ASSERT_NE(instance1, nullptr);
    ASSERT_NE(instance2, nullptr);
    EXPECT_EQ(instance1, instance2);

    EXPECT_EQ(mApi->Deinit(), 0);

    int initRet = mApi->Init();
    ASSERT_TRUE(initRet == 0 || initRet == -1);
    if (initRet == 0) {
        EXPECT_EQ(mApi->Init(), 0);
    }

    EXPECT_EQ(mApi->Deinit(), 0);
    EXPECT_EQ(mApi->Deinit(), 0);
}

// 用例说明：服务不可用时，电源操作与回调注册都应返回失败，避免误触发。
TEST_F(External_PowerManagerInterface, ReturnsErrorWhenServiceUnavailable) {
    mApi->Deinit();

    EXPECT_EQ(mApi->PowerOn(), -1);
    EXPECT_EQ(mApi->PowerOff(), -1);
    EXPECT_EQ(mApi->RegisterCallback(TestPowerCallbackA), -1);
    EXPECT_EQ(mApi->UnRegisterCallback(TestPowerCallbackA), -1);
}

// 用例说明：回调注册/去重/注销在用户常见使用顺序下行为一致且稳定。
TEST_F(External_PowerManagerInterface, CallbackRegisterAndUnregisterScenarios) {
    if (mApi->Init() != 0) {
        GTEST_SKIP() << "PowerManager service unavailable in current environment.";
    }

    EXPECT_EQ(mApi->RegisterCallback(nullptr), -1);

    ASSERT_EQ(mApi->RegisterCallback(TestPowerCallbackA), 0);
    EXPECT_EQ(mApi->RegisterCallback(TestPowerCallbackA), 0);
    ASSERT_EQ(mApi->RegisterCallback(TestPowerCallbackB), 0);

    EXPECT_EQ(mApi->UnRegisterCallback(TestPowerCallbackA), 0);
    EXPECT_EQ(mApi->UnRegisterCallback(TestPowerCallbackA), 0);
    EXPECT_EQ(mApi->UnRegisterCallback(TestPowerCallbackB), 0);
    EXPECT_EQ(mApi->UnRegisterCallback(TestPowerCallbackB), 0);
}

// 用例说明：多个回调均按顺序收到待机、休眠和重新上电事件。
TEST_F(External_PowerManagerInterface, MultipleCallbacksReceiveOrderedPowerEvents) {
    if (mApi->Init() != 0) {
        GTEST_SKIP() << "PowerManager service unavailable in current environment.";
    }

    const CallbackType callbacks[] = {
        TestPowerCallbackA,
        TestPowerCallbackB,
        TestPowerCallbackC,
        TestPowerCallbackD
    };

    for (size_t i = 0; i < sizeof(callbacks) / sizeof(callbacks[0]); ++i) {
        ASSERT_EQ(mApi->RegisterCallback(callbacks[i]), 0);
    }

    std::array<size_t, kCallbackCount> nextEventIndices = {};
    ASSERT_EQ(mApi->PowerOn(), 0);
    ASSERT_EQ(mApi->PowerOff(), 0);
    ASSERT_TRUE(WaitForAllCallbacksEvent(POWER_MGR_STANDBY, nextEventIndices, kStandbyCallbackTimeoutMs))
        << "Timeout waiting for all callbacks: POWER_MGR_STANDBY";
    ASSERT_TRUE(WaitForAllCallbacksEvent(POWER_MGR_SLEEP, nextEventIndices, kSleepCallbackTimeoutMs))
        << "Timeout waiting for all callbacks: POWER_MGR_SLEEP";

    ASSERT_EQ(mApi->PowerOn(), 0);
    ASSERT_TRUE(WaitForAllCallbacksEvent(POWER_MGR_ACTIVE, nextEventIndices, kCallbackEventTimeoutMs))
        << "Timeout waiting for all callbacks after power-on: POWER_MGR_ACTIVE";

    for (size_t i = 0; i < sizeof(callbacks) / sizeof(callbacks[0]); ++i) {
        EXPECT_EQ(mApi->UnRegisterCallback(callbacks[i]), 0);
    }
}

// 用例说明：事件回调收到有效事件时，当前接口事件不携带 payload，参数应为空且长度为零。
TEST_F(External_PowerManagerInterface, EventCallbackPayloadContract) {
    if (mApi->Init() != 0) {
        GTEST_SKIP() << "PowerManager service unavailable in current environment.";
    }

    ASSERT_EQ(mApi->RegisterCallback(TestPowerCallbackA), 0);
    ASSERT_EQ(mApi->PowerOn(), 0);
    ASSERT_EQ(mApi->PowerOff(), 0);

    const int64_t deadlineMs = GetMonotonicMs() + kCallbackEventTimeoutMs;
    while (gCallbackCount.load() == 0 && GetMonotonicMs() < deadlineMs) {
        usleep(1000);
    }

    EXPECT_GT(gCallbackCount.load(), 0);
    EXPECT_EQ(gCallbackPayloadErrors.load(), 0);
    EXPECT_EQ(mApi->UnRegisterCallback(TestPowerCallbackA), 0);
}

// 用例说明：电源开关在多轮调用中保持稳定返回，不因重复调用崩溃或异常退出。
TEST_F(External_PowerManagerInterface, RepeatedPowerOperationsStability) {
    if (mApi->Init() != 0) {
        GTEST_SKIP() << "PowerManager service unavailable in current environment.";
    }

    for (int32_t i = 0; i < 10; ++i) {
        int32_t onRet = mApi->PowerOn();
        int32_t offRet = mApi->PowerOff();
        EXPECT_EQ(onRet, 0);
        EXPECT_EQ(offRet, 0);
    }
}

// 用例说明：服务不可用时所有对外能力应快速失败，避免调用线程被长时间卡住。
TEST_F(External_PowerManagerInterface, NoServiceCallsReturnQuickly) {
    mApi->Deinit();
    const int64_t maxSingleCallMs = 200;

    for (int32_t i = 0; i < 20; ++i) {
        int64_t startMs = GetMonotonicMs();
        EXPECT_EQ(mApi->PowerOn(), -1);
        EXPECT_LT(GetMonotonicMs() - startMs, maxSingleCallMs);

        startMs = GetMonotonicMs();
        EXPECT_EQ(mApi->PowerOff(), -1);
        EXPECT_LT(GetMonotonicMs() - startMs, maxSingleCallMs);

        startMs = GetMonotonicMs();
        EXPECT_EQ(mApi->RegisterCallback(TestPowerCallbackA), -1);
        EXPECT_LT(GetMonotonicMs() - startMs, maxSingleCallMs);
    }
}

// 用例说明：复杂使用场景下反复注册/注销回调并交织电源操作，长期运行不崩溃。
TEST_F(External_PowerManagerInterface, LongRunCallbackChurnAndPowerOperations) {
    if (mApi->Init() != 0) {
        GTEST_SKIP() << "PowerManager service unavailable in current environment.";
    }

    const int64_t maxRoundMs = 3000;
    for (int32_t i = 0; i < 60; ++i) {
        int64_t startMs = GetMonotonicMs();
        ASSERT_EQ(mApi->RegisterCallback(TestPowerCallbackA), 0);
        ASSERT_EQ(mApi->RegisterCallback(TestPowerCallbackB), 0);
        ASSERT_EQ(mApi->RegisterCallback(TestPowerCallbackC), 0);
        ASSERT_EQ(mApi->RegisterCallback(TestPowerCallbackD), 0);

        int32_t onRet = mApi->PowerOn();
        int32_t offRet = mApi->PowerOff();
        EXPECT_EQ(onRet, 0);
        EXPECT_EQ(offRet, 0);

        EXPECT_EQ(mApi->UnRegisterCallback(TestPowerCallbackA), 0);
        EXPECT_EQ(mApi->UnRegisterCallback(TestPowerCallbackB), 0);
        EXPECT_EQ(mApi->UnRegisterCallback(TestPowerCallbackC), 0);
        EXPECT_EQ(mApi->UnRegisterCallback(TestPowerCallbackD), 0);
        EXPECT_LT(GetMonotonicMs() - startMs, maxRoundMs);
    }
}

// 用例说明：同一进程多线程并发调用（回调注册/注销 + 电源开关）应保持稳定且不死锁。
TEST_F(External_PowerManagerInterface, MultiThreadedMixedOperationsStability) {
    if (mApi->Init() != 0) {
        GTEST_SKIP() << "PowerManager service unavailable in current environment.";
    }

    const int32_t threadCount = 6;
    const int32_t roundsPerThread = 30;
    std::atomic<int32_t> failures(0);
    std::vector<std::thread> threads;
    const CallbackType callbacks[] = {
        TestPowerCallbackA,
        TestPowerCallbackB,
        TestPowerCallbackC,
        TestPowerCallbackD
    };

    // 每个线程注册一个不同回调，覆盖并发注册与一对多分发。
    for (size_t i = 0; i < sizeof(callbacks) / sizeof(callbacks[0]); ++i) {
        CallbackType callback = callbacks[i];
        threads.emplace_back([this, &failures, callback]() {
            if (mApi->RegisterCallback(callback) != 0) {
                ++failures;
            }
        });
    }

    for (size_t i = 0; i < threads.size(); ++i) {
        threads[i].join();
    }
    threads.clear();
    ASSERT_EQ(failures.load(), 0);

    // 回调保持注册期间，多线程并发触发电源请求，验证分发与事务并发不互相阻塞。
    for (int32_t t = 0; t < threadCount; ++t) {
        threads.emplace_back([this, &failures, roundsPerThread]() {
            for (int32_t i = 0; i < roundsPerThread; ++i) {
                int64_t startMs = GetMonotonicMs();
                int32_t onRet = mApi->PowerOn();
                int32_t offRet = mApi->PowerOff();
                if (onRet != 0 || offRet != 0) {
                    ++failures;
                }

                if (GetMonotonicMs() - startMs >= 3000) {
                    ++failures;
                }
            }
        });
    }

    for (size_t i = 0; i < threads.size(); ++i) {
        threads[i].join();
    }

    EXPECT_EQ(failures.load(), 0);

    for (size_t i = 0; i < sizeof(callbacks) / sizeof(callbacks[0]); ++i) {
        EXPECT_EQ(mApi->UnRegisterCallback(callbacks[i]), 0);
    }
}

// 用例说明：多进程并发使用（每进程一对多回调注册）应保持稳定，内部实现变化不影响调用方式。
TEST_F(External_PowerManagerInterface, MultiProcessOneToManyCallbacksStability) {
    if (mApi->Init() != 0) {
        GTEST_SKIP() << "PowerManager service unavailable in current environment.";
    }
    ASSERT_EQ(mApi->Deinit(), 0);

    const int32_t childCount = 3;
    std::vector<pid_t> children;
    children.reserve(childCount);

    for (int32_t i = 0; i < childCount; ++i) {
        pid_t pid = fork();
        if (pid == 0) {
            PowerManagerInterface* api = PowerManagerInterface::GetInstance();
            if (api == nullptr) {
                _exit(11);
            }
            if (api->Init() != 0) {
                _exit(12);
            }

            for (int32_t r = 0; r < 20; ++r) {
                if (api->RegisterCallback(TestPowerCallbackA) != 0) {
                    _exit(13);
                }
                if (api->RegisterCallback(TestPowerCallbackB) != 0) {
                    _exit(14);
                }
                if (api->RegisterCallback(TestPowerCallbackC) != 0) {
                    _exit(15);
                }

                int32_t onRet = api->PowerOn();
                int32_t offRet = api->PowerOff();
                if (onRet != 0 || offRet != 0) {
                    _exit(16);
                }

                if (api->UnRegisterCallback(TestPowerCallbackA) != 0) {
                    _exit(17);
                }
                if (api->UnRegisterCallback(TestPowerCallbackB) != 0) {
                    _exit(18);
                }
                if (api->UnRegisterCallback(TestPowerCallbackC) != 0) {
                    _exit(19);
                }
            }

            if (api->Deinit() != 0) {
                _exit(20);
            }
            _exit(0);
        }

        ASSERT_GT(pid, 0);
        children.push_back(pid);
    }

    for (size_t i = 0; i < children.size(); ++i) {
        int status = 0;
        ASSERT_EQ(waitpid(children[i], &status, 0), children[i]);
        ASSERT_TRUE(WIFEXITED(status));
        EXPECT_EQ(WEXITSTATUS(status), 0);
    }

    EXPECT_EQ(mApi->Init(), 0);
}
