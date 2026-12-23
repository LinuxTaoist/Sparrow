/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2026  <dx_65535@163.com>.
 *
 *  @file       : TestBenchmark_SignalBus.cc
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : SignalBus benchmark cases
 *  @date       : 2026/12/23
 *---------------------------------------------------------------------------------------------------------------------
 */

#include <atomic>
#include <string>
#include <thread>
#include <chrono>
#include <mutex>
#include <vector>
#include <numeric>
#include <cstdlib>
#include "gtest/gtest.h"
#include "BenchCommon.h"
#include "SignalBusInterface.h"

namespace {
constexpr int32_t SIGNAL_BUS_DRAIN_TIMEOUT_MS = 5000;
constexpr int32_t SIGNAL_BUS_CALLBACK_WAIT_MS = 7000;
constexpr int32_t SIGNAL_BUS_VALUE_SIZE = 8;

struct SignalNotifyRecord {
    uint16_t targetOps;
    uint16_t sequence;
    uint32_t sendUs;
    uint64_t latencyUs;
    bool isValid;
};

std::mutex gNotifyMutex;
std::vector<SignalNotifyRecord> gNotifyRecords;
std::atomic<int32_t> gNotifyCount(0);
std::string gBenchChannel;
std::string gBenchKey;
int32_t gExpectedTargetOps = 0;

void WriteUint16(std::vector<uint8_t>& value, size_t offset, uint16_t number) {
    value[offset] = static_cast<uint8_t>((number >> 8) & 0xFF);
    value[offset + 1] = static_cast<uint8_t>(number & 0xFF);
}

uint16_t ReadUint16(const std::vector<uint8_t>& value, size_t offset) {
    return (static_cast<uint16_t>(value[offset]) << 8) |
           static_cast<uint16_t>(value[offset + 1]);
}

void WriteUint32(std::vector<uint8_t>& value, size_t offset, uint32_t number) {
    value[offset] = static_cast<uint8_t>((number >> 24) & 0xFF);
    value[offset + 1] = static_cast<uint8_t>((number >> 16) & 0xFF);
    value[offset + 2] = static_cast<uint8_t>((number >> 8) & 0xFF);
    value[offset + 3] = static_cast<uint8_t>(number & 0xFF);
}

uint32_t ReadUint32(const std::vector<uint8_t>& value, size_t offset) {
    return (static_cast<uint32_t>(value[offset]) << 24) |
           (static_cast<uint32_t>(value[offset + 1]) << 16) |
           (static_cast<uint32_t>(value[offset + 2]) << 8) |
            static_cast<uint32_t>(value[offset + 3]);
}

void OnSignalBusNotify(const std::string& channel,
                       const std::string& key,
                       const std::vector<uint8_t>& value) {
    SignalNotifyRecord notifyRecord = {};
    notifyRecord.isValid = false;
    uint64_t callbackUs = BenchNowUs();
    {
        std::lock_guard<std::mutex> lock(gNotifyMutex);
        if (channel == gBenchChannel && key == gBenchKey && value.size() == SIGNAL_BUS_VALUE_SIZE) {
            notifyRecord.targetOps = ReadUint16(value, 0);
            notifyRecord.sequence = ReadUint16(value, 2);
            notifyRecord.sendUs = ReadUint32(value, 4);
            notifyRecord.latencyUs = notifyRecord.sendUs > 0
                                   ? static_cast<uint32_t>(callbackUs) - notifyRecord.sendUs
                                   : 0;
            notifyRecord.isValid = notifyRecord.targetOps == static_cast<uint16_t>(gExpectedTargetOps);
        }
        gNotifyRecords.push_back(notifyRecord);
    }
    gNotifyCount.fetch_add(1);
}
} // namespace

class Core_SignalBusBench : public ::testing::TestWithParam<int32_t> {
protected:
    Core_SignalBusBench()
        : mApi(nullptr) {
    }

    static void SetUpTestSuite() {
        BenchInstallReportListener();
        BenchInstallGlobalEnvironment();
    }

    static void TearDownTestSuite() {
        BenchPrintModuleSummary("SignalBus");
    }

    void SetUp() override {
        mApi = SignalBusInterface::GetInstance();
        ASSERT_NE(mApi, nullptr);
        ASSERT_EQ(mApi->Init(), 0);
    }

    void TearDown() override {
        if (mApi != nullptr) {
            EXPECT_EQ(0, mApi->Deinit());
        }
    }

