/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2026  <dx_65535@163.com>.
 *
 *  @file       : TestParcel.cc
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Binder Parcel unit tests.
 *  @date       : 2026/11/26
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <cmath>
#include <cstring>
#include <limits>
#include <string>
#include <vector>
#include "Parcel.h"
#include "gtest/gtest.h"

// 测试整数边界值和布尔值的序列化读写
TEST(UtilModules_Parcel, IntegerAndBooleanBoundaries) {
    Parcel parcel;
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteBool(false));
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteBool(true));
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteInt8(std::numeric_limits<int8_t>::min()));
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteInt8(std::numeric_limits<int8_t>::max()));
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteUint8(std::numeric_limits<uint8_t>::max()));
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteInt16(std::numeric_limits<int16_t>::min()));
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteInt16(std::numeric_limits<int16_t>::max()));
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteUint16(std::numeric_limits<uint16_t>::max()));
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteInt32(std::numeric_limits<int32_t>::min()));
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteInt32(std::numeric_limits<int32_t>::max()));
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteUint32(std::numeric_limits<uint32_t>::max()));
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteInt64(std::numeric_limits<int64_t>::min()));
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteInt64(std::numeric_limits<int64_t>::max()));
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteUint64(std::numeric_limits<uint64_t>::max()));

    bool valueBool = true;
    int8_t valueInt8 = 0;
    uint8_t valueUint8 = 0;
    int16_t valueInt16 = 0;
    uint16_t valueUint16 = 0;
    int32_t valueInt32 = 0;
    uint32_t valueUint32 = 0;
    int64_t valueInt64 = 0;
    uint64_t valueUint64 = 0;

    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadBool(valueBool));
    EXPECT_FALSE(valueBool);
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadBool(valueBool));
    EXPECT_TRUE(valueBool);
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadInt8(valueInt8));
    EXPECT_EQ(std::numeric_limits<int8_t>::min(), valueInt8);
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadInt8(valueInt8));
    EXPECT_EQ(std::numeric_limits<int8_t>::max(), valueInt8);
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadUint8(valueUint8));
    EXPECT_EQ(std::numeric_limits<uint8_t>::max(), valueUint8);
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadInt16(valueInt16));
    EXPECT_EQ(std::numeric_limits<int16_t>::min(), valueInt16);
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadInt16(valueInt16));
    EXPECT_EQ(std::numeric_limits<int16_t>::max(), valueInt16);
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadUint16(valueUint16));
    EXPECT_EQ(std::numeric_limits<uint16_t>::max(), valueUint16);
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadInt32(valueInt32));
    EXPECT_EQ(std::numeric_limits<int32_t>::min(), valueInt32);
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadInt32(valueInt32));
    EXPECT_EQ(std::numeric_limits<int32_t>::max(), valueInt32);
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadUint32(valueUint32));
    EXPECT_EQ(std::numeric_limits<uint32_t>::max(), valueUint32);
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadInt64(valueInt64));
    EXPECT_EQ(std::numeric_limits<int64_t>::min(), valueInt64);
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadInt64(valueInt64));
    EXPECT_EQ(std::numeric_limits<int64_t>::max(), valueInt64);
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadUint64(valueUint64));
    EXPECT_EQ(std::numeric_limits<uint64_t>::max(), valueUint64);
}

// 测试浮点特殊值的读写保留符号位和非有限值
TEST(UtilModules_Parcel, FloatingPointSpecialValues) {
    Parcel parcel;
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteFloat(-0.0F));
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteFloat(std::numeric_limits<float>::infinity()));
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteDouble(std::numeric_limits<double>::quiet_NaN()));
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteDouble(-std::numeric_limits<double>::infinity()));

    float valueFloat = 0;
    double valueDouble = 0;
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadFloat(valueFloat));
    EXPECT_EQ(0.0F, valueFloat);
    EXPECT_TRUE(std::signbit(valueFloat));
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadFloat(valueFloat));
    EXPECT_TRUE(std::isinf(valueFloat));
    EXPECT_GT(valueFloat, 0.0F);
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadDouble(valueDouble));
    EXPECT_TRUE(std::isnan(valueDouble));
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadDouble(valueDouble));
    EXPECT_TRUE(std::isinf(valueDouble));
    EXPECT_LT(valueDouble, 0.0);
}

// 测试字符串、字节数组和 DATA 的二进制内容及写入副本语义
TEST(UtilModules_Parcel, StringAndBufferValuesOwnTheirData) {
    Parcel parcel;
    std::string inputString("a\0b", 3);
    std::vector<uint8_t> inputBytes = {0x00, 0x7F, 0xFF};
    uint8_t inputData[] = {0x12, 0x34, 0x56};

    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteString(inputString));
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteBytes(inputBytes));
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteData(inputData, sizeof(inputData)));
    inputString[0] = 'z';
    inputBytes[0] = 0xEE;
    inputData[0] = 0xEE;

    std::string valueString;
    std::vector<uint8_t> valueBytes;
    uint8_t valueData[3] = {};
    uint32_t valueDataSize = sizeof(valueData);
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadString(valueString));
    EXPECT_EQ(std::string("a\0b", 3), valueString);
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadBytes(valueBytes));
    EXPECT_EQ((std::vector<uint8_t>{0x00, 0x7F, 0xFF}), valueBytes);
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadData(valueData, valueDataSize, sizeof(valueData)));
    EXPECT_EQ(sizeof(valueData), valueDataSize);
    const uint8_t expectedData[] = {0x12, 0x34, 0x56};
    EXPECT_EQ(0, std::memcmp(expectedData, valueData, sizeof(valueData)));
}

