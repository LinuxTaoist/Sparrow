/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2026  <dx_65535@163.com>.
 *
 *  @file       : TestSignalBusInterface.cc
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : External tests for SignalBusInterface.
 *  @date       : 2026/12/14
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <map>
#include <atomic>
#include <mutex>
#include <string>
#include <vector>
#include <chrono>
#include <condition_variable>
#include <time.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <sys/wait.h>
#include "gtest/gtest.h"
#include "SignalBusInterface.h"

namespace {

std::mutex gNotifyMutex;
std::condition_variable gNotifyCv;
std::atomic<int32_t> gNotifyCount(0);
std::atomic<int32_t> gNotifyCountAlt(0);
std::string gLastKey;
std::vector<uint8_t> gLastValue;

struct SNotifyRecord {
    std::string channel;
    std::string key;
    std::vector<uint8_t> value;
};

std::vector<SNotifyRecord> gNotifyRecords;
std::vector<SNotifyRecord> gNotifyRecordsAlt;

struct SChildNotifyReport {
    int32_t status;
    int32_t notifyCount;
    int32_t exactMatchCount;
};

int64_t GetMonotonicMs() {
    struct timespec ts = {};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<int64_t>(ts.tv_sec) * 1000 + static_cast<int64_t>(ts.tv_nsec) / 1000000;
}

bool WriteAll(int fd, const void* data, size_t size) {
    const uint8_t* ptr = static_cast<const uint8_t*>(data);
    size_t written = 0;
    while (written < size) {
        ssize_t ret = write(fd, ptr + written, size - written);
        if (ret <= 0) {
            return false;
        }
        written += static_cast<size_t>(ret);
    }

    return true;
}

bool ReadAll(int fd, void* data, size_t size) {
    uint8_t* ptr = static_cast<uint8_t*>(data);
    size_t readSize = 0;
    while (readSize < size) {
        ssize_t ret = read(fd, ptr + readSize, size - readSize);
        if (ret <= 0) {
            return false;
        }
        readSize += static_cast<size_t>(ret);
    }

    return true;
}

void AppendNotifyRecord(std::vector<SNotifyRecord>& records,
                        const std::string& channel,
                        const std::string& key,
                        const std::vector<uint8_t>& value) {
    SNotifyRecord record;
    record.channel = channel;
    record.key = key;
    record.value = value;
    records.push_back(record);
}

bool WaitNotifyCount(std::atomic<int32_t>& notifyCount,
                     int32_t expected,
                     int32_t timeoutMs = 1000) {
    std::unique_lock<std::mutex> notifyLock(gNotifyMutex);
    return gNotifyCv.wait_for(notifyLock,
                              std::chrono::milliseconds(timeoutMs),
                              [&notifyCount, expected]() {
                                  return notifyCount.load() >= expected;
                              });
}

bool WaitNoMoreNotify(std::atomic<int32_t>& notifyCount,
                      int32_t base,
                      int32_t timeoutMs = 250) {
    std::unique_lock<std::mutex> notifyLock(gNotifyMutex);
    return !gNotifyCv.wait_for(notifyLock,
                               std::chrono::milliseconds(timeoutMs),
                               [&notifyCount, base]() {
                                   return notifyCount.load() > base;
                               });
}

bool WaitNotifyCountExact(std::atomic<int32_t>& notifyCount,
                          int32_t expected,
                          int32_t timeoutMs = 1000,
                          int32_t settleMs = 250) {
    if (!WaitNotifyCount(notifyCount, expected, timeoutMs)) {
        return false;
    }

    if (notifyCount.load() != expected) {
        return false;
    }

    return WaitNoMoreNotify(notifyCount, expected, settleMs);
}

std::vector<SNotifyRecord> CopyNotifyRecords(bool useAlt) {
    std::lock_guard<std::mutex> notifyLock(gNotifyMutex);
    return useAlt ? gNotifyRecordsAlt : gNotifyRecords;
}

bool HasRecord(const std::vector<SNotifyRecord>& records,
               const std::string& key,
               const std::vector<uint8_t>& value) {
    for (const SNotifyRecord& record : records) {
        if (record.key == key && record.value == value) {
            return true;
        }
    }

    return false;
}

bool HasChannelRecord(const std::vector<SNotifyRecord>& records,
                      const std::string& channel,
                      const std::string& key,
                      const std::vector<uint8_t>& value) {
    for (const SNotifyRecord& record : records) {
        if (record.channel == channel && record.key == key && record.value == value) {
            return true;
        }
    }
    return false;
}

int32_t CountRecordsByKey(const std::vector<SNotifyRecord>& records,
                          const std::string& key) {
    int32_t count = 0;
    for (const SNotifyRecord& record : records) {
        if (record.key == key) {
            ++count;
        }
    }

    return count;
}

int32_t CountExactRecords(const std::vector<SNotifyRecord>& records,
                          const std::string& channel,
                          const std::string& key,
                          const std::vector<uint8_t>& value) {
    int32_t count = 0;
    for (const SNotifyRecord& record : records) {
        if (record.channel == channel && record.key == key && record.value == value) {
            ++count;
        }
    }

    return count;
}

uint32_t ParseValueIndex(const std::vector<uint8_t>& value) {
    if (value.size() != 4) {
        return UINT32_MAX;
    }

    return (static_cast<uint32_t>(value[0]) << 24) |
           (static_cast<uint32_t>(value[1]) << 16) |
           (static_cast<uint32_t>(value[2]) << 8)  |
            static_cast<uint32_t>(value[3]);
}

std::vector<uint8_t> MakeValueByIndex(uint32_t index) {
    std::vector<uint8_t> value;
    value.push_back(static_cast<uint8_t>((index >> 24) & 0xFF));
    value.push_back(static_cast<uint8_t>((index >> 16) & 0xFF));
    value.push_back(static_cast<uint8_t>((index >> 8) & 0xFF));
    value.push_back(static_cast<uint8_t>(index & 0xFF));
    return value;
}

void ResetNotifyState() {
    gNotifyCount = 0;
    gNotifyCountAlt = 0;
    std::lock_guard<std::mutex> notifyLock(gNotifyMutex);
    gLastKey.clear();
    gLastValue.clear();
    gNotifyRecords.clear();
    gNotifyRecordsAlt.clear();
}

void OnSignalEventCallback(const std::string& channel,
                           const std::string& key,
                           const std::vector<uint8_t>& value) {
    {
        std::lock_guard<std::mutex> notifyLock(gNotifyMutex);
        gLastKey = key;
        gLastValue = value;
        AppendNotifyRecord(gNotifyRecords, channel, key, value);
    }
    ++gNotifyCount;
    gNotifyCv.notify_all();
}

void OnSignalAltCallback(const std::string& channel,
                         const std::string& key,
                         const std::vector<uint8_t>& value) {
    {
        std::lock_guard<std::mutex> notifyLock(gNotifyMutex);
        AppendNotifyRecord(gNotifyRecordsAlt, channel, key, value);
    }
    ++gNotifyCountAlt;
    gNotifyCv.notify_all();
}

} // namespace

class External_SignalBusInterface : public ::testing::Test {
protected:
    void SetUp() override {
        mApi = SignalBusInterface::GetInstance();
        ASSERT_NE(mApi, nullptr);
        mApi->Deinit();
        ResetNotifyState();
        ASSERT_EQ(mApi->Init(), 0);
    }

    void TearDown() override {
        if (mApi != nullptr) {
            mApi->Deinit();
        }
        ResetNotifyState();
    }

    SignalBusInterface* mApi = nullptr;
};

// 用例说明：单例与生命周期接口可重复调用，避免用户重复初始化/反初始化导致异常。
TEST_F(External_SignalBusInterface, SingletonLifecycle) {
    SignalBusInterface* instance1 = SignalBusInterface::GetInstance();
    SignalBusInterface* instance2 = SignalBusInterface::GetInstance();
    ASSERT_NE(instance1, nullptr);
    ASSERT_NE(instance2, nullptr);
    EXPECT_EQ(instance1, instance2);
    EXPECT_EQ(mApi->Deinit(), 0);
    EXPECT_EQ(mApi->Init(), 0);
    EXPECT_EQ(mApi->Deinit(), 0);
    EXPECT_EQ(mApi->Deinit(), 0);
}

// 用例说明：服务未连接时，接口应返回失败，避免误报成功。
TEST_F(External_SignalBusInterface, ServiceUnavailableReturnsError) {
    mApi->Deinit();

    const std::string key = "k";
    std::vector<uint8_t> value;
    value.push_back(1);
    std::vector<uint8_t> out;
    uint64_t subscriptionId = 0;
    std::vector<std::string> keys;
    keys.push_back(key);

    EXPECT_EQ(mApi->SetSignalValue(key, value), -1);
    EXPECT_EQ(mApi->GetSignalValue(key, out), -1);
    EXPECT_EQ(mApi->SubscribeSignals(keys, OnSignalEventCallback, subscriptionId), -1);
    EXPECT_EQ(mApi->UnsubscribeSignals(1), -1);
    EXPECT_EQ(mApi->AddSubscribeSignal(1, {{key, ""}}), -1);
    EXPECT_EQ(mApi->DelSubscribeSignal(1, {{key, ""}}), -1);
}

// 用例说明：用户典型场景下可写入并读取信号值，更新后读取结果一致。
TEST_F(External_SignalBusInterface, SetGetRoundTrip) {
    const std::string key = "roundtrip_key_main";

    std::vector<uint8_t> value1;
    value1.push_back(0x01);
    value1.push_back(0x02);
    value1.push_back(0x03);
    ASSERT_EQ(mApi->SetSignalValue(key, value1), 0);

    std::vector<uint8_t> out;
    ASSERT_EQ(mApi->GetSignalValue(key, out), 0);
    EXPECT_EQ(out, value1);

    std::vector<uint8_t> value2;
    value2.push_back(0x11);
    value2.push_back(0x22);
    ASSERT_EQ(mApi->SetSignalValue(key, value2), 0);

    out.clear();
    ASSERT_EQ(mApi->GetSignalValue(key, out), 0);
    EXPECT_EQ(out, value2);
}

