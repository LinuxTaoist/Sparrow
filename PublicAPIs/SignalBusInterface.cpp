/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : SignalBusInterface.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Signal bus public API.
 *  @date       : 2026/12/14
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <map>
#include <mutex>
#include <atomic>
#include <memory>
#include <vector>
#include <cstring>
#include <limits>
#include <type_traits>
#include <unistd.h>
#include "SignalBusInterface.h"
#include "CommonMacros.h"
#include "CoreTypeDefs.h"
#include "IBinderInterface.h"
#include "GeneralUtils.h"

using namespace InternalDefs;
using namespace GeneralUtils;

#define SPR_LOGI(fmt, args...) printf("%s %6d %-12s I: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "SignalBusApi", __LINE__, ##args)
#define SPR_LOGD(fmt, args...) printf("%s %6d %-12s D: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "SignalBusApi", __LINE__, ##args)
#define SPR_LOGW(fmt, args...) printf("%s %6d %-12s W: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "SignalBusApi", __LINE__, ##args)
#define SPR_LOGE(fmt, args...) printf("%s %6d %-12s E: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "SignalBusApi", __LINE__, ##args)

static bool mEnable;
static std::atomic<bool> gObjAlive(true);
static std::mutex gEventMutex;
static std::map<uint64_t, SignalBusCallbackType> gSubscriptionCallbacks;
static std::shared_ptr<IBinderInterface> pIBinder = nullptr;

template <typename T>
void EncodeSignalInteger(T value, std::vector<uint8_t>& bytes) {
    using Unsigned = typename std::make_unsigned<T>::type;
    Unsigned encoded = static_cast<Unsigned>(value);
    bytes.resize(sizeof(T));
    for (size_t i = 0; i < sizeof(T); ++i) {
        const size_t shift = (sizeof(T) - i - 1) * 8;
        bytes[i] = static_cast<uint8_t>((encoded >> shift) & 0xFF);
    }
}

template <typename T>
bool DecodeSignalInteger(const std::vector<uint8_t>& bytes, T& value) {
    if (bytes.size() != sizeof(T)) {
        return false;
    }

    using Unsigned = typename std::make_unsigned<T>::type;
    Unsigned decoded = 0;
    for (uint8_t byte : bytes) {
        decoded = static_cast<Unsigned>((decoded << 8) | byte);
    }
    value = static_cast<T>(decoded);
    return true;
}

template <typename T>
int SetIntegerSignal(SignalBusInterface* api, const std::string& key, T value, const std::string& channel) {
    std::vector<uint8_t> bytes;
    EncodeSignalInteger(value, bytes);
    return api->SetSignalValue(key, bytes, channel);
}

template <typename T>
int GetIntegerSignal(SignalBusInterface* api, const std::string& key, T& value, const std::string& channel) {
    std::vector<uint8_t> bytes;
    int ret = api->GetSignalValue(key, bytes, channel);
    if (ret != 0) {
        return ret;
    }
    return DecodeSignalInteger(bytes, value) ? 0 : -1;
}

static void SignalBusDeathCallback() {
    SPR_LOGE("SignalBus service died!\n");
}