// 测试空字符串、空数组和空 DATA 可读写
TEST(UtilModules_Parcel, EmptyValuesRoundTrip) {
    Parcel parcel;
    const std::vector<uint8_t> emptyBytes;
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteString(std::string()));
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteBytes(emptyBytes));
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteData(nullptr, 0));

    std::string valueString("value");
    std::vector<uint8_t> valueBytes(1, 0xFF);
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadString(valueString));
    EXPECT_TRUE(valueString.empty());
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadBytes(valueBytes));
    EXPECT_TRUE(valueBytes.empty());
    uint32_t valueDataSize = 0;
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadData(nullptr, valueDataSize, 0));
    EXPECT_EQ(0U, valueDataSize);
}

// 测试类型不匹配和读取耗尽不会修改输出值或推进游标
TEST(UtilModules_Parcel, TypeMismatchAndExhaustedReadPreserveState) {
    Parcel parcel;
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteInt32(42));
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteString("text"));

    uint32_t wrongType = 7;
    EXPECT_EQ(BINDER_STATUS_INVALID_DATA, parcel.ReadUint32(wrongType));
    EXPECT_EQ(7U, wrongType);
    int32_t valueInt32 = 0;
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadInt32(valueInt32));
    EXPECT_EQ(42, valueInt32);

    std::vector<uint8_t> wrongStringType(1, 0xAA);
    EXPECT_EQ(BINDER_STATUS_INVALID_DATA, parcel.ReadBytes(wrongStringType));
    EXPECT_EQ((std::vector<uint8_t>{0xAA}), wrongStringType);
    std::string valueString;
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadString(valueString));
    EXPECT_EQ("text", valueString);
    EXPECT_EQ(BINDER_STATUS_INVALID_DATA, parcel.ReadString(valueString));
    EXPECT_EQ("text", valueString);
}

// 测试复制和赋值保留当前位置且各自维护独立读取游标
TEST(UtilModules_Parcel, CopyAndAssignmentKeepIndependentReadPositions) {
    Parcel original;
    ASSERT_EQ(BINDER_STATUS_OK, original.WriteInt32(10));
    ASSERT_EQ(BINDER_STATUS_OK, original.WriteInt32(20));
    ASSERT_EQ(BINDER_STATUS_OK, original.WriteInt32(30));

    int32_t value = 0;
    ASSERT_EQ(BINDER_STATUS_OK, original.ReadInt32(value));
    EXPECT_EQ(10, value);

    Parcel copied(original);
    Parcel assigned;
    ASSERT_EQ(BINDER_STATUS_OK, assigned.WriteInt32(99));
    assigned = original;

    EXPECT_EQ(BINDER_STATUS_OK, original.ReadInt32(value));
    EXPECT_EQ(20, value);
    EXPECT_EQ(BINDER_STATUS_OK, copied.ReadInt32(value));
    EXPECT_EQ(20, value);
    EXPECT_EQ(BINDER_STATUS_OK, copied.ReadInt32(value));
    EXPECT_EQ(30, value);
    EXPECT_EQ(BINDER_STATUS_OK, assigned.ReadInt32(value));
    EXPECT_EQ(20, value);
    EXPECT_EQ(BINDER_STATUS_OK, original.ReadInt32(value));
    EXPECT_EQ(30, value);
}

// 测试 DATA 参数错误及容量不足后可修正参数重试
TEST(UtilModules_Parcel, DataArgumentErrorsDoNotConsumeValue) {
    Parcel parcel;
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, parcel.WriteData(nullptr, 1));
    uint8_t input[] = {1, 2, 3};
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteData(input, sizeof(input)));
    ASSERT_EQ(BINDER_STATUS_OK, parcel.WriteInt32(77));

    uint8_t output[3] = {};
    uint32_t size = 0;
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, parcel.ReadData(output, size, 2));
    EXPECT_EQ(sizeof(input), size);
    size = 0;
    EXPECT_EQ(BINDER_STATUS_INVALID_ARGUMENT, parcel.ReadData(nullptr, size, sizeof(output)));
    EXPECT_EQ(sizeof(input), size);

    size = sizeof(output);
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadData(output, size, sizeof(output)));
    EXPECT_EQ(sizeof(input), size);
    EXPECT_EQ(0, std::memcmp(input, output, sizeof(input)));
    int32_t nextValue = 0;
    EXPECT_EQ(BINDER_STATUS_OK, parcel.ReadInt32(nextValue));
    EXPECT_EQ(77, nextValue);
}