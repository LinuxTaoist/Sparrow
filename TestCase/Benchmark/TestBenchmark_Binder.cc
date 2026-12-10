/**
 *-------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : TestBenchmark_Binder.cc
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Binder benchmark cases
 *  @date       : 2026/12/03
 *-------------------------------------------------------------------------------------------------------
 */

#include <atomic>
#include <string>
#include <thread>
#include <chrono>
#include <mutex>
#include <memory>
#include <new>
#include <vector>
#include <numeric>
#include "gtest/gtest.h"
#include "SprMsg.h"
#include "BenchCommon.h"
#include "BinderDefs.h"
#include "BinderInterface.h"
#include "IBinderInterface.h"

namespace {
constexpr int32_t BINDER_DRAIN_TIMEOUT_MS = 5000;
constexpr int32_t BINDER_RPC_TIMEOUT_MS = 3000;
const std::string BINDER_BENCH_SERVICE_NAME = "sparrow_bench_binder_srv";

enum BinderBenchCmd : int32_t {
    BINDER_BENCH_CMD_PING = 1,
    BINDER_BENCH_CMD_PUSH_MSG,
};

class TestBinderHub : public BinderInterface {
public:
    explicit TestBinderHub(const std::string& srvName)
        : mSrvName(srvName) {
    }

    int32_t InitializeHub() {
        return AddService(mSrvName);
    }

    int32_t DestroyHub() {
        return DelService();
    }

    int32_t GetRecvCount() const {
        return mRecvCount.load();
    }

    size_t GetLatencyCount() const {
        std::lock_guard<std::mutex> lock(mMutex);
        return mLatencyUs.size();
    }

    std::vector<uint64_t> GetLatencySamplesSince(size_t beginIndex) const {
        std::lock_guard<std::mutex> lock(mMutex);
        if (beginIndex >= mLatencyUs.size()) {
            return std::vector<uint64_t>();
        }
        return std::vector<uint64_t>(mLatencyUs.begin() + static_cast<std::vector<uint64_t>::difference_type>(beginIndex),
                                     mLatencyUs.end());
    }

private:

    int32_t OnTransact(Parcel& data, Parcel& reply) override {
        int32_t cmd = 0;
        int32_t ret = data.ReadInt32(cmd);
        if (ret != BINDER_STATUS_OK) {
            return ret;
        }

        switch (cmd) {
            case BINDER_BENCH_CMD_PING: {
                ret = ReplyPing(reply);
                break;
            }
            case BINDER_BENCH_CMD_PUSH_MSG: {
                int32_t seq = 0;
                uint64_t sendUs = 0;
                std::string payload;
                data.ReadInt32(seq);
                data.ReadUint64(sendUs);
                data.ReadString(payload);
                uint64_t latencyUs = RecordPushMsg(seq, payload, sendUs);
                ret = ReplyPushMsg(reply, latencyUs);
                break;
            }
            default: {
                ret = BINDER_STATUS_UNKNOWN_TRANSACTION;
                break;
            }
        }

        return ret;
    }

    int32_t ReplyPing(Parcel& reply) {
        return reply.WriteInt32(0);
    }

    int32_t ReplyPushMsg(Parcel& reply, uint64_t latencyUs) {
        int32_t ret = reply.WriteInt32(0);
        if (ret != BINDER_STATUS_OK) {
            return ret;
        }

        return reply.WriteUint64(latencyUs);
    }

    uint64_t RecordPushMsg(int32_t seq, const std::string& payload, uint64_t sendUs) {
        uint64_t nowUs = BenchNowUs();
        uint64_t latencyUs = (sendUs != 0 && nowUs >= sendUs) ? (nowUs - sendUs) : 0ULL;
        {
            std::lock_guard<std::mutex> lock(mMutex);
            mLastSeq = seq;
            mLastPayload = payload;
            mLatencyUs.push_back(latencyUs);
        }
        mRecvCount.fetch_add(1);
        return latencyUs;
    }

private:
    std::string mSrvName;
    mutable std::mutex mMutex;
    std::vector<uint64_t> mLatencyUs;
    std::string mLastPayload;
    int32_t mLastSeq = 0;
    std::atomic<int32_t> mRecvCount { 0 };
};

class BinderBenchInterface {
public:
    BinderBenchInterface()
        : mEnable(false),
          mBinder(new (std::nothrow) IBinderInterface()) {
    }

    int32_t Init(const std::string& srvName) {
        if (!mBinder) {
            return -1;
        }
        if (mEnable) {
            return 0;
        }

        int32_t ret = mBinder->GetService(srvName, 10);
        if (ret != BINDER_STATUS_OK) {
            mEnable = false;
            return -1;
        }

        mEnable = true;
        return 0;
    }

    int32_t Deinit() {
        if (!mBinder) {
            return -1;
        }
        if (!mEnable) {
            return 0;
        }

        int32_t ret = mBinder->ReleaseService();
        if (ret != BINDER_STATUS_OK) {
            return -1;
        }

        mEnable = false;
        return 0;
    }

    int32_t Ping() {
        if (!mEnable) {
            return -1;
        }

        Parcel reqParcel;
        Parcel rspParcel;
        reqParcel.WriteInt32(BINDER_BENCH_CMD_PING);
        mBinder->Transact(reqParcel, rspParcel, BINDER_RPC_TIMEOUT_MS);

        int32_t result = -1;
        rspParcel.ReadInt32(result);
        return result;
    }

    int32_t SendMsg(const SprMsg& msg, uint64_t& latencyUs) {
        if (!mEnable) {
            return -1;
        }

        Parcel reqParcel;
        Parcel rspParcel;
        reqParcel.WriteInt32(BINDER_BENCH_CMD_PUSH_MSG);
        reqParcel.WriteInt32(static_cast<int32_t>(msg.GetU32Value()));
        reqParcel.WriteUint64(msg.GetU64Value());
        reqParcel.WriteString(msg.GetString());
        mBinder->Transact(reqParcel, rspParcel, BINDER_RPC_TIMEOUT_MS);

        int32_t result = -1;
        rspParcel.ReadInt32(result);
        if (result != 0) {
            return -1;
        }

        rspParcel.ReadUint64(latencyUs);
        return 0;
    }

private:
    bool mEnable;
    std::shared_ptr<IBinderInterface> mBinder;
};

} // namespace

class Core_BinderBench : public ::testing::TestWithParam<int32_t> {
protected:
    Core_BinderBench()
        : mHub(BINDER_BENCH_SERVICE_NAME) {
    }

    static void SetUpTestSuite() {
        BenchInstallReportListener();
        BenchInstallGlobalEnvironment();
    }

    static void TearDownTestSuite() {
        BenchPrintModuleSummary("Binder");
    }

    void SetUp() override {
        ASSERT_EQ(BINDER_STATUS_OK, mHub.InitializeHub());
        ASSERT_EQ(0, mClient.Init(BINDER_BENCH_SERVICE_NAME));
        ASSERT_TRUE(BenchWaitUntil([this]() { return mClient.Ping() == 0; }, 1000, 10));
    }

    void TearDown() override {
        EXPECT_EQ(0, mClient.Deinit());
        EXPECT_EQ(BINDER_STATUS_OK, mHub.DestroyHub());
    }

    void PrepareCaseState() {
        const int32_t timeoutMs = BINDER_DRAIN_TIMEOUT_MS;
        const int32_t stepMs = 5;
        const int32_t quietMs = 50;

        int32_t lastRecv = mHub.GetRecvCount();
        int32_t stableMs = 0;
        int32_t elapsedMs = 0;
        while (elapsedMs < timeoutMs) {
            std::this_thread::sleep_for(std::chrono::milliseconds(stepMs));
            elapsedMs += stepMs;

            int32_t curRecv = mHub.GetRecvCount();
            if (curRecv == lastRecv) {
                stableMs += stepMs;
                if (stableMs >= quietMs) {
                    return;
                }
            } else {
                lastRecv = curRecv;
                stableMs = 0;
            }
        }
    }

