/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2026  <dx_65535@163.com>.
 *
 *  @file       : TestIBinderInterface.cc
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Binder client interface unit tests.
 *  @date       : 2026/11/26
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <atomic>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>
#include <unistd.h>
#include "BinderDefs.h"
#include "BinderInterface.h"
#include "IBinderInterface.h"
#include "gtest/gtest.h"

enum IBinderTestCommand : int32_t {
    BINDER_TEST_ECHO = 1,
    BINDER_TEST_DELAY_ECHO,
    BINDER_TEST_RPC_ADD,
    BINDER_TEST_RPC_SUBTRACT,
    BINDER_TEST_RPC_MULTIPLY,
};

std::atomic<uint64_t> gNameIndex(0);
std::atomic<int32_t> gEventCount(0);
std::atomic<uint32_t> gLastEvent(0);
std::atomic<int32_t> gCallbackDeInitStatus(1);
std::atomic<int32_t> gCallbackUnregisterStatus(1);
IBinderInterface* gCallbackClient = nullptr;

std::string MakeIBinderName() {
    char buffer[128] = {};
    std::snprintf(buffer, sizeof(buffer), "spr_ibinder_test_%d_%llu", static_cast<int>(getpid()),
                  static_cast<unsigned long long>(gNameIndex.fetch_add(1)));
    return buffer;
}

bool WaitForCount(const std::atomic<int32_t>& count, int32_t expected, uint32_t timeoutMs) {
    for (uint32_t elapsedMs = 0; elapsedMs < timeoutMs; ++elapsedMs) {
        if (count.load() >= expected) {
            return true;
        }
        usleep(1000);
    }
    return count.load() >= expected;
}

void OnReentrantEvent(Parcel& event) {
    uint32_t eventId = 0;
    if (event.ReadUint32(eventId) != BINDER_STATUS_OK) {
        return;
    }

    gLastEvent.store(eventId);
    if (gCallbackClient != nullptr) {
        gCallbackDeInitStatus.store(gCallbackClient->DeInit());
        gCallbackUnregisterStatus.store(gCallbackClient->UnregisterEventCallback(OnReentrantEvent));
    }
    ++gEventCount;
}

class IBinderTestService : public BinderInterface {
public:
    IBinderTestService()
        : mTransactionCount(0) {
    }

    int32_t OnTransact(Parcel& data, Parcel& reply) override {
        int32_t command = 0;
        int32_t ret = data.ReadInt32(command);
        if (ret != BINDER_STATUS_OK) {
            return ret;
        }
        ++mTransactionCount;

        int32_t value = 0;
        if (command == BINDER_TEST_ECHO) {
            ret = data.ReadInt32(value);
            return ret == BINDER_STATUS_OK ? reply.WriteInt32(value) : ret;
        }
        if (command == BINDER_TEST_DELAY_ECHO) {
            int32_t delayMs = 0;
            ret = data.ReadInt32(delayMs);
            if (ret != BINDER_STATUS_OK) {
                return ret;
            }
            ret = data.ReadInt32(value);
            if (ret != BINDER_STATUS_OK) {
                return ret;
            }
            usleep(static_cast<useconds_t>(delayMs * 1000));
            return reply.WriteInt32(value);
        }
        return BINDER_STATUS_UNKNOWN_TRANSACTION;
    }

    const std::atomic<int32_t>& GetTransactionCount() const {
        return mTransactionCount;
    }

private:
    std::atomic<int32_t> mTransactionCount;
};

class BinderRpcTestService : public BinderInterface {
public:
    int32_t Add(int32_t left, int32_t right) {
        return left + right;
    }

    int32_t Subtract(int32_t left, int32_t right) {
        return left - right;
    }

    int32_t Multiply(int32_t left, int32_t right) {
        return left * right;
    }

    int32_t OnTransact(Parcel& data, Parcel& reply) override {
        int32_t ret = BINDER_STATUS_OK;
        int32_t command = 0;
        data.ReadInt32(command);

        switch (command) {
            case BINDER_TEST_RPC_ADD: {
                int32_t left = 0;
                int32_t right = 0;
                data.ReadInt32(left);
                data.ReadInt32(right);
                reply.WriteInt32(Add(left, right));
                break;
            }
            case BINDER_TEST_RPC_SUBTRACT: {
                int32_t left = 0;
                int32_t right = 0;
                data.ReadInt32(left);
                data.ReadInt32(right);
                reply.WriteInt32(Subtract(left, right));
                break;
            }
            case BINDER_TEST_RPC_MULTIPLY: {
                int32_t left = 0;
                int32_t right = 0;
                data.ReadInt32(left);
                data.ReadInt32(right);
                reply.WriteInt32(Multiply(left, right));
                break;
            }
            default:
                ret = BINDER_STATUS_UNKNOWN_TRANSACTION;
                break;
        }

        return ret;
    }
};

