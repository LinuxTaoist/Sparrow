/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2026  <dx_65535@163.com>.
 *
 *  @file       : TestBinderInterface.cc
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Binder util module internal tests.
 *  @date       : 2026/11/26
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <atomic>
#include <cstdio>
#include <ctime>
#include <string>
#include <cstring>
#include <vector>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include "BinderDefs.h"
#include "BinderInterface.h"
#include "IBinderInterface.h"
#include "gtest/gtest.h"

namespace {

enum BinderTestCommand : int32_t {
    BINDER_TEST_ECHO_INT32 = 1,
    BINDER_TEST_ECHO_TYPES,
    BINDER_TEST_DELAY_ECHO,
    BINDER_TEST_EMPTY_REPLY,
    BINDER_TEST_READ_MISSING_VALUE,
};

std::atomic<uint64_t> gNameIndex(0);
std::atomic<int32_t> gEventCount(0);
std::atomic<uint32_t> gLastEvent(0);
std::atomic<uint32_t> gLastEventDataSize(0);
std::atomic<uint8_t> gLastEventDataFirst(0);
std::atomic<int32_t> gDeathCount(0);

std::string MakeBinderName() {
    struct timespec now = {};
    clock_gettime(CLOCK_MONOTONIC, &now);
    char buffer[128] = {};
    std::snprintf(buffer, sizeof(buffer), "spr_binder_%d_%ld_%llu", static_cast<int>(getpid()), now.tv_nsec,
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

int32_t TransactInt32(IBinderInterface& client, int32_t command, int32_t input, int32_t& output,
                      int32_t timeoutMs = 1000) {
    Parcel request;
    int32_t ret = request.WriteInt32(command);
    if (ret != BINDER_STATUS_OK) {
        return ret;
    }
    ret = request.WriteInt32(input);
    if (ret != BINDER_STATUS_OK) {
        return ret;
    }

    Parcel reply;
    ret = client.Transact(request, reply, timeoutMs);
    if (ret != BINDER_STATUS_OK) {
        return ret;
    }
    return reply.ReadInt32(output);
}

void OnBinderEvent(Parcel& event) {
    uint32_t eventId = 0;
    if (event.ReadUint32(eventId) != BINDER_STATUS_OK) {
        return;
    }

    uint8_t data[8] = {};
    uint32_t size = sizeof(data);
    int32_t ret = event.ReadData(data, size, sizeof(data));
    if (ret != BINDER_STATUS_OK && ret != BINDER_STATUS_INVALID_DATA) {
        return;
    }

    gLastEvent.store(eventId);
    gLastEventDataSize.store(ret == BINDER_STATUS_OK ? size : 0);
    gLastEventDataFirst.store(size > 0 ? data[0] : 0);
    ++gEventCount;
}

void OnBinderDeath() {
    ++gDeathCount;
}

void ResetCallbackState() {
    gEventCount.store(0);
    gLastEvent.store(0);
    gLastEventDataSize.store(0);
    gLastEventDataFirst.store(0);
    gDeathCount.store(0);
}

class BinderTestService : public BinderInterface {
public:
    BinderTestService()
        : mTransactionCount(0) {
    }

    int32_t OnTransact(Parcel& data, Parcel& reply) override {
        int32_t command = 0;
        int32_t ret = data.ReadInt32(command);
        if (ret != BINDER_STATUS_OK) {
            return ret;
        }
        ++mTransactionCount;

        switch (command) {
            case BINDER_TEST_ECHO_INT32: {
                int32_t value = 0;
                ret = data.ReadInt32(value);
                return ret == BINDER_STATUS_OK ? reply.WriteInt32(value) : ret;
            }
            case BINDER_TEST_ECHO_TYPES:
                return EchoTypes(data, reply);
            case BINDER_TEST_DELAY_ECHO: {
                int32_t delayMs = 0;
                int32_t value = 0;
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
            case BINDER_TEST_EMPTY_REPLY:
                return BINDER_STATUS_OK;
            case BINDER_TEST_READ_MISSING_VALUE: {
                int32_t value = 0;
                return data.ReadInt32(value);
            }
            default:
                return BINDER_STATUS_UNKNOWN_TRANSACTION;
        }
    }

    const std::atomic<int32_t>& GetTransactionCount() const {
        return mTransactionCount;
    }

private:
    int32_t EchoTypes(Parcel& data, Parcel& reply) {
        bool valueBool = false;
        int8_t valueInt8 = 0;
        uint8_t valueUint8 = 0;
        int16_t valueInt16 = 0;
        uint16_t valueUint16 = 0;
        int32_t valueInt32 = 0;
        uint32_t valueUint32 = 0;
        int64_t valueInt64 = 0;
        uint64_t valueUint64 = 0;
        float valueFloat = 0;
        double valueDouble = 0;
        std::string valueString;
        std::vector<uint8_t> valueBytes;
        uint8_t valueData[4] = {};
        uint32_t valueDataSize = sizeof(valueData);
        int32_t ret = data.ReadBool(valueBool);
        if (ret != BINDER_STATUS_OK) return ret;
        ret = data.ReadInt8(valueInt8);
        if (ret != BINDER_STATUS_OK) return ret;
        ret = data.ReadUint8(valueUint8);
        if (ret != BINDER_STATUS_OK) return ret;
        ret = data.ReadInt16(valueInt16);
        if (ret != BINDER_STATUS_OK) return ret;
        ret = data.ReadUint16(valueUint16);
        if (ret != BINDER_STATUS_OK) return ret;
        ret = data.ReadInt32(valueInt32);
        if (ret != BINDER_STATUS_OK) return ret;
        ret = data.ReadUint32(valueUint32);
        if (ret != BINDER_STATUS_OK) return ret;
        ret = data.ReadInt64(valueInt64);
        if (ret != BINDER_STATUS_OK) return ret;
        ret = data.ReadUint64(valueUint64);
        if (ret != BINDER_STATUS_OK) return ret;
        ret = data.ReadFloat(valueFloat);
        if (ret != BINDER_STATUS_OK) return ret;
        ret = data.ReadDouble(valueDouble);
        if (ret != BINDER_STATUS_OK) return ret;
        ret = data.ReadString(valueString);
        if (ret != BINDER_STATUS_OK) return ret;
        ret = data.ReadBytes(valueBytes);
        if (ret != BINDER_STATUS_OK) return ret;
        ret = data.ReadData(valueData, valueDataSize, sizeof(valueData));
        if (ret != BINDER_STATUS_OK) return ret;

        ret = reply.WriteBool(valueBool);
        if (ret != BINDER_STATUS_OK) return ret;
        ret = reply.WriteInt8(valueInt8);
        if (ret != BINDER_STATUS_OK) return ret;
        ret = reply.WriteUint8(valueUint8);
        if (ret != BINDER_STATUS_OK) return ret;
        ret = reply.WriteInt16(valueInt16);
        if (ret != BINDER_STATUS_OK) return ret;
        ret = reply.WriteUint16(valueUint16);
        if (ret != BINDER_STATUS_OK) return ret;
        ret = reply.WriteInt32(valueInt32);
        if (ret != BINDER_STATUS_OK) return ret;
        ret = reply.WriteUint32(valueUint32);
        if (ret != BINDER_STATUS_OK) return ret;
        ret = reply.WriteInt64(valueInt64);
        if (ret != BINDER_STATUS_OK) return ret;
        ret = reply.WriteUint64(valueUint64);
        if (ret != BINDER_STATUS_OK) return ret;
        ret = reply.WriteFloat(valueFloat);
        if (ret != BINDER_STATUS_OK) return ret;
        ret = reply.WriteDouble(valueDouble);
        if (ret != BINDER_STATUS_OK) return ret;
        ret = reply.WriteString(valueString);
        if (ret != BINDER_STATUS_OK) return ret;
        ret = reply.WriteBytes(valueBytes);
        if (ret != BINDER_STATUS_OK) return ret;
        return reply.WriteData(valueData, valueDataSize);
    }

private:
    std::atomic<int32_t> mTransactionCount;
};

bool SendMalformedData(const std::string& path) {
    int32_t fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        return false;
    }

    sockaddr_un address = {};
    address.sun_family = AF_UNIX;
    std::snprintf(address.sun_path, sizeof(address.sun_path), "%s", path.c_str());
    if (connect(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0) {
        close(fd);
        return false;
    }

    const uint8_t bytes[] = {0xFF, 'B', 'P', 'R', 'C', 0x04, 0x01};
    ssize_t count = send(fd, bytes, sizeof(bytes), 0);
    close(fd);
    return count == static_cast<ssize_t>(sizeof(bytes));
}

} // namespace

class UtilModules_Binder : public ::testing::Test {
protected:
    void SetUp() override {
        mName = MakeBinderName();
        mPath = std::string(BINDER_USOCKET_ROOT_PATH) + mName + BINDER_USOCKET_FILE_SUFFIX;
        unlink(mPath.c_str());
        ResetCallbackState();
    }

    void TearDown() override {
        unlink(mPath.c_str());
    }

protected:
    std::string mName;
    std::string mPath;
};

// --------------------------------------------------------------------------------------------------------------------
// - Parcel 数据读写：支持类型、类型校验、空值、拷贝和容量异常
// --------------------------------------------------------------------------------------------------------------------
// 协议场景：所有 Parcel 数据类型通过 Binder 请求和响应完整往返
TEST_F(UtilModules_Binder, ParcelAllValueTypesRoundTrip) {
    BinderTestService service;
    ASSERT_EQ(BINDER_STATUS_OK, service.Init(mName));
    IBinderInterface client;
    ASSERT_EQ(BINDER_STATUS_OK, client.Init(mName));

    Parcel request;
    ASSERT_EQ(BINDER_STATUS_OK, request.WriteInt32(BINDER_TEST_ECHO_TYPES));
    ASSERT_EQ(BINDER_STATUS_OK, request.WriteBool(true));
    ASSERT_EQ(BINDER_STATUS_OK, request.WriteInt8(-8));
    ASSERT_EQ(BINDER_STATUS_OK, request.WriteUint8(250));
    ASSERT_EQ(BINDER_STATUS_OK, request.WriteInt16(-1234));
    ASSERT_EQ(BINDER_STATUS_OK, request.WriteUint16(0xABCD));
    ASSERT_EQ(BINDER_STATUS_OK, request.WriteInt32(-12345678));
    ASSERT_EQ(BINDER_STATUS_OK, request.WriteUint32(0xFEDCBA98U));
    ASSERT_EQ(BINDER_STATUS_OK, request.WriteInt64(-1234567890123LL));
    ASSERT_EQ(BINDER_STATUS_OK, request.WriteUint64(0xFEDCBA9876543210ULL));
    ASSERT_EQ(BINDER_STATUS_OK, request.WriteFloat(3.25F));
    ASSERT_EQ(BINDER_STATUS_OK, request.WriteDouble(-9.5));
    ASSERT_EQ(BINDER_STATUS_OK, request.WriteString(std::string("a\0b", 3)));
    const std::vector<uint8_t> bytes = {0x00, 0x7F, 0xFF};
    ASSERT_EQ(BINDER_STATUS_OK, request.WriteBytes(bytes));
    uint8_t data[] = {0x10, 0x20, 0x30, 0x40};
    ASSERT_EQ(BINDER_STATUS_OK, request.WriteData(data, sizeof(data)));

    Parcel reply;
    ASSERT_EQ(BINDER_STATUS_OK, client.Transact(request, reply, 1000));
    bool valueBool = false;
    int8_t valueInt8 = 0;
    uint8_t valueUint8 = 0;
    int16_t valueInt16 = 0;
    uint16_t valueUint16 = 0;
    int32_t valueInt32 = 0;
    uint32_t valueUint32 = 0;
    int64_t valueInt64 = 0;
    uint64_t valueUint64 = 0;
    float valueFloat = 0;
    double valueDouble = 0;
    std::string valueString;
    std::vector<uint8_t> valueBytes;
    uint8_t valueData[4] = {};
    uint32_t valueDataSize = sizeof(valueData);

    EXPECT_EQ(BINDER_STATUS_OK, reply.ReadBool(valueBool));
    EXPECT_EQ(BINDER_STATUS_OK, reply.ReadInt8(valueInt8));
    EXPECT_EQ(BINDER_STATUS_OK, reply.ReadUint8(valueUint8));
    EXPECT_EQ(BINDER_STATUS_OK, reply.ReadInt16(valueInt16));
    EXPECT_EQ(BINDER_STATUS_OK, reply.ReadUint16(valueUint16));
    EXPECT_EQ(BINDER_STATUS_OK, reply.ReadInt32(valueInt32));
    EXPECT_EQ(BINDER_STATUS_OK, reply.ReadUint32(valueUint32));
    EXPECT_EQ(BINDER_STATUS_OK, reply.ReadInt64(valueInt64));
    EXPECT_EQ(BINDER_STATUS_OK, reply.ReadUint64(valueUint64));
    EXPECT_EQ(BINDER_STATUS_OK, reply.ReadFloat(valueFloat));
    EXPECT_EQ(BINDER_STATUS_OK, reply.ReadDouble(valueDouble));
    EXPECT_EQ(BINDER_STATUS_OK, reply.ReadString(valueString));
    EXPECT_EQ(BINDER_STATUS_OK, reply.ReadBytes(valueBytes));
    EXPECT_EQ(BINDER_STATUS_OK, reply.ReadData(valueData, valueDataSize, sizeof(valueData)));

    EXPECT_TRUE(valueBool);
    EXPECT_EQ(-8, valueInt8);
    EXPECT_EQ(250, valueUint8);
    EXPECT_EQ(-1234, valueInt16);
    EXPECT_EQ(0xABCD, valueUint16);
    EXPECT_EQ(-12345678, valueInt32);
    EXPECT_EQ(0xFEDCBA98U, valueUint32);
    EXPECT_EQ(-1234567890123LL, valueInt64);
    EXPECT_EQ(0xFEDCBA9876543210ULL, valueUint64);
    EXPECT_FLOAT_EQ(3.25F, valueFloat);
    EXPECT_DOUBLE_EQ(-9.5, valueDouble);
    EXPECT_EQ(std::string("a\0b", 3), valueString);
    EXPECT_EQ(bytes, valueBytes);
    ASSERT_EQ(sizeof(data), valueDataSize);
    EXPECT_EQ(0, std::memcmp(data, valueData, sizeof(data)));
    EXPECT_EQ(BINDER_STATUS_INVALID_DATA, reply.ReadUint8(valueUint8));
}

// 协议异常：字段类型不匹配或读取越界时不推进读取位置
TEST_F(UtilModules_Binder, ParcelTypeMismatchAndExhaustedRead) {
    Parcel parcel;
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteInt32(42));
    Parcel copied(parcel);
    Parcel assigned;
    assigned = parcel;

    uint32_t wrongType = 0;
    EXPECT_EQ(BINDER_STATUS_INVALID_DATA, parcel.ReadUint32(wrongType));
    int32_t value = 0;
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadInt32(value));
    EXPECT_EQ(42, value);
    EXPECT_EQ(BINDER_STATUS_INVALID_DATA, parcel.ReadInt32(value));

    EXPECT_EQ(BINDER_STATUS_OK, copied.ReadInt32(value));
    EXPECT_EQ(42, value);
    EXPECT_EQ(BINDER_STATUS_OK, assigned.ReadInt32(value));
    EXPECT_EQ(42, value);
}

// 协议场景：空字符串、空字节数组和空 DATA 可正常读写
TEST_F(UtilModules_Binder, ParcelEmptyValuesRoundTrip) {
    Parcel parcel;
    const std::vector<uint8_t> emptyBytes;
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteString(std::string()));
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteBytes(emptyBytes));
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteData(nullptr, 0));

    std::string valueString("non-empty");
    std::vector<uint8_t> valueBytes(1, 0xFF);
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadString(valueString));
    EXPECT_TRUE(valueString.empty());
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadBytes(valueBytes));
    EXPECT_TRUE(valueBytes.empty());
    uint32_t size = 0;
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadData(nullptr, size, 0));
    EXPECT_EQ(0U, size);
}