// 用例说明：类型化信号值可正确写入并读取，确保类型化接口行为一致。
TEST_F(External_SignalBusInterface, SetGetTypedValues) {
    const std::string channel = "typed_ch";
    const std::string text = std::string("signal\0value", 12);
    std::string textOut;
    ASSERT_EQ(mApi->SetSignalValue("typed_string", text, channel), 0);
    ASSERT_EQ(mApi->GetSignalValue("typed_string", textOut, channel), 0);
    EXPECT_EQ(textOut, text);

    const bool boolValue = true;
    bool boolOut = false;
    ASSERT_EQ(mApi->SetSignalValue("typed_bool", boolValue, channel), 0);
    ASSERT_EQ(mApi->GetSignalValue("typed_bool", boolOut, channel), 0);
    EXPECT_EQ(boolOut, boolValue);

    ASSERT_EQ(mApi->SetSignalValue("typed_bool_false", false, channel), 0);
    boolOut = true;
    ASSERT_EQ(mApi->GetSignalValue("typed_bool_false", boolOut, channel), 0);
    EXPECT_FALSE(boolOut);

    const int8_t int8Value = -8;
    int8_t int8Out = 0;
    ASSERT_EQ(mApi->SetSignalValue("typed_int8", int8Value, channel), 0);
    ASSERT_EQ(mApi->GetSignalValue("typed_int8", int8Out, channel), 0);
    EXPECT_EQ(int8Out, int8Value);

    const uint8_t uint8Value = 248;
    uint8_t uint8Out = 0;
    ASSERT_EQ(mApi->SetSignalValue("typed_uint8", uint8Value, channel), 0);
    ASSERT_EQ(mApi->GetSignalValue("typed_uint8", uint8Out, channel), 0);
    EXPECT_EQ(uint8Out, uint8Value);

    const int16_t int16Value = -16000;
    int16_t int16Out = 0;
    ASSERT_EQ(mApi->SetSignalValue("typed_int16", int16Value, channel), 0);
    ASSERT_EQ(mApi->GetSignalValue("typed_int16", int16Out, channel), 0);
    EXPECT_EQ(int16Out, int16Value);

    const uint16_t uint16Value = 65000;
    uint16_t uint16Out = 0;
    ASSERT_EQ(mApi->SetSignalValue("typed_uint16", uint16Value, channel), 0);
    ASSERT_EQ(mApi->GetSignalValue("typed_uint16", uint16Out, channel), 0);
    EXPECT_EQ(uint16Out, uint16Value);

    const int32_t int32Value = -32000000;
    int32_t int32Out = 0;
    ASSERT_EQ(mApi->SetSignalValue("typed_int32", int32Value, channel), 0);
    ASSERT_EQ(mApi->GetSignalValue("typed_int32", int32Out, channel), 0);
    EXPECT_EQ(int32Out, int32Value);

    const int32_t wireValue = 0x12345678;
    ASSERT_EQ(mApi->SetSignalValue("typed_wire_int32", wireValue, channel), 0);
    std::vector<uint8_t> wireBytes;
    ASSERT_EQ(mApi->GetSignalValue("typed_wire_int32", wireBytes, channel), 0);
    const std::vector<uint8_t> expectedWireBytes{0x12, 0x34, 0x56, 0x78};
    EXPECT_EQ(wireBytes, expectedWireBytes);

    const uint32_t uint32Value = 4200000000U;
    uint32_t uint32Out = 0;
    ASSERT_EQ(mApi->SetSignalValue("typed_uint32", uint32Value, channel), 0);
    ASSERT_EQ(mApi->GetSignalValue("typed_uint32", uint32Out, channel), 0);
    EXPECT_EQ(uint32Out, uint32Value);

    const int64_t int64Value = -64000000000LL;
    int64_t int64Out = 0;
    ASSERT_EQ(mApi->SetSignalValue("typed_int64", int64Value, channel), 0);
    ASSERT_EQ(mApi->GetSignalValue("typed_int64", int64Out, channel), 0);
    EXPECT_EQ(int64Out, int64Value);

    const uint64_t uint64Value = 18446744073709551600ULL;
    uint64_t uint64Out = 0;
    ASSERT_EQ(mApi->SetSignalValue("typed_uint64", uint64Value, channel), 0);
    ASSERT_EQ(mApi->GetSignalValue("typed_uint64", uint64Out, channel), 0);
    EXPECT_EQ(uint64Out, uint64Value);

    const float floatValue = -123.5f;
    float floatOut = 0.0f;
    ASSERT_EQ(mApi->SetSignalValue("typed_float", floatValue, channel), 0);
    ASSERT_EQ(mApi->GetSignalValue("typed_float", floatOut, channel), 0);
    EXPECT_EQ(floatOut, floatValue);

    const double doubleValue = 1234567.875;
    double doubleOut = 0.0;
    ASSERT_EQ(mApi->SetSignalValue("typed_double", doubleValue, channel), 0);
    ASSERT_EQ(mApi->GetSignalValue("typed_double", doubleOut, channel), 0);
    EXPECT_EQ(doubleOut, doubleValue);
}

// 用例说明：类型化读取遇到宽度不符时失败且不改写输出，空值和单字节布尔值保持一致。
TEST_F(External_SignalBusInterface, TypedReadWidthAndEmptyValueContracts) {
    const std::string channel = "width_contract_ch";
    const std::string widthKey = "width_contract_key";
    const std::vector<uint8_t> threeBytes{0x12, 0x34, 0x56};
    ASSERT_EQ(mApi->SetSignalValue(widthKey, threeBytes, channel), 0);

    int32_t intValue = 123456;
    EXPECT_EQ(mApi->GetSignalValue(widthKey, intValue, channel), -1);
    EXPECT_EQ(intValue, 123456);

    float floatValue = 1.25f;
    EXPECT_EQ(mApi->GetSignalValue(widthKey, floatValue, channel), -1);
    EXPECT_FLOAT_EQ(floatValue, 1.25f);

    double doubleValue = 2.5;
    EXPECT_EQ(mApi->GetSignalValue(widthKey, doubleValue, channel), -1);
    EXPECT_DOUBLE_EQ(doubleValue, 2.5);

    bool boolValue = true;
    EXPECT_EQ(mApi->GetSignalValue(widthKey, boolValue, channel), -1);
    EXPECT_TRUE(boolValue);

    std::string missingText = "unchanged";
    EXPECT_EQ(mApi->GetSignalValue("missing_width_contract_key", missingText, channel), -1);
    EXPECT_EQ(missingText, "unchanged");
    bool missingBool = true;
    EXPECT_EQ(mApi->GetSignalValue("missing_width_contract_key", missingBool, channel), -1);
    EXPECT_TRUE(missingBool);
    int32_t missingInt = 123456;
    EXPECT_EQ(mApi->GetSignalValue("missing_width_contract_key", missingInt, channel), -1);
    EXPECT_EQ(missingInt, 123456);
    float missingFloat = 1.25f;
    EXPECT_EQ(mApi->GetSignalValue("missing_width_contract_key", missingFloat, channel), -1);
    EXPECT_FLOAT_EQ(missingFloat, 1.25f);
    double missingDouble = 2.5;
    EXPECT_EQ(mApi->GetSignalValue("missing_width_contract_key", missingDouble, channel), -1);
    EXPECT_DOUBLE_EQ(missingDouble, 2.5);
    EXPECT_EQ(mApi->UnsubscribeSignals(0), -1);

    const std::vector<uint8_t> emptyValue;
    ASSERT_EQ(mApi->SetSignalValue("empty_contract_key", emptyValue, channel), 0);
    std::string textValue = "stale";
    ASSERT_EQ(mApi->GetSignalValue("empty_contract_key", textValue, channel), 0);
    EXPECT_TRUE(textValue.empty());

    const std::vector<uint8_t> nonzeroBool{0x02};
    ASSERT_EQ(mApi->SetSignalValue("bool_nonzero_key", nonzeroBool, channel), 0);
    boolValue = false;
    ASSERT_EQ(mApi->GetSignalValue("bool_nonzero_key", boolValue, channel), 0);
    EXPECT_TRUE(boolValue);
}

// 用例说明：默认 channel 中空 payload 更新仍触发一次通知，通知字段与写入值一致。
TEST_F(External_SignalBusInterface, EmptyValueNotificationUsesDefaultChannel) {
    const std::string key = std::string("empty_notify_") + std::to_string(getpid()) + "_" +
                            std::to_string(GetMonotonicMs());
    uint64_t subscriptionId = 0;
    ASSERT_EQ(mApi->SubscribeSignals({key}, OnSignalEventCallback, subscriptionId,
                                     {}, NOTIFY_TRIGGER_UPDATE, false), 0);
    ASSERT_NE(subscriptionId, 0U);
    ResetNotifyState();

    const std::vector<uint8_t> emptyValue;
    ASSERT_EQ(mApi->SetSignalValue(key, emptyValue), 0);
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCount, 1));

    const std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
    ASSERT_EQ(records.size(), 1U);
    EXPECT_TRUE(records[0].channel.empty());
    EXPECT_EQ(records[0].key, key);
    EXPECT_TRUE(records[0].value.empty());
    EXPECT_EQ(mApi->UnsubscribeSignals(subscriptionId), 0);
}

// 用例说明：同一 key 在默认及不同 channel 中的值相互独立。
TEST_F(External_SignalBusInterface, SetGetChannelValues) {
    const std::string key = "channel_roundtrip_key";
    const std::string channelA = "rt_ch_a";
    const std::string channelB = "rt_ch_b";
    const std::vector<uint8_t> defaultValue{0x11};
    const std::vector<uint8_t> valueA{0x22};
    const std::vector<uint8_t> valueB{0x33};
    std::vector<uint8_t> out;

    ASSERT_EQ(mApi->SetSignalValue(key, defaultValue), 0);
    ASSERT_EQ(mApi->SetSignalValue(key, valueA, channelA), 0);
    ASSERT_EQ(mApi->SetSignalValue(key, valueB, channelB), 0);

    ASSERT_EQ(mApi->GetSignalValue(key, out), 0);
    EXPECT_EQ(out, defaultValue);
    ASSERT_EQ(mApi->GetSignalValue(key, out, channelA), 0);
    EXPECT_EQ(out, valueA);
    ASSERT_EQ(mApi->GetSignalValue(key, out, channelB), 0);
    EXPECT_EQ(out, valueB);
    ASSERT_EQ(mApi->GetSignalValue(key, out, ""), 0);
    EXPECT_EQ(out, defaultValue);
    EXPECT_NE(mApi->GetSignalValue(key, out, "missing_ch"), 0);
    EXPECT_NE(mApi->SetSignalValue("", valueA, channelA), 0);
    EXPECT_NE(mApi->GetSignalValue("", out, channelA), 0);
}

// 用例说明：同一 key 按 channel 增删订阅，通知只来自仍匹配的 channel。
TEST_F(External_SignalBusInterface, AddDeleteChannelSubscriptions) {
    const std::string key = "ch_subscription_key";
    const std::string channelA = "sub_ch_a";
    const std::string channelB = "sub_ch_b";
    const std::vector<uint8_t> before{0x41};
    const std::vector<uint8_t> after{0x42};
    const std::vector<uint8_t> restored{0x43};

    uint64_t id = 0;
    ASSERT_EQ(mApi->SubscribeSignals({"ch_sub_base"}, OnSignalEventCallback, id), 0);
    ASSERT_EQ(mApi->AddSubscribeSignal(id, {{key, channelA}, {key, channelB}}), 0);
    ResetNotifyState();
    ASSERT_EQ(mApi->SetSignalValue(key, before, channelA), 0);
    ASSERT_EQ(mApi->SetSignalValue(key, before, channelB), 0);
    ASSERT_EQ(mApi->SetSignalValue(key, before), 0);
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCount, 2));
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, 2));
    EXPECT_TRUE(HasChannelRecord(CopyNotifyRecords(false), channelA, key, before));
    EXPECT_TRUE(HasChannelRecord(CopyNotifyRecords(false), channelB, key, before));

    ASSERT_EQ(mApi->DelSubscribeSignal(id, {{key, channelA}}), 0);
    ASSERT_EQ(mApi->SetSignalValue(key, after, channelA), 0);
    ASSERT_EQ(mApi->SetSignalValue(key, after, channelB), 0);
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCount, 3));
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, 3));
    EXPECT_FALSE(HasChannelRecord(CopyNotifyRecords(false), channelA, key, after));
    EXPECT_TRUE(HasChannelRecord(CopyNotifyRecords(false), channelB, key, after));

    ASSERT_EQ(mApi->DelSubscribeSignal(id, {{"", channelB}}), 0);
    ASSERT_EQ(mApi->SetSignalValue(key, restored, channelB), 0);
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, 3));
    ASSERT_EQ(mApi->AddSubscribeSignal(id, {{key, channelA}}), 0);
    ASSERT_EQ(mApi->SetSignalValue(key, restored, channelA), 0);
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCount, 4));
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, 4));
    EXPECT_TRUE(HasChannelRecord(CopyNotifyRecords(false), channelA, key, restored));
    EXPECT_EQ(mApi->UnsubscribeSignals(id), 0);
}

