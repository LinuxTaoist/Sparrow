/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : SignalBusHub.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : SignalBus RPC hub.
 *  @date       : 2026/12/12
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <stdio.h>
#include "SprLog.h"
#include "BinderLog.h"
#include "CoreTypeDefs.h"
#include "CommonMacros.h"
#include "SignalBusHub.h"

#define LOG_TAG "SigBusHub"

using namespace InternalDefs;

SignalBusHub::SignalBusHub(const std::string& srvName, SignalBusManager* signalBusManager)
    : mSrvName(srvName), mSignalBusManager(signalBusManager) {
}

SignalBusHub::~SignalBusHub() {
    DestroyHub();
}

int32_t SignalBusHub::InitializeHub() {
    if (!mSignalBusManager) {
        SPR_LOGE("mSignalBusManager is nullptr!");
        return BINDER_STATUS_INVALID_ARGUMENT;
    }

    RegisterBinderLog();

    int32_t ret = AddService(mSrvName);
    if (ret != BINDER_STATUS_OK) {
        SPR_LOGE("AddService failed: %d", ret);
        return ret;
    }

    mSignalBusManager->RegisterPostAEvent([this](uint32_t event, void* args, uint32_t size) {
        return PostAEvent(event, args, size);
    });

    return BINDER_STATUS_OK;
}

int32_t SignalBusHub::DestroyHub() {
    return DelService();
}

void SignalBusHub::RegisterBinderLog() {
    BinderLog& theLog = BinderLog::GetInstance();
    theLog.RegisterPrintCallback([](int level, int line, const char* tag, const char* fmt, va_list ap) {
        char logBuf[1024] = {0};
        vsnprintf(logBuf, sizeof(logBuf), fmt, ap);
        switch (level) {
            case BinderLogLevel::BLOG_LEVEL_DEBUG:
                SprLog::GetInstance()->d(tag, "%4d %s", line, logBuf);
                break;
            case BinderLogLevel::BLOG_LEVEL_INFO:
                SprLog::GetInstance()->i(tag, "%4d %s", line, logBuf);
                break;
            case BinderLogLevel::BLOG_LEVEL_ERROR:
                SprLog::GetInstance()->e(tag, "%4d %s", line, logBuf);
                break;
            case BinderLogLevel::BLOG_LEVEL_WARN:
                SprLog::GetInstance()->w(tag, "%4d %s", line, logBuf);
                break;
            default:
                SprLog::GetInstance()->i(tag, "%4d %s", line, logBuf);
                break;
        }
    });
}

