/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : SignalBusManager.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2026/12/12
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <unistd.h>
#include "SprLog.h"
#include "SprSigId.h"
#include "SprDebugNode.h"
#include "CoreTypeDefs.h"
#include "GeneralUtils.h"
#include "GeneralConversions.h"
#include "SignalBusManager.h"

using namespace InternalDefs;

#define LOG_TAG "SignalBusM"

SignalBusManager::SignalBusManager()
    : SprObserverWithMQueue(MODULE_SIGNAL_BUS, "SignalBus"),
      mDebugPrint(false),
      mChCnt(0),
      mSigCnt(0),
      mSigFailCnt(0),
      mNtfCnt(0),
      mNtfFailCnt(0),
      mRun(false) {
}

SignalBusManager::~SignalBusManager() {
    Deinitialize();
}

int32_t SignalBusManager::Init() {
    RegisterDebugFuncs();
    StartNotifyWorker();

    int32_t ret = mSignalPluginManager.Init([this](const std::string& key,
                                                   const std::vector<uint8_t>& value,
                                                   const std::string& channel) {
        SetSignalValue(key, value, channel);
    });

    RegisterTimer(10000, 10000, SIG_ID_SIGBUS_PRINT_DETAILS_TIMER_EVENT, 0);
    SPR_LOGI("SignalBus framework initialized");
    return ret;
}

int32_t SignalBusManager::Deinit() {
    StopNotifyWorker();
    UnregisterDebugFuncs();
    UnregisterTimer(SIG_ID_SIGBUS_PRINT_DETAILS_TIMER_EVENT);
    mSignalPluginManager.Deinit();
    SPR_LOGI("SignalBusManager deinitialized");
    return 0;
}

int32_t SignalBusManager::ProcessMsg(const SprMsg& msg) {
    switch (msg.GetMsgId()) {
        case SIG_ID_POWER_STARTUP:
            MsgRespondPowerStartup(msg);
            break;
        case SIG_ID_POWER_STANDBY:
            MsgRespondPowerStandby(msg);
            break;
        case SIG_ID_SIGBUS_CLEAR_SIGNAL_ALL:
            MsgRespondClearSignalAll(msg);
            break;
        case SIG_ID_SIGBUS_CLEAR_SIGNAL_BY_CHANNEL:
            MsgRespondClearSignalByChannel(msg);
            break;
        case SIG_ID_SIGBUS_CLEAR_SIGNAL_BY_KEY:
            MsgRespondClearSignalByKey(msg);
            break;
        case SIG_ID_SIGBUS_PRINT_DETAILS_TIMER_EVENT:
        case SIG_ID_SIGBUS_PRINT_DETAILS:
            MsgRespondPrintDetails(msg);
            break;
        default:
            break;
    }

    return 0;
}

int32_t SignalBusManager::SetSignalValue(const std::string& key,
                                         const std::vector<uint8_t>& value,
                                         const std::string& channel) {
    if (key.empty() ||
        key.size() > SIGNAL_KEY_MAX_SIZE ||
        value.size() > SIGNAL_VALUE_MAX_SIZE) {
        ++mSigFailCnt;
        SPR_LOGE("Invalid parameter! (channel = %s, key = %s[%zu])", channel.c_str(), key.c_str(), value.size());
        return -1;
    }

    bool isChanged = false;
    std::string hexStrng = GeneralConversions::ToHexString(value);
    int32_t ret = mSignalTable.SetSignal(key, value, isChanged, channel);
    if (ret != 0) {
        ++mSigFailCnt;
        SPR_LOGE("[SigBus][Set] [CH:%-12.12s] [KEY:%-32.32s] [LEN:%4zu] [VAL:%-20.20s%3s] SetSignal fail!",
            channel.c_str(), key.c_str(), value.size(), hexStrng.c_str(), hexStrng.size() > 20 ? "..." : "");
        return ret;
    }

    if (mDebugPrint) {
        SPR_LOGD("[SigBus][Set] [CH:%-12.12s] [KEY:%-32.32s] [LEN:%4zu] [VAL:%-20.20s%3s] [%c]",
            channel.c_str(), key.c_str(), value.size(), hexStrng.c_str(),
            hexStrng.size() > 20 ? "..." : "", isChanged ? '+' : '=');
    }

    EnqueueNotifyTask(key, channel, value, isChanged);
    ++mSigCnt;
    {
        std::lock_guard<std::mutex> channelLock(mChannelMutex);
        if (mChannels.insert(channel).second) {
            ++mChCnt;
        }
    }
    return 0;
}