class BinderRpcTestClient : public IBinderInterface {
public:
    int32_t Add(int32_t left, int32_t right) {
        Parcel request;
        request.WriteInt32(BINDER_TEST_RPC_ADD);
        request.WriteInt32(left);
        request.WriteInt32(right);
        Parcel reply;
        Transact(request, reply, 1000);
        int32_t result = 0;
        reply.ReadInt32(result);
        return result;
    }

    int32_t Subtract(int32_t left, int32_t right) {
        Parcel request;
        request.WriteInt32(BINDER_TEST_RPC_SUBTRACT);
        request.WriteInt32(left);
        request.WriteInt32(right);
        Parcel reply;
        Transact(request, reply, 1000);
        int32_t result = 0;
        reply.ReadInt32(result);
        return result;
    }

    int32_t Multiply(int32_t left, int32_t right) {
        Parcel request;
        Parcel reply;
        int32_t result = 0;

        request.WriteInt32(BINDER_TEST_RPC_MULTIPLY);
        request.WriteInt32(left);
        request.WriteInt32(right);

        Transact(request, reply, 1000);
        reply.ReadInt32(result);
        return result;
    }
};

class UtilModules_IBinderInterface : public ::testing::Test {
protected:
    void SetUp() override {
        mName = MakeIBinderName();
        mPath = std::string(BINDER_USOCKET_ROOT_PATH) + mName + BINDER_USOCKET_FILE_SUFFIX;
        unlink(mPath.c_str());
        gEventCount.store(0);
        gLastEvent.store(0);
        gCallbackDeInitStatus.store(1);
        gCallbackUnregisterStatus.store(1);
        gCallbackClient = nullptr;
    }

    void TearDown() override {
        gCallbackClient = nullptr;
        unlink(mPath.c_str());
    }

    std::string mName;
    std::string mPath;
};

// 客户端异常：参数校验、未连接状态、重复初始化和重复释放
TEST_F(UtilModules_IBinderInterface, LifecycleAndArgumentValidation) {
    IBinderInterface client;
    Parcel request;
    Parcel reply;
    EXPECT_EQ(BINDER_STATUS_OK, client.DeInit());
    EXPECT_EQ(BINDER_STATUS_OK, client.DeInit());
    EXPECT_EQ(BINDER_STATUS_DISCONNECTED, client.Transact(request, reply));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, client.Transact(request, reply, -1));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, client.Init(""));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, client.Init(std::string(200, 'x')));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, client.Init(std::string("bad\0name", 8)));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, client.Init(mName, 0));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, client.Init(mName, -1));

    ASSERT_EQ(BINDER_STATUS_OK, client.Init(mName, 10));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, client.Init(mName, 10));
    EXPECT_EQ(BINDER_STATUS_DISCONNECTED, client.Transact(request, reply));
    EXPECT_EQ(BINDER_STATUS_OK, client.DeInit());
    EXPECT_EQ(BINDER_STATUS_OK, client.DeInit());
    ASSERT_EQ(BINDER_STATUS_OK, client.Init(mName, 10));
    EXPECT_EQ(BINDER_STATUS_OK, client.DeInit());
}