    void RunDualThreadLoad1sScenario(const char* scenario, int32_t targetOps) {
        const std::string channel = "test_" + std::to_string(targetOps);
        const std::string key = "signal_" + std::to_string(targetOps);
        {
            std::lock_guard<std::mutex> lock(gNotifyMutex);
            gNotifyRecords.clear();
            gNotifyRecords.reserve(static_cast<size_t>(targetOps));
            gBenchChannel = channel;
            gBenchKey = key;
            gExpectedTargetOps = targetOps;
        }
        gNotifyCount.store(0);

        uint64_t subscriptionId = 0;
        ASSERT_EQ(0, mApi->SubscribeSignals(std::vector<std::string>(1, key), OnSignalBusNotify,
                                           subscriptionId, std::vector<std::string>(1, channel),
                                           NOTIFY_TRIGGER_UPDATE, false));

        uint64_t t0 = BenchNowUs();
        std::atomic<int32_t> sendOk(0);
        std::atomic<int32_t> sendFail(0);
        std::vector<uint32_t> sendTimes(static_cast<size_t>(targetOps), 0U);
        std::vector<bool> sent(static_cast<size_t>(targetOps), false);
        std::vector<uint64_t> setLatenciesUs;
        setLatenciesUs.reserve(static_cast<size_t>(targetOps));

        std::thread senderThread([&]() {
            std::vector<uint8_t> value(SIGNAL_BUS_VALUE_SIZE, 0);
            const auto start = std::chrono::steady_clock::now();
            for (int32_t i = 0; i < targetOps; ++i) {
                auto due = start + std::chrono::microseconds(
                    static_cast<int64_t>(i + 1) * 1000000LL / static_cast<int64_t>(targetOps));
                std::this_thread::sleep_until(due);

                uint32_t sendUs = static_cast<uint32_t>(BenchNowUs());
                WriteUint16(value, 0, static_cast<uint16_t>(targetOps));
                WriteUint16(value, 2, static_cast<uint16_t>(i));
                WriteUint32(value, 4, sendUs);
                uint64_t opStartUs = BenchNowUs();
                if (mApi->SetSignalValue(key, value, channel) == 0) {
                    sent[static_cast<size_t>(i)] = true;
                    sendTimes[static_cast<size_t>(i)] = sendUs;
                    setLatenciesUs.push_back(BenchNowUs() - opStartUs);
                    sendOk.fetch_add(1);
                } else {
                    sendFail.fetch_add(1);
                }
            }
        });
        senderThread.join();

        bool drained = BenchWaitUntil([&]() {
            return gNotifyCount.load() >= sendOk.load();
        }, SIGNAL_BUS_DRAIN_TIMEOUT_MS);
        uint64_t callbacksDoneUs = BenchNowUs();
        if (drained) {
            std::this_thread::sleep_for(std::chrono::milliseconds(120));
        }

        std::vector<SignalNotifyRecord> notifyRecords;
        {
            std::lock_guard<std::mutex> lock(gNotifyMutex);
            notifyRecords = gNotifyRecords;
        }

        std::vector<bool> received(static_cast<size_t>(targetOps), false);
        std::vector<uint64_t> notifyLatenciesUs;
        notifyLatenciesUs.reserve(static_cast<size_t>(targetOps));
        int32_t dataFail = 0;
        int32_t duplicateCount = 0;
        for (size_t i = 0; i < notifyRecords.size(); ++i) {
            const SignalNotifyRecord& notifyRecord = notifyRecords[i];
            if (!notifyRecord.isValid || notifyRecord.targetOps != static_cast<uint16_t>(targetOps) ||
                notifyRecord.sequence >= static_cast<uint16_t>(targetOps) ||
                !sent[notifyRecord.sequence] || notifyRecord.sendUs != sendTimes[notifyRecord.sequence]) {
                ++dataFail;
                continue;
            }
            if (received[notifyRecord.sequence]) {
                ++duplicateCount;
                continue;
            }
            received[notifyRecord.sequence] = true;
            notifyLatenciesUs.push_back(notifyRecord.latencyUs);
        }

        int32_t sendOkValue = sendOk.load();
        int32_t sendFailValue = sendFail.load();
        int32_t recvOk = static_cast<int32_t>(notifyLatenciesUs.size());
        int32_t recvFail = sendOkValue - recvOk;
        uint64_t elapsedUs = callbacksDoneUs - t0;
        double sendLossRate = static_cast<double>(targetOps - sendOkValue) / static_cast<double>(targetOps);
        double notifyLossRate = static_cast<double>(targetOps - recvOk) / static_cast<double>(targetOps);
        double setThroughput = elapsedUs > 0
                             ? static_cast<double>(sendOkValue) * 1000000.0 / static_cast<double>(elapsedUs)
                             : 0.0;
        double notifyThroughput = elapsedUs > 0
                                ? static_cast<double>(recvOk) * 1000000.0 / static_cast<double>(elapsedUs)
                                : 0.0;

        if (!setLatenciesUs.empty()) {
            BenchRecordByTimes("SignalBus", std::string(scenario) + "Set", setLatenciesUs,
                               static_cast<uint64_t>(sendOkValue), sendLossRate,
                               "attempt=" + std::to_string(targetOps)
                               + ",send_ok=" + std::to_string(sendOkValue)
                               + ",send_fail=" + std::to_string(sendFailValue)
                               + ",value_size=" + std::to_string(SIGNAL_BUS_VALUE_SIZE)
                               + ",drained=" + std::to_string(drained ? 1 : 0),
                               setThroughput);
        } else {
            BenchResult result = {0, 0, 0, 0};
            BenchRecordBySummary("SignalBus", std::string(scenario) + "Set", result,
                                 setThroughput, sendLossRate,
                                 "attempt=" + std::to_string(targetOps)
                                 + ",send_ok=" + std::to_string(sendOkValue)
                                 + ",send_fail=" + std::to_string(sendFailValue)
                                 + ",value_size=" + std::to_string(SIGNAL_BUS_VALUE_SIZE)
                                 + ",drained=" + std::to_string(drained ? 1 : 0));
        }

        if (!notifyLatenciesUs.empty()) {
            BenchRecordByTimes("SignalBus", std::string(scenario) + "Notify", notifyLatenciesUs,
                               static_cast<uint64_t>(recvOk), notifyLossRate,
                               "attempt=" + std::to_string(targetOps)
                               + ",send_ok=" + std::to_string(sendOkValue)
                               + ",recv_ok=" + std::to_string(recvOk)
                               + ",send_fail=" + std::to_string(sendFailValue)
                               + ",recv_fail=" + std::to_string(recvFail)
                               + ",data_fail=" + std::to_string(dataFail)
                               + ",duplicate=" + std::to_string(duplicateCount)
                               + ",value_size=" + std::to_string(SIGNAL_BUS_VALUE_SIZE)
                               + ",drained=" + std::to_string(drained ? 1 : 0),
                               notifyThroughput);
        } else {
            BenchResult result = {0, 0, 0, 0};
            BenchRecordBySummary("SignalBus", std::string(scenario) + "Notify", result,
                                 notifyThroughput, notifyLossRate,
                                 "attempt=" + std::to_string(targetOps)
                                 + ",send_ok=" + std::to_string(sendOkValue)
                                 + ",recv_ok=" + std::to_string(recvOk)
                                 + ",send_fail=" + std::to_string(sendFailValue)
                                 + ",recv_fail=" + std::to_string(recvFail)
                                 + ",data_fail=" + std::to_string(dataFail)
                                 + ",duplicate=" + std::to_string(duplicateCount)
                                 + ",value_size=" + std::to_string(SIGNAL_BUS_VALUE_SIZE)
                                 + ",drained=" + std::to_string(drained ? 1 : 0));
        }

        BenchLog("SignalBus dual thread %s: attempt=%d send_ok=%d recv_ok=%d send_fail=%d recv_fail=%d data_fail=%d duplicate=%d drained=%d set_avg=%.1f us/op notify_avg=%.1f us/op set_rate=%.1f ops/s notify_rate=%.1f signal/s",
                 scenario, targetOps, sendOkValue, recvOk, sendFailValue, recvFail, dataFail,
                 duplicateCount, drained ? 1 : 0,
                 !setLatenciesUs.empty() ? static_cast<double>(std::accumulate(setLatenciesUs.begin(), setLatenciesUs.end(), 0ULL)) /
                                           static_cast<double>(setLatenciesUs.size()) : 0.0,
                 !notifyLatenciesUs.empty() ? static_cast<double>(std::accumulate(notifyLatenciesUs.begin(), notifyLatenciesUs.end(), 0ULL)) /
                                              static_cast<double>(notifyLatenciesUs.size()) : 0.0,
                 setThroughput, notifyThroughput);

        EXPECT_TRUE(drained);
        EXPECT_EQ(0, dataFail);
        EXPECT_EQ(0, duplicateCount);
        EXPECT_EQ(0, mApi->UnsubscribeSignals(subscriptionId));
    }