// 协议异常：DATA 空指针、容量不足和重试读取
TEST_F(UtilModules_Binder, ParcelDataArgumentAndCapacityValidation) {
    Parcel parcel;
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, parcel.WriteData(nullptr, 1));
    uint8_t input[] = {1, 2, 3};
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteData(input, sizeof(input)));

    uint8_t smallBuffer[2] = {};
    uint32_t size = 0;
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, parcel.ReadData(smallBuffer, size, sizeof(smallBuffer)));
    EXPECT_EQ(sizeof(input), size);

    size = 0;
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, parcel.ReadData(nullptr, size, sizeof(input)));
    EXPECT_EQ(sizeof(input), size);

    uint8_t output[3] = {};
    size = sizeof(output);
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadData(output, size, sizeof(output)));
    EXPECT_EQ(sizeof(input), size);
    EXPECT_EQ(0, std::memcmp(input, output, sizeof(input)));
}

// --------------------------------------------------------------------------------------------------------------------
// - Binder 服务/客户端生命周期、IPC 事务、事件通知和断线恢复
// --------------------------------------------------------------------------------------------------------------------
// 服务异常：校验 socket 名称、重复初始化、重复释放和重新初始化
TEST_F(UtilModules_Binder, ServiceLifecycleAndPathValidation) {
    BinderTestService service;
    EXPECT_EQ(BINDER_STATUS_OK, service.DeInit());
    EXPECT_EQ(BINDER_STATUS_DISCONNECTED, service.PostAEvent(1));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, service.Init(""));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, service.Init(std::string(200, 'x')));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, service.Init(std::string("bad\0name", 8)));

    ASSERT_EQ(BINDER_STATUS_OK, service.Init(mName));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, service.Init(mName));
    EXPECT_EQ(BINDER_STATUS_OK, service.DeInit());
    EXPECT_EQ(BINDER_STATUS_OK, service.DeInit());
    EXPECT_NE(0, access(mPath.c_str(), F_OK));

    ASSERT_EQ(BINDER_STATUS_OK, service.Init(mName));
    EXPECT_EQ(BINDER_STATUS_OK, service.DeInit());
}

