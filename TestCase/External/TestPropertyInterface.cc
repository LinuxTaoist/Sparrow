/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2026  <dx_65535@163.com>.
 *
 *  @file       : TestPropertyInterface.cc
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : External tests for PropertyInterface.
 *  @date       : 2026/12/07
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <ctime>
#include <cstdio>
#include <unistd.h>
#include <string>
#include <map>
#include <vector>
#include <thread>
#include <atomic>
#include <sys/wait.h>
#include "PropertyInterface.h"
#include "gtest/gtest.h"

namespace {
int64_t GetMonotonicMs() {
    struct timespec ts = {};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<int64_t>(ts.tv_sec) * 1000 + static_cast<int64_t>(ts.tv_nsec) / 1000000;
}

std::string MakeUniquePropertyKey() {
    struct timespec ts = {};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    char buffer[128] = {};
    std::snprintf(buffer, sizeof(buffer), "ext_prop_key_%d_%ld", static_cast<int>(getpid()), ts.tv_nsec);
    return std::string(buffer);
}
}

class External_PropertyInterface : public ::testing::Test {
protected:
    void SetUp() override {
        mApi = PropertyInterface::GetInstance();
        ASSERT_NE(mApi, nullptr);
        mApi->Deinit();
    }

    void TearDown() override {
        if (mApi != nullptr) {
            mApi->Deinit();
        }
    }

    PropertyInterface* mApi = nullptr;
};

