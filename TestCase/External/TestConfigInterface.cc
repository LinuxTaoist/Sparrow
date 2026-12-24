/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2026  <dx_65535@163.com>.
 *
 *  @file       : TestConfigInterface.cc
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : External tests for ConfigInterface.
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
#include "ConfigInterface.h"
#include "gtest/gtest.h"

namespace {
int64_t GetMonotonicMs() {
    struct timespec ts = {};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<int64_t>(ts.tv_sec) * 1000 + static_cast<int64_t>(ts.tv_nsec) / 1000000;
}

std::string MakeUniqueName(const std::string& prefix) {
    struct timespec ts = {};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    char buffer[128] = {};
    std::snprintf(buffer, sizeof(buffer), "%s_%d_%ld", prefix.c_str(), static_cast<int>(getpid()), ts.tv_nsec);
    return std::string(buffer);
}
}

class External_ConfigInterface : public ::testing::Test {
protected:
    void SetUp() override {
        mApi = ConfigInterface::GetInstance();
        ASSERT_NE(mApi, nullptr);
        mApi->Deinit();
        mNamespace = MakeUniqueName("ext_cfg_ns");
    }

    void TearDown() override {
        if (mApi != nullptr) {
            mApi->Deinit();
        }
    }

    ConfigInterface* mApi = nullptr;
    std::string mNamespace;
};

