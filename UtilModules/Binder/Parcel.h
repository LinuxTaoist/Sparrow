/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : Parcel.h
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2026/11/21
 *---------------------------------------------------------------------------------------------------------------------
 */
#ifndef __PARCEL_H__
#define __PARCEL_H__

#include <string>
#include <vector>
#include <stdint.h>
#include "BinderDefs.h"

class BinderInterface;
class IBinderInterfaceImpl;

class Parcel {
public:
    Parcel();
    explicit Parcel(ParcelMessageType type, uint64_t id = 0, int32_t status = BINDER_STATUS_OK);
    Parcel(const Parcel& other);
    ~Parcel();
    Parcel& operator=(const Parcel& other);

    int32_t WriteBool(bool value);
    int32_t WriteInt8(int8_t value);
    int32_t WriteUint8(uint8_t value);
    int32_t WriteInt16(int16_t value);
    int32_t WriteUint16(uint16_t value);
    int32_t WriteInt32(int32_t value);
    int32_t WriteUint32(uint32_t value);
    int32_t WriteInt64(int64_t value);
    int32_t WriteUint64(uint64_t value);
    int32_t WriteFloat(float value);
    int32_t WriteDouble(double value);
    int32_t WriteString(const std::string& value);
    int32_t WriteBytes(const std::vector<uint8_t>& value);
    int32_t WriteData(void* data, uint32_t size);

    int32_t ReadBool(bool& value);
    int32_t ReadInt8(int8_t& value);
    int32_t ReadUint8(uint8_t& value);
    int32_t ReadInt16(int16_t& value);
    int32_t ReadUint16(uint16_t& value);
    int32_t ReadInt32(int32_t& value);
    int32_t ReadUint32(uint32_t& value);
    int32_t ReadInt64(int64_t& value);
    int32_t ReadUint64(uint64_t& value);
    int32_t ReadFloat(float& value);
    int32_t ReadDouble(double& value);
    int32_t ReadString(std::string& value);
    int32_t ReadBytes(std::vector<uint8_t>& value);
    int32_t ReadData(void* data, uint32_t& size, uint32_t capacity);

    int32_t Encode(std::vector<uint8_t>& bytes) const;
    int32_t Decode(const std::vector<uint8_t>& bytes, uint32_t& consumed);

private:
    friend class BinderInterface;
    friend class IBinderInterfaceImpl;

    enum class ValueType : uint8_t {
        INVALID = 0,
        BOOL,
        INT8,
        UINT8,
        INT16,
        UINT16,
        INT32,
        UINT32,
        INT64,
        UINT64,
        FLOAT,
        DOUBLE,
        STRING,
        BYTES,
        DATA,
    };

    struct Value {
        ValueType type = ValueType::INVALID;
        std::vector<uint8_t> data;
    };

    struct ValueView {
        const uint8_t* data = nullptr;
        uint32_t size = 0;
    };

    template<typename T>
    int32_t WriteScalar(ValueType type, T value);

    template<typename T>
    int32_t ReadScalar(ValueType type, T& value);

    int32_t WriteValue(ValueType type, const void* data, uint32_t size);
    int32_t ReadValue(ValueType type, ValueView& view);

    void SetMessageType(ParcelMessageType type);
    ParcelMessageType GetMessageType() const;

    void SetTransaction(uint64_t id, int32_t status);
    int32_t GetStatus() const;
    uint64_t GetTransactionId() const;

    int32_t DecodeFrame(const uint8_t* bytes, uint32_t frameSize);

private:
    int32_t mStatus;
    uint32_t mReadPosition;
    uint64_t mTransactionId;
    ParcelMessageType mMessageType;
    std::vector<Value> mValues;
};

#endif // __PARCEL_H__
