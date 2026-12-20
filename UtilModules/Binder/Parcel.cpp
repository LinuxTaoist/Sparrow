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
#include "Parcel.h"

namespace {

// 帧：魔数(4) + 版本(1) + 类型(1) + 事务号(8) + 状态(4) + 长度(4) + 负载 + CRC32(4)
// 值：类型(1) + 长度(4) + 数据；多字节字段取本机表示，仅限同机同 ABI 通信
const uint8_t FRAME_MAGIC[] = {'B', 'P', 'R', 'C'};
const uint8_t FRAME_VERSION = 4;
const uint32_t FRAME_TRANSACTION_OFFSET = sizeof(FRAME_MAGIC) + 2;
const uint32_t FRAME_STATUS_OFFSET = FRAME_TRANSACTION_OFFSET + sizeof(uint64_t);
const uint32_t FRAME_LENGTH_OFFSET = FRAME_STATUS_OFFSET + sizeof(uint32_t);
const uint32_t FRAME_HEADER_SIZE = FRAME_LENGTH_OFFSET + sizeof(uint32_t);
const uint32_t FRAME_CHECKSUM_SIZE = sizeof(uint32_t);
const uint32_t VALUE_HEADER_SIZE = 1 + sizeof(uint32_t);

const int32_t SIZE_INVALID = -1;
const int32_t SIZE_VARIABLE = 0;

uint32_t MaxPayloadSize() {
    return static_cast<uint32_t>(BINDER_MAX_FRAME_SIZE) - FRAME_HEADER_SIZE - FRAME_CHECKSUM_SIZE;
}

template<typename T>
void AppendRaw(std::vector<uint8_t>& bytes, T value) {
    const uint8_t* begin = reinterpret_cast<const uint8_t*>(&value);
    bytes.insert(bytes.end(), begin, begin + sizeof(T));
}

template<typename T>
T ReadRaw(const uint8_t* bytes) {
    T value = T();
    std::memcpy(&value, bytes, sizeof(value));
    return value;
}

int32_t FixedDataSize(uint8_t type) {
    static const int32_t kSize[] = {-1, 1, 1, 1, 2, 2, 4, 4, 8, 8, 4, 8, 0, 0, 0};
    const uint32_t count = sizeof(kSize) / sizeof(kSize[0]);
    return type < count ? kSize[type] : SIZE_INVALID;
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
    : mStatus(status),
      mReadPosition(0),
      mTransactionId(id),
      mMessageType(type) {
}

Parcel::Parcel(const Parcel& other) = default;

Parcel::~Parcel() {
}

Parcel& Parcel::operator=(const Parcel& other) = default;

int32_t Parcel::WriteBool(bool value) {
    return WriteScalar<uint8_t>(ValueType::BOOL, value ? 1 : 0);
}

int32_t Parcel::WriteInt8(int8_t value) {
    return WriteScalar(ValueType::INT8, value);
}

int32_t Parcel::WriteUint8(uint8_t value) {
    return WriteScalar(ValueType::UINT8, value);
}

int32_t Parcel::WriteInt16(int16_t value) {
    return WriteScalar(ValueType::INT16, value);
}

int32_t Parcel::WriteUint16(uint16_t value) {
    return WriteScalar(ValueType::UINT16, value);
}

int32_t Parcel::WriteInt32(int32_t value) {
    return WriteScalar(ValueType::INT32, value);
}

int32_t Parcel::WriteUint32(uint32_t value) {
    return WriteScalar(ValueType::UINT32, value);
}

int32_t Parcel::WriteInt64(int64_t value) {
    return WriteScalar(ValueType::INT64, value);
}

int32_t Parcel::WriteUint64(uint64_t value) {
    return WriteScalar(ValueType::UINT64, value);
}

int32_t Parcel::WriteFloat(float value) {
    return WriteScalar(ValueType::FLOAT, value);
}

int32_t Parcel::WriteDouble(double value) {
    return WriteScalar(ValueType::DOUBLE, value);
}

int32_t Parcel::WriteString(const std::string& value) {
    return WriteValue(ValueType::STRING, value.data(), static_cast<uint32_t>(value.size()));
}

int32_t Parcel::WriteBytes(const std::vector<uint8_t>& value) {
    return WriteValue(ValueType::BYTES, value.data(), static_cast<uint32_t>(value.size()));
}

int32_t Parcel::WriteData(void* data, uint32_t size) {
    return WriteValue(ValueType::DATA, data, size);
}

int32_t Parcel::ReadBool(bool& value) {
    uint8_t raw = 0;
    int32_t ret = ReadScalar(ValueType::BOOL, raw);
    if (ret == BINDER_STATUS_OK) {
        value = (raw != 0);
    }
    return ret;
}

int32_t Parcel::ReadInt8(int8_t& value) {
    return ReadScalar(ValueType::INT8, value);
}

int32_t Parcel::ReadUint8(uint8_t& value) {
    return ReadScalar(ValueType::UINT8, value);
}

int32_t Parcel::ReadInt16(int16_t& value) {
    return ReadScalar(ValueType::INT16, value);
}

int32_t Parcel::ReadUint16(uint16_t& value) {
    return ReadScalar(ValueType::UINT16, value);
}

int32_t Parcel::ReadInt32(int32_t& value) {
    return ReadScalar(ValueType::INT32, value);
}

int32_t Parcel::ReadUint32(uint32_t& value) {
    return ReadScalar(ValueType::UINT32, value);
}

int32_t Parcel::ReadInt64(int64_t& value) {
    return ReadScalar(ValueType::INT64, value);
}

int32_t Parcel::ReadUint64(uint64_t& value) {
    return ReadScalar(ValueType::UINT64, value);
}

int32_t Parcel::ReadFloat(float& value) {
    return ReadScalar(ValueType::FLOAT, value);
}

int32_t Parcel::ReadDouble(double& value) {
    return ReadScalar(ValueType::DOUBLE, value);
}

int32_t Parcel::ReadString(std::string& value) {
    ValueView view;
    int32_t ret = ReadValue(ValueType::STRING, view);
    if (ret != BINDER_STATUS_OK) {
        return ret;
    }
    value.clear();
    if (view.size != 0) {
        value.assign(reinterpret_cast<const char*>(view.data), view.size);
    }
    return BINDER_STATUS_OK;
}

int32_t Parcel::ReadBytes(std::vector<uint8_t>& value) {
    ValueView view;
    int32_t ret = ReadValue(ValueType::BYTES, view);
    if (ret != BINDER_STATUS_OK) {
        return ret;
    }
    value.clear();
    if (view.size != 0) {
        value.assign(view.data, view.data + view.size);
    }
    return BINDER_STATUS_OK;
}

int32_t Parcel::ReadData(void* data, uint32_t& size, uint32_t capacity) {
    ValueView view;
    int32_t ret = ReadValue(ValueType::DATA, view);
    if (ret != BINDER_STATUS_OK) {
        return ret;
    }
    if (view.size > capacity || (view.size != 0 && data == nullptr)) {
        return BINDER_STATUS_INVALID_ARGUMENT;
    }
    size = view.size;
    if (view.size != 0) {
        std::memcpy(data, view.data, view.size);
    }
    return BINDER_STATUS_OK;
}

template<typename T>
int32_t Parcel::WriteScalar(ValueType type, T value) {
    return WriteValue(type, &value, static_cast<uint32_t>(sizeof(T)));
}

template<typename T>
int32_t Parcel::ReadScalar(ValueType type, T& value) {
    ValueView view;
    int32_t ret = ReadValue(type, view);
    if (ret != BINDER_STATUS_OK) {
        return ret;
    }
    if (view.size != static_cast<uint32_t>(sizeof(T))) {
        return BINDER_STATUS_INVALID_DATA;
    }
    std::memcpy(&value, view.data, sizeof(T));
    return BINDER_STATUS_OK;
}

int32_t Parcel::WriteValue(ValueType type, const void* data, uint32_t size) {
    if (size != 0 && data == nullptr) {
        return BINDER_STATUS_INVALID_ARGUMENT;
    }

    Value value;
    value.type = type;
    if (size != 0) {
        const uint8_t* bytes = static_cast<const uint8_t*>(data);
        value.data.assign(bytes, bytes + size);
    }
    mValues.push_back(std::move(value));
    return BINDER_STATUS_OK;
}

int32_t Parcel::ReadValue(ValueType type, ValueView& view) {
    if (mReadPosition >= mValues.size() || mValues[mReadPosition].type != type) {
        return BINDER_STATUS_INVALID_DATA;
    }

    const Value& value = mValues[mReadPosition++];
    view.size = static_cast<uint32_t>(value.data.size());
    view.data = view.size != 0 ? value.data.data() : nullptr;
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
    uint64_t payloadSize = 0;
    for (const Value& value : mValues) {
        payloadSize += VALUE_HEADER_SIZE + value.data.size();
    }
    if (payloadSize > MaxPayloadSize()) {
        return BINDER_STATUS_INVALID_DATA;
    }

    std::vector<uint8_t> frame;
    frame.reserve(FRAME_HEADER_SIZE + static_cast<uint32_t>(payloadSize) + FRAME_CHECKSUM_SIZE);
    frame.insert(frame.end(), FRAME_MAGIC, FRAME_MAGIC + sizeof(FRAME_MAGIC));
    frame.push_back(FRAME_VERSION);
    frame.push_back(static_cast<uint8_t>(mMessageType));
    AppendRaw(frame, mTransactionId);
    AppendRaw(frame, mStatus);
    AppendRaw(frame, static_cast<uint32_t>(payloadSize));

    for (const Value& value : mValues) {
        frame.push_back(static_cast<uint8_t>(value.type));
        AppendRaw(frame, static_cast<uint32_t>(value.data.size()));
        frame.insert(frame.end(), value.data.begin(), value.data.end());
    }

    AppendRaw(frame, CalculateCrc32(frame.data(), static_cast<uint32_t>(frame.size())));
    bytes.swap(frame);
    return static_cast<int32_t>(bytes.size());
}

int32_t Parcel::Decode(const std::vector<uint8_t>& bytes, uint32_t& consumed) {
    consumed = 0;
    if (bytes.size() > static_cast<size_t>(std::numeric_limits<uint32_t>::max())) {
        return BINDER_STATUS_INVALID_ARGUMENT;
    }

    const uint32_t size = static_cast<uint32_t>(bytes.size());
    const uint8_t* data = bytes.data();

    const uint32_t magicSize = size < sizeof(FRAME_MAGIC) ? size : static_cast<uint32_t>(sizeof(FRAME_MAGIC));
    if (magicSize != 0 && std::memcmp(data, FRAME_MAGIC, magicSize) != 0) {
        consumed = 1;
        return BINDER_STATUS_INVALID_DATA;
    }
    if (size < FRAME_HEADER_SIZE) {
        return BINDER_STATUS_TIMEOUT;
    }

    const uint8_t version = data[sizeof(FRAME_MAGIC)];
    const ParcelMessageType type = static_cast<ParcelMessageType>(data[sizeof(FRAME_MAGIC) + 1]);
    const uint32_t payloadSize = ReadRaw<uint32_t>(data + FRAME_LENGTH_OFFSET);
    const bool knownType = (type == PMSG_REQUEST || type == PMSG_REPLY || type == PMSG_EVENT);
    if (version != FRAME_VERSION || !knownType || payloadSize > MaxPayloadSize()) {
        consumed = 1;
        return BINDER_STATUS_INVALID_DATA;
    }

    const uint32_t frameSize = FRAME_HEADER_SIZE + payloadSize + FRAME_CHECKSUM_SIZE;
    if (size < frameSize) {
        return BINDER_STATUS_TIMEOUT;
    }

    const int32_t ret = DecodeFrame(data, frameSize);
    consumed = frameSize;
    return ret;
}

int32_t Parcel::DecodeFrame(const uint8_t* bytes, uint32_t frameSize) {
    const uint32_t payloadEnd = frameSize - FRAME_CHECKSUM_SIZE;
    if (ReadRaw<uint32_t>(bytes + payloadEnd) != CalculateCrc32(bytes, payloadEnd)) {
        return BINDER_STATUS_INVALID_DATA;
    }

    std::vector<Value> values;
    uint32_t position = FRAME_HEADER_SIZE;
    while (position < payloadEnd) {
        if (payloadEnd - position < VALUE_HEADER_SIZE) {
            return BINDER_STATUS_INVALID_DATA;
        }

        Value value;
        value.type = static_cast<ValueType>(bytes[position]);
        const uint32_t dataSize = ReadRaw<uint32_t>(bytes + position + 1);
        const int32_t fixedSize = FixedDataSize(static_cast<uint8_t>(value.type));
        position += VALUE_HEADER_SIZE;

        if (fixedSize == SIZE_INVALID ||
            (fixedSize != SIZE_VARIABLE && dataSize != static_cast<uint32_t>(fixedSize)) ||
            dataSize > payloadEnd - position) {
            return BINDER_STATUS_INVALID_DATA;
        }
        if (value.type == ValueType::BOOL && bytes[position] > 1) {
            return BINDER_STATUS_INVALID_DATA;
        }

        value.data.assign(bytes + position, bytes + position + dataSize);
        values.push_back(std::move(value));
        position += dataSize;
    }

    mValues.swap(values);
    mReadPosition = 0;
    mMessageType = static_cast<ParcelMessageType>(bytes[sizeof(FRAME_MAGIC) + 1]);
    mTransactionId = ReadRaw<uint64_t>(bytes + FRAME_TRANSACTION_OFFSET);
    mStatus = ReadRaw<int32_t>(bytes + FRAME_STATUS_OFFSET);
    return static_cast<int32_t>(mValues.size());
}