static void SignalBusEventCallback(Parcel& data) {
    uint32_t eventID = 0;
    int32_t ret = data.ReadUint32(eventID);
    if (ret != BINDER_STATUS_OK) {
        SPR_LOGE("Read eventID failed: %d\n", ret);
        return;
    }

    if (eventID != SIGNAL_BUS_EVENT_NOTIFY) {
        return;
    }

    SBusPacket packet = {};

    uint32_t size = 0;
    ret = data.ReadData(&packet, size, static_cast<uint32_t>(sizeof(SBusPacket)));
    if (ret != BINDER_STATUS_OK || size < sizeof(packet.num)) {
        SPR_LOGE("Read notify payload failed: ret=%d size=%u\n", ret, size);
        return;
    }

    if (packet.num == 0) {
        return;
    }

    if (packet.num > SBUS_MAX_ITEMS) {
        SPR_LOGE("Invalid notify packet num: %u\n", packet.num);
        return;
    }

    uint32_t minPacketSize = static_cast<uint32_t>(sizeof(packet.num) +
                                                   sizeof(SBusDetail) * packet.num);
    if (size < minPacketSize) {
        SPR_LOGE("Invalid notify packet size: size=%u expect=%u\n", size, minPacketSize);
        return;
    }

    for (uint32_t i = 0; i < packet.num; ++i) {
        const SBusDetail& item = packet.signal[i];
        if (item.channelSize > SBUS_CHANNEL_MAX_SIZE ||
            item.keySize > SBUS_KEY_MAX_SIZE ||
            item.valueSize > SBUS_VALUE_MAX_SIZE) {
            SPR_LOGE("Invalid notify item size: idx=%u channel=%u key=%u value=%u\n",
                     i,
                     item.channelSize,
                     item.keySize,
                     item.valueSize);
            return;
        }

        std::string channel;
        if (item.channelSize > 0) {
            channel.assign(item.channel, item.channelSize);
        }

        std::string key;
        if (item.keySize > 0) {
            key.assign(item.key, item.keySize);
        }

        std::vector<uint8_t> value;
        if (item.valueSize > 0) {
            value.assign(item.value, item.value + item.valueSize);
        }

        SignalBusCallbackType targetCallback = nullptr;
        {
            std::lock_guard<std::mutex> eventLock(gEventMutex);
            auto it = gSubscriptionCallbacks.find(item.subscriptionId);
            if (it != gSubscriptionCallbacks.end()) {
                targetCallback = it->second;
            }
        }

        if (!targetCallback) {
            continue;
        }

        targetCallback(channel, key, value);
    }
}

SignalBusInterface::SignalBusInterface() {
    mEnable = false;
    pIBinder = std::make_shared<IBinderInterface>();
}

SignalBusInterface::~SignalBusInterface() {
    if (mEnable) {
        Deinit();
    }

    gObjAlive = false;
}

SignalBusInterface* SignalBusInterface::GetInstance() {
    if (!gObjAlive) {
        return nullptr;
    }

    static SignalBusInterface instance;
    return &instance;
}

int SignalBusInterface::Init() {
    if (!pIBinder) {
        pIBinder = std::make_shared<IBinderInterface>();
    }
    if (mEnable) {
        SPR_LOGW("Already initialized!\n");
        return 0;
    }

    int32_t ret = pIBinder->GetService(SRV_NAME_SIGNAL_BUS);
    if (ret != BINDER_STATUS_OK) {
        SPR_LOGE("GetService failed: %d\n", ret);
        mEnable = false;
        return -1;
    }

    ret = pIBinder->RegisterEventCallback(SignalBusEventCallback);
    if (ret != BINDER_STATUS_OK) {
        SPR_LOGE("RegisterEventCallback failed: %d\n", ret);
        mEnable = false;
        return -1;
    }

    ret = pIBinder->RegisterDeathCallback(SignalBusDeathCallback);
    if (ret != BINDER_STATUS_OK) {
        SPR_LOGE("RegisterDeathCallback failed: %d\n", ret);
        mEnable = false;
        return -1;
    }

    mEnable = true;
    return 0;
}

int SignalBusInterface::Deinit() {
    if (!pIBinder) {
        SPR_LOGE("pIBinder is nullptr!\n");
        return -1;
    }
    if (!mEnable) {
        SPR_LOGW("Already deinitialized!\n");
        return 0;
    }

    int32_t ret = pIBinder->UnregisterEventCallback(SignalBusEventCallback);
    if (ret != BINDER_STATUS_OK && ret != BINDER_STATUS_INVALID_ARGUMENT) {
        SPR_LOGE("UnregisterEventCallback failed: %d\n", ret);
        return -1;
    }

    ret = pIBinder->UnregisterDeathCallback(SignalBusDeathCallback);
    if (ret != BINDER_STATUS_OK && ret != BINDER_STATUS_INVALID_ARGUMENT) {
        SPR_LOGE("UnregisterDeathCallback failed: %d\n", ret);
        return -1;
    }

    ret = pIBinder->ReleaseService();
    if (ret != BINDER_STATUS_OK) {
        SPR_LOGE("ReleaseService failed: %d\n", ret);
        return -1;
    }

    mEnable = false;
    {
        std::lock_guard<std::mutex> eventLock(gEventMutex);
        gSubscriptionCallbacks.clear();
    }
    return 0;
}