// 用例说明：参数校验路径完整覆盖，非法组合应快速失败。
TEST_F(External_SignalBusInterface, ParameterValidation) {
    std::vector<uint8_t> value;
    value.push_back(0x7F);
    std::vector<uint8_t> out;
    uint64_t subscriptionId = 0;
    std::vector<std::string> emptyKeys;
    std::vector<std::string> emptyChannels;
    std::vector<std::string> oneKey;
    oneKey.push_back("param_validation_key");
    std::vector<std::string> emptyKeyItem(1, "");

    EXPECT_NE(mApi->SetSignalValue("", value), 0);
    EXPECT_NE(mApi->GetSignalValue("", out), 0);
    EXPECT_EQ(mApi->SubscribeSignals(emptyKeys, OnSignalEventCallback, subscriptionId, emptyChannels), -1);
    EXPECT_EQ(mApi->SubscribeSignals(oneKey, nullptr, subscriptionId), -1);
    subscriptionId = 99;
    EXPECT_EQ(mApi->SubscribeSignals(emptyKeyItem, OnSignalEventCallback, subscriptionId), -1);
    EXPECT_EQ(subscriptionId, 0U);

    ESignalNotifyTrigger invalidTrigger = static_cast<ESignalNotifyTrigger>(NOTIFY_TRIGGER_BUTT);
    ESignalNotifyTrigger negativeTrigger = static_cast<ESignalNotifyTrigger>(-1);
    EXPECT_EQ(mApi->SubscribeSignals(oneKey, OnSignalEventCallback, subscriptionId, emptyChannels, invalidTrigger, false), -1);
    EXPECT_EQ(mApi->SubscribeSignals(oneKey, OnSignalEventCallback, subscriptionId, emptyChannels, negativeTrigger, false), -1);
    EXPECT_EQ(mApi->AddSubscribeSignal(0, {{oneKey[0], ""}}), -1);
    EXPECT_EQ(mApi->AddSubscribeSignal(1, {}), -1);
    EXPECT_EQ(mApi->AddSubscribeSignal(1, {{oneKey[0], ""}}, invalidTrigger), -1);
    EXPECT_EQ(mApi->AddSubscribeSignal(1, {{oneKey[0], ""}}, negativeTrigger), -1);
    EXPECT_EQ(mApi->DelSubscribeSignal(0, {{oneKey[0], ""}}), -1);
    EXPECT_EQ(mApi->DelSubscribeSignal(1, {}), -1);
}

// 用例说明：在原订阅上增删信号项，保持回调不变并验证批量参数的失败路径。
TEST_F(External_SignalBusInterface, AddDelSubscribeSignals) {
    const std::string baseKey = "add_del_base_key";
    const std::string addedKey = "add_del_added_key";
    const std::string invalidBatchKey = "add_del_bad_key";
    const std::vector<uint8_t> value{0x71};

    uint64_t subscriptionId = 0;
    ASSERT_EQ(mApi->SubscribeSignals({baseKey}, OnSignalEventCallback, subscriptionId), 0);
    ASSERT_NE(subscriptionId, 0U);

    EXPECT_NE(mApi->AddSubscribeSignal(subscriptionId, {{invalidBatchKey, ""}, {"", ""}}), 0);
    ASSERT_EQ(mApi->AddSubscribeSignal(subscriptionId, {{addedKey, ""}, {"other", "other_channel"}}), 0);

    ResetNotifyState();
    ASSERT_EQ(mApi->SetSignalValue(invalidBatchKey, value), 0);
    ASSERT_EQ(mApi->SetSignalValue(addedKey, value), 0);
    ASSERT_EQ(mApi->SetSignalValue(baseKey, value), 0);
    EXPECT_TRUE(WaitNotifyCountExact(gNotifyCount, 2));
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, 2));
    std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
    EXPECT_EQ(records.size(), 2U);
    EXPECT_TRUE(HasRecord(records, addedKey, value));
    EXPECT_TRUE(HasRecord(records, baseKey, value));

    ASSERT_EQ(mApi->DelSubscribeSignal(subscriptionId, {{addedKey, ""}, {"", "other_channel"}}), 0);
    ResetNotifyState();
    ASSERT_EQ(mApi->SetSignalValue(addedKey, value), 0);
    ASSERT_EQ(mApi->SetSignalValue(baseKey, value), 0);
    EXPECT_TRUE(WaitNotifyCountExact(gNotifyCount, 1));
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, 1));
    records = CopyNotifyRecords(false);
    EXPECT_EQ(records.size(), 1U);
    EXPECT_TRUE(HasRecord(records, baseKey, value));

    EXPECT_EQ(mApi->DelSubscribeSignal(subscriptionId, {{"", ""}}), 0);
    EXPECT_NE(mApi->AddSubscribeSignal(subscriptionId, {{addedKey, ""}}), 0);
    EXPECT_EQ(mApi->UnsubscribeSignals(subscriptionId), 0);
}

// 用例说明：增量订阅的变化触发策略应经过 RPC 传递并生效。
TEST_F(External_SignalBusInterface, AddSubscribeSignalChangeTrigger) {
    const std::string baseKey = "add_change_base_key";
    const std::string addedKey = "add_change_added_key";
    std::vector<uint8_t> oldValue;
    mApi->GetSignalValue(addedKey, oldValue);
    std::vector<uint8_t> value{0x81};
    if (oldValue == value) {
        value[0] = 0x82;
    }
    const std::vector<uint8_t> changedValue{0x83};

    uint64_t subscriptionId = 0;
    ASSERT_EQ(mApi->SubscribeSignals({baseKey}, OnSignalEventCallback, subscriptionId), 0);
    ASSERT_EQ(mApi->AddSubscribeSignal(subscriptionId, {{addedKey, ""}}, NOTIFY_TRIGGER_CHANGE, false), 0);

    ResetNotifyState();
    ASSERT_EQ(mApi->SetSignalValue(addedKey, value), 0);
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCount, 1));
    ASSERT_EQ(mApi->SetSignalValue(addedKey, value), 0);
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, 1));
    ASSERT_EQ(mApi->SetSignalValue(addedKey, changedValue), 0);
    EXPECT_TRUE(WaitNotifyCountExact(gNotifyCount, 2));

    std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
    EXPECT_EQ(records.size(), 2U);
    EXPECT_TRUE(HasRecord(records, addedKey, value));
    EXPECT_TRUE(HasRecord(records, addedKey, changedValue));
    EXPECT_EQ(mApi->UnsubscribeSignals(subscriptionId), 0);
}

// 用例说明：批量删除 key 后仅保留未删除的 key，其他订阅不受影响，重新添加后恢复通知。
TEST_F(External_SignalBusInterface, DeleteKeysAndRestoreWithOtherSubscriber) {
    const std::string keyA = "del_keys_a";
    const std::string keyB = "del_keys_b";
    const std::string keyC = "del_keys_c";
    const std::vector<uint8_t> before{0x11};
    const std::vector<uint8_t> after{0x22};
    const std::vector<uint8_t> restored{0x33};

    uint64_t id = 0;
    uint64_t otherId = 0;
    ASSERT_EQ(mApi->SubscribeSignals({keyA, keyB, keyC}, OnSignalEventCallback, id), 0);
    ASSERT_EQ(mApi->SubscribeSignals({keyA}, OnSignalAltCallback, otherId), 0);
    ResetNotifyState();

    ASSERT_EQ(mApi->SetSignalValue(keyA, before), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyB, before), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyC, before), 0);
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCount, 3));
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCountAlt, 1));
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, 3));
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCountAlt, 1));
    std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
    EXPECT_TRUE(HasRecord(records, keyA, before));
    EXPECT_TRUE(HasRecord(records, keyB, before));
    EXPECT_TRUE(HasRecord(records, keyC, before));

    ASSERT_EQ(mApi->DelSubscribeSignal(id, {{keyA, ""}, {keyB, ""}}), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyA, after), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyB, after), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyC, after), 0);
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCount, 4));
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCountAlt, 2));
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, 4));
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCountAlt, 2));
    records = CopyNotifyRecords(false);
    EXPECT_FALSE(HasRecord(records, keyA, after));
    EXPECT_FALSE(HasRecord(records, keyB, after));
    EXPECT_TRUE(HasRecord(records, keyC, after));
    EXPECT_TRUE(HasRecord(CopyNotifyRecords(true), keyA, after));

    ASSERT_EQ(mApi->AddSubscribeSignal(id, {{keyA, ""}}), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyA, restored), 0);
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCount, 5));
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCountAlt, 3));
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, 5));
    EXPECT_TRUE(HasRecord(CopyNotifyRecords(false), keyA, restored));

    EXPECT_EQ(mApi->UnsubscribeSignals(id), 0);
    EXPECT_EQ(mApi->UnsubscribeSignals(otherId), 0);
}

// 用例说明：默认 channel 的全量订阅注销后不再收到任何 key，其他订阅仍可收到通知。
TEST_F(External_SignalBusInterface, UnsubscribeDefaultChannelAll) {
    const std::string keyA = "del_channel_all_a";
    const std::string keyB = "del_channel_all_b";
    const std::vector<uint8_t> before{0x41};
    const std::vector<uint8_t> after{0x42};

    uint64_t channelId = 0;
    uint64_t keyId = 0;
    ASSERT_EQ(mApi->SubscribeSignals({}, OnSignalEventCallback, channelId, {""}), 0);
    ASSERT_EQ(mApi->SubscribeSignals({keyA}, OnSignalAltCallback, keyId), 0);
    ResetNotifyState();

    ASSERT_EQ(mApi->SetSignalValue(keyA, before), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyB, before), 0);
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCount, 2));
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCountAlt, 1));
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, 2));
    EXPECT_TRUE(HasRecord(CopyNotifyRecords(false), keyA, before));
    EXPECT_TRUE(HasRecord(CopyNotifyRecords(false), keyB, before));

    ASSERT_EQ(mApi->UnsubscribeSignals(channelId), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyA, after), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyB, after), 0);
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCountAlt, 2));
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, 2));
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCountAlt, 2));
    EXPECT_FALSE(HasRecord(CopyNotifyRecords(false), keyA, after));
    EXPECT_FALSE(HasRecord(CopyNotifyRecords(false), keyB, after));
    EXPECT_TRUE(HasRecord(CopyNotifyRecords(true), keyA, after));
    EXPECT_EQ(mApi->UnsubscribeSignals(keyId), 0);
}

// 用例说明：channel+key 订阅删除指定 key 后，其他 key 仍能在默认 channel 收到通知。
TEST_F(External_SignalBusInterface, DeleteKeyFromDefaultChannelRules) {
    const std::string keyA = "del_channel_key_a";
    const std::string keyB = "del_channel_key_b";
    const std::vector<uint8_t> before{0x51};
    const std::vector<uint8_t> after{0x52};

    uint64_t id = 0;
    ASSERT_EQ(mApi->SubscribeSignals({keyA, keyB}, OnSignalEventCallback, id, {""}), 0);
    ResetNotifyState();
    ASSERT_EQ(mApi->SetSignalValue(keyA, before), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyB, before), 0);
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCount, 2));
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, 2));
    EXPECT_TRUE(HasRecord(CopyNotifyRecords(false), keyA, before));
    EXPECT_TRUE(HasRecord(CopyNotifyRecords(false), keyB, before));

    ASSERT_EQ(mApi->DelSubscribeSignal(id, {{keyA, ""}}), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyA, after), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyB, after), 0);
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCount, 3));
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, 3));
    EXPECT_FALSE(HasRecord(CopyNotifyRecords(false), keyA, after));
    EXPECT_TRUE(HasRecord(CopyNotifyRecords(false), keyB, after));
    EXPECT_EQ(mApi->UnsubscribeSignals(id), 0);
}

