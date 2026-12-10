/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : Parcel.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2026/11/21
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <cstring>
#include <limits>
#include <utility>
#include <type_traits>
#include "Parcel.h"

namespace {

// 帧格式：魔数(4) + 版本(1) + 类型(1) + 事务号(8) + 状态(4) + 长度(4) + 负载 + CRC32(4)。
// 负载由类型(1) + 数据长度(4) + 数据组成；多字节整数和长度均为大端序。
// CRC-32/ISO-HDLC 覆盖从魔数到负载末尾的所有字节，校验值本身为大端序。
const uint8_t FRAME_MAGIC[] = {'B', 'P', 'R', 'C'};
const uint8_t FRAME_VERSION = 4;
const uint32_t FRAME_TRANSACTION_OFFSET = sizeof(FRAME_MAGIC) + 2;
const uint32_t FRAME_STATUS_OFFSET = FRAME_TRANSACTION_OFFSET + sizeof(uint64_t);
const uint32_t FRAME_LENGTH_OFFSET = FRAME_STATUS_OFFSET + sizeof(uint32_t);
const uint32_t FRAME_HEADER_SIZE = FRAME_LENGTH_OFFSET + sizeof(uint32_t);
const uint32_t FRAME_CHECKSUM_SIZE = sizeof(uint32_t);
const uint32_t VALUE_HEADER_SIZE = 1 + sizeof(uint32_t);

void AppendUint32(std::vector<uint8_t>& bytes, uint32_t value) {
    for (int32_t shift = 24; shift >= 0; shift -= 8) {
        bytes.push_back(static_cast<uint8_t>(value >> shift));
    }
}

void AppendUint64(std::vector<uint8_t>& bytes, uint64_t value) {
    for (int32_t shift = 56; shift >= 0; shift -= 8) {
        bytes.push_back(static_cast<uint8_t>(value >> shift));
    }
}

uint32_t ReadFrameUint32(const uint8_t* bytes) {
    uint32_t value = 0;
    for (uint32_t i = 0; i < sizeof(value); ++i) {
        value = (value << 8) | bytes[i];
    }
    return value;
}

uint64_t ReadFrameUint64(const uint8_t* bytes) {
    uint64_t value = 0;
    for (uint32_t i = 0; i < sizeof(value); ++i) {
        value = (value << 8) | bytes[i];
    }
    return value;
}

int32_t ReadFrameInt32(const uint8_t* bytes) {
    int32_t value = 0;
    uint32_t bits = ReadFrameUint32(bytes);
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

uint32_t CalculateCrc32(const uint8_t* data, uint32_t size) {
    uint32_t crc = 0xFFFFFFFFU;
    for (uint32_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (int32_t bit = 0; bit < 8; ++bit) {
            crc = (crc >> 1) ^ ((crc & 1U) ? 0xEDB88320U : 0U);
        }
    }
    return crc ^ 0xFFFFFFFFU;
}

} // namespace

Parcel::Parcel()
    : Parcel(PMSG_REQUEST) {
}

Parcel::Parcel(ParcelMessageType type, uint64_t id, int32_t status)
    : mReadPosition  (0),
      mMessageType   (type),
      mTransactionId (id),
      mStatus        (status) {
}

Parcel::Parcel(const Parcel& other) = default;

Parcel::~Parcel() {
}

Parcel& Parcel::operator=(const Parcel& other) = default;

int32_t Parcel::WriteBool(bool value) {
    return WriteInteger(ValueType::BOOL, static_cast<uint8_t>(value));
}

int32_t Parcel::WriteInt8(int8_t value) {
    return WriteInteger(ValueType::INT8, value);
}

int32_t Parcel::WriteUint8(uint8_t value) {
    return WriteInteger(ValueType::UINT8, value);
}

int32_t Parcel::WriteInt16(int16_t value) {
    return WriteInteger(ValueType::INT16, value);
}

int32_t Parcel::WriteUint16(uint16_t value) {
    return WriteInteger(ValueType::UINT16, value);
}

int32_t Parcel::WriteInt32(int32_t value) {
    return WriteInteger(ValueType::INT32, value);
}

int32_t Parcel::WriteUint32(uint32_t value) {
    return WriteInteger(ValueType::UINT32, value);
}

int32_t Parcel::WriteInt64(int64_t value) {
    return WriteInteger(ValueType::INT64, value);
}

int32_t Parcel::WriteUint64(uint64_t value) {
    return WriteInteger(ValueType::UINT64, value);
}

int32_t Parcel::WriteFloat(float value) {
    static_assert(sizeof(float) == sizeof(uint32_t) && std::numeric_limits<float>::is_iec559,
                  "Parcel requires IEEE 754 binary32 floats");
    uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    return WriteInteger(ValueType::FLOAT, bits);
}

int32_t Parcel::WriteDouble(double value) {
    static_assert(sizeof(double) == sizeof(uint64_t) && std::numeric_limits<double>::is_iec559,
                  "Parcel requires IEEE 754 binary64 doubles");
    uint64_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    return WriteInteger(ValueType::DOUBLE, bits);
}

int32_t Parcel::WriteString(const std::string& value) {
    return WriteValue(ValueType::STRING, value.data(), value.size());
}

int32_t Parcel::WriteBytes(const std::vector<uint8_t>& value) {
    return WriteValue(ValueType::BYTES, value.data(), value.size());
}

int32_t Parcel::WriteData(void* data, uint32_t size) {
    return WriteValue(ValueType::DATA, data, size);
}

int32_t Parcel::ReadBool(bool& value) {
    const std::vector<uint8_t>* data = nullptr;
    int32_t ret = ReadValue(ValueType::BOOL, data);
    if (ret != BINDER_STATUS_OK) {
        return ret;
    }
    value = (*data)[0] != 0;
    ++mReadPosition;
    return BINDER_STATUS_OK;
}

int32_t Parcel::ReadInt8(int8_t& value) {
    return ReadInteger(ValueType::INT8, value);
}

int32_t Parcel::ReadUint8(uint8_t& value) {
    return ReadInteger(ValueType::UINT8, value);
}

int32_t Parcel::ReadInt16(int16_t& value) {
    return ReadInteger(ValueType::INT16, value);
}

int32_t Parcel::ReadUint16(uint16_t& value) {
    return ReadInteger(ValueType::UINT16, value);
}

int32_t Parcel::ReadInt32(int32_t& value) {
    return ReadInteger(ValueType::INT32, value);
}

int32_t Parcel::ReadUint32(uint32_t& value) {
    return ReadInteger(ValueType::UINT32, value);
}

int32_t Parcel::ReadInt64(int64_t& value) {
    return ReadInteger(ValueType::INT64, value);
}

int32_t Parcel::ReadUint64(uint64_t& value) {
    return ReadInteger(ValueType::UINT64, value);
}

int32_t Parcel::ReadFloat(float& value) {
    uint32_t bits = 0;
    int32_t ret = ReadInteger(ValueType::FLOAT, bits);
    if (ret == BINDER_STATUS_OK) {
        std::memcpy(&value, &bits, sizeof(value));
    }
    return ret;
}

int32_t Parcel::ReadDouble(double& value) {
    uint64_t bits = 0;
    int32_t ret = ReadInteger(ValueType::DOUBLE, bits);
    if (ret == BINDER_STATUS_OK) {
        std::memcpy(&value, &bits, sizeof(value));
    }
    return ret;
}

int32_t Parcel::ReadString(std::string& value) {
    const std::vector<uint8_t>* data = nullptr;
    int32_t ret = ReadValue(ValueType::STRING, data);
    if (ret != BINDER_STATUS_OK) {
        return ret;
    }
    value.assign(data->begin(), data->end());
    ++mReadPosition;
    return BINDER_STATUS_OK;
}

int32_t Parcel::ReadBytes(std::vector<uint8_t>& value) {
    const std::vector<uint8_t>* data = nullptr;
    int32_t ret = ReadValue(ValueType::BYTES, data);
    if (ret != BINDER_STATUS_OK) {
        return ret;
    }
    value = *data;
    ++mReadPosition;
    return BINDER_STATUS_OK;
}

int32_t Parcel::ReadData(void* data, uint32_t& size, uint32_t capacity) {
    const std::vector<uint8_t>* value = nullptr;
    int32_t ret = ReadValue(ValueType::DATA, value);
    if (ret != BINDER_STATUS_OK) {
        return ret;
    }
    size = static_cast<uint32_t>(value->size());
    if (size > capacity || (size != 0 && data == nullptr)) {
        return BINDER_STATUS_INVALID_ARGUMENT;
    }
    if (size != 0) {
        std::memcpy(data, value->data(), size);
    }
    ++mReadPosition;
    return BINDER_STATUS_OK;
}

template<typename T>
int32_t Parcel::WriteInteger(ValueType type, T value) {
    typedef typename std::make_unsigned<T>::type UnsignedType;
    UnsignedType bits = static_cast<UnsignedType>(value);
    uint8_t data[sizeof(T)] = {};
    for (uint32_t i = 0; i < sizeof(T); ++i) {
        data[sizeof(T) - 1 - i] = static_cast<uint8_t>(bits);
        bits >>= 8;
    }
    return WriteValue(type, data, sizeof(data));
}

template<typename T>
int32_t Parcel::ReadInteger(ValueType type, T& value) {
    const std::vector<uint8_t>* data = nullptr;
    int32_t ret = ReadValue(type, data);
    if (ret != BINDER_STATUS_OK) {
        return ret;
    }
    typedef typename std::make_unsigned<T>::type UnsignedType;
    UnsignedType bits = 0;
    for (uint32_t i = 0; i < static_cast<uint32_t>(data->size()); ++i) {
        bits = static_cast<UnsignedType>((bits << 8) | (*data)[i]);
    }
    std::memcpy(&value, &bits, sizeof(value));
    ++mReadPosition;
    return BINDER_STATUS_OK;
}

int32_t Parcel::WriteValue(ValueType type, const void* data, uint32_t size) {
    if (size != 0 && data == nullptr) {
        return BINDER_STATUS_INVALID_ARGUMENT;
    }

    Value value = {};
    value.type = type;
    if (size != 0) {
        const uint8_t* bytes = static_cast<const uint8_t*>(data);
        value.data.assign(bytes, bytes + size);
    }
    mValues.push_back(std::move(value));
    return BINDER_STATUS_OK;
}

int32_t Parcel::ReadValue(ValueType type, const std::vector<uint8_t>*& data) const {
    if (mReadPosition >= mValues.size() || mValues[mReadPosition].type != type) {
        return BINDER_STATUS_INVALID_DATA;
    }
    data = &mValues[mReadPosition].data;
    return BINDER_STATUS_OK;
}

void Parcel::SetMessageType(ParcelMessageType type) {
    mMessageType = type;
}

ParcelMessageType Parcel::GetMessageType() const {
    return mMessageType;
}

void Parcel::SetTransaction(uint64_t id, int32_t status) {
    mTransactionId = id;
    mStatus = status;
}

int32_t Parcel::GetStatus() const {
    return mStatus;
}

uint64_t Parcel::GetTransactionId() const {
    return mTransactionId;
}

int32_t Parcel::Encode(std::vector<uint8_t>& bytes) const {
    uint32_t payloadSize = 0;
    const uint32_t maxPayloadSize = static_cast<uint32_t>(BINDER_MAX_FRAME_SIZE) - FRAME_HEADER_SIZE - FRAME_CHECKSUM_SIZE;
    for (const Value& value : mValues) {
        if (value.data.size() > std::numeric_limits<uint32_t>::max()) {
            return BINDER_STATUS_INVALID_DATA;
        }
        uint32_t dataSize = static_cast<uint32_t>(value.data.size());
        if (payloadSize > maxPayloadSize - VALUE_HEADER_SIZE ||
            dataSize > maxPayloadSize - payloadSize - VALUE_HEADER_SIZE) {
            return BINDER_STATUS_INVALID_DATA;
        }
        payloadSize += VALUE_HEADER_SIZE + dataSize;
    }
    std::vector<uint8_t> frame;
    frame.reserve(FRAME_HEADER_SIZE + payloadSize + FRAME_CHECKSUM_SIZE);
    frame.insert(frame.end(), FRAME_MAGIC, FRAME_MAGIC + sizeof(FRAME_MAGIC));
    frame.push_back(FRAME_VERSION);
    frame.push_back(static_cast<uint8_t>(mMessageType));
    AppendUint64(frame, mTransactionId);
    AppendUint32(frame, static_cast<uint32_t>(mStatus));
    AppendUint32(frame, static_cast<uint32_t>(payloadSize));
    for (const Value& value : mValues) {
        frame.push_back(static_cast<uint8_t>(value.type));
        AppendUint32(frame, static_cast<uint32_t>(value.data.size()));
        frame.insert(frame.end(), value.data.begin(), value.data.end());
    }
    uint32_t checksum = CalculateCrc32(frame.data(), frame.size());
    AppendUint32(frame, checksum);
    bytes.swap(frame);
    return static_cast<int32_t>(bytes.size());
}

int32_t Parcel::Decode(const std::vector<uint8_t>& bytes) {
    Parcel parcel;
    if (bytes.size() > std::numeric_limits<uint32_t>::max()) {
        return BINDER_STATUS_INVALID_ARGUMENT;
    }
    uint32_t consumed = 0;
    int32_t ret = parcel.Decode(bytes.data(), static_cast<uint32_t>(bytes.size()), consumed);
    if (ret < 0 || consumed != bytes.size()) {
        return BINDER_STATUS_INVALID_DATA;
    }
    mValues.swap(parcel.mValues);
    mReadPosition = parcel.mReadPosition;
    mMessageType = parcel.mMessageType;
    mTransactionId = parcel.mTransactionId;
    mStatus = parcel.mStatus;
    return ret;
}

int32_t Parcel::Decode(const uint8_t* bytes, uint32_t size, uint32_t& consumed) {
    consumed = 0;
    if (size != 0 && bytes == nullptr) {
        return BINDER_STATUS_INVALID_ARGUMENT;
    }
    uint32_t magicSize = size < sizeof(FRAME_MAGIC) ? size : sizeof(FRAME_MAGIC);
    if (magicSize != 0 && std::memcmp(bytes, FRAME_MAGIC, magicSize) != 0) {
        consumed = 1;
        return BINDER_STATUS_INVALID_DATA;
    }
    if (size < FRAME_HEADER_SIZE) {
        return BINDER_STATUS_TIMEOUT;
    }
    if (bytes[sizeof(FRAME_MAGIC)] != FRAME_VERSION) {
        consumed = 1;
        return BINDER_STATUS_INVALID_DATA;
    }
    ParcelMessageType type = static_cast<ParcelMessageType>(bytes[sizeof(FRAME_MAGIC) + 1]);
    if (type != PMSG_REQUEST && type != PMSG_REPLY && type != PMSG_EVENT) {
        consumed = 1;
        return BINDER_STATUS_INVALID_DATA;
    }
    uint32_t payloadSize = ReadFrameUint32(bytes + FRAME_LENGTH_OFFSET);
    if (payloadSize > BINDER_MAX_FRAME_SIZE - FRAME_HEADER_SIZE - FRAME_CHECKSUM_SIZE) {
        consumed = 1;
        return BINDER_STATUS_INVALID_DATA;
    }
    uint32_t frameSize = FRAME_HEADER_SIZE + payloadSize + FRAME_CHECKSUM_SIZE;
    if (size < frameSize) {
        return BINDER_STATUS_TIMEOUT;
    }

    int32_t ret = DecodeFrame(bytes, frameSize);
    consumed = ret < 0 ? 1 : frameSize;
    return ret;
}

int32_t Parcel::DecodeFrame(const uint8_t* bytes, uint32_t frameSize) {
    ParcelMessageType type = static_cast<ParcelMessageType>(bytes[sizeof(FRAME_MAGIC) + 1]);
    uint32_t payloadEnd = frameSize - FRAME_CHECKSUM_SIZE;
    uint32_t checksum = ReadFrameUint32(bytes + payloadEnd);
    if (checksum != CalculateCrc32(bytes, payloadEnd)) {
        return BINDER_STATUS_INVALID_DATA;
    }

    std::vector<Value> values;
    uint32_t position = FRAME_HEADER_SIZE;
    while (position < payloadEnd) {
        if (payloadEnd - position < VALUE_HEADER_SIZE) {
            return BINDER_STATUS_INVALID_DATA;
        }
        Value value = {};
        value.type = static_cast<ValueType>(bytes[position]);
        uint32_t valueSize = ReadFrameUint32(bytes + position + 1);
        position += VALUE_HEADER_SIZE;
        if (valueSize > payloadEnd - position) {
            return BINDER_STATUS_INVALID_DATA;
        }

        uint32_t expectedSize = 0;
        switch (value.type) {
            case ValueType::BOOL:
            case ValueType::INT8:
            case ValueType::UINT8:
                expectedSize = sizeof(uint8_t);
                break;
            case ValueType::INT16:
            case ValueType::UINT16:
                expectedSize = sizeof(uint16_t);
                break;
            case ValueType::INT32:
            case ValueType::UINT32:
                expectedSize = sizeof(uint32_t);
                break;
            case ValueType::FLOAT:
                expectedSize = sizeof(float);
                break;
            case ValueType::INT64:
            case ValueType::UINT64:
                expectedSize = sizeof(uint64_t);
                break;
            case ValueType::DOUBLE:
                expectedSize = sizeof(double);
                break;
            case ValueType::STRING:
            case ValueType::BYTES:
            case ValueType::DATA:
                break;
            default:
                return BINDER_STATUS_INVALID_DATA;
        }
        if ((expectedSize != 0 && valueSize != expectedSize) ||
            (value.type == ValueType::BOOL && bytes[position] > 1)) {
            return BINDER_STATUS_INVALID_DATA;
        }
        value.data.assign(bytes + position, bytes + position + valueSize);
        values.push_back(std::move(value));
        position += valueSize;
    }

    mValues.swap(values);
    mReadPosition = 0;
    mMessageType = type;
    mTransactionId = ReadFrameUint64(bytes + FRAME_TRANSACTION_OFFSET);
    mStatus = ReadFrameInt32(bytes + FRAME_STATUS_OFFSET);
    return static_cast<int32_t>(mValues.size());
}