int SignalBusInterface::SetSignalValue(const std::string& key,
                                       const std::vector<uint8_t>& value,
                                       const std::string& channel) {
    if (!mEnable || !pIBinder) {
        SPR_LOGE("SignalBus is disable!\n");
        return -1;
    }

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(SIGNALBUS_CMD_SET_VALUE));
    NONZERO_CHECK_RET(reqParcel.WriteString(key));
    NONZERO_CHECK_RET(reqParcel.WriteString(channel));
    NONZERO_CHECK_RET(reqParcel.WriteInt32(0));
    NONZERO_CHECK_RET(reqParcel.WriteBytes(value));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int ret = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));
    return ret;
}

int SignalBusInterface::SetSignalValue(const std::string& key,
                                       const std::string& value,
                                       const std::string& channel) {
    std::vector<uint8_t> bytes(value.begin(), value.end());
    return SetSignalValue(key, bytes, channel);
}

int SignalBusInterface::SetSignalValue(const std::string& key, bool value, const std::string& channel) {
    std::vector<uint8_t> bytes(1, value ? 1 : 0);
    return SetSignalValue(key, bytes, channel);
}

int SignalBusInterface::SetSignalValue(const std::string& key, int8_t value, const std::string& channel) {
    return SetIntegerSignal(this, key, value, channel);
}

int SignalBusInterface::SetSignalValue(const std::string& key, uint8_t value, const std::string& channel) {
    return SetIntegerSignal(this, key, value, channel);
}

int SignalBusInterface::SetSignalValue(const std::string& key, int16_t value, const std::string& channel) {
    return SetIntegerSignal(this, key, value, channel);
}

int SignalBusInterface::SetSignalValue(const std::string& key, uint16_t value, const std::string& channel) {
    return SetIntegerSignal(this, key, value, channel);
}

int SignalBusInterface::SetSignalValue(const std::string& key, int32_t value, const std::string& channel) {
    return SetIntegerSignal(this, key, value, channel);
}

int SignalBusInterface::SetSignalValue(const std::string& key, uint32_t value, const std::string& channel) {
    return SetIntegerSignal(this, key, value, channel);
}

int SignalBusInterface::SetSignalValue(const std::string& key, int64_t value, const std::string& channel) {
    return SetIntegerSignal(this, key, value, channel);
}

int SignalBusInterface::SetSignalValue(const std::string& key, uint64_t value, const std::string& channel) {
    return SetIntegerSignal(this, key, value, channel);
}

int SignalBusInterface::SetSignalValue(const std::string& key, float value, const std::string& channel) {
    static_assert(sizeof(float) == sizeof(uint32_t), "float must be 32-bit");
    static_assert(std::numeric_limits<float>::is_iec559, "float must use IEEE 754 representation");
    uint32_t encoded = 0;
    std::memcpy(&encoded, &value, sizeof(value));
    return SetSignalValue(key, encoded, channel);
}

int SignalBusInterface::SetSignalValue(const std::string& key, double value, const std::string& channel) {
    static_assert(sizeof(double) == sizeof(uint64_t), "double must be 64-bit");
    static_assert(std::numeric_limits<double>::is_iec559, "double must use IEEE 754 representation");
    uint64_t encoded = 0;
    std::memcpy(&encoded, &value, sizeof(value));
    return SetSignalValue(key, encoded, channel);
}

int SignalBusInterface::GetSignalValue(const std::string& key,
                                       std::vector<uint8_t>& value,
                                       const std::string& channel) {
    if (!mEnable || !pIBinder) {
        SPR_LOGE("SignalBus is disable!\n");
        return -1;
    }

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(SIGNALBUS_CMD_GET_VALUE));
    NONZERO_CHECK_RET(reqParcel.WriteString(key));
    NONZERO_CHECK_RET(reqParcel.WriteString(channel));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int ret = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));
    if (ret == 0) {
        NONZERO_CHECK_RET(rspParcel.ReadBytes(value));
    }

    return ret;
}