// 用例说明：删除 key 规则不会拆分 channel 全量规则，删除全部规则后才停止通知。
TEST_F(External_SignalBusInterface, DeleteOverlappingRules) {
    const std::string key = "del_overlap_key";
    const std::vector<uint8_t> before{0x61};
    const std::vector<uint8_t> after{0x62};
    const std::vector<uint8_t> removed{0x63};

    uint64_t id = 0;
    ASSERT_EQ(mApi->SubscribeSignals({}, OnSignalEventCallback, id, {""}), 0);
    ASSERT_EQ(mApi->AddSubscribeSignal(id, {{key, ""}}), 0);
    ResetNotifyState();
    ASSERT_EQ(mApi->SetSignalValue(key, before), 0);
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCount, 1));
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, 1));
    EXPECT_TRUE(HasRecord(CopyNotifyRecords(false), key, before));

    ASSERT_EQ(mApi->DelSubscribeSignal(id, {{key, ""}}), 0);
    ASSERT_EQ(mApi->SetSignalValue(key, after), 0);
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCount, 2));
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, 2));
    EXPECT_TRUE(HasRecord(CopyNotifyRecords(false), key, after));

    ASSERT_EQ(mApi->DelSubscribeSignal(id, {{"", ""}}), 0);
    ASSERT_EQ(mApi->SetSignalValue(key, removed), 0);
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, 2));
    EXPECT_FALSE(HasRecord(CopyNotifyRecords(false), key, removed));
    EXPECT_EQ(mApi->UnsubscribeSignals(id), 0);
}

// 用例说明：仅通过 add 增加的 key，在 del 后再次 set 不应再收到回调。
TEST_F(External_SignalBusInterface, AddThenDeleteKeyStopsNotify) {
    const std::string baseKey = "add_del_stop_base";
    const std::string key = "hello";
    const std::vector<uint8_t> valueBefore{0x31};
    const std::vector<uint8_t> valueAfter{0x32};

    uint64_t id = 0;
    ASSERT_EQ(mApi->SubscribeSignals({baseKey}, OnSignalEventCallback, id), 0);

    ResetNotifyState();
    ASSERT_EQ(mApi->SetSignalValue(key, valueBefore), 0);
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, 0));

    ASSERT_EQ(mApi->AddSubscribeSignal(id, {{key, ""}}), 0);
    ASSERT_EQ(mApi->SetSignalValue(key, valueBefore), 0);
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCount, 1));
    EXPECT_TRUE(HasRecord(CopyNotifyRecords(false), key, valueBefore));

    ASSERT_EQ(mApi->DelSubscribeSignal(id, {{key, ""}}), 0);
    ResetNotifyState();
    ASSERT_EQ(mApi->SetSignalValue(key, valueAfter), 0);
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, 0));
    EXPECT_FALSE(HasRecord(CopyNotifyRecords(false), key, valueAfter));

    EXPECT_EQ(mApi->UnsubscribeSignals(id), 0);
}

// 用例说明：若基础规则是默认 channel 全量订阅，则 del 单 key 后该 key 仍会被全量规则命中。
TEST_F(External_SignalBusInterface, ChannelAllBaseStillReceivesAfterDeleteKey) {
    const std::string key = "hello";
    const std::vector<uint8_t> value1{0x41};
    const std::vector<uint8_t> value2{0x42};

    uint64_t id = 0;
    ASSERT_EQ(mApi->SubscribeSignals({}, OnSignalEventCallback, id, {""}), 0);
    ASSERT_EQ(mApi->AddSubscribeSignal(id, {{key, ""}}), 0);

    ResetNotifyState();
    ASSERT_EQ(mApi->SetSignalValue(key, value1), 0);
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCount, 1));

    ASSERT_EQ(mApi->DelSubscribeSignal(id, {{key, ""}}), 0);
    ASSERT_EQ(mApi->SetSignalValue(key, value2), 0);
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCount, 2));

    std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
    ASSERT_EQ(records.size(), 2U);
    EXPECT_TRUE(HasRecord(records, key, value1));
    EXPECT_TRUE(HasRecord(records, key, value2));

    EXPECT_EQ(mApi->UnsubscribeSignals(id), 0);
}

// 用例说明：同一订阅者命中多条重叠规则时，同一次 Set 只能回调一次，且 key/value 精确匹配。
TEST_F(External_SignalBusInterface, OverlappingRulesNotifyExactlyOnce) {
    const std::string key = "overlap_once_key";
    const std::vector<uint8_t> value{0xA1, 0xA2, 0xA3};

    uint64_t id = 0;
    ASSERT_EQ(mApi->SubscribeSignals({}, OnSignalEventCallback, id, {""}), 0);
    ASSERT_EQ(mApi->AddSubscribeSignal(id, {{key, ""}}), 0);

    ResetNotifyState();
    ASSERT_EQ(mApi->SetSignalValue(key, value), 0);

    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCount, 1));
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, 1));

    std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
    ASSERT_EQ(records.size(), 1U);
    EXPECT_EQ(records[0].channel, "");
    EXPECT_EQ(records[0].key, key);
    EXPECT_EQ(records[0].value, value);

    EXPECT_EQ(mApi->UnsubscribeSignals(id), 0);
}

// 用例说明：批量订阅/退订在三类作用域下可稳定工作，返回 subscriptionId 可用于注销。
TEST_F(External_SignalBusInterface, SubscribeUnsubscribeScopes) {
    std::vector<std::string> keys;
    keys.push_back("scope_key_a");
    keys.push_back("scope_key_b");

    std::vector<std::string> channels;
    channels.push_back("ext_channel_a");
    channels.push_back("ext_channel_b");

    uint64_t idChannelKey = 0;
    ASSERT_EQ(mApi->SubscribeSignals(keys, OnSignalEventCallback, idChannelKey, channels, NOTIFY_TRIGGER_UPDATE, false), 0);
    EXPECT_NE(idChannelKey, 0U);
    EXPECT_EQ(mApi->UnsubscribeSignals(idChannelKey), 0);

    uint64_t idKeyGlobal = 0;
    ASSERT_EQ(mApi->SubscribeSignals(keys, OnSignalEventCallback, idKeyGlobal), 0);
    EXPECT_NE(idKeyGlobal, 0U);
    EXPECT_EQ(mApi->UnsubscribeSignals(idKeyGlobal), 0);

    std::vector<std::string> noKeys;
    uint64_t idChannelAll = 0;
    ASSERT_EQ(mApi->SubscribeSignals(noKeys, OnSignalEventCallback, idChannelAll, channels, NOTIFY_TRIGGER_UPDATE, false), 0);
    EXPECT_NE(idChannelAll, 0U);
    EXPECT_EQ(mApi->UnsubscribeSignals(idChannelAll), 0);
}

// 用例说明：CHANGE 触发模式首次订阅仍应收到当前值，且只返回本次 channel-key 范围。
TEST_F(External_SignalBusInterface, SubscribeSnapshotMatchesChannelKeyAndChangeTrigger) {
    const std::string channel = "snap_ck";
    const std::string otherChannel = "snap_ck_x";
    const std::string keyA = "snapshot_ck_key_a";
    const std::string keyB = "snapshot_ck_key_b";
    const std::string otherKey = "snapshot_ck_other_key";
    const std::vector<uint8_t> valueA{0x11};
    const std::vector<uint8_t> valueB{0x22, 0x23};

    ASSERT_EQ(mApi->SetSignalValue(keyA, valueA, channel), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyB, valueB, channel), 0);
    ASSERT_EQ(mApi->SetSignalValue(otherKey, {0x33}, channel), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyA, {0x44}, otherChannel), 0);
    ResetNotifyState();

    uint64_t subscriptionId = 0;
    ASSERT_EQ(mApi->SubscribeSignals({keyA, keyB},
                                     OnSignalEventCallback,
                                     subscriptionId,
                                     {channel},
                                     NOTIFY_TRIGGER_CHANGE,
                                     true),
              0);
    ASSERT_NE(subscriptionId, 0U);
    EXPECT_TRUE(WaitNotifyCountExact(gNotifyCount, 2));

    std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
    ASSERT_EQ(records.size(), 2U);
    EXPECT_TRUE(HasChannelRecord(records, channel, keyA, valueA));
    EXPECT_TRUE(HasChannelRecord(records, channel, keyB, valueB));
    EXPECT_FALSE(HasChannelRecord(records, channel, otherKey, {0x33}));
    EXPECT_FALSE(HasChannelRecord(records, otherChannel, keyA, {0x44}));

    EXPECT_EQ(mApi->UnsubscribeSignals(subscriptionId), 0);
}

// 用例说明：仅传 keys 时快照跨所有 channel，但不包含未订阅 key。
TEST_F(External_SignalBusInterface, SubscribeSnapshotMatchesKeyOnlyAcrossChannels) {
    const std::string key = "snapshot_key_global";
    const std::string otherKey = "snap_kg_other";
    const std::string channelA = "snap_key_a";
    const std::string channelB = "snap_key_b";
    const std::vector<uint8_t> valueA{0x51};
    const std::vector<uint8_t> valueB{0x52, 0x53};

    ASSERT_EQ(mApi->SetSignalValue(key, valueA, channelA), 0);
    ASSERT_EQ(mApi->SetSignalValue(key, valueB, channelB), 0);
    ASSERT_EQ(mApi->SetSignalValue(otherKey, {0x54}, channelA), 0);
    ResetNotifyState();

    uint64_t subscriptionId = 0;
    ASSERT_EQ(mApi->SubscribeSignals({key}, OnSignalEventCallback, subscriptionId,
                                     {}, NOTIFY_TRIGGER_UPDATE, true), 0);
    ASSERT_NE(subscriptionId, 0U);
    EXPECT_TRUE(WaitNotifyCountExact(gNotifyCount, 2));

    std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
    ASSERT_EQ(records.size(), 2U);
    EXPECT_TRUE(HasChannelRecord(records, channelA, key, valueA));
    EXPECT_TRUE(HasChannelRecord(records, channelB, key, valueB));
    EXPECT_FALSE(HasRecord(records, otherKey, {0x54}));

    EXPECT_EQ(mApi->UnsubscribeSignals(subscriptionId), 0);
}

// 用例说明：仅传 channels 时快照包含指定 channel 的所有 key，不包含其他 channel。
TEST_F(External_SignalBusInterface, SubscribeSnapshotMatchesChannelOnly) {
    const std::string channelA = "snap_ch_a";
    const std::string channelB = "snap_ch_b";
    const std::string otherChannel = "snap_ch_x";
    const std::string keyA = "snapshot_channel_key_a";
    const std::string keyB = "snapshot_channel_key_b";
    const std::string keyC = "snapshot_channel_key_c";
    const std::vector<uint8_t> valueA{0x61};
    const std::vector<uint8_t> valueB{0x62, 0x63};
    const std::vector<uint8_t> valueC{0x64};

    ASSERT_EQ(mApi->SetSignalValue(keyA, valueA, channelA), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyB, valueB, channelA), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyC, valueC, channelB), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyA, {0x65}, otherChannel), 0);
    ResetNotifyState();

    uint64_t subscriptionId = 0;
    ASSERT_EQ(mApi->SubscribeSignals({}, OnSignalEventCallback, subscriptionId,
                                     {channelA, channelB}, NOTIFY_TRIGGER_UPDATE, true), 0);
    ASSERT_NE(subscriptionId, 0U);
    EXPECT_TRUE(WaitNotifyCountExact(gNotifyCount, 3));

    std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
    ASSERT_EQ(records.size(), 3U);
    EXPECT_TRUE(HasChannelRecord(records, channelA, keyA, valueA));
    EXPECT_TRUE(HasChannelRecord(records, channelA, keyB, valueB));
    EXPECT_TRUE(HasChannelRecord(records, channelB, keyC, valueC));
    EXPECT_FALSE(HasChannelRecord(records, otherChannel, keyA, {0x65}));

    EXPECT_EQ(mApi->UnsubscribeSignals(subscriptionId), 0);
}