// 用例说明：单例与生命周期接口可重复调用，避免用户重复初始化/反初始化导致异常。
TEST_F(External_PropertyInterface, SingletonAndLifecycleStability) {
    PropertyInterface* instance1 = PropertyInterface::GetInstance();
    PropertyInterface* instance2 = PropertyInterface::GetInstance();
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

// 用例说明：服务未连接时，接口应返回失败，避免误报成功。
TEST_F(External_PropertyInterface, ReturnsErrorWhenServiceUnavailable) {
    mApi->Deinit();

    std::string value = "origin";
    std::map<std::string, std::string> properties;
    EXPECT_EQ(mApi->SetProperty("k", "v"), -1);
    EXPECT_EQ(mApi->GetProperty("k", value, "default_value"), -1);
    EXPECT_EQ(mApi->GetProperties(properties), -1);
    EXPECT_EQ(mApi->DumpProperties(), -1);
}

// 用例说明：用户典型场景下可设置、读取、遍历属性，并支持默认值策略。
TEST_F(External_PropertyInterface, SetGetAndListProperties) {
    if (mApi->Init() != 0) {
        GTEST_SKIP() << "Property service unavailable in current environment.";
    }

    const std::string key = MakeUniquePropertyKey();
    const std::string value = "value_for_external_test";
    ASSERT_EQ(mApi->SetProperty(key, value), 0);

    std::string out;
    ASSERT_EQ(mApi->GetProperty(key, out, "default_value"), 0);
    EXPECT_EQ(out, value);

    std::string missingValue;
    int missingRet = mApi->GetProperty(MakeUniquePropertyKey(), missingValue, "fallback");
    ASSERT_TRUE(missingRet == 0 || missingRet == -1);
    if (missingRet == 0) {
        EXPECT_EQ(missingValue, "fallback");
    }

    std::map<std::string, std::string> properties;
    ASSERT_EQ(mApi->GetProperties(properties), 0);
    ASSERT_TRUE(properties.find(key) != properties.end());
    EXPECT_EQ(properties[key], value);

    EXPECT_EQ(mApi->DumpProperties(), 0);
}

// 用例说明：多轮读写下接口保持稳定，不出现随机失败。
TEST_F(External_PropertyInterface, RepeatedReadWriteStability) {
    if (mApi->Init() != 0) {
        GTEST_SKIP() << "Property service unavailable in current environment.";
    }

    for (int32_t i = 0; i < 30; ++i) {
        const std::string key = MakeUniquePropertyKey();
        const std::string value = std::string("v_") + std::to_string(i);
        ASSERT_EQ(mApi->SetProperty(key, value), 0);

        std::string out;
        ASSERT_EQ(mApi->GetProperty(key, out, "default_value"), 0);
        EXPECT_EQ(out, value);
    }
}

// 用例说明：服务不可用时接口应快速失败，避免调用方长时间阻塞。
TEST_F(External_PropertyInterface, NoServiceCallsReturnQuickly) {
    mApi->Deinit();
    const int64_t maxSingleCallMs = 200;

    for (int32_t i = 0; i < 20; ++i) {
        std::string value;
        std::map<std::string, std::string> properties;

        int64_t startMs = GetMonotonicMs();
        EXPECT_EQ(mApi->SetProperty("k", "v"), -1);
        EXPECT_LT(GetMonotonicMs() - startMs, maxSingleCallMs);

        startMs = GetMonotonicMs();
        EXPECT_EQ(mApi->GetProperty("k", value, "default_value"), -1);
        EXPECT_LT(GetMonotonicMs() - startMs, maxSingleCallMs);

        startMs = GetMonotonicMs();
        EXPECT_EQ(mApi->GetProperties(properties), -1);
        EXPECT_LT(GetMonotonicMs() - startMs, maxSingleCallMs);

        startMs = GetMonotonicMs();
        EXPECT_EQ(mApi->DumpProperties(), -1);
        EXPECT_LT(GetMonotonicMs() - startMs, maxSingleCallMs);
    }
}

// 用例说明：复杂用户路径（反复初始化、写入、查询、枚举、反初始化）长时间运行保持稳定。
TEST_F(External_PropertyInterface, LongRunMixedOperationsStability) {
    if (mApi->Init() != 0) {
        GTEST_SKIP() << "Property service unavailable in current environment.";
    }

    const int64_t maxRoundMs = 3000;
    for (int32_t i = 0; i < 80; ++i) {
        int64_t roundStartMs = GetMonotonicMs();
        const std::string key = MakeUniquePropertyKey();
        const std::string value = std::string("mixed_") + std::to_string(i);

        ASSERT_EQ(mApi->Init(), 0);
        ASSERT_EQ(mApi->SetProperty(key, value), 0);

        std::string out;
        ASSERT_EQ(mApi->GetProperty(key, out, "fallback"), 0);
        EXPECT_EQ(out, value);

        std::map<std::string, std::string> properties;
        ASSERT_EQ(mApi->GetProperties(properties), 0);
        ASSERT_TRUE(properties.find(key) != properties.end());

        EXPECT_EQ(mApi->Deinit(), 0);
        EXPECT_EQ(mApi->GetProperty(key, out, "fallback"), -1);
        EXPECT_LT(GetMonotonicMs() - roundStartMs, maxRoundMs);

        ASSERT_EQ(mApi->Init(), 0);
    }
}

// 用例说明：状态机序列（未初始化/已初始化/反初始化）交错调用保持稳定，不因顺序变化出现卡死。
TEST_F(External_PropertyInterface, StateMachineSequenceRobustness) {
    std::string out;
    std::map<std::string, std::string> properties;

    EXPECT_EQ(mApi->Deinit(), 0);
    EXPECT_EQ(mApi->SetProperty("state_key", "v"), -1);
    EXPECT_EQ(mApi->GetProperty("state_key", out, "d"), -1);
    EXPECT_EQ(mApi->GetProperties(properties), -1);

    int initRet = mApi->Init();
    ASSERT_TRUE(initRet == 0 || initRet == -1);
    if (initRet == 0) {
        EXPECT_EQ(mApi->SetProperty("state_key", "v2"), 0);
        EXPECT_EQ(mApi->GetProperty("state_key", out, "d"), 0);
        EXPECT_EQ(out, "v2");
        EXPECT_EQ(mApi->DumpProperties(), 0);
    }

    EXPECT_EQ(mApi->Deinit(), 0);
    EXPECT_EQ(mApi->GetProperty("state_key", out, "d"), -1);
}

// 用例说明：参数组合矩阵覆盖边界 key/value 输入，接口应保持可用且调用耗时可控。
TEST_F(External_PropertyInterface, ParameterCombinationRobustness) {
    if (mApi->Init() != 0) {
        GTEST_SKIP() << "Property service unavailable in current environment.";
    }

    std::vector<std::string> keys;
    keys.push_back("");
    keys.push_back("k");
    keys.push_back(MakeUniquePropertyKey());
    keys.push_back(std::string(256, 'k'));

    std::vector<std::string> values;
    values.push_back("");
    values.push_back("v");
    values.push_back(std::string("value_") + MakeUniquePropertyKey());
    values.push_back(std::string(512, 'x'));

    const int64_t maxCallMs = 3000;
    for (size_t i = 0; i < keys.size(); ++i) {
        for (size_t j = 0; j < values.size(); ++j) {
            int64_t startMs = GetMonotonicMs();
            int32_t setRet = mApi->SetProperty(keys[i], values[j]);
            EXPECT_LE(setRet, 0);
            EXPECT_LT(GetMonotonicMs() - startMs, maxCallMs);

            std::string out;
            startMs = GetMonotonicMs();
            int32_t getRet = mApi->GetProperty(keys[i], out, "fallback");
            EXPECT_LE(getRet, 0);
            EXPECT_LT(GetMonotonicMs() - startMs, maxCallMs);
        }
    }
}

// 用例说明：同一进程多线程并发读写属性，接口应稳定且不死锁。
TEST_F(External_PropertyInterface, MultiThreadedReadWriteStability) {
    if (mApi->Init() != 0) {
        GTEST_SKIP() << "Property service unavailable in current environment.";
    }

    const int32_t threadCount = 6;
    const int32_t roundsPerThread = 30;
    std::atomic<int32_t> failures(0);
    std::vector<std::thread> threads;

    for (int32_t t = 0; t < threadCount; ++t) {
        threads.emplace_back([this, t, roundsPerThread, &failures]() {
            for (int32_t i = 0; i < roundsPerThread; ++i) {
                const std::string key = std::string("prop_mt_") + std::to_string(t) + "_" + std::to_string(i);
                const std::string value = std::string("mv_") + std::to_string(i);
                if (mApi->SetProperty(key, value) != 0) {
                    ++failures;
                    continue;
                }

                std::string out;
                if (mApi->GetProperty(key, out, "fallback") != 0 || out != value) {
                    ++failures;
                }
            }
        });
    }

    for (size_t i = 0; i < threads.size(); ++i) {
        threads[i].join();
    }

    EXPECT_EQ(failures.load(), 0);
}

// 用例说明：多进程并发访问属性接口，保证用户跨进程使用方式稳定一致。
TEST_F(External_PropertyInterface, MultiProcessLifecycleAndIOStability) {
    if (mApi->Init() != 0) {
        GTEST_SKIP() << "Property service unavailable in current environment.";
    }
    ASSERT_EQ(mApi->Deinit(), 0);

    const int32_t childCount = 3;
    std::vector<pid_t> children;
    children.reserve(childCount);

    for (int32_t i = 0; i < childCount; ++i) {
        pid_t pid = fork();
        if (pid == 0) {
            PropertyInterface* api = PropertyInterface::GetInstance();
            if (api == nullptr) {
                _exit(51);
            }
            if (api->Init() != 0) {
                _exit(52);
            }

            const std::string key = MakeUniquePropertyKey();
            if (api->SetProperty(key, "child") != 0) {
                _exit(53);
            }

            std::string out;
            if (api->GetProperty(key, out, "fallback") != 0 || out != "child") {
                _exit(54);
            }

            if (api->Deinit() != 0) {
                _exit(55);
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