int SignalBusInterface::GetSignalValue(const std::string& key,
                                       std::string& value,
                                       const std::string& channel) {
    std::vector<uint8_t> bytes;
    int ret = GetSignalValue(key, bytes, channel);
    if (ret != 0) {
        return ret;
    }
    if (bytes.empty()) {
        value.clear();
    } else {
        value.assign(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    }
    return 0;
}

int SignalBusInterface::GetSignalValue(const std::string& key, bool& value, const std::string& channel) {
    std::vector<uint8_t> bytes;
    int ret = GetSignalValue(key, bytes, channel);
    if (ret != 0) {
        return ret;
    }
    if (bytes.size() != 1) {
        return -1;
    }
    value = bytes[0] != 0;
    return 0;
}

int SignalBusInterface::GetSignalValue(const std::string& key, int8_t& value, const std::string& channel) {
    return GetIntegerSignal(this, key, value, channel);
}

int SignalBusInterface::GetSignalValue(const std::string& key, uint8_t& value, const std::string& channel) {
    return GetIntegerSignal(this, key, value, channel);
}

int SignalBusInterface::GetSignalValue(const std::string& key, int16_t& value, const std::string& channel) {
    return GetIntegerSignal(this, key, value, channel);
}

int SignalBusInterface::GetSignalValue(const std::string& key, uint16_t& value, const std::string& channel) {
    return GetIntegerSignal(this, key, value, channel);
}

int SignalBusInterface::GetSignalValue(const std::string& key, int32_t& value, const std::string& channel) {
    return GetIntegerSignal(this, key, value, channel);
}

int SignalBusInterface::GetSignalValue(const std::string& key, uint32_t& value, const std::string& channel) {
    return GetIntegerSignal(this, key, value, channel);
}

int SignalBusInterface::GetSignalValue(const std::string& key, int64_t& value, const std::string& channel) {
    return GetIntegerSignal(this, key, value, channel);
}

int SignalBusInterface::GetSignalValue(const std::string& key, uint64_t& value, const std::string& channel) {
    return GetIntegerSignal(this, key, value, channel);
}

int SignalBusInterface::GetSignalValue(const std::string& key, float& value, const std::string& channel) {
    static_assert(sizeof(float) == sizeof(uint32_t), "float must be 32-bit");
    static_assert(std::numeric_limits<float>::is_iec559, "float must use IEEE 754 representation");
    uint32_t encoded = 0;
    int ret = GetSignalValue(key, encoded, channel);
    if (ret == 0) {
        std::memcpy(&value, &encoded, sizeof(value));
    }
    return ret;
}

int SignalBusInterface::GetSignalValue(const std::string& key, double& value, const std::string& channel) {
    static_assert(sizeof(double) == sizeof(uint64_t), "double must be 64-bit");
    static_assert(std::numeric_limits<double>::is_iec559, "double must use IEEE 754 representation");
    uint64_t encoded = 0;
    int ret = GetSignalValue(key, encoded, channel);
    if (ret == 0) {
        std::memcpy(&value, &encoded, sizeof(value));
    }
    return ret;
}

int SignalBusInterface::SubscribeSignals(const std::vector<std::string>& keys,
                                         const SignalBusCallbackType& callback,
                                         uint64_t& subscriptionId,
                                         const std::vector<std::string>& channels,
                                         ESignalNotifyTrigger trigger,
                                         bool withSnapshot) {
    if (!mEnable || !pIBinder) {
        SPR_LOGE("SignalBus is disable!\n");
        return -1;
    }

    if (keys.empty() && channels.empty()) {
        SPR_LOGE("Invalid subscribe scope! keys and channels are both empty\n");
        return -1;
    }

    if (trigger < NOTIFY_TRIGGER_UPDATE || trigger >= NOTIFY_TRIGGER_BUTT) {
        SPR_LOGE("Invalid trigger: %d\n", static_cast<int32_t>(trigger));
        return -1;
    }

    if (callback == nullptr) {
        SPR_LOGE("Callback is nullptr!\n");
        return -1;
    }

    subscriptionId = 0;
    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(SIGNALBUS_CMD_SUBSCRIBE_SIGNALS));
    NONZERO_CHECK_RET(reqParcel.WriteInt32(static_cast<int32_t>(keys.size())));
    for (const std::string& key : keys) {
        NONZERO_CHECK_RET(reqParcel.WriteString(key));
    }

    NONZERO_CHECK_RET(reqParcel.WriteInt32(static_cast<int32_t>(channels.size())));
    for (const std::string& channel : channels) {
        NONZERO_CHECK_RET(reqParcel.WriteString(channel));
    }

    NONZERO_CHECK_RET(reqParcel.WriteInt32(static_cast<int32_t>(trigger)));
    NONZERO_CHECK_RET(reqParcel.WriteBool(withSnapshot));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int ret = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));
    if (ret == 0) {
        NONZERO_CHECK_RET(rspParcel.ReadUint64(subscriptionId));

        std::lock_guard<std::mutex> eventLock(gEventMutex);
        gSubscriptionCallbacks[subscriptionId] = callback;
    }

    return ret;
}