// 用例说明：withSnapshot=false 不回放已有值，但订阅建立后的 set 仍正常通知。
TEST_F(External_SignalBusInterface, SubscribeWithoutSnapshotDoesNotReplay) {
    const std::string key = "snapshot_disabled_key";
    const std::vector<uint8_t> oldValue{0x71};
    const std::vector<uint8_t> newValue{0x72};
    ASSERT_EQ(mApi->SetSignalValue(key, oldValue), 0);
    ResetNotifyState();

    uint64_t subscriptionId = 0;
    ASSERT_EQ(mApi->SubscribeSignals({key}, OnSignalEventCallback, subscriptionId,
                                     {}, NOTIFY_TRIGGER_UPDATE, false), 0);
    ASSERT_NE(subscriptionId, 0U);
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, 0));

    ASSERT_EQ(mApi->SetSignalValue(key, newValue), 0);
    EXPECT_TRUE(WaitNotifyCountExact(gNotifyCount, 1));
    std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
    ASSERT_EQ(records.size(), 1U);
    EXPECT_TRUE(HasRecord(records, key, newValue));

    EXPECT_EQ(mApi->UnsubscribeSignals(subscriptionId), 0);
}

// 用例说明：增量订阅快照只返回新增规则命中的值，重复新增范围不重复回调。
TEST_F(External_SignalBusInterface, AddSubscribeSnapshotOnlyAddedScope) {
    const std::string channel = "snap_add";
    const std::string otherChannel = "snap_add_x";
    const std::string oldKey = "snapshot_add_old_key";
    const std::string addedKey = "snapshot_add_new_key";
    const std::vector<uint8_t> oldValue{0x81};
    const std::vector<uint8_t> addedValue{0x82, 0x83};

    ASSERT_EQ(mApi->SetSignalValue(oldKey, oldValue, channel), 0);
    ASSERT_EQ(mApi->SetSignalValue(addedKey, addedValue, channel), 0);
    ASSERT_EQ(mApi->SetSignalValue(addedKey, {0x84}, otherChannel), 0);
    ResetNotifyState();

    uint64_t subscriptionId = 0;
    ASSERT_EQ(mApi->SubscribeSignals({oldKey}, OnSignalEventCallback, subscriptionId), 0);
    ASSERT_NE(subscriptionId, 0U);
    ASSERT_EQ(mApi->AddSubscribeSignal(subscriptionId,
                                       {{addedKey, channel}, {addedKey, channel}},
                                       NOTIFY_TRIGGER_CHANGE,
                                       true), 0);
    EXPECT_TRUE(WaitNotifyCountExact(gNotifyCount, 1));

    std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
    ASSERT_EQ(records.size(), 1U);
    EXPECT_TRUE(HasChannelRecord(records, channel, addedKey, addedValue));
    EXPECT_FALSE(HasChannelRecord(records, channel, oldKey, oldValue));
    EXPECT_FALSE(HasChannelRecord(records, otherChannel, addedKey, {0x84}));

    EXPECT_EQ(mApi->UnsubscribeSignals(subscriptionId), 0);
}

// 用例说明：Add 的空 channel 表示 key-global，空 key 表示 channel 全量，重叠信号只回调一次。
TEST_F(External_SignalBusInterface, AddSubscribeSnapshotMatchesKeyAndChannelScopes) {
    const std::string channel = "snap_scope";
    const std::string otherChannel = "snap_scope_x";
    const std::string keyA = "snap_add_key_a";
    const std::string keyB = "snap_add_key_b";
    const std::vector<uint8_t> valueA{0x91};
    const std::vector<uint8_t> valueB{0x92};
    const std::vector<uint8_t> valueOther{0x93};

    ASSERT_EQ(mApi->SetSignalValue(keyA, valueA, channel), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyB, valueB, channel), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyA, valueOther, otherChannel), 0);
    ResetNotifyState();

    uint64_t subscriptionId = 0;
    ASSERT_EQ(mApi->SubscribeSignals({"snap_scope_base"},
                                     OnSignalEventCallback,
                                     subscriptionId), 0);
    ASSERT_NE(subscriptionId, 0U);
    ASSERT_EQ(mApi->AddSubscribeSignal(subscriptionId,
                                       {{keyA, ""}, {"", channel}},
                                       NOTIFY_TRIGGER_UPDATE,
                                       true),
              0);
    EXPECT_TRUE(WaitNotifyCountExact(gNotifyCount, 3));

    std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
    ASSERT_EQ(records.size(), 3U);
    EXPECT_TRUE(HasChannelRecord(records, channel, keyA, valueA));
    EXPECT_TRUE(HasChannelRecord(records, channel, keyB, valueB));
    EXPECT_TRUE(HasChannelRecord(records, otherChannel, keyA, valueOther));

    EXPECT_EQ(mApi->UnsubscribeSignals(subscriptionId), 0);
}

// 用例说明：Add 的 withSnapshot=false 不回放已有值，但新增规则仍接收后续更新。
TEST_F(External_SignalBusInterface, AddSubscribeWithoutSnapshotDoesNotReplay) {
    const std::string baseKey = "snap_add_base";
    const std::string addedKey = "snap_add_new";
    const std::vector<uint8_t> oldValue{0xA1};
    const std::vector<uint8_t> newValue{0xA2};
    ASSERT_EQ(mApi->SetSignalValue(addedKey, oldValue), 0);
    ResetNotifyState();

    uint64_t subscriptionId = 0;
    ASSERT_EQ(mApi->SubscribeSignals({baseKey}, OnSignalEventCallback, subscriptionId), 0);
    ASSERT_NE(subscriptionId, 0U);
    ASSERT_EQ(mApi->AddSubscribeSignal(subscriptionId,
                                       {{addedKey, ""}},
                                       NOTIFY_TRIGGER_UPDATE,
                                       false),
              0);
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, 0));

    ASSERT_EQ(mApi->SetSignalValue(addedKey, newValue), 0);
    EXPECT_TRUE(WaitNotifyCountExact(gNotifyCount, 1));
    std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
    ASSERT_EQ(records.size(), 1U);
    EXPECT_TRUE(HasRecord(records, addedKey, newValue));

    EXPECT_EQ(mApi->UnsubscribeSignals(subscriptionId), 0);
}

// 用例说明：省略 withSnapshot 时默认不回放 Subscribe/Add 前已有的值，后续更新仍通知。
TEST_F(External_SignalBusInterface, DefaultSnapshotOptionsDoNotReplay) {
    const std::string subscribedKey = "snap_default_sub";
    const std::string addedKey = "snapshot_default_added";
    const std::vector<uint8_t> oldValue{0xB1};
    const std::vector<uint8_t> newValue{0xB2};
    ASSERT_EQ(mApi->SetSignalValue(subscribedKey, oldValue), 0);
    ASSERT_EQ(mApi->SetSignalValue(addedKey, oldValue), 0);
    ResetNotifyState();

    uint64_t subscriptionId = 0;
    ASSERT_EQ(mApi->SubscribeSignals({subscribedKey}, OnSignalEventCallback, subscriptionId), 0);
    ASSERT_NE(subscriptionId, 0U);
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, 0));

    ASSERT_EQ(mApi->AddSubscribeSignal(subscriptionId, {{addedKey, ""}}), 0);
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, 0));

    ASSERT_EQ(mApi->SetSignalValue(subscribedKey, newValue), 0);
    ASSERT_EQ(mApi->SetSignalValue(addedKey, newValue), 0);
    EXPECT_TRUE(WaitNotifyCountExact(gNotifyCount, 2));

    std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
    ASSERT_EQ(records.size(), 2U);
    EXPECT_TRUE(HasRecord(records, subscribedKey, newValue));
    EXPECT_TRUE(HasRecord(records, addedKey, newValue));
    EXPECT_FALSE(HasRecord(records, subscribedKey, oldValue));
    EXPECT_FALSE(HasRecord(records, addedKey, oldValue));

    EXPECT_EQ(mApi->UnsubscribeSignals(subscriptionId), 0);
}

// 用例说明：订阅后写入匹配 key 可收到通知，若当前环境不提供事件推送则跳过。
TEST_F(External_SignalBusInterface, NotifyOnMatchedUpdate) {
    const std::string key = "notify_update_key";
    std::vector<std::string> keys;
    keys.push_back(key);

    uint64_t subscriptionId = 0;
    ASSERT_EQ(mApi->SubscribeSignals(keys, OnSignalEventCallback, subscriptionId, {}, NOTIFY_TRIGGER_UPDATE, false), 0);
    ASSERT_NE(subscriptionId, 0U);

    ResetNotifyState();
    std::vector<uint8_t> value;
    value.push_back(0x88);
    value.push_back(0x99);
    ASSERT_EQ(mApi->SetSignalValue(key, value), 0);

    bool notified = false;
    {
        std::unique_lock<std::mutex> lock(gNotifyMutex);
        notified = gNotifyCv.wait_for(lock,
                                      std::chrono::milliseconds(1000),
                                      []() { return gNotifyCount.load() > 0; });
    }

    EXPECT_EQ(mApi->UnsubscribeSignals(subscriptionId), 0);

    {
        std::lock_guard<std::mutex> notifyLock(gNotifyMutex);
        EXPECT_EQ(gLastKey, key);
        EXPECT_EQ(gLastValue, value);
    }
    EXPECT_TRUE(notified);
}

// 用例说明：按 key 全局订阅时，连续设置多个 key，只应收到订阅 key 的回调。
TEST_F(External_SignalBusInterface, KeyGlobalFiltersKeys) {
    const std::string keyA = "kg_sub_key_a";
    const std::string keyB = "kg_sub_key_b";
    const std::string keyX = "kg_other_key_x";
    const std::string keyY = "kg_other_key_y";

    std::vector<std::string> keys;
    keys.push_back(keyA);
    keys.push_back(keyB);

    uint64_t subscriptionId = 0;
    ASSERT_EQ(mApi->SubscribeSignals(keys, OnSignalEventCallback, subscriptionId), 0);
    ASSERT_NE(subscriptionId, 0U);

    ResetNotifyState();
    const std::vector<uint8_t> valueA{0x10, 0x11};
    const std::vector<uint8_t> valueB{0x20, 0x21};
    const std::vector<uint8_t> valueX{0x30};
    const std::vector<uint8_t> valueY{0x40};

    ASSERT_EQ(mApi->SetSignalValue(keyX, valueX), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyA, valueA), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyY, valueY), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyB, valueB), 0);

    EXPECT_TRUE(WaitNotifyCountExact(gNotifyCount, 2));
    int32_t finalCount = gNotifyCount.load();
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, finalCount));

    std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
    EXPECT_EQ(records.size(), 2U);
    EXPECT_TRUE(HasRecord(records, keyA, valueA));
    EXPECT_TRUE(HasRecord(records, keyB, valueB));

    EXPECT_EQ(mApi->UnsubscribeSignals(subscriptionId), 0);
}