// 客户端异常：参数错误、服务缺失、重复初始化以及重复释放
TEST_F(UtilModules_Binder, ClientLifecycleAndDisconnectedTransaction) {
    IBinderInterface client;
    Parcel request;
    Parcel reply;
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, client.Transact(request, reply, -1));
    EXPECT_EQ(BINDER_STATUS_DISCONNECTED, client.Transact(request, reply));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, client.RegisterEventCallback(nullptr));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, client.UnregisterEventCallback(OnBinderEvent));
    EXPECT_EQ(BINDER_STATUS_OK, client.RegisterEventCallback(OnBinderEvent));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, client.RegisterEventCallback(OnBinderEvent));
    EXPECT_EQ(BINDER_STATUS_OK, client.UnregisterEventCallback(OnBinderEvent));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, client.UnregisterEventCallback(OnBinderEvent));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, client.RegisterDeathCallback(nullptr));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, client.UnregisterDeathCallback(OnBinderDeath));
    EXPECT_EQ(BINDER_STATUS_OK, client.RegisterDeathCallback(OnBinderDeath));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, client.RegisterDeathCallback(OnBinderDeath));
    EXPECT_EQ(BINDER_STATUS_OK, client.UnregisterDeathCallback(OnBinderDeath));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, client.UnregisterDeathCallback(OnBinderDeath));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, client.Init(std::string(200, 'x')));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, client.Init(std::string("bad\0name", 8)));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, client.Init(mName, 0));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, client.Init(mName, -1));

    ASSERT_EQ(BINDER_STATUS_OK, client.Init(mName, 10));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, client.Init(mName, 10));
    EXPECT_EQ(BINDER_STATUS_DISCONNECTED, client.Transact(request, reply));
    EXPECT_EQ(BINDER_STATUS_OK, client.DeInit());
    EXPECT_EQ(BINDER_STATUS_OK, client.DeInit());
    EXPECT_EQ(BINDER_STATUS_DISCONNECTED, client.Transact(request, reply));
}