    void RunDualThreadLoad1sScenario(const char* scenario, int32_t targetOps) {
        PrepareCaseState();
        int32_t recvBase = mHub.GetRecvCount();
        size_t latencyBase = mHub.GetLatencyCount();
        uint64_t t0 = BenchNowUs();

        std::atomic<int32_t> sendOk(0);
        std::atomic<int32_t> sendFail(0);

        std::thread senderThread([&]() {
            SprMsg msg;
            msg.SetString("dual thread load");
            const auto start = std::chrono::steady_clock::now();
            for (int32_t i = 0; i < targetOps; ++i) {
                auto due = start + std::chrono::microseconds((int64_t)(i + 1) * 1000000LL / (int64_t)targetOps);
                std::this_thread::sleep_until(due);

                msg.SetU32Value(static_cast<uint32_t>(i));
                msg.SetU64Value(BenchNowUs());
                msg.SetString("dual thread load #" + std::to_string(i));

                uint64_t latencyUs = 0;
                if (mClient.SendMsg(msg, latencyUs) == 0) {
                    sendOk.fetch_add(1);
                } else {
                    sendFail.fetch_add(1);
                }
            }
        });
        senderThread.join();

        bool drained = BenchWaitUntil([&]() {
            return mHub.GetRecvCount() >= (recvBase + sendOk.load());
        }, BINDER_DRAIN_TIMEOUT_MS);

        std::vector<uint64_t> latenciesUs = mHub.GetLatencySamplesSince(latencyBase);
        std::vector<uint64_t> validLatencies;
        validLatencies.reserve(latenciesUs.size());
        for (size_t i = 0; i < latenciesUs.size(); ++i) {
            if (latenciesUs[i] > 0ULL) {
                validLatencies.push_back(latenciesUs[i]);
            }
        }

        int32_t sendOkValue = sendOk.load();
        int32_t recvOk = static_cast<int32_t>(validLatencies.size());
        if (recvOk > sendOkValue) {
            recvOk = sendOkValue;
        }
        int32_t recvFail = sendOkValue - recvOk;
        int32_t dataFail = recvFail;

        uint64_t elapsedUs = BenchNowUs() - t0;
        double lossRate = static_cast<double>(targetOps - recvOk) / static_cast<double>(targetOps);

        if (!validLatencies.empty()) {
            BenchRecordByTimes("Binder", scenario, validLatencies, static_cast<uint64_t>(recvOk), lossRate,
                               "attempt=" + std::to_string(targetOps)
                               + ",send_ok=" + std::to_string(sendOkValue)
                               + ",recv_ok=" + std::to_string(recvOk)
                               + ",send_fail=" + std::to_string(sendFail.load())
                               + ",recv_fail=" + std::to_string(recvFail)
                               + ",data_fail=" + std::to_string(dataFail)
                               + ",drained=" + std::to_string(drained ? 1 : 0),
                               elapsedUs > 0 ? static_cast<double>(recvOk) * 1000000.0 / static_cast<double>(elapsedUs) : 0.0);
        } else {
            BenchResult r = {0, 0, 0, 0};
            BenchRecordBySummary("Binder", scenario, r,
                                 elapsedUs > 0 ? static_cast<double>(recvOk) * 1000000.0 / static_cast<double>(elapsedUs) : 0.0,
                                 lossRate,
                                 "attempt=" + std::to_string(targetOps)
                                 + ",send_ok=" + std::to_string(sendOkValue)
                                 + ",recv_ok=" + std::to_string(recvOk)
                                 + ",send_fail=" + std::to_string(sendFail.load())
                                 + ",recv_fail=" + std::to_string(recvFail)
                                 + ",data_fail=" + std::to_string(dataFail)
                                 + ",drained=" + std::to_string(drained ? 1 : 0));
        }

        BenchLog("Binder dual thread %s: attempt=%d send_ok=%d recv_ok=%d send_fail=%d recv_fail=%d data_fail=%d drained=%d loss=%.2f%% avg=%.1f us/op rate=%.1f msg/s",
                 scenario, targetOps, sendOkValue, recvOk, sendFail.load(), recvFail, dataFail,
                 drained ? 1 : 0, lossRate * 100.0,
                 !validLatencies.empty() ? static_cast<double>(std::accumulate(validLatencies.begin(), validLatencies.end(), 0ULL)) / static_cast<double>(validLatencies.size()) : 0.0,
                 elapsedUs > 0 ? static_cast<double>(recvOk) * 1000000.0 / static_cast<double>(elapsedUs) : 0.0);
    }

protected:
    TestBinderHub mHub;
    BinderBenchInterface mClient;
};

TEST_P(Core_BinderBench, Load1sOpsDualThread) {
    const int32_t targetOps = GetParam();
    const std::string scenario = "Load1s" + std::to_string(targetOps) + "Ops";
    RunDualThreadLoad1sScenario(scenario.c_str(), targetOps);
}

INSTANTIATE_TEST_SUITE_P(
    Load,
    Core_BinderBench,
    ::testing::Values(200, 500, 1000, 10000),
    [](const ::testing::TestParamInfo<int32_t>& info) {
        return std::to_string(info.param);
    }
);