// 用例说明：按 channel+key 订阅（空 channel）时，仅匹配订阅 key 回调。
TEST_F(External_SignalBusInterface, ChannelKeyFiltersKeys) {
    const std::string keyA = "ck_sub_key_a";
    const std::string keyB = "ck_sub_key_b";
    const std::string keyX = "ck_other_key_x";

    std::vector<std::string> keys;
    keys.push_back(keyA);
    keys.push_back(keyB);
    std::vector<std::string> channels;
    channels.push_back("");

    uint64_t subscriptionId = 0;
    ASSERT_EQ(mApi->SubscribeSignals(keys, OnSignalEventCallback, subscriptionId, channels, NOTIFY_TRIGGER_UPDATE, false), 0);
    ASSERT_NE(subscriptionId, 0U);

    ResetNotifyState();
    const std::vector<uint8_t> valueA{0x51};
    const std::vector<uint8_t> valueB{0x52, 0x53};
    const std::vector<uint8_t> valueX{0x54};

    ASSERT_EQ(mApi->SetSignalValue(keyX, valueX), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyA, valueA), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyB, valueB), 0);

    EXPECT_TRUE(WaitNotifyCountExact(gNotifyCount, 2));
    int32_t finalCount = gNotifyCount.load();
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, finalCount));

    std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
    EXPECT_EQ(records.size(), 2U);
    EXPECT_TRUE(HasRecord(records, keyA, valueA));
    EXPECT_TRUE(HasRecord(records, keyB, valueB));
    for (const SNotifyRecord& record : records) {
        EXPECT_TRUE(record.channel.empty());
    }

    EXPECT_EQ(mApi->UnsubscribeSignals(subscriptionId), 0);
}

// 用例说明：同 key 订阅到不同 channel 时，修改默认 channel 的 key 不应串报到其他 channel。
TEST_F(External_SignalBusInterface, ChannelKeyNoCrossReportSameKey) {
    const std::string key = "ch_isolate_same_key";
    const std::vector<uint8_t> value{0x5A, 0x5B};

    uint64_t idDefaultChannel = 0;
    std::vector<std::string> keys;
    keys.push_back(key);
    std::vector<std::string> defaultChannel;
    defaultChannel.push_back("");
    ASSERT_EQ(mApi->SubscribeSignals(keys,
                                     OnSignalEventCallback,
                                     idDefaultChannel,
                                     defaultChannel,
                                     NOTIFY_TRIGGER_UPDATE,
                                     false),
              0);
    ASSERT_NE(idDefaultChannel, 0U);

    uint64_t idOtherChannel = 0;
    std::vector<std::string> otherChannel;
    otherChannel.push_back("iso_other");
    ASSERT_EQ(mApi->SubscribeSignals(keys,
                                     OnSignalAltCallback,
                                     idOtherChannel,
                                     otherChannel,
                                     NOTIFY_TRIGGER_UPDATE,
                                     false),
              0);
    ASSERT_NE(idOtherChannel, 0U);

    ResetNotifyState();
    ASSERT_EQ(mApi->SetSignalValue(key, value), 0);

    EXPECT_TRUE(WaitNotifyCountExact(gNotifyCount, 1));
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCountAlt, 0));

    std::vector<SNotifyRecord> recordsDefault = CopyNotifyRecords(false);
    EXPECT_EQ(recordsDefault.size(), 1U);
    EXPECT_TRUE(HasRecord(recordsDefault, key, value));
    EXPECT_TRUE(recordsDefault[0].channel.empty());

    std::vector<SNotifyRecord> recordsOther = CopyNotifyRecords(true);
    EXPECT_EQ(recordsOther.size(), 0U);

    EXPECT_EQ(mApi->UnsubscribeSignals(idDefaultChannel), 0);
    EXPECT_EQ(mApi->UnsubscribeSignals(idOtherChannel), 0);
}

// 用例说明：channel-all 订阅应只覆盖各自 channel，默认 channel 数据不应串报到其他 channel-all 订阅。
TEST_F(External_SignalBusInterface, ChannelAllNoCrossReport) {
    const std::string keyA = "ch_all_iso_key_a";
    const std::string keyB = "ch_all_iso_key_b";
    const std::vector<uint8_t> valueA{0x6A};
    const std::vector<uint8_t> valueB{0x6B};

    std::vector<std::string> noKeys;
    uint64_t idDefaultChannelAll = 0;
    std::vector<std::string> defaultChannel;
    defaultChannel.push_back("");
    ASSERT_EQ(mApi->SubscribeSignals(noKeys,
                                     OnSignalEventCallback,
                                     idDefaultChannelAll,
                                     defaultChannel,
                                     NOTIFY_TRIGGER_UPDATE,
                                     false),
              0);
    ASSERT_NE(idDefaultChannelAll, 0U);

    uint64_t idOtherChannelAll = 0;
    std::vector<std::string> otherChannel;
    otherChannel.push_back("all_other");
    ASSERT_EQ(mApi->SubscribeSignals(noKeys,
                                     OnSignalAltCallback,
                                     idOtherChannelAll,
                                     otherChannel,
                                     NOTIFY_TRIGGER_UPDATE,
                                     false),
              0);
    ASSERT_NE(idOtherChannelAll, 0U);

    ResetNotifyState();
    ASSERT_EQ(mApi->SetSignalValue(keyA, valueA), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyB, valueB), 0);

    EXPECT_TRUE(WaitNotifyCountExact(gNotifyCount, 2));
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCountAlt, 0));

    std::vector<SNotifyRecord> recordsDefault = CopyNotifyRecords(false);
    EXPECT_EQ(recordsDefault.size(), 2U);
    EXPECT_TRUE(HasRecord(recordsDefault, keyA, valueA));
    EXPECT_TRUE(HasRecord(recordsDefault, keyB, valueB));

    std::vector<SNotifyRecord> recordsOther = CopyNotifyRecords(true);
    EXPECT_EQ(recordsOther.size(), 0U);

    EXPECT_EQ(mApi->UnsubscribeSignals(idDefaultChannelAll), 0);
    EXPECT_EQ(mApi->UnsubscribeSignals(idOtherChannelAll), 0);
}

// 用例说明：key-global 与 channel+key 组合订阅同 key 时，默认 channel 更新仅命中 key-global，不应串报到其他 channel+key。
TEST_F(External_SignalBusInterface, KeyGlobalAndChannelKeyNoCrossReport) {
    const std::string key = "kg_ck_iso_same_key";
    const std::vector<uint8_t> value{0x7A, 0x7B};

    uint64_t idKeyGlobal = 0;
    std::vector<std::string> keys;
    keys.push_back(key);
    ASSERT_EQ(mApi->SubscribeSignals(keys, OnSignalEventCallback, idKeyGlobal), 0);
    ASSERT_NE(idKeyGlobal, 0U);

    uint64_t idOtherChannelKey = 0;
    std::vector<std::string> channels;
    channels.push_back("kgck_other");
    ASSERT_EQ(mApi->SubscribeSignals(keys,
                                     OnSignalAltCallback,
                                     idOtherChannelKey,
                                     channels,
                                     NOTIFY_TRIGGER_UPDATE,
                                     false),
              0);
    ASSERT_NE(idOtherChannelKey, 0U);

    ResetNotifyState();
    ASSERT_EQ(mApi->SetSignalValue(key, value), 0);

    EXPECT_TRUE(WaitNotifyCountExact(gNotifyCount, 1));
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCountAlt, 0));

    std::vector<SNotifyRecord> recordsGlobal = CopyNotifyRecords(false);
    EXPECT_EQ(recordsGlobal.size(), 1U);
    EXPECT_TRUE(HasRecord(recordsGlobal, key, value));

    std::vector<SNotifyRecord> recordsOther = CopyNotifyRecords(true);
    EXPECT_EQ(recordsOther.size(), 0U);

    EXPECT_EQ(mApi->UnsubscribeSignals(idKeyGlobal), 0);
    EXPECT_EQ(mApi->UnsubscribeSignals(idOtherChannelKey), 0);
}

// 用例说明：按 channel 全量订阅（空 channel）时，应接收该 channel 下所有 key 更新。
TEST_F(External_SignalBusInterface, ChannelAllReceivesAllKeys) {
    const std::string keyA = "ca_key_a";
    const std::string keyB = "ca_key_b";
    const std::string keyC = "ca_key_c";

    std::vector<std::string> channels;
    channels.push_back("");

    uint64_t subscriptionId = 0;
    std::vector<std::string> keys;
    ASSERT_EQ(mApi->SubscribeSignals(keys, OnSignalEventCallback, subscriptionId, channels, NOTIFY_TRIGGER_UPDATE, false), 0);
    ASSERT_NE(subscriptionId, 0U);

    ResetNotifyState();
    const std::vector<uint8_t> valueA{0x61};
    const std::vector<uint8_t> valueB{0x62, 0x63};
    const std::vector<uint8_t> valueC{0x64, 0x65, 0x66};

    ASSERT_EQ(mApi->SetSignalValue(keyA, valueA), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyB, valueB), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyC, valueC), 0);

    EXPECT_TRUE(WaitNotifyCountExact(gNotifyCount, 3));
    int32_t finalCount = gNotifyCount.load();
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, finalCount));

    std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
    EXPECT_EQ(records.size(), 3U);
    EXPECT_TRUE(HasRecord(records, keyA, valueA));
    EXPECT_TRUE(HasRecord(records, keyB, valueB));
    EXPECT_TRUE(HasRecord(records, keyC, valueC));

    EXPECT_EQ(mApi->UnsubscribeSignals(subscriptionId), 0);
}

// 用例说明：CHANGE 触发模式下，重复设置相同值不应重复回调，值变化才通知。
TEST_F(External_SignalBusInterface, ChangeTriggerNotifyOnChange) {
    const std::string key = "change_trigger_key";
    std::vector<std::string> keys;
    keys.push_back(key);

    uint64_t subscriptionId = 0;
    ASSERT_EQ(mApi->SubscribeSignals(keys,
                                     OnSignalEventCallback,
                                     subscriptionId,
                                     {},
                                     NOTIFY_TRIGGER_CHANGE,
                                     false),
              0);
    ASSERT_NE(subscriptionId, 0U);

    ResetNotifyState();
    const std::vector<uint8_t> value1{0x71, 0x72};
    const std::vector<uint8_t> value2{0x73, 0x74};

    ASSERT_EQ(mApi->SetSignalValue(key, value1), 0);
    ASSERT_EQ(mApi->SetSignalValue(key, value1), 0);
    ASSERT_EQ(mApi->SetSignalValue(key, value2), 0);

    EXPECT_TRUE(WaitNotifyCountExact(gNotifyCount, 2));
    int32_t finalCount = gNotifyCount.load();
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, finalCount));

    std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
    EXPECT_EQ(records.size(), 2U);
    EXPECT_TRUE(HasRecord(records, key, value1));
    EXPECT_TRUE(HasRecord(records, key, value2));

    EXPECT_EQ(mApi->UnsubscribeSignals(subscriptionId), 0);
}

// 用例说明：多回调并行订阅时，各自只接收命中自身订阅范围的数据。
TEST_F(External_SignalBusInterface, MultiCallbackOwnKeysOnly) {
    const std::string keyA = "multi_cb_key_a";
    const std::string keyB = "multi_cb_key_b";
    const std::string keyC = "multi_cb_key_c";
    const std::string keyX = "multi_cb_key_x";

    uint64_t subscriptionIdA = 0;
    std::vector<std::string> keysA;
    keysA.push_back(keyA);
    ASSERT_EQ(mApi->SubscribeSignals(keysA, OnSignalEventCallback, subscriptionIdA), 0);
    ASSERT_NE(subscriptionIdA, 0U);

    uint64_t subscriptionIdB = 0;
    std::vector<std::string> keysB;
    keysB.push_back(keyB);
    keysB.push_back(keyC);
    ASSERT_EQ(mApi->SubscribeSignals(keysB, OnSignalAltCallback, subscriptionIdB), 0);
    ASSERT_NE(subscriptionIdB, 0U);

    ResetNotifyState();
    const std::vector<uint8_t> valueA{0x81};
    const std::vector<uint8_t> valueB{0x82};
    const std::vector<uint8_t> valueC{0x83};
    const std::vector<uint8_t> valueX{0x84};

    ASSERT_EQ(mApi->SetSignalValue(keyA, valueA), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyB, valueB), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyX, valueX), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyC, valueC), 0);

    EXPECT_TRUE(WaitNotifyCountExact(gNotifyCount, 1));
    EXPECT_TRUE(WaitNotifyCountExact(gNotifyCountAlt, 2));
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, gNotifyCount.load()));
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCountAlt, gNotifyCountAlt.load()));

    std::vector<SNotifyRecord> recordsA = CopyNotifyRecords(false);
    EXPECT_EQ(recordsA.size(), 1U);
    EXPECT_TRUE(HasRecord(recordsA, keyA, valueA));

    std::vector<SNotifyRecord> recordsB = CopyNotifyRecords(true);
    EXPECT_EQ(recordsB.size(), 2U);
    EXPECT_TRUE(HasRecord(recordsB, keyB, valueB));
    EXPECT_TRUE(HasRecord(recordsB, keyC, valueC));

    EXPECT_EQ(mApi->UnsubscribeSignals(subscriptionIdA), 0);
    EXPECT_EQ(mApi->UnsubscribeSignals(subscriptionIdB), 0);
}

// 用例说明：不同订阅作用域并行生效时，各回调都应收到各自范围内的更新。
TEST_F(External_SignalBusInterface, MixedScopeParallelSubscribe) {
    const std::string keyA = "mix_scope_key_a";
    const std::string keyB = "mix_scope_key_b";
    const std::string keyX = "mix_scope_key_x";

    std::vector<std::string> keysA;
    keysA.push_back(keyA);
    keysA.push_back(keyB);
    uint64_t idKeyGlobal = 0;
    ASSERT_EQ(mApi->SubscribeSignals(keysA, OnSignalEventCallback, idKeyGlobal), 0);
    ASSERT_NE(idKeyGlobal, 0U);

    std::vector<std::string> channels;
    channels.push_back("");
    std::vector<std::string> noKeys;
    uint64_t idChannelAll = 0;
    ASSERT_EQ(mApi->SubscribeSignals(noKeys,
                                     OnSignalAltCallback,
                                     idChannelAll,
                                     channels,
                                     NOTIFY_TRIGGER_UPDATE,
                                     false),
              0);
    ASSERT_NE(idChannelAll, 0U);

    ResetNotifyState();
    const std::vector<uint8_t> valueA{0x91};
    const std::vector<uint8_t> valueB{0x92};
    const std::vector<uint8_t> valueX{0x93};

    ASSERT_EQ(mApi->SetSignalValue(keyA, valueA), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyB, valueB), 0);
    ASSERT_EQ(mApi->SetSignalValue(keyX, valueX), 0);

    EXPECT_TRUE(WaitNotifyCountExact(gNotifyCount, 2));
    EXPECT_TRUE(WaitNotifyCountExact(gNotifyCountAlt, 3));
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, gNotifyCount.load()));
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCountAlt, gNotifyCountAlt.load()));

    std::vector<SNotifyRecord> recordsGlobal = CopyNotifyRecords(false);
    EXPECT_EQ(recordsGlobal.size(), 2U);
    EXPECT_TRUE(HasRecord(recordsGlobal, keyA, valueA));
    EXPECT_TRUE(HasRecord(recordsGlobal, keyB, valueB));

    std::vector<SNotifyRecord> recordsChannelAll = CopyNotifyRecords(true);
    EXPECT_EQ(recordsChannelAll.size(), 3U);
    EXPECT_TRUE(HasRecord(recordsChannelAll, keyA, valueA));
    EXPECT_TRUE(HasRecord(recordsChannelAll, keyB, valueB));
    EXPECT_TRUE(HasRecord(recordsChannelAll, keyX, valueX));

    EXPECT_EQ(mApi->UnsubscribeSignals(idKeyGlobal), 0);
    EXPECT_EQ(mApi->UnsubscribeSignals(idChannelAll), 0);
}

// 用例说明：同一订阅重复 add 同一 key 时，单次 set 仍只能收到一次回调。
TEST_F(External_SignalBusInterface, DuplicateAddSameKeyNotifyOnce) {
    const std::string baseKey = "dup_add_base_key";
    const std::string key = "dup_add_target_key";
    const std::vector<uint8_t> value{0xA6, 0xA7};

    uint64_t id = 0;
    ASSERT_EQ(mApi->SubscribeSignals({baseKey}, OnSignalEventCallback, id), 0);
    ASSERT_EQ(mApi->AddSubscribeSignal(id, {{key, ""}}), 0);
    ASSERT_EQ(mApi->AddSubscribeSignal(id, {{key, ""}}), 0);

    ResetNotifyState();
    ASSERT_EQ(mApi->SetSignalValue(key, value), 0);
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCount, 1));

    std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
    ASSERT_EQ(records.size(), 1U);
    EXPECT_EQ(CountExactRecords(records, "", key, value), 1);

    EXPECT_EQ(mApi->UnsubscribeSignals(id), 0);
}

// 用例说明：两个订阅即使绑定同一回调函数，单次 set 也应各自触发一次。
TEST_F(External_SignalBusInterface, SameCallbackDifferentSubscriptionsReceiveTwice) {
    const std::string key = "same_cb_key";
    const std::vector<uint8_t> value{0xB1, 0xB2};

    uint64_t idA = 0;
    uint64_t idB = 0;
    ASSERT_EQ(mApi->SubscribeSignals({key}, OnSignalEventCallback, idA), 0);
    ASSERT_EQ(mApi->SubscribeSignals({key}, OnSignalEventCallback, idB), 0);

    ResetNotifyState();
    ASSERT_EQ(mApi->SetSignalValue(key, value), 0);
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCount, 2));

    std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
    ASSERT_EQ(records.size(), 2U);
    EXPECT_EQ(CountExactRecords(records, "", key, value), 2);

    EXPECT_EQ(mApi->UnsubscribeSignals(idA), 0);
    EXPECT_EQ(mApi->UnsubscribeSignals(idB), 0);
}

// 用例说明：删除不存在规则不应影响已有订阅规则。
TEST_F(External_SignalBusInterface, DeleteNonexistentRuleKeepsExistingRules) {
    const std::string keySubscribed = "keep_subscribed";
    const std::string keyOther = "delete_nonexist_other";
    const std::vector<uint8_t> value1{0xC1};
    const std::vector<uint8_t> value2{0xC2};

    uint64_t id = 0;
    ASSERT_EQ(mApi->SubscribeSignals({keySubscribed}, OnSignalEventCallback, id), 0);
    ASSERT_EQ(mApi->DelSubscribeSignal(id, {{keyOther, ""}}), 0);

    ResetNotifyState();
    ASSERT_EQ(mApi->SetSignalValue(keySubscribed, value1), 0);
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCount, 1));

    ASSERT_EQ(mApi->SetSignalValue(keyOther, value2), 0);
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, 1));

    std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
    ASSERT_EQ(records.size(), 1U);
    EXPECT_EQ(records[0].key, keySubscribed);
    EXPECT_EQ(records[0].value, value1);

    EXPECT_EQ(mApi->UnsubscribeSignals(id), 0);
}

// 用例说明：同一回调的多个订阅中，退订其中一个不应影响另一个。
TEST_F(External_SignalBusInterface, UnsubscribeOneOfSameCallbackSubscriptions) {
    const std::string key = "same_callback_unsub_key";
    const std::vector<uint8_t> value1{0xD1};
    const std::vector<uint8_t> value2{0xD2};

    uint64_t idA = 0;
    uint64_t idB = 0;
    ASSERT_EQ(mApi->SubscribeSignals({key}, OnSignalEventCallback, idA), 0);
    ASSERT_EQ(mApi->SubscribeSignals({key}, OnSignalEventCallback, idB), 0);

    ResetNotifyState();
    ASSERT_EQ(mApi->SetSignalValue(key, value1), 0);
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCount, 2));

    ASSERT_EQ(mApi->UnsubscribeSignals(idA), 0);
    ResetNotifyState();
    ASSERT_EQ(mApi->SetSignalValue(key, value2), 0);
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCount, 1));

    std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
    ASSERT_EQ(records.size(), 1U);
    EXPECT_EQ(records[0].channel, "");
    EXPECT_EQ(records[0].key, key);
    EXPECT_EQ(records[0].value, value2);

    EXPECT_EQ(mApi->UnsubscribeSignals(idB), 0);
}

// 用例说明：删除某 channel 的全量规则后，不应影响同订阅中的 key-global 规则。
TEST_F(External_SignalBusInterface, DeleteChannelAllKeepsKeyGlobalRule) {
    const std::string key = "keep_key_global";
    const std::vector<uint8_t> valueVehicle{0xE1};
    const std::vector<uint8_t> valueDefault{0xE2};
    const std::vector<uint8_t> valueTemp{0xE3};

    uint64_t id = 0;
    ASSERT_EQ(mApi->SubscribeSignals({key}, OnSignalEventCallback, id), 0);
    ASSERT_EQ(mApi->AddSubscribeSignal(id, {{"", "vehicle"}}), 0);

    ResetNotifyState();
    ASSERT_EQ(mApi->SetSignalValue("temp_key_ch_all", valueTemp, "vehicle"), 0);
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCount, 1));

    ASSERT_EQ(mApi->DelSubscribeSignal(id, {{"", "vehicle"}}), 0);
    ResetNotifyState();
    ASSERT_EQ(mApi->SetSignalValue("temp_key_ch_all", valueTemp, "vehicle"), 0);
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, 0));

    ASSERT_EQ(mApi->SetSignalValue(key, valueVehicle, "vehicle"), 0);
    ASSERT_EQ(mApi->SetSignalValue(key, valueDefault), 0);
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCount, 2));

    std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
    EXPECT_EQ(CountExactRecords(records, "vehicle", key, valueVehicle), 1);
    EXPECT_EQ(CountExactRecords(records, "", key, valueDefault), 1);

    EXPECT_EQ(mApi->UnsubscribeSignals(id), 0);
}

// 用例说明：批量 add 中存在非法项时，整个批次失败且已有规则保持不变。
TEST_F(External_SignalBusInterface, InvalidAddBatchKeepsExistingRules) {
    const std::string baseKey = "invalid_add_batch_base";
    const std::string keepKey = "invalid_add_batch_keep";
    const std::string newKey = "invalid_add_batch_new";
    const std::vector<uint8_t> value{0xF1};

    uint64_t id = 0;
    ASSERT_EQ(mApi->SubscribeSignals({baseKey}, OnSignalEventCallback, id), 0);
    ASSERT_EQ(mApi->AddSubscribeSignal(id, {{keepKey, ""}}), 0);

    ASSERT_NE(mApi->AddSubscribeSignal(id, {{newKey, ""}, {"", ""}}), 0);

    ResetNotifyState();
    ASSERT_EQ(mApi->SetSignalValue(baseKey, value), 0);
    ASSERT_EQ(mApi->SetSignalValue(keepKey, value), 0);
    ASSERT_EQ(mApi->SetSignalValue(newKey, value), 0);
    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCount, 2));

    std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
    EXPECT_EQ(records.size(), 2U);
    EXPECT_TRUE(HasRecord(records, baseKey, value));
    EXPECT_TRUE(HasRecord(records, keepKey, value));
    EXPECT_FALSE(HasRecord(records, newKey, value));

    EXPECT_EQ(mApi->UnsubscribeSignals(id), 0);
}