int32_t SignalBusManager::GetSignalValue(const std::string& key,
                                         std::vector<uint8_t>& value,
                                         const std::string& channel) const {
    if (key.empty() || key.size() > SIGNAL_KEY_MAX_SIZE) {
        SPR_LOGE("Invalid get key! (channel = %s, key = %s)", channel.c_str(), key.c_str());
        return -1;
    }

    return mSignalTable.GetSignal(key, value, channel);
}

int32_t SignalBusManager::SubscribeSignals(const std::vector<std::string>& keys,
                                           uint64_t& subscriptionId,
                                           const std::vector<std::string>& channels,
                                           ESignalNotifyTrigger trigger,
                                           bool withSnapshot) {
    std::vector<SignalBusTable::SSignalValue> snapshotSignals;
    int32_t ret = mSignalTable.SubscribeSignals(keys,
                                                channels,
                                                trigger,
                                                withSnapshot,
                                                subscriptionId,
                                                snapshotSignals);
    if (ret != 0) {
        SPR_LOGE("Subscribe fail! ret = %d", ret);
        return -1;
    }

    if (withSnapshot) {
        ret = EmitSnapshotTasks(subscriptionId, snapshotSignals);
        if (ret != 0) {
            SPR_LOGE("Subscribe snapshot fail! id = %llu ret = %d",
                     static_cast<unsigned long long>(subscriptionId), ret);
            return -1;
        }
    }

    size_t count = 0;
    if (!keys.empty() && !channels.empty()) {
        count = keys.size() * channels.size();
    } else if (!keys.empty()) {
        count = keys.size();
    } else {
        count = channels.size();
    }

    SPR_LOGI("Subscribe success, subscriptionId = %llu count = %zu trigger = %d snapshot = %d",
        static_cast<unsigned long long>(subscriptionId), count, static_cast<int32_t>(trigger),
        static_cast<int32_t>(withSnapshot));
    return 0;
}

int32_t SignalBusManager::UnsubscribeSignals(uint64_t subscriptionId) {
    if (subscriptionId == 0) {
        SPR_LOGE("Invalid subscription id: %llu", static_cast<unsigned long long>(subscriptionId));
        return -1;
    }

    int32_t ret = mSignalTable.DelSubscriberRules(subscriptionId);
    if (ret != 0) {
        SPR_LOGE("Remove subscribe rules fail! id = %llu ret = %d", static_cast<unsigned long long>(subscriptionId), ret);
        return -1;
    }

    SPR_LOGI("Unsubscribe success, id = %llu", static_cast<unsigned long long>(subscriptionId));
    return 0;
}

int32_t SignalBusManager::AddSubscribeSignal(uint64_t subscriptionId,
                                             const std::vector<KCPairType>& keyChannels,
                                             ESignalNotifyTrigger trigger,
                                             bool withSnapshot) {
    size_t addedCount = 0;
    std::vector<SignalBusTable::SSignalValue> snapshotSignals;
    int32_t ret = mSignalTable.AddSubscribeSignals(subscriptionId,
                                                   keyChannels,
                                                   trigger,
                                                   withSnapshot,
                                                   addedCount,
                                                   snapshotSignals);
    if (ret != 0) {
        SPR_LOGE("Add subscribe signal fail! id = %llu ret = %d", static_cast<unsigned long long>(subscriptionId), ret);
        return -1;
    }

    if (withSnapshot) {
        ret = EmitSnapshotTasks(subscriptionId, snapshotSignals);
        if (ret != 0) {
            SPR_LOGE("Add subscribe snapshot fail! id = %llu ret = %d",
                    static_cast<unsigned long long>(subscriptionId), ret);
            return -1;
        }
    }

    SPR_LOGI("Add subscribe signal success, id = %llu addCount = %zu trigger = %d snapshot = %d",
            static_cast<unsigned long long>(subscriptionId), addedCount,
            static_cast<int32_t>(trigger), static_cast<int32_t>(withSnapshot));
    return 0;
}

int32_t SignalBusManager::DelSubscribeSignal(uint64_t subscriptionId, const std::vector<KCPairType>& keyChannels) {
    size_t removeCount = 0;
    int32_t ret = mSignalTable.DelSubscribeSignals(subscriptionId, keyChannels, removeCount);
    if (ret != 0) {
        SPR_LOGE("Delete subscribe signals fail! id = %llu ret = %d", static_cast<unsigned long long>(subscriptionId), ret);
        return -1;
    }

    SPR_LOGI("Delete subscribe signals success, id = %llu removeCount = %zu",
                static_cast<unsigned long long>(subscriptionId), removeCount);
    return 0;
}