int32_t SignalBusHub::OnTransact(Parcel& data, Parcel& reply) {
    int32_t cmd = 0;
    NONZERO_CHECK_RET(data.ReadInt32(cmd));

    int32_t ret = 0;
    int32_t status = BINDER_STATUS_OK;
    switch (cmd) {
        case SIGNALBUS_CMD_SET_VALUE: {
            std::string key;
            std::string channel;
            int32_t valueType = 0;
            std::vector<uint8_t> bytes;
            NONZERO_CHECK_RET(data.ReadString(key));
            NONZERO_CHECK_RET(data.ReadString(channel));
            NONZERO_CHECK_RET(data.ReadInt32(valueType));
            NONZERO_CHECK_RET(data.ReadBytes(bytes));
            SPR_LOGD("Set request channel=%s key=%s type=%d size=%zu",
                    channel.c_str(), key.c_str(), valueType, bytes.size());

            ret = mSignalBusManager->SetSignalValue(key, bytes, channel);
            NONZERO_CHECK_RET(reply.WriteInt32(ret));
            break;
        }
        case SIGNALBUS_CMD_GET_VALUE: {
            std::string key;
            std::string channel;
            NONZERO_CHECK_RET(data.ReadString(key));
            NONZERO_CHECK_RET(data.ReadString(channel));

            std::vector<uint8_t> bytes;
            ret = mSignalBusManager->GetSignalValue(key, bytes, channel);
            NONZERO_CHECK_RET(reply.WriteInt32(ret));
            if (ret == 0) {
                NONZERO_CHECK_RET(reply.WriteBytes(bytes));
            }
            break;
        }
        case SIGNALBUS_CMD_SUBSCRIBE_SIGNALS: {
            std::vector<std::string> keys;
            std::vector<std::string> channels;
            int32_t keyCount = 0;
            int32_t channelCount = 0;
            int32_t trigger = NOTIFY_TRIGGER_UPDATE;
            bool withSnapshot = false;
            NONZERO_CHECK_RET(data.ReadInt32(keyCount));
            if (keyCount < 0) {
                return BINDER_STATUS_INVALID_ARGUMENT;
            }
            keys.reserve(static_cast<size_t>(keyCount));
            for (int32_t i = 0; i < keyCount; ++i) {
                std::string key;
                NONZERO_CHECK_RET(data.ReadString(key));
                keys.push_back(key);
            }

            NONZERO_CHECK_RET(data.ReadInt32(channelCount));
            for (int32_t i = 0; i < channelCount; ++i) {
                std::string channel;
                NONZERO_CHECK_RET(data.ReadString(channel));
                channels.push_back(channel);
            }

            NONZERO_CHECK_RET(data.ReadInt32(trigger));
            NONZERO_CHECK_RET(data.ReadBool(withSnapshot));

            uint64_t subscriptionId = 0;
            ret = mSignalBusManager->SubscribeSignals(keys,
                                                      subscriptionId,
                                                      channels,
                                                      static_cast<ESignalNotifyTrigger>(trigger),
                                                      withSnapshot);
            NONZERO_CHECK_RET(reply.WriteInt32(ret));
            if (ret == 0) {
                NONZERO_CHECK_RET(reply.WriteUint64(subscriptionId));
            }
            break;
        }
        case SIGNALBUS_CMD_UNSUBSCRIBE_SIGNALS: {
            uint64_t subscriptionId = 0;
            NONZERO_CHECK_RET(data.ReadUint64(subscriptionId));

            ret = mSignalBusManager->UnsubscribeSignals(subscriptionId);
            NONZERO_CHECK_RET(reply.WriteInt32(ret));
            break;
        }
        case SIGNALBUS_CMD_ADD_SUBSCRIBE_SIGNAL: {
            uint64_t subscriptionId = 0;
            int32_t count = 0;
            std::vector<SignalBusManager::KCPairType> keyChannels;
            NONZERO_CHECK_RET(data.ReadUint64(subscriptionId));
            NONZERO_CHECK_RET(data.ReadInt32(count));
            if (count <= 0) {
                return BINDER_STATUS_INVALID_ARGUMENT;
            }
            for (int32_t i = 0; i < count; ++i) {
                std::string key;
                std::string channel;
                NONZERO_CHECK_RET(data.ReadString(key));
                NONZERO_CHECK_RET(data.ReadString(channel));
                keyChannels.emplace_back(key, channel);
            }

            int32_t trigger = NOTIFY_TRIGGER_UPDATE;
            bool withSnapshot = false;
            NONZERO_CHECK_RET(data.ReadInt32(trigger));
            NONZERO_CHECK_RET(data.ReadBool(withSnapshot));
            ret = mSignalBusManager->AddSubscribeSignal(subscriptionId,
                                                        keyChannels,
                                                        static_cast<ESignalNotifyTrigger>(trigger),
                                                        withSnapshot);
            NONZERO_CHECK_RET(reply.WriteInt32(ret));
            break;
        }
        case SIGNALBUS_CMD_DEL_SUBSCRIBE_SIGNAL: {
            uint64_t subscriptionId = 0;
            int32_t count = 0;
            std::vector<SignalBusManager::KCPairType> keyChannels;
            NONZERO_CHECK_RET(data.ReadUint64(subscriptionId));
            NONZERO_CHECK_RET(data.ReadInt32(count));
            if (count <= 0) {
                return BINDER_STATUS_INVALID_ARGUMENT;
            }
            for (int32_t i = 0; i < count; ++i) {
                std::string key;
                std::string channel;
                NONZERO_CHECK_RET(data.ReadString(key));
                NONZERO_CHECK_RET(data.ReadString(channel));
                keyChannels.emplace_back(key, channel);
            }

            ret = mSignalBusManager->DelSubscribeSignal(subscriptionId, keyChannels);
            NONZERO_CHECK_RET(reply.WriteInt32(ret));
            break;
        }
        default: {
            SPR_LOGE("Unknown cmd: 0x%x", cmd);
            status = BINDER_STATUS_UNKNOWN_TRANSACTION;
            break;
        }
    }

    return status;
}