// 用例说明：高频更新1000次后，订阅回调事件数与发送次数一致，不应丢失。
TEST_F(External_SignalBusInterface, HighFrequencyNoEventLoss) {
    const std::string key = "hf_notify_key";
    std::vector<std::string> keys;
    keys.push_back(key);

    uint64_t subscriptionId = 0;
    ASSERT_EQ(mApi->SubscribeSignals(keys, OnSignalEventCallback, subscriptionId), 0);
    ASSERT_NE(subscriptionId, 0U);

    ResetNotifyState();
    const int32_t totalUpdates = 1000;
    for (int32_t i = 0; i < totalUpdates; ++i) {
        std::vector<uint8_t> value = MakeValueByIndex(static_cast<uint32_t>(i));
        ASSERT_EQ(mApi->SetSignalValue(key, value), 0);
    }

    EXPECT_TRUE(WaitNotifyCountExact(gNotifyCount, totalUpdates, 10000));
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCount, gNotifyCount.load(), 500));

    std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
    EXPECT_EQ(static_cast<int32_t>(records.size()), totalUpdates);
    EXPECT_EQ(CountRecordsByKey(records, key), totalUpdates);
    EXPECT_TRUE(HasRecord(records, key, MakeValueByIndex(0)));
    EXPECT_TRUE(HasRecord(records, key, MakeValueByIndex(static_cast<uint32_t>(totalUpdates - 1))));

    EXPECT_EQ(mApi->UnsubscribeSignals(subscriptionId), 0);
}

// 用例说明：高频更新后逐条核对 payload，确保每个 value 仅出现一次且无错乱。
TEST_F(External_SignalBusInterface, HighFrequencyAllPayloadsMatch) {
    const std::string key = "hf_payload_key";
    const int32_t totalUpdates = 300;

    uint64_t subscriptionId = 0;
    ASSERT_EQ(mApi->SubscribeSignals({key}, OnSignalEventCallback, subscriptionId), 0);

    ResetNotifyState();
    for (int32_t i = 0; i < totalUpdates; ++i) {
        ASSERT_EQ(mApi->SetSignalValue(key, MakeValueByIndex(static_cast<uint32_t>(i))), 0);
    }

    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCount, totalUpdates, 10000, 500));

    std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
    ASSERT_EQ(static_cast<int32_t>(records.size()), totalUpdates);

    std::map<uint32_t, int32_t> valueCounter;
    for (const SNotifyRecord& record : records) {
        EXPECT_EQ(record.channel, "");
        EXPECT_EQ(record.key, key);

        uint32_t index = ParseValueIndex(record.value);
        ASSERT_NE(index, UINT32_MAX);
        ++valueCounter[index];
    }

    ASSERT_EQ(static_cast<int32_t>(valueCounter.size()), totalUpdates);
    for (int32_t i = 0; i < totalUpdates; ++i) {
        auto it = valueCounter.find(static_cast<uint32_t>(i));
        ASSERT_TRUE(it != valueCounter.end());
        EXPECT_EQ(it->second, 1);
    }

    EXPECT_EQ(mApi->UnsubscribeSignals(subscriptionId), 0);
}

// 用例说明：双进程订阅不同 key 时，各进程只接收自己的 key。
TEST_F(External_SignalBusInterface, MultiProcessDifferentKeysIsolation) {
    const std::string parentKey = "mp_isolation_parent_key";
    const std::string childKey = "mp_isolation_child_key";
    const std::vector<uint8_t> parentValue{0x21, 0x22};
    const std::vector<uint8_t> childValue{0x31, 0x32};

    int readyPipe[2] = {-1, -1};
    int reportPipe[2] = {-1, -1};
    ASSERT_EQ(pipe(readyPipe), 0);
    ASSERT_EQ(pipe(reportPipe), 0);

    ASSERT_EQ(mApi->Deinit(), 0);
    ResetNotifyState();

    pid_t pid = fork();
    ASSERT_GE(pid, 0);

    if (pid == 0) {
        close(readyPipe[0]);
        close(reportPipe[0]);

        SChildNotifyReport report = {-1, 0, 0};
        SignalBusInterface* api = SignalBusInterface::GetInstance();
        if (api == nullptr) {
            WriteAll(reportPipe[1], &report, sizeof(report));
            _exit(1);
        }

        ResetNotifyState();
        if (api->Init() != 0) {
            WriteAll(reportPipe[1], &report, sizeof(report));
            _exit(1);
        }

        uint64_t childId = 0;
        if (api->SubscribeSignals({childKey}, OnSignalEventCallback, childId) != 0) {
            api->Deinit();
            WriteAll(reportPipe[1], &report, sizeof(report));
            _exit(1);
        }

        char readyFlag = 1;
        if (!WriteAll(readyPipe[1], &readyFlag, sizeof(readyFlag))) {
            api->UnsubscribeSignals(childId);
            api->Deinit();
            WriteAll(reportPipe[1], &report, sizeof(report));
            _exit(1);
        }

        if (!WaitNotifyCountExact(gNotifyCount, 1, 6000, 400)) {
            report.status = -2;
        } else {
            std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
            report.status = 0;
            report.notifyCount = static_cast<int32_t>(records.size());
            report.exactMatchCount = CountExactRecords(records, "", childKey, childValue);
        }

        api->UnsubscribeSignals(childId);
        api->Deinit();
        WriteAll(reportPipe[1], &report, sizeof(report));
        _exit(0);
    }

    close(readyPipe[1]);
    close(reportPipe[1]);

    char readyFlag = 0;
    ASSERT_TRUE(ReadAll(readyPipe[0], &readyFlag, sizeof(readyFlag)));
    ASSERT_EQ(readyFlag, 1);

    ASSERT_EQ(mApi->Init(), 0);

    uint64_t parentId = 0;
    ASSERT_EQ(mApi->SubscribeSignals({parentKey}, OnSignalAltCallback, parentId), 0);

    ResetNotifyState();
    ASSERT_EQ(mApi->SetSignalValue(parentKey, parentValue), 0);
    ASSERT_EQ(mApi->SetSignalValue(childKey, childValue), 0);

    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCountAlt, 1, 6000, 400));
    EXPECT_TRUE(WaitNoMoreNotify(gNotifyCountAlt, 1, 400));

    std::vector<SNotifyRecord> parentRecords = CopyNotifyRecords(true);
    ASSERT_EQ(parentRecords.size(), 1U);
    EXPECT_EQ(parentRecords[0].key, parentKey);
    EXPECT_EQ(parentRecords[0].value, parentValue);

    SChildNotifyReport report = {};
    ASSERT_TRUE(ReadAll(reportPipe[0], &report, sizeof(report)));
    EXPECT_EQ(report.status, 0);
    EXPECT_EQ(report.notifyCount, 1);
    EXPECT_EQ(report.exactMatchCount, 1);

    int childStatus = 0;
    waitpid(pid, &childStatus, 0);
    EXPECT_TRUE(WIFEXITED(childStatus));

    EXPECT_EQ(mApi->UnsubscribeSignals(parentId), 0);
    close(readyPipe[0]);
    close(reportPipe[0]);
}

// 用例说明：双进程订阅同一 key 时，单次 set 应在两个进程各触发一次。
TEST_F(External_SignalBusInterface, MultiProcessSameKeyBothReceive) {
    const std::string key = "mp_same_key_both_receive";
    const std::vector<uint8_t> value{0x41, 0x42, 0x43};

    int readyPipe[2] = {-1, -1};
    int reportPipe[2] = {-1, -1};
    ASSERT_EQ(pipe(readyPipe), 0);
    ASSERT_EQ(pipe(reportPipe), 0);

    ASSERT_EQ(mApi->Deinit(), 0);
    ResetNotifyState();

    pid_t pid = fork();
    ASSERT_GE(pid, 0);

    if (pid == 0) {
        close(readyPipe[0]);
        close(reportPipe[0]);

        SChildNotifyReport report = {-1, 0, 0};
        SignalBusInterface* api = SignalBusInterface::GetInstance();
        if (api == nullptr) {
            WriteAll(reportPipe[1], &report, sizeof(report));
            _exit(1);
        }

        ResetNotifyState();
        if (api->Init() != 0) {
            WriteAll(reportPipe[1], &report, sizeof(report));
            _exit(1);
        }

        uint64_t childId = 0;
        if (api->SubscribeSignals({key}, OnSignalEventCallback, childId) != 0) {
            api->Deinit();
            WriteAll(reportPipe[1], &report, sizeof(report));
            _exit(1);
        }

        char readyFlag = 1;
        if (!WriteAll(readyPipe[1], &readyFlag, sizeof(readyFlag))) {
            api->UnsubscribeSignals(childId);
            api->Deinit();
            WriteAll(reportPipe[1], &report, sizeof(report));
            _exit(1);
        }

        if (!WaitNotifyCountExact(gNotifyCount, 1, 6000, 400)) {
            report.status = -2;
        } else {
            std::vector<SNotifyRecord> records = CopyNotifyRecords(false);
            report.status = 0;
            report.notifyCount = static_cast<int32_t>(records.size());
            report.exactMatchCount = CountExactRecords(records, "", key, value);
        }

        api->UnsubscribeSignals(childId);
        api->Deinit();
        WriteAll(reportPipe[1], &report, sizeof(report));
        _exit(0);
    }

    close(readyPipe[1]);
    close(reportPipe[1]);

    char readyFlag = 0;
    ASSERT_TRUE(ReadAll(readyPipe[0], &readyFlag, sizeof(readyFlag)));
    ASSERT_EQ(readyFlag, 1);

    ASSERT_EQ(mApi->Init(), 0);

    uint64_t parentId = 0;
    ASSERT_EQ(mApi->SubscribeSignals({key}, OnSignalAltCallback, parentId), 0);

    ResetNotifyState();
    ASSERT_EQ(mApi->SetSignalValue(key, value), 0);

    ASSERT_TRUE(WaitNotifyCountExact(gNotifyCountAlt, 1, 6000, 400));
    std::vector<SNotifyRecord> parentRecords = CopyNotifyRecords(true);
    ASSERT_EQ(parentRecords.size(), 1U);
    EXPECT_EQ(parentRecords[0].channel, "");
    EXPECT_EQ(parentRecords[0].key, key);
    EXPECT_EQ(parentRecords[0].value, value);

    SChildNotifyReport report = {};
    ASSERT_TRUE(ReadAll(reportPipe[0], &report, sizeof(report)));
    EXPECT_EQ(report.status, 0);
    EXPECT_EQ(report.notifyCount, 1);
    EXPECT_EQ(report.exactMatchCount, 1);

    int childStatus = 0;
    waitpid(pid, &childStatus, 0);
    EXPECT_TRUE(WIFEXITED(childStatus));

    EXPECT_EQ(mApi->UnsubscribeSignals(parentId), 0);
    close(readyPipe[0]);
    close(reportPipe[0]);
}

// 用例说明：混合操作长轮次运行稳定，避免用户高频调用下出现随机失败。
TEST_F(External_SignalBusInterface, LongRunMixedStability) {
    const int64_t maxRoundMs = 3000;
    for (int32_t i = 0; i < 50; ++i) {
        int64_t startMs = GetMonotonicMs();
        const std::string key = std::string("longrun_key_") + std::to_string(i);

        std::vector<uint8_t> value;
        value.push_back(static_cast<uint8_t>(i & 0xFF));
        value.push_back(static_cast<uint8_t>((i + 1) & 0xFF));

        ASSERT_EQ(mApi->SetSignalValue(key, value), 0);

        std::vector<uint8_t> out;
        ASSERT_EQ(mApi->GetSignalValue(key, out), 0);
        EXPECT_EQ(out, value);

        std::vector<std::string> keys;
        keys.push_back(key);
        uint64_t subscriptionId = 0;
        ASSERT_EQ(mApi->SubscribeSignals(keys, OnSignalEventCallback, subscriptionId), 0);
        EXPECT_EQ(mApi->UnsubscribeSignals(subscriptionId), 0);

        EXPECT_LT(GetMonotonicMs() - startMs, maxRoundMs);
    }
}