int SignalBusInterface::UnsubscribeSignals(uint64_t subscriptionId) {
    if (!mEnable || !pIBinder) {
        SPR_LOGE("SignalBus is disable!\n");
        return -1;
    }

    if (subscriptionId == 0) {
        SPR_LOGE("Invalid subscription id!\n");
        return -1;
    }

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(SIGNALBUS_CMD_UNSUBSCRIBE_SIGNALS));
    NONZERO_CHECK_RET(reqParcel.WriteUint64(subscriptionId));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int32_t serverRet = -1;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(serverRet));
    if (serverRet != 0) {
        return -1;
    }

    {
        std::lock_guard<std::mutex> eventLock(gEventMutex);
        gSubscriptionCallbacks.erase(subscriptionId);
    }

    return 0;
}

int SignalBusInterface::AddSubscribeSignal(uint64_t subscriptionId,
                                           const std::vector<KCPairType>& keyChannels,
                                           ESignalNotifyTrigger trigger,
                                           bool withSnapshot) {
    if (!mEnable || !pIBinder) {
        SPR_LOGE("SignalBus is disable!\n");
        return -1;
    }

    if (subscriptionId == 0 || keyChannels.empty() || keyChannels.size() > INT32_MAX) {
        SPR_LOGE("Invalid subscribe parameter!\n");
        return -1;
    }

    if (trigger < NOTIFY_TRIGGER_UPDATE || trigger >= NOTIFY_TRIGGER_BUTT) {
        SPR_LOGE("Invalid trigger: %d\n", static_cast<int32_t>(trigger));
        return -1;
    }

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(SIGNALBUS_CMD_ADD_SUBSCRIBE_SIGNAL));
    NONZERO_CHECK_RET(reqParcel.WriteUint64(subscriptionId));
    NONZERO_CHECK_RET(reqParcel.WriteInt32(static_cast<int32_t>(keyChannels.size())));
    for (const KCPairType& item : keyChannels) {
        NONZERO_CHECK_RET(reqParcel.WriteString(item.first));
        NONZERO_CHECK_RET(reqParcel.WriteString(item.second));
    }
    NONZERO_CHECK_RET(reqParcel.WriteInt32(static_cast<int32_t>(trigger)));
    NONZERO_CHECK_RET(reqParcel.WriteBool(withSnapshot));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int32_t ret = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));
    return ret;
}

int SignalBusInterface::DelSubscribeSignal(uint64_t subscriptionId, const std::vector<KCPairType>& keyChannels) {
    if (!mEnable || !pIBinder) {
        SPR_LOGE("SignalBus is disable!\n");
        return -1;
    }

    if (subscriptionId == 0 || keyChannels.empty() || keyChannels.size() > INT32_MAX) {
        SPR_LOGE("Invalid subscribe parameter!\n");
        return -1;
    }

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(SIGNALBUS_CMD_DEL_SUBSCRIBE_SIGNAL));
    NONZERO_CHECK_RET(reqParcel.WriteUint64(subscriptionId));
    NONZERO_CHECK_RET(reqParcel.WriteInt32(static_cast<int32_t>(keyChannels.size())));
    for (const KCPairType& item : keyChannels) {
        NONZERO_CHECK_RET(reqParcel.WriteString(item.first));
        NONZERO_CHECK_RET(reqParcel.WriteString(item.second));
    }
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int32_t ret = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));
    return ret;
}