// 事务场景：验证单向请求、同步响应、未知命令和缺失参数
TEST_F(UtilModules_IBinderInterface, OneWaySynchronousAndApplicationErrors) {
    IBinderTestService service;
    ASSERT_EQ(BINDER_STATUS_OK, service.Init(mName));
    IBinderInterface client;
    ASSERT_EQ(BINDER_STATUS_OK, client.Init(mName));

    Parcel request;
    ASSERT_EQ(BINDER_STATUS_OK, request.WriteInt32(BINDER_TEST_ECHO));
    ASSERT_EQ(BINDER_STATUS_OK, request.WriteInt32(19));
    Parcel reply;
    EXPECT_EQ(BINDER_STATUS_OK, client.Transact(request, reply, 0));
    ASSERT_TRUE(WaitForCount(service.GetTransactionCount(), 1, 500));

    int32_t output = 0;
    ASSERT_EQ(BINDER_STATUS_OK, client.Transact(request, reply, 1000));
    EXPECT_EQ(BINDER_STATUS_OK, reply.ReadInt32(output));
    EXPECT_EQ(19, output);

    Parcel unknownRequest;
    ASSERT_EQ(BINDER_STATUS_OK, unknownRequest.WriteInt32(999));
    EXPECT_EQ(BINDER_STATUS_UNKNOWN_TRANSACTION, client.Transact(unknownRequest, reply, 1000));

    Parcel missingArgument;
    ASSERT_EQ(BINDER_STATUS_OK, missingArgument.WriteInt32(BINDER_TEST_ECHO));
    EXPECT_EQ(BINDER_STATUS_INVALID_DATA, client.Transact(missingArgument, reply, 1000));
}

// 并发场景：多个线程共享一个客户端时响应仍对应各自事务
TEST_F(UtilModules_IBinderInterface, ConcurrentTransactionsKeepRepliesMatched) {
    IBinderTestService service;
    ASSERT_EQ(BINDER_STATUS_OK, service.Init(mName));
    IBinderInterface client;
    ASSERT_EQ(BINDER_STATUS_OK, client.Init(mName));

    const int32_t requestCount = 12;
    std::vector<int32_t> statuses(requestCount, BINDER_STATUS_DISCONNECTED);
    std::vector<int32_t> replies(requestCount, 0);
    std::vector<std::thread> threads;
    for (int32_t i = 0; i < requestCount; ++i) {
        threads.emplace_back([&client, &statuses, &replies, i]() {
            Parcel request;
            int32_t ret = request.WriteInt32(BINDER_TEST_ECHO);
            if (ret == BINDER_STATUS_OK) {
                ret = request.WriteInt32(i * 17 - 31);
            }
            Parcel reply;
            if (ret == BINDER_STATUS_OK) {
                ret = client.Transact(request, reply, 2000);
            }
            if (ret == BINDER_STATUS_OK) {
                ret = reply.ReadInt32(replies[i]);
            }
            statuses[i] = ret;
        });
    }
    for (std::thread& thread : threads) {
        thread.join();
    }

    for (int32_t i = 0; i < requestCount; ++i) {
        EXPECT_EQ(BINDER_STATUS_OK, statuses[i]);
        EXPECT_EQ(i * 17 - 31, replies[i]);
    }
}

// 断线异常：事务等待响应期间服务端退出时等待方返回断连状态
TEST_F(UtilModules_IBinderInterface, PendingTransactionIsReleasedWhenServiceStops) {
    IBinderTestService service;
    ASSERT_EQ(BINDER_STATUS_OK, service.Init(mName));
    IBinderInterface client;
    ASSERT_EQ(BINDER_STATUS_OK, client.Init(mName));

    Parcel handshake;
    ASSERT_EQ(BINDER_STATUS_OK, handshake.WriteInt32(BINDER_TEST_ECHO));
    ASSERT_EQ(BINDER_STATUS_OK, handshake.WriteInt32(1));
    Parcel reply;
    ASSERT_EQ(BINDER_STATUS_OK, client.Transact(handshake, reply, 1000));

    std::atomic<int32_t> transactionStatus(BINDER_STATUS_TIMEOUT);
    std::thread transaction([&client, &transactionStatus]() {
        Parcel request;
        int32_t ret = request.WriteInt32(BINDER_TEST_DELAY_ECHO);
        if (ret == BINDER_STATUS_OK) {
            ret = request.WriteInt32(300);
        }
        if (ret == BINDER_STATUS_OK) {
            ret = request.WriteInt32(2);
        }
        Parcel transactionReply;
        if (ret == BINDER_STATUS_OK) {
            ret = client.Transact(request, transactionReply, 2000);
        }
        transactionStatus.store(ret);
    });

    bool transactionStarted = WaitForCount(service.GetTransactionCount(), 2, 500);
    EXPECT_TRUE(transactionStarted);
    if (!transactionStarted) {
        transaction.join();
        return;
    }
    EXPECT_EQ(BINDER_STATUS_OK, service.DeInit());
    transaction.join();
    EXPECT_EQ(BINDER_STATUS_DISCONNECTED, transactionStatus.load());
    EXPECT_EQ(BINDER_STATUS_DISCONNECTED, client.Transact(handshake, reply, 1000));
}

