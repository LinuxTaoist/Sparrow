/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : SignalBusManager.h
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2026/12/12
 *---------------------------------------------------------------------------------------------------------------------
 */
#ifndef __SIGNAL_BUS_MANAGER_H__
#define __SIGNAL_BUS_MANAGER_H__

#include <set>
#include <deque>
#include <mutex>
#include <atomic>
#include <string>
#include <thread>
#include <vector>
#include <functional>
#include <condition_variable>
#include <stdint.h>
#include "SprObserverWithMQueue.h"
#include "SignalBusTable.h"
#include "SignalPluginManager.h"

using AEventCbType = std::function<int32_t(uint32_t event, void* args, uint32_t size)>;

class SignalBusManager : public SprObserverWithMQueue {
public:
    SignalBusManager();
    ~SignalBusManager() override;

    using KCPairType = std::pair<std::string, std::string>;

    int32_t Init() override;
    int32_t Deinit() override;
    int32_t ProcessMsg(const SprMsg& msg) override;
    int32_t SetSignalValue(const std::string& key,
                           const std::vector<uint8_t>& value,
                           const std::string& channel = "");
    int32_t GetSignalValue(const std::string& key,
                           std::vector<uint8_t>& value,
                           const std::string& channel = "") const;
    int32_t SubscribeSignals(const std::vector<std::string>& keys,
                             uint64_t& subscriptionId,
                             const std::vector<std::string>& channels = {},
                             ESignalNotifyTrigger trigger = NOTIFY_TRIGGER_UPDATE,
                             bool withSnapshot = false);
    int32_t UnsubscribeSignals(uint64_t subscriptionId);
    int32_t AddSubscribeSignal(uint64_t subscriptionId,
                               const std::vector<KCPairType>& keyChannels,
                               ESignalNotifyTrigger trigger = NOTIFY_TRIGGER_UPDATE,
                               bool withSnapshot = false);
    int32_t DelSubscribeSignal(uint64_t subscriptionId, const std::vector<KCPairType>& keyChannels);

    void RegisterPostAEvent(AEventCbType cb);

private:
    struct SNotifyTask {
        bool isChanged;
        std::string key;
        std::string channel;
        std::vector<uint8_t> value;
        std::vector<uint64_t> subscriberIds;

        SNotifyTask(bool changed,
                   const std::string& k,
                   const std::string& ch,
                   const std::vector<uint8_t>& val,
                   const std::vector<uint64_t>& targets)
            : isChanged(changed),
              key(k),
              channel(ch),
              value(val),
              subscriberIds(targets) {}
    };

    void StartNotifyWorker();
    void StopNotifyWorker();
    void EnqueueNotifyTask(const std::string& key,
                           const std::string& channel,
                           const std::vector<uint8_t>& value,
                           bool isChanged,
                           uint64_t targetSubscriberId = 0);
    int32_t EmitSnapshotTasks(uint64_t subscriptionId,
                              const std::vector<SignalBusTable::SSignalValue>& snapshotSignals);

    int32_t PostAEvent(uint32_t event, void* args = nullptr, uint32_t size = 0);
    void NotifySignalByRules(const std::vector<SNotifyTask>& tasks);

    void MsgRespondPowerStartup(const SprMsg& msg);
    void MsgRespondPowerStandby(const SprMsg& msg);
    void MsgRespondClearSignalAll(const SprMsg& msg);
    void MsgRespondClearSignalByChannel(const SprMsg& msg);
    void MsgRespondClearSignalByKey(const SprMsg& msg);
    void MsgRespondPrintDetails(const SprMsg& msg);

    /* 注册/注销所有调试函数 */
    void RegisterDebugFuncs();
    void UnregisterDebugFuncs();

    /* 调试函数 */
    void DebugRealTimePrint(const std::vector<std::string>& args);
    void DebugPrintDetails(const std::vector<std::string>& args);
    void DebugDumpSignalAll(const std::vector<std::string>& args);
    void DebugDumpSignalKeys(const std::vector<std::string>& args);
    void DebugDumpAllRules(const std::vector<std::string>& args);
    void DebugReloadPlugins(const std::vector<std::string>& args);
    void DebugBenchWrite(const std::vector<std::string>& args);

private:
    bool mDebugPrint;
    std::mutex mChannelMutex;
    std::atomic<int32_t> mChCnt;
    std::atomic<int32_t> mSigCnt;
    std::atomic<int32_t> mSigFailCnt;
    std::atomic<int32_t> mNtfCnt;
    std::atomic<int32_t> mNtfFailCnt;
    std::set<std::string> mChannels;

    AEventCbType mPostAEventCallback;
    SignalPluginManager mSignalPluginManager;
    SignalBusTable mSignalTable;

    bool mRun;
    std::mutex mNotifyMutex;
    std::condition_variable mNotifyCv;
    std::deque<SNotifyTask> mNotifyQueue;
    std::thread mNotifyThread;
};

#endif // __SIGNAL_BUS_MANAGER_H__