void SignalBusManager::RegisterPostAEvent(AEventCbType cb) {
    mPostAEventCallback = cb;
}

int32_t SignalBusManager::PostAEvent(uint32_t event, void* args, uint32_t size) {
    ++mNtfCnt;
    if (!mPostAEventCallback) {
        ++mNtfFailCnt;
        return -1;
    }

    int32_t ret = mPostAEventCallback(event, args, size);
    if (ret != 0) {
        ++mNtfFailCnt;
    }

    return ret;
}

void SignalBusManager::StartNotifyWorker() {
    std::lock_guard<std::mutex> notifyLock(mNotifyMutex);
    if (mNotifyThread.joinable()) {
        return;
    }

    mNotifyQueue.clear();
    mRun = true;
    mNotifyThread = std::thread([this]() {
        const uint32_t notifyBatchIntervalMs = 100;
        const size_t notifyBatchMaxCount = 50;
        std::deque<SNotifyTask> localQueue;
        std::vector<SNotifyTask> batchTasks;
        batchTasks.reserve(notifyBatchMaxCount);
        while (mRun || !localQueue.empty()) {
            batchTasks.clear();
            if (localQueue.empty()) {
                std::unique_lock<std::mutex> notifyLock(mNotifyMutex);
                mNotifyCv.wait(notifyLock, [this]() { return !mRun || !mNotifyQueue.empty(); });

                if (!mRun && mNotifyQueue.empty()) {
                    break;
                }

                if (mRun) {
                    mNotifyCv.wait_for(
                        notifyLock, std::chrono::milliseconds(notifyBatchIntervalMs),
                        [this, notifyBatchMaxCount]() {
                            return !mRun || mNotifyQueue.size() >= notifyBatchMaxCount;
                        });
                }

                localQueue.swap(mNotifyQueue);
            }

            size_t dispatchCount = std::min(localQueue.size(), notifyBatchMaxCount);
            for (size_t i = 0; i < dispatchCount; ++i) {
                batchTasks.push_back(localQueue.front());
                localQueue.pop_front();
            }

            NotifySignalByRules(batchTasks);
        }
    });
}

void SignalBusManager::StopNotifyWorker() {
    {
        std::lock_guard<std::mutex> notifyLock(mNotifyMutex);
        mRun = false;
    }
    mNotifyCv.notify_all();
    if (mNotifyThread.joinable()) {
        mNotifyThread.join();
    }

    std::lock_guard<std::mutex> notifyLock(mNotifyMutex);
    mNotifyQueue.clear();
}

void SignalBusManager::EnqueueNotifyTask(const std::string& key,
                                         const std::string& channel,
                                         const std::vector<uint8_t>& value,
                                         bool isChanged,
                                         uint64_t targetSubscriberId) {
    std::vector<uint64_t> subscriberIds;
    if (targetSubscriberId != 0) {
        subscriberIds.push_back(targetSubscriberId);
    } else {
        int32_t ret = mSignalTable.MatchNotifySubscribers(key, channel, isChanged, subscriberIds);
        if (ret != 0) {
            SPR_LOGE("Match rules fail! channel = %s key = %s ret = %d", channel.c_str(), key.c_str(), ret);
            return;
        }
    }

    {
        std::lock_guard<std::mutex> notifyLock(mNotifyMutex);
        if (!mRun) {
            return;
        }

        SNotifyTask task{isChanged, key, channel, value, subscriberIds};
        mNotifyQueue.push_back(task);
    }

    mNotifyCv.notify_one();
}