// 回调异常：回调线程重入 DeInit 被拒绝，自注销后不再收到事件
TEST_F(UtilModules_IBinderInterface, EventCallbackCanUnregisterAndRejectWorkerDeInit) {
    IBinderTestService service;
    ASSERT_EQ(BINDER_STATUS_OK, service.Init(mName));
    IBinderInterface client;
    ASSERT_EQ(BINDER_STATUS_OK, client.Init(mName));
    gCallbackClient = &client;

    Parcel request;
    ASSERT_EQ(BINDER_STATUS_OK, request.WriteInt32(BINDER_TEST_ECHO));
    ASSERT_EQ(BINDER_STATUS_OK, request.WriteInt32(1));
    Parcel reply;
    ASSERT_EQ(BINDER_STATUS_OK, client.Transact(request, reply, 1000));
    ASSERT_EQ(BINDER_STATUS_OK, client.RegisterEventCallback(OnReentrantEvent));

    EXPECT_EQ(BINDER_STATUS_OK, service.PostAEvent(42));
    ASSERT_TRUE(WaitForCount(gEventCount, 1, 500));
    EXPECT_EQ(42U, gLastEvent.load());
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, gCallbackDeInitStatus.load());
    EXPECT_EQ(BINDER_STATUS_OK, gCallbackUnregisterStatus.load());

    EXPECT_EQ(BINDER_STATUS_OK, service.PostAEvent(43));
    usleep(30000);
    EXPECT_EQ(1, gEventCount.load());
    EXPECT_EQ(BINDER_STATUS_OK, client.Transact(request, reply, 1000));
}

// RPC 场景：客户端与服务端采用一致的 Add 接口，由客户端封装远程调用
TEST_F(UtilModules_IBinderInterface, ClientRpcApiRequestResponse) {
    BinderRpcTestService service;
    ASSERT_EQ(BINDER_STATUS_OK, service.Init(mName));
    BinderRpcTestClient client;
    ASSERT_EQ(BINDER_STATUS_OK, client.Init(mName));

    EXPECT_EQ(42, client.Add(19, 23));
    EXPECT_EQ(-58, client.Add(-80, 22));
    EXPECT_EQ(-4, client.Subtract(19, 23));
    EXPECT_EQ(-437, client.Multiply(19, -23));
}

// 并发 RPC：多个线程共享同一客户端交错调用加、减、乘命令
TEST_F(UtilModules_IBinderInterface, ConcurrentRpcClientCalls) {
    BinderRpcTestService service;
    ASSERT_EQ(BINDER_STATUS_OK, service.Init(mName));
    BinderRpcTestClient client;
    ASSERT_EQ(BINDER_STATUS_OK, client.Init(mName));

    const int32_t threadCount = 8;
    const int32_t callsPerThread = 8;
    const int32_t commandsPerCall = 3;
    std::vector<int32_t> results(threadCount * callsPerThread * commandsPerCall, 0);
    std::vector<std::thread> threads;
    for (int32_t threadIndex = 0; threadIndex < threadCount; ++threadIndex) {
        threads.emplace_back([&client, &results, threadIndex, callsPerThread]() {
            for (int32_t callIndex = 0; callIndex < callsPerThread; ++callIndex) {
                int32_t left = threadIndex * 100 + callIndex + 1;
                int32_t right = callIndex + 2;
                size_t resultIndex = static_cast<size_t>((threadIndex * callsPerThread + callIndex) * 3);
                results[resultIndex] = client.Add(left, right);
                results[resultIndex + 1] = client.Subtract(left, right);
                results[resultIndex + 2] = client.Multiply(left, right);
            }
        });
    }
    for (std::thread& thread : threads) {
        thread.join();
    }

    for (int32_t threadIndex = 0; threadIndex < threadCount; ++threadIndex) {
        for (int32_t callIndex = 0; callIndex < callsPerThread; ++callIndex) {
            int32_t left = threadIndex * 100 + callIndex + 1;
            int32_t right = callIndex + 2;
            size_t resultIndex = static_cast<size_t>((threadIndex * callsPerThread + callIndex) * commandsPerCall);
            EXPECT_EQ(left + right, results[resultIndex]);
            EXPECT_EQ(left - right, results[resultIndex + 1]);
            EXPECT_EQ(left * right, results[resultIndex + 2]);
        }
    }
}