// 协议场景：客户端请求经 Unix socket 到服务端处理并收到响应
TEST_F(UtilModules_Binder, TransactionEchoAndApplicationErrors) {
    BinderTestService service;
    ASSERT_EQ(BINDER_STATUS_OK, service.Init(mName));
    IBinderInterface client;
    ASSERT_EQ(BINDER_STATUS_OK, client.Init(mName));

    int32_t output = 0;
    EXPECT_EQ(BINDER_STATUS_OK, TransactInt32(client, BINDER_TEST_ECHO_INT32, -123456, output));
    EXPECT_EQ(-123456, output);

    Parcel unknownRequest;
    ASSERT_EQ(BINDER_STATUS_OK, unknownRequest.WriteInt32(999));
    Parcel reply;
    EXPECT_EQ(BINDER_STATUS_UNKNOWN_TRANSACTION, client.Transact(unknownRequest, reply, 1000));

    Parcel missingValueRequest;
    ASSERT_EQ(BINDER_STATUS_OK, missingValueRequest.WriteInt32(BINDER_TEST_READ_MISSING_VALUE));
    EXPECT_EQ(BINDER_STATUS_INVALID_DATA, client.Transact(missingValueRequest, reply, 1000));

    Parcel emptyReplyRequest;
    ASSERT_EQ(BINDER_STATUS_OK, emptyReplyRequest.WriteInt32(BINDER_TEST_EMPTY_REPLY));
    ASSERT_EQ(BINDER_STATUS_OK, client.Transact(emptyReplyRequest, reply, 1000));
    EXPECT_EQ(BINDER_STATUS_INVALID_DATA, reply.ReadInt32(output));
}