    void RunServerWriteCallbackScenario(int32_t targetOps) {
        const std::string channel = "bench_" + std::to_string(targetOps);
        const std::string key = "signal_" + std::to_string(targetOps);
        {
            std::lock_guard<std::mutex> lock(gNotifyMutex);
            gNotifyRecords.clear();
            gNotifyRecords.reserve(static_cast<size_t>(targetOps));
            gBenchChannel = channel;
            gBenchKey = key;
            gExpectedTargetOps = targetOps;
        }
        gNotifyCount.store(0);

        uint64_t subscriptionId = 0;
        ASSERT_EQ(0, mApi->SubscribeSignals(std::vector<std::string>(1, key), OnSignalBusNotify,
                                           subscriptionId, std::vector<std::string>(1, channel),
                                           NOTIFY_TRIGGER_UPDATE, false));

        uint64_t t0 = BenchNowUs();
        const std::string command = "echo BenchWrite " + std::to_string(targetOps) + " " +
                        channel + " " + key + " > /tmp/signalbussrv";
        bool commandSent = std::system(command.c_str()) == 0;
        if (commandSent) {
            std::this_thread::sleep_for(std::chrono::milliseconds(SIGNAL_BUS_CALLBACK_WAIT_MS));
        }
        uint64_t callbacksDoneUs = BenchNowUs();

        std::vector<SignalNotifyRecord> notifyRecords;
        {
            std::lock_guard<std::mutex> lock(gNotifyMutex);
            notifyRecords = gNotifyRecords;
        }

        std::vector<bool> received(static_cast<size_t>(targetOps), false);
        int32_t recvOk = 0;
        int32_t dataFail = 0;
        int32_t duplicateCount = 0;
        for (const SignalNotifyRecord& notifyRecord : notifyRecords) {
            if (!notifyRecord.isValid || notifyRecord.targetOps != static_cast<uint16_t>(targetOps) ||
                notifyRecord.sequence >= static_cast<uint16_t>(targetOps)) {
                ++dataFail;
                continue;
            }
            if (received[notifyRecord.sequence]) {
                ++duplicateCount;
                continue;
            }
            received[notifyRecord.sequence] = true;
            ++recvOk;
        }

        int32_t recvFail = targetOps - recvOk;
        uint64_t elapsedUs = callbacksDoneUs - t0;
        double notifyLossRate = static_cast<double>(recvFail) / static_cast<double>(targetOps);
        double notifyThroughput = elapsedUs > 0
                                ? static_cast<double>(recvOk) * 1000000.0 / static_cast<double>(elapsedUs)
                                : 0.0;
        std::string note = "attempt=" + std::to_string(targetOps)
                         + ",command_sent=" + std::to_string(commandSent ? 1 : 0)
                         + ",recv_ok=" + std::to_string(recvOk)
                         + ",recv_fail=" + std::to_string(recvFail)
                         + ",data_fail=" + std::to_string(dataFail)
                         + ",duplicate=" + std::to_string(duplicateCount)
                         + ",value_size=" + std::to_string(SIGNAL_BUS_VALUE_SIZE)
                         + ",wait_ms=" + std::to_string(commandSent ? SIGNAL_BUS_CALLBACK_WAIT_MS : 0);

        const std::string scenario = "ServerWriteCallback" + std::to_string(targetOps);
        BenchResult result = {0, 0, 0, static_cast<uint64_t>(recvOk)};
        BenchRecordBySummary("SignalBus", scenario, result, notifyThroughput, notifyLossRate, note);

        BenchLog("SignalBus internal write %d: command_sent=%d recv_ok=%d recv_fail=%d data_fail=%d duplicate=%d wait_ms=%d callback_rate=%.1f signal/s",
                 targetOps, commandSent ? 1 : 0, recvOk, recvFail, dataFail, duplicateCount,
                 commandSent ? SIGNAL_BUS_CALLBACK_WAIT_MS : 0,
                 notifyThroughput);

        EXPECT_TRUE(commandSent);
        EXPECT_EQ(0, dataFail);
        EXPECT_EQ(0, duplicateCount);
        EXPECT_EQ(0, mApi->UnsubscribeSignals(subscriptionId));
    }

protected:
    SignalBusInterface* mApi;
};

TEST_P(Core_SignalBusBench, Load1sOpsDualThread) {
    const int32_t targetOps = GetParam();
    const std::string scenario = "Load1s" + std::to_string(targetOps) + "Ops";
    RunDualThreadLoad1sScenario(scenario.c_str(), targetOps);
}

TEST_P(Core_SignalBusBench, ServerWriteCallback) {
    RunServerWriteCallbackScenario(GetParam());
}

INSTANTIATE_TEST_SUITE_P(
    Load,
    Core_SignalBusBench,
    ::testing::Values(200, 500, 1000, 5000, 8000, 10000),
    [](const ::testing::TestParamInfo<int32_t>& info) {
        return std::to_string(info.param);
    });