void SignalBusManager::NotifySignalByRules(const std::vector<SNotifyTask>& tasks) {
    SBusPacket packet = {};
    auto postPacket = [this, &packet]() {
        if (packet.num == 0) {
            return;
        }

        PostAEvent(SIGNAL_BUS_EVENT_NOTIFY, &packet, sizeof(SBusPacket));
        packet.num = 0;
    };

    for (const SNotifyTask& task : tasks) {
        if (task.channel.size() > SBUS_CHANNEL_MAX_SIZE ||
            task.key.size() > SBUS_KEY_MAX_SIZE         ||
            task.value.size() > SBUS_VALUE_MAX_SIZE) {
            SPR_LOGE("Notify data too large! channel = %zu key = %zu value = %zu",
                      task.channel.size(), task.key.size(), task.value.size());
            continue;
        }

        for (uint64_t subscriptionId : task.subscriberIds) {
            if (packet.num >= SBUS_MAX_ITEMS) {
                postPacket();
            }

            SBusDetail& item = packet.signal[packet.num];
            item.subscriptionId = subscriptionId;
            item.channelSize = static_cast<uint32_t>(task.channel.size());
            item.keySize = static_cast<uint32_t>(task.key.size());
            item.valueSize = static_cast<uint32_t>(task.value.size());

            if (item.channelSize > 0) {
                std::memcpy(item.channel, task.channel.data(), item.channelSize);
            }
            if (item.keySize > 0) {
                std::memcpy(item.key, task.key.data(), item.keySize);
            }
            if (item.valueSize > 0) {
                std::memcpy(item.value, task.value.data(), item.valueSize);
            }

            ++packet.num;
        }
    }

    postPacket();
}

int32_t SignalBusManager::EmitSnapshotTasks(uint64_t subscriptionId,
        const std::vector<SignalBusTable::SSignalValue>& snapshotSignals) {
    if (subscriptionId == 0) {
        return -1;
    }

    for (const SignalBusTable::SSignalValue& item : snapshotSignals) {
        EnqueueNotifyTask(item.key, item.channel, item.value, true, subscriptionId);
    }

    return 0;
}

void SignalBusManager::MsgRespondPowerStartup(const SprMsg& msg) {
    SPR_LOGI("Received power startup");
}

void SignalBusManager::MsgRespondPowerStandby(const SprMsg& msg) {
    SPR_LOGI("Received power standby");
}

void SignalBusManager::MsgRespondClearSignalAll(const SprMsg& msg) {
    int32_t ret = mSignalTable.ClearSignalAll();
    if (ret != 0) {
        SPR_LOGE("Clear all signal fail! ret = %d", ret);
        return;
    }

    SPR_LOGI("Clear all signals success, from = %u", msg.GetFrom());
}

void SignalBusManager::MsgRespondClearSignalByChannel(const SprMsg& msg) {
    std::vector<std::string> channels = GeneralUtils::Split(msg.GetString(), ' ');
    channels.erase(std::remove(channels.begin(), channels.end(), ""), channels.end());
    int32_t ret = mSignalTable.ClearSignalByChannel(channels);
    if (ret != 0) {
        SPR_LOGE("Clear channels fail! ret = %d", ret);
        return;
    }

    SPR_LOGI("Clear channel signals success, channels = %zu", channels.size());
}

void SignalBusManager::MsgRespondClearSignalByKey(const SprMsg& msg) {
    std::vector<std::string> keys = GeneralUtils::Split(msg.GetString(), ' ');
    keys.erase(std::remove(keys.begin(), keys.end(), ""), keys.end());
    int32_t ret = mSignalTable.ClearSignalByKey(keys);
    if (ret != 0) {
        SPR_LOGE("Clear keys fail! ret = %d", ret);
        return;
    }

    SPR_LOGI("Clear key signals success, keys = %zu", keys.size());
}

void SignalBusManager::MsgRespondPrintDetails(const SprMsg&) {
    int32_t chCnt = 0;
    {
        std::lock_guard<std::mutex> channelLock(mChannelMutex);
        chCnt = mChCnt.exchange(0, std::memory_order_relaxed);
        mChannels.clear();
    }

    size_t nfyQSize = 0;
    {
        std::lock_guard<std::mutex> notifyLock(mNotifyMutex);
        nfyQSize = mNotifyQueue.size();
    }

    int32_t setCnt = mSigCnt.exchange(0, std::memory_order_relaxed);
    int32_t failCnt = mSigFailCnt.exchange(0, std::memory_order_relaxed);
    int32_t nfyCnt = mNtfCnt.exchange(0, std::memory_order_relaxed);
    int32_t nfyFailCnt = mNtfFailCnt.exchange(0, std::memory_order_relaxed);

    if (setCnt > 0) {
        SPR_LOGI("Bus Details: CHCnt:%d SigCnt:%d SigFail:%d NfyCnt:%d NfyFailCnt:%d NfyQSize:%zu",
            chCnt, setCnt, failCnt, nfyCnt, nfyFailCnt, nfyQSize);
    }
}