// 事务异常：负超时非法，零超时单向发送，超时后的迟到响应不影响后续事务
TEST_F(UtilModules_Binder, TransactionTimeoutOneWayAndLateReply) {
    BinderTestService service;
    ASSERT_EQ(BINDER_STATUS_OK, service.Init(mName));
    IBinderInterface client;
    ASSERT_EQ(BINDER_STATUS_OK, client.Init(mName));

    Parcel request;
    ASSERT_EQ(BINDER_STATUS_OK, request.WriteInt32(BINDER_TEST_ECHO_INT32));
    ASSERT_EQ(BINDER_STATUS_OK, request.WriteInt32(7));
    Parcel reply;
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, client.Transact(request, reply, -1));
    EXPECT_EQ(BINDER_STATUS_OK, client.Transact(request, reply, 0));
    ASSERT_TRUE(WaitForCount(service.GetTransactionCount(), 1, 500));

    Parcel delayedRequest;
    ASSERT_EQ(BINDER_STATUS_OK, delayedRequest.WriteInt32(BINDER_TEST_DELAY_ECHO));
    ASSERT_EQ(BINDER_STATUS_OK, delayedRequest.WriteInt32(100));
    ASSERT_EQ(BINDER_STATUS_OK, delayedRequest.WriteInt32(99));
    EXPECT_EQ(BINDER_STATUS_TIMEOUT, client.Transact(delayedRequest, reply, 10));
    usleep(150000);

    int32_t output = 0;
    EXPECT_EQ(BINDER_STATUS_OK, TransactInt32(client, BINDER_TEST_ECHO_INT32, 123, output));
    EXPECT_EQ(123, output);
}