// 用例说明：单例接口可重复获取，生命周期接口重复调用保持稳定。
TEST_F(External_ConfigInterface, SingletonAndLifecycleStability) {
    ConfigInterface* instance1 = ConfigInterface::GetInstance();
    ConfigInterface* instance2 = ConfigInterface::GetInstance();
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

// 用例说明：服务不可用时，接口返回失败并正确回退默认值。
TEST_F(External_ConfigInterface, FallbackAndErrorPathWhenServiceUnavailable) {
    mApi->Deinit();

    std::string text = "origin";
    EXPECT_EQ(mApi->SetValue("k", "v"), -1);
    EXPECT_EQ(mApi->SetIntValue("int_key", 7), -1);
    EXPECT_EQ(mApi->GetValue("k", text, "default_text"), -1);
    EXPECT_EQ(text, "default_text");

    bool boolValue = true;
    EXPECT_EQ(mApi->GetBoolValue("bool_key", boolValue, false), -1);
    EXPECT_FALSE(boolValue);

    int32_t intValue = 7;
    EXPECT_EQ(mApi->GetIntValue("int_key", intValue, -99), -1);
    EXPECT_EQ(intValue, -99);

    int64_t int64Value = 9;
    EXPECT_EQ(mApi->GetInt64Value("int64_key", int64Value, -123456789LL), -1);
    EXPECT_EQ(int64Value, -123456789LL);

    float floatValue = 1.0f;
    EXPECT_EQ(mApi->GetFloatValue("float_key", floatValue, 3.14f), -1);
    EXPECT_FLOAT_EQ(floatValue, 3.14f);

    double doubleValue = 2.0;
    EXPECT_EQ(mApi->GetDoubleValue("double_key", doubleValue, 6.28), -1);
    EXPECT_DOUBLE_EQ(doubleValue, 6.28);

    std::map<std::string, std::string> items;
    EXPECT_EQ(mApi->ListNamespace("namespace", items), -1);
    int32_t revision = -1;
    EXPECT_EQ(mApi->DeleteValue("namespace", "key", CONFIG_SCOPE_USER, revision), -1);
    EXPECT_EQ(mApi->DeleteValue("namespace", "key", CONFIG_SCOPE_USER), -1);
    EXPECT_EQ(mApi->Backup(), -1);
}

// 用例说明：常见用户场景下字符串/类型化配置可写可读，并支持按命名空间查询与删除。
TEST_F(External_ConfigInterface, ReadWriteTypedValuesAndNamespaceOperations) {
    if (mApi->Init() != 0) {
        GTEST_SKIP() << "Config service unavailable in current environment.";
    }

    const std::string stringKey = MakeUniqueName("string_key");
    const std::string boolKey = MakeUniqueName("bool_key");
    const std::string intKey = MakeUniqueName("int_key");
    const std::string int64Key = MakeUniqueName("int64_key");
    const std::string floatKey = MakeUniqueName("float_key");
    const std::string doubleKey = MakeUniqueName("double_key");

    ASSERT_EQ(mApi->SetValueWithScope(mNamespace, stringKey, "alpha", CONFIG_SCOPE_USER), 0);
    ASSERT_EQ(mApi->SetBoolValue(boolKey, true, CONFIG_SCOPE_USER, mNamespace), 0);
    ASSERT_EQ(mApi->SetIntValue(intKey, -2026, CONFIG_SCOPE_USER, mNamespace), 0);
    ASSERT_EQ(mApi->SetInt64Value(int64Key, 1234567890123LL, CONFIG_SCOPE_USER, mNamespace), 0);
    ASSERT_EQ(mApi->SetFloatValue(floatKey, 1.25f, CONFIG_SCOPE_USER, mNamespace), 0);
    ASSERT_EQ(mApi->SetDoubleValue(doubleKey, 2.5, CONFIG_SCOPE_USER, mNamespace), 0);

    std::string stringValue;
    int32_t scope = CONFIG_SCOPE_DEFAULT;
    int32_t revision = 0;
    ASSERT_EQ(mApi->GetValue(mNamespace, stringKey, stringValue, "", scope, revision), 0);
    EXPECT_EQ(stringValue, "alpha");
    EXPECT_EQ(scope, CONFIG_SCOPE_USER);
    EXPECT_GE(revision, 0);

    ASSERT_EQ(mApi->SetValueWithScope("cache_ab", "c", "first", CONFIG_SCOPE_USER), 0);
    ASSERT_EQ(mApi->SetValueWithScope("cache_a", "bc", "second", CONFIG_SCOPE_USER), 0);
    std::string firstValue;
    std::string secondValue;
    ASSERT_EQ(mApi->GetValue("cache_ab", "c", firstValue, ""), 0);
    ASSERT_EQ(mApi->GetValue("cache_a", "bc", secondValue, ""), 0);
    EXPECT_EQ(firstValue, "first");
    EXPECT_EQ(secondValue, "second");

    bool boolValue = false;
    int32_t intValue = 0;
    int64_t int64Value = 0;
    float floatValue = 0.0f;
    double doubleValue = 0.0;
    ASSERT_EQ(mApi->GetBoolValue(boolKey, boolValue, false, mNamespace), 0);
    ASSERT_EQ(mApi->GetIntValue(intKey, intValue, 0, mNamespace), 0);
    ASSERT_EQ(mApi->GetInt64Value(int64Key, int64Value, 0, mNamespace), 0);
    ASSERT_EQ(mApi->GetFloatValue(floatKey, floatValue, 0.0f, mNamespace), 0);
    ASSERT_EQ(mApi->GetDoubleValue(doubleKey, doubleValue, 0.0, mNamespace), 0);
    EXPECT_TRUE(boolValue);
    EXPECT_EQ(intValue, -2026);
    EXPECT_EQ(int64Value, 1234567890123LL);
    EXPECT_FLOAT_EQ(floatValue, 1.25f);
    EXPECT_DOUBLE_EQ(doubleValue, 2.5);

    std::map<std::string, std::string> namespaceItems;
    ASSERT_EQ(mApi->ListNamespace(mNamespace, namespaceItems), 0);
    ASSERT_TRUE(namespaceItems.find(stringKey) != namespaceItems.end());

    ASSERT_EQ(mApi->DeleteValue(mNamespace, stringKey, CONFIG_SCOPE_USER), 0);
    ASSERT_NE(mApi->GetValue(mNamespace, stringKey, stringValue, "fallback"), 0);
    EXPECT_EQ(stringValue, "fallback");

    std::string missingValue;
    EXPECT_NE(mApi->GetValue(mNamespace, MakeUniqueName("missing_key"), missingValue, "missing_default"), 0);
    EXPECT_EQ(missingValue, "missing_default");
}

// 用例说明：高频调用下接口稳定，元信息和备份操作可重复执行。
TEST_F(External_ConfigInterface, MetaAndBackupStabilityUnderRepeatedOperations) {
    if (mApi->Init() != 0) {
        GTEST_SKIP() << "Config service unavailable in current environment.";
    }

    const std::string key = MakeUniqueName("meta_key");
    ASSERT_EQ(mApi->SetValueWithScope(mNamespace, key, "v1", CONFIG_SCOPE_USER), 0);

    for (int32_t i = 0; i < 20; ++i) {
        int32_t scope = CONFIG_SCOPE_DEFAULT;
        int32_t revision = -1;
        EXPECT_EQ(mApi->GetMeta(mNamespace, key, scope, revision), 0);
        EXPECT_TRUE(scope == CONFIG_SCOPE_USER || scope == CONFIG_SCOPE_FACTORY || scope == CONFIG_SCOPE_DEFAULT);
        EXPECT_GE(revision, 0);
    }

    EXPECT_EQ(mApi->Backup(), 0);
}

// 用例说明：服务不可用时调用应快速返回失败，避免外部调用长时间阻塞。
TEST_F(External_ConfigInterface, NoServiceCallsReturnQuickly) {
    mApi->Deinit();
    const int64_t maxSingleCallMs = 200;

    for (int32_t i = 0; i < 20; ++i) {
        std::string value;

        int64_t startMs = GetMonotonicMs();
        EXPECT_EQ(mApi->SetValue("k", "v"), -1);
        EXPECT_LT(GetMonotonicMs() - startMs, maxSingleCallMs);

        startMs = GetMonotonicMs();
        EXPECT_EQ(mApi->GetValue("k", value, "default_text"), -1);
        EXPECT_LT(GetMonotonicMs() - startMs, maxSingleCallMs);

        int32_t scope = CONFIG_SCOPE_DEFAULT;
        int32_t revision = 0;
        startMs = GetMonotonicMs();
        EXPECT_EQ(mApi->GetMeta("ns", "k", scope, revision), -1);
        EXPECT_LT(GetMonotonicMs() - startMs, maxSingleCallMs);
    }
}

// 用例说明：复杂组合场景（多类型写入、命名空间查询、删除、备份）持续运行保持稳定。
TEST_F(External_ConfigInterface, LongRunMixedOperationsStability) {
    if (mApi->Init() != 0) {
        GTEST_SKIP() << "Config service unavailable in current environment.";
    }

    const int64_t maxRoundMs = 3000;
    for (int32_t i = 0; i < 60; ++i) {
        const std::string nameSpace = MakeUniqueName("ext_cfg_long");
        const std::string key = MakeUniqueName("k");
        int64_t startMs = GetMonotonicMs();

        ASSERT_EQ(mApi->SetValueWithScope(nameSpace, key, "str", CONFIG_SCOPE_USER), 0);
        ASSERT_EQ(mApi->SetBoolValue(key + "_b", i % 2 == 0, CONFIG_SCOPE_USER, nameSpace), 0);
        ASSERT_EQ(mApi->SetIntValue(key + "_i", i, CONFIG_SCOPE_USER, nameSpace), 0);

        std::string value;
        ASSERT_EQ(mApi->GetValue(nameSpace, key, value, ""), 0);
        EXPECT_EQ(value, "str");

        std::map<std::string, std::string> items;
        ASSERT_EQ(mApi->ListNamespace(nameSpace, items), 0);
        EXPECT_TRUE(items.find(key) != items.end());

        ASSERT_EQ(mApi->DeleteValue(nameSpace, key, CONFIG_SCOPE_USER), 0);
        ASSERT_NE(mApi->GetValue(nameSpace, key, value, "fallback"), 0);
        EXPECT_EQ(value, "fallback");

        EXPECT_EQ(mApi->Backup(), 0);
        EXPECT_LT(GetMonotonicMs() - startMs, maxRoundMs);
    }
}

// 用例说明：同一进程多线程并发读写配置，接口应保持稳定且无死锁。
TEST_F(External_ConfigInterface, MultiThreadedReadWriteStability) {
    if (mApi->Init() != 0) {
        GTEST_SKIP() << "Config service unavailable in current environment.";
    }

    const int32_t threadCount = 6;
    const int32_t roundsPerThread = 25;
    std::atomic<int32_t> failures(0);
    std::vector<std::thread> threads;

    for (int32_t t = 0; t < threadCount; ++t) {
        threads.emplace_back([this, t, roundsPerThread, &failures]() {
            for (int32_t i = 0; i < roundsPerThread; ++i) {
                const std::string nameSpace = MakeUniqueName(std::string("cfg_mt_ns_") + std::to_string(t));
                const std::string key = MakeUniqueName(std::string("cfg_mt_key_") + std::to_string(i));

                if (mApi->SetValueWithScope(nameSpace, key, "value", CONFIG_SCOPE_USER) != 0) {
                    ++failures;
                    continue;
                }

                std::string out;
                if (mApi->GetValue(nameSpace, key, out, "") != 0 || out != "value") {
                    ++failures;
                }

                if (mApi->DeleteValue(nameSpace, key, CONFIG_SCOPE_USER) != 0) {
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

// 用例说明：多进程并发调用配置接口，内部重构不应影响用户调用方式与稳定性。
TEST_F(External_ConfigInterface, MultiProcessLifecycleAndBasicIOStability) {
    if (mApi->Init() != 0) {
        GTEST_SKIP() << "Config service unavailable in current environment.";
    }
    ASSERT_EQ(mApi->Deinit(), 0);

    const int32_t childCount = 3;
    std::vector<pid_t> children;
    children.reserve(childCount);

    for (int32_t i = 0; i < childCount; ++i) {
        pid_t pid = fork();
        if (pid == 0) {
            ConfigInterface* api = ConfigInterface::GetInstance();
            if (api == nullptr) {
                _exit(31);
            }
            if (api->Init() != 0) {
                _exit(32);
            }

            const std::string nameSpace = MakeUniqueName("cfg_mp_ns");
            const std::string key = MakeUniqueName("cfg_mp_key");
            if (api->SetValueWithScope(nameSpace, key, "child", CONFIG_SCOPE_USER) != 0) {
                _exit(33);
            }

            std::string out;
            if (api->GetValue(nameSpace, key, out, "") != 0 || out != "child") {
                _exit(34);
            }

            if (api->DeleteValue(nameSpace, key, CONFIG_SCOPE_USER) != 0) {
                _exit(35);
            }

            if (api->Deinit() != 0) {
                _exit(36);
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

// 用例说明：状态机序列覆盖（未初始化/已初始化/反初始化）下的组合调用，确保黑盒行为稳定。
TEST_F(External_ConfigInterface, StateMachineSequenceRobustness) {
    std::string value;
    int32_t scope = CONFIG_SCOPE_DEFAULT;
    int32_t revision = 0;

    EXPECT_EQ(mApi->Deinit(), 0);
    EXPECT_EQ(mApi->SetValue("k", "v"), -1);
    EXPECT_EQ(mApi->GetValue("k", value, "fallback"), -1);
    EXPECT_EQ(value, "fallback");
    EXPECT_EQ(mApi->GetMeta("ns", "k", scope, revision), -1);

    int32_t initRet = mApi->Init();
    ASSERT_TRUE(initRet == 0 || initRet == -1);
    if (initRet == 0) {
        const std::string nameSpace = MakeUniqueName("cfg_sm_ns");
        const std::string key = MakeUniqueName("cfg_sm_key");
        EXPECT_EQ(mApi->SetValueWithScope(nameSpace, key, "state_v", CONFIG_SCOPE_USER), 0);
        EXPECT_EQ(mApi->GetValue(nameSpace, key, value, ""), 0);
        EXPECT_EQ(value, "state_v");
        EXPECT_EQ(mApi->DeleteValue(nameSpace, key, CONFIG_SCOPE_USER), 0);
    }

    EXPECT_EQ(mApi->Deinit(), 0);
    EXPECT_EQ(mApi->GetValue("k", value, "fallback2"), -1);
    EXPECT_EQ(value, "fallback2");
}

// 用例说明：覆盖便捷重载、作用域优先级、revision 及类型不匹配时的默认值行为。
TEST_F(External_ConfigInterface, OverloadsScopesAndTypedFallbacks) {
    if (mApi->Init() != 0) {
        GTEST_SKIP() << "Config service unavailable in current environment.";
    }

    const std::string nameSpace = MakeUniqueName("cfg_scope_ns");
    const std::string key = MakeUniqueName("cfg_scope_key");
    std::string value;

    ASSERT_EQ(mApi->SetValue(key, "global_value"), 0);
    ASSERT_EQ(mApi->GetValue(key, value, "fallback"), 0);
    EXPECT_EQ(value, "global_value");
    ASSERT_EQ(mApi->DeleteValue(DEFAULT_NAMESPACE, key, CONFIG_SCOPE_USER), 0);

    ASSERT_EQ(mApi->SetValue(nameSpace, key, "namespace_value"), 0);
    ASSERT_EQ(mApi->SetStrValue(key, "user_value", CONFIG_SCOPE_USER, nameSpace), 0);
    ASSERT_EQ(mApi->SetBoolValue("false_bool", false, CONFIG_SCOPE_USER, nameSpace), 0);
    bool falseValue = true;
    ASSERT_EQ(mApi->GetBoolValue("false_bool", falseValue, true, nameSpace), 0);
    EXPECT_FALSE(falseValue);

    const std::string scopedKey = MakeUniqueName("cfg_layers_key");
    int32_t defaultRevision = -1;
    int32_t factoryRevision = -1;
    int32_t userRevision = -1;
    ASSERT_EQ(mApi->SetValueWithScope(nameSpace, scopedKey, "default_value",
                                      CONFIG_SCOPE_DEFAULT, defaultRevision), 0);
    ASSERT_EQ(mApi->SetValueWithScope(nameSpace, scopedKey, "factory_value",
                                      CONFIG_SCOPE_FACTORY, factoryRevision), 0);
    ASSERT_EQ(mApi->SetValueWithScope(nameSpace, scopedKey, "user_value",
                                      CONFIG_SCOPE_USER, userRevision), 0);
    EXPECT_GE(defaultRevision, 0);
    EXPECT_GE(factoryRevision, 0);
    EXPECT_GE(userRevision, 0);

    int32_t scope = CONFIG_SCOPE_DEFAULT;
    int32_t revision = -1;
    ASSERT_EQ(mApi->GetValue(nameSpace, scopedKey, value, "fallback", scope), 0);
    EXPECT_EQ(value, "user_value");
    EXPECT_EQ(scope, CONFIG_SCOPE_USER);
    ASSERT_EQ(mApi->GetValue(nameSpace, scopedKey, value, "fallback", scope, revision), 0);
    EXPECT_EQ(value, "user_value");
    EXPECT_EQ(scope, CONFIG_SCOPE_USER);
    EXPECT_EQ(revision, userRevision);

    int32_t deletedRevision = -1;
    ASSERT_EQ(mApi->DeleteValue(nameSpace, scopedKey, CONFIG_SCOPE_USER, deletedRevision), 0);
    EXPECT_GE(deletedRevision, 0);
    ASSERT_EQ(mApi->GetValue(nameSpace, scopedKey, value, "fallback", scope), 0);
    EXPECT_EQ(value, "factory_value");
    EXPECT_EQ(scope, CONFIG_SCOPE_FACTORY);
    ASSERT_EQ(mApi->DeleteValue(nameSpace, scopedKey, CONFIG_SCOPE_FACTORY, deletedRevision), 0);
    ASSERT_EQ(mApi->GetValue(nameSpace, scopedKey, value, "fallback", scope), 0);
    EXPECT_EQ(value, "default_value");
    EXPECT_EQ(scope, CONFIG_SCOPE_DEFAULT);
    ASSERT_EQ(mApi->DeleteValue(nameSpace, scopedKey, CONFIG_SCOPE_DEFAULT, deletedRevision), 0);
    EXPECT_NE(mApi->GetValue(nameSpace, scopedKey, value, "missing_default"), 0);
    EXPECT_EQ(value, "missing_default");

    const std::string typedKey = MakeUniqueName("cfg_typed_mismatch");
    ASSERT_EQ(mApi->SetIntValue(typedKey, 2026, CONFIG_SCOPE_USER, nameSpace), 0);
    int32_t intValue = -1;
    ASSERT_EQ(mApi->GetIntValue(typedKey, intValue, -9, nameSpace), 0);
    EXPECT_EQ(intValue, 2026);

    double doubleValue = 3.5;
    EXPECT_EQ(mApi->GetDoubleValue(typedKey, doubleValue, 6.25, nameSpace), -1);
    EXPECT_DOUBLE_EQ(doubleValue, 6.25);
    int32_t missingInt = 7;
    EXPECT_NE(mApi->GetIntValue(MakeUniqueName("cfg_typed_missing"), missingInt,
                                -123, nameSpace), 0);
    EXPECT_EQ(missingInt, -123);
    int32_t missingScope = CONFIG_SCOPE_DEFAULT;
    int32_t missingRevision = -1;
    EXPECT_EQ(mApi->GetMeta(nameSpace, MakeUniqueName("cfg_meta_missing"),
                            missingScope, missingRevision), -1);

    const std::string stringKey = MakeUniqueName("cfg_list_string");
    ASSERT_EQ(mApi->SetValueWithScope(nameSpace, stringKey, "listed", CONFIG_SCOPE_USER), 0);
    std::map<std::string, std::string> items;
    items["stale_entry"] = "stale";
    ASSERT_EQ(mApi->ListNamespace(nameSpace, items), 0);
    EXPECT_EQ(items.find("stale_entry"), items.end());
    ASSERT_NE(items.find(stringKey), items.end());
    EXPECT_EQ(items[stringKey], "listed");

    std::map<std::string, std::string> invalidItems;
    invalidItems["preserved_entry"] = "preserved";
    EXPECT_EQ(mApi->ListNamespace("", invalidItems), -1);
    ASSERT_EQ(invalidItems.size(), 1U);
    EXPECT_EQ(invalidItems["preserved_entry"], "preserved");

    int32_t invalidRevision = -1;
    EXPECT_EQ(mApi->SetValueWithScope("", key, "invalid", CONFIG_SCOPE_USER), -1);
    EXPECT_EQ(mApi->SetValueWithScope(nameSpace, key, "invalid", CONFIG_SCOPE_BUTT), -1);
    EXPECT_EQ(mApi->DeleteValue("", key, CONFIG_SCOPE_USER, invalidRevision), -1);
    EXPECT_EQ(mApi->GetValue("", key, value, "invalid_default"), -1);
    EXPECT_EQ(value, "invalid_default");

    EXPECT_EQ(mApi->DeleteValue(nameSpace, key, CONFIG_SCOPE_USER), 0);
    EXPECT_EQ(mApi->DeleteValue(nameSpace, typedKey, CONFIG_SCOPE_USER), 0);
    EXPECT_EQ(mApi->DeleteValue(nameSpace, stringKey, CONFIG_SCOPE_USER), 0);
    EXPECT_EQ(mApi->DeleteValue(nameSpace, "false_bool", CONFIG_SCOPE_USER), 0);
}