void SignalBusManager::RegisterDebugFuncs() {
    SprDebugNode* p = SprDebugNode::GetInstance();
    if (!p) {
        SPR_LOGE("p is nullptr!");
        return;
    }

    p->RegisterCmd(mModuleName, "DebugPrint",       "Debug print signals",  std::bind(&SignalBusManager::DebugPrintDetails, this, std::placeholders::_1));
    p->RegisterCmd(mModuleName, "DumpAllSignals",   "Dump all signals",     std::bind(&SignalBusManager::DebugDumpSignalAll, this, std::placeholders::_1));
    p->RegisterCmd(mModuleName, "DumpSignalKeys",   "Dump signal keys",     std::bind(&SignalBusManager::DebugDumpSignalKeys, this, std::placeholders::_1));
    p->RegisterCmd(mModuleName, "DumpAllRules",     "Dump all rules",       std::bind(&SignalBusManager::DebugDumpAllRules, this, std::placeholders::_1));
    p->RegisterCmd(mModuleName, "ReloadPlugins",    "Reload all plugins",   std::bind(&SignalBusManager::DebugReloadPlugins, this, std::placeholders::_1));
    p->RegisterCmd(mModuleName, "BenchWrite",       "Benchmark write",      std::bind(&SignalBusManager::DebugBenchWrite, this, std::placeholders::_1));
}

void SignalBusManager::UnregisterDebugFuncs() {
    SprDebugNode* p = SprDebugNode::GetInstance();
    if (!p) {
        SPR_LOGE("p is nullptr!");
        return;
    }

    SPR_LOGD("Unregister %s all debug funcs", mModuleName.c_str());
    p->UnregisterCmd(mModuleName);
}

void SignalBusManager::DebugRealTimePrint(const std::vector<std::string>& args) {
    mDebugPrint = !mDebugPrint;
    SPR_LOGI("Debug print signals %s", mDebugPrint ? "enabled" : "disabled");
}

void SignalBusManager::DebugPrintDetails(const std::vector<std::string>& args) {
    SPR_LOGI("Print details");
    SendMsg(SIG_ID_SIGBUS_PRINT_DETAILS);
}

void SignalBusManager::DebugDumpSignalAll(const std::vector<std::string>&) {
    mSignalTable.DebugDumpSignalAll();
}

void SignalBusManager::DebugDumpSignalKeys(const std::vector<std::string>& args) {
    mSignalTable.DebugDumpSignalKeys(args);
}

void SignalBusManager::DebugDumpAllRules(const std::vector<std::string>&) {
    mSignalTable.DebugDumpAllRules();
}

void SignalBusManager::DebugReloadPlugins(const std::vector<std::string>& args) {
    int32_t ret = mSignalPluginManager.ReloadAll();
    if (ret != 0) {
        SPR_LOGE("Reload plugins fail! ret = %d", ret);
        return;
    }

    SPR_LOGI("Reload plugins success");
}

void SignalBusManager::DebugBenchWrite(const std::vector<std::string>& args) {
    if (args.size() != 4) {
        SPR_LOGE("Usage: BenchWrite {count} {channel} {key}");
        return;
    }

    int32_t targetOps = std::atoi(args[1].c_str());
    if (targetOps <= 0 || targetOps > UINT16_MAX ||
        args[2].empty() || args[2].size() > SBUS_CHANNEL_MAX_SIZE ||
        args[3].empty() || args[3].size() > SIGNAL_KEY_MAX_SIZE) {
        SPR_LOGE("Invalid benchmark arguments");
        return;
    }

    const std::string& channel = args[2];
    const std::string& key = args[3];
    std::vector<uint8_t> value(8, 0);
    value[0] = static_cast<uint8_t>(targetOps >> 8);
    value[1] = static_cast<uint8_t>(targetOps);
    SPR_LOGI("Benchmark start: requested = %d channel = %s key = %s", targetOps, channel.c_str(), key.c_str());

    int32_t setOk = 0;
    int32_t setFail = 0;
    for (int32_t i = 0; i < targetOps; ++i) {
        uint16_t sequence = static_cast<uint16_t>(i);
        value[2] = static_cast<uint8_t>(sequence >> 8);
        value[3] = static_cast<uint8_t>(sequence);

        if (SetSignalValue(key, value, channel) == 0) {
            ++setOk;
        } else {
            ++setFail;
        }
        usleep(100);
    }

    SPR_LOGI("Benchmark complete: requested = %d set_ok = %d set_fail = %d", targetOps, setOk, setFail);
}