// 帧异常：超过最大帧长的请求在编码阶段被拒绝
TEST_F(UtilModules_Binder, TransactionRejectsOversizedFrame) {
    BinderTestService service;
    ASSERT_EQ(BINDER_STATUS_OK, service.Init(mName));
    IBinderInterface client;
    ASSERT_EQ(BINDER_STATUS_OK, client.Init(mName));

    Parcel request;
    ASSERT_EQ(BINDER_STATUS_OK, request.WriteString(std::string(BINDER_MAX_FRAME_SIZE, 'x')));
    Parcel reply;
    EXPECT_EQ(BINDER_STATUS_INVALID_DATA, client.Transact(request, reply, 1000));
}

// 协议异常：无效帧不会破坏同一服务上的其他客户端事务
TEST_F(UtilModules_Binder, ServerIgnoresMalformedClientFrame) {
    BinderTestService service;
    ASSERT_EQ(BINDER_STATUS_OK, service.Init(mName));
    IBinderInterface client;
    ASSERT_EQ(BINDER_STATUS_OK, client.Init(mName));

    ASSERT_TRUE(SendMalformedData(mPath));
    int32_t output = 0;
    EXPECT_EQ(BINDER_STATUS_OK, TransactInt32(client, BINDER_TEST_ECHO_INT32, 314, output));
    EXPECT_EQ(314, output);
}

// 事件场景：校验回调注册、事件数据传递和空载荷
TEST_F(UtilModules_Binder, EventCallbackRegistrationAndDelivery) {
    BinderTestService service;
    ASSERT_EQ(BINDER_STATUS_OK, service.Init(mName));
    IBinderInterface client;
    ASSERT_EQ(BINDER_STATUS_OK, client.Init(mName));

    int32_t output = 0;
    ASSERT_EQ(BINDER_STATUS_OK, TransactInt32(client, BINDER_TEST_ECHO_INT32, 1, output));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, client.RegisterEventCallback(nullptr));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, client.UnregisterEventCallback(OnBinderEvent));
    ASSERT_EQ(BINDER_STATUS_OK, client.RegisterEventCallback(OnBinderEvent));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, client.RegisterEventCallback(OnBinderEvent));

    uint8_t oversizedPayload = 0;
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, service.PostAEvent(1, nullptr, 1));
    EXPECT_EQ(BINDER_STATUS_INVALID_DATA, service.PostAEvent(1, &oversizedPayload, UINT32_MAX));
    EXPECT_EQ(BINDER_STATUS_INVALID_DATA,
              service.PostAEvent(1, &oversizedPayload, BINDER_MAX_FRAME_SIZE));
    uint8_t payload[] = {0xA5, 0x5A, 0x01};
    EXPECT_EQ(BINDER_STATUS_OK, service.PostAEvent(42, payload, sizeof(payload)));
    ASSERT_TRUE(WaitForCount(gEventCount, 1, 500));
    EXPECT_EQ(42U, gLastEvent.load());
    EXPECT_EQ(sizeof(payload), gLastEventDataSize.load());
    EXPECT_EQ(payload[0], gLastEventDataFirst.load());

    EXPECT_EQ(BINDER_STATUS_OK, service.PostAEvent(99));
    ASSERT_TRUE(WaitForCount(gEventCount, 2, 500));
    EXPECT_EQ(99U, gLastEvent.load());
    EXPECT_EQ(0U, gLastEventDataSize.load());
    EXPECT_EQ(BINDER_STATUS_OK, client.UnregisterEventCallback(OnBinderEvent));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, client.UnregisterEventCallback(OnBinderEvent));
}

// 连接场景：客户端先启动后等待服务出现，服务重启后自动恢复事务
TEST_F(UtilModules_Binder, ClientReconnectsAfterServiceRestart) {
    IBinderInterface client;
    ASSERT_EQ(BINDER_STATUS_OK, client.Init(mName, 10));
    EXPECT_EQ(BINDER_STATUS_OK, client.RegisterDeathCallback(OnBinderDeath));
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, client.RegisterDeathCallback(OnBinderDeath));

    BinderTestService service;
    ASSERT_EQ(BINDER_STATUS_OK, service.Init(mName));
    int32_t output = 0;
    int32_t ret = BINDER_STATUS_DISCONNECTED;
    for (int32_t attempt = 0; attempt < 200 && ret == BINDER_STATUS_DISCONNECTED; ++attempt) {
        ret = TransactInt32(client, BINDER_TEST_ECHO_INT32, 11, output);
        if (ret == BINDER_STATUS_DISCONNECTED) {
            usleep(10000);
        }
    }
    ASSERT_EQ(BINDER_STATUS_OK, ret);
    EXPECT_EQ(11, output);

    ASSERT_EQ(BINDER_STATUS_OK, service.DeInit());
    ASSERT_TRUE(WaitForCount(gDeathCount, 1, 1000));
    ASSERT_EQ(BINDER_STATUS_OK, service.Init(mName));

    ret = BINDER_STATUS_DISCONNECTED;
    for (int32_t attempt = 0; attempt < 200 && ret == BINDER_STATUS_DISCONNECTED; ++attempt) {
        ret = TransactInt32(client, BINDER_TEST_ECHO_INT32, 22, output);
        if (ret == BINDER_STATUS_DISCONNECTED) {
            usleep(10000);
        }
    }
    EXPECT_EQ(BINDER_STATUS_OK, ret);
    EXPECT_EQ(22, output);
    EXPECT_EQ(BINDER_STATUS_OK, client.UnregisterDeathCallback(OnBinderDeath));
}
