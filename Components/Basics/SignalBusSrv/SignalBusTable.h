/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : SignalBusTable.h
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Signal bus table model.
 *  @date       : 2026/12/12
 *---------------------------------------------------------------------------------------------------------------------
 */
#ifndef __SIGNAL_BUS_TABLE_H__
#define __SIGNAL_BUS_TABLE_H__

#include <map>
#include <set>
#include <mutex>
#include <utility>
#include <vector>
#include <string>
#include <stdint.h>
#include <atomic>
#include "CommonTypeDefs.h"

class SignalBusTable {
public:
    enum ESubscribeScope {
        SUB_SCOPE_KEY_ONLY = 0,
        SUB_SCOPE_CHANNEL_ONLY,
        SUB_SCOPE_CHANNEL_KEY,
        SUB_SCOPE_BUTT
    };

    struct SSignalValue {
        std::string channel;
        std::string key;
        std::vector<uint8_t> value;

        SSignalValue(const std::string& channelValue, const std::string& keyValue, const std::vector<uint8_t>& valueValue)
            : channel(channelValue), key(keyValue), value(valueValue) {
        }
    };

    struct SSubscribeRule {
        SSubscribeRule()
            : ruleId(0),
              subscriberId(0),
              scopeType(SUB_SCOPE_CHANNEL_ONLY),
              triggerType(NOTIFY_TRIGGER_UPDATE),
              withSnapshot(false) {
        }

        SSubscribeRule(uint64_t ruleIdValue,
                       uint64_t subscriberIdValue,
                       ESubscribeScope scopeTypeValue,
                       ESignalNotifyTrigger triggerTypeValue,
                       const std::string& channelValue,
                       const std::string& keyValue,
                       bool withSnapshotValue)
            : ruleId(ruleIdValue),
              subscriberId(subscriberIdValue),
              scopeType(scopeTypeValue),
              triggerType(triggerTypeValue),
              channel(channelValue),
              key(keyValue),
              withSnapshot(withSnapshotValue) {
        }

        uint64_t ruleId;
        uint64_t subscriberId;
        ESubscribeScope scopeType;
        ESignalNotifyTrigger triggerType;
        std::string channel;
        std::string key;
        bool withSnapshot;
    };

    using KCPairType = std::pair<std::string, std::string>;

public:
    SignalBusTable();
    ~SignalBusTable() = default;

    int32_t SetSignal(const std::string& key,
                      const std::vector<uint8_t>& value,
                      bool& isChanged,
                      const std::string& channel = "");

    int32_t GetSignal(const std::string& key,
                      std::vector<uint8_t>& value,
                      const std::string& channel = "") const;

    int32_t ClearSignalAll();
    int32_t ClearSignalByChannel(const std::vector<std::string>& channels);
    int32_t ClearSignalByKey(const std::vector<std::string>& keys);

    int32_t SubscribeSignals(const std::vector<std::string>& keys,
                             const std::vector<std::string>& channels,
                             ESignalNotifyTrigger trigger,
                             bool withSnapshot,
                             uint64_t& subscriptionId,
                             std::vector<SSignalValue>& snapshotSignals);

    int32_t AddSubscribeSignals(uint64_t subscriptionId,
                                const std::vector<KCPairType>& keyChannels,
                                ESignalNotifyTrigger trigger,
                                bool withSnapshot,
                                size_t& addedCount,
                                std::vector<SSignalValue>& snapshotSignals);

    int32_t DelSubscribeSignals(uint64_t subscriptionId,
                                const std::vector<KCPairType>& keyChannels,
                                size_t& removedCount);

    int32_t DelSubscriberRules(uint64_t subscriberId);
    int32_t MatchNotifySubscribers(const std::string& key,
                                   const std::string& channel,
                                   bool isChanged,
                                   std::vector<uint64_t>& subscriberIds) const;

    void DebugDumpSignalAll() const;
    void DebugDumpSignalKeys(const std::vector<std::string>& args) const;
    void DebugDumpAllRules() const;

private:
    using SignalTableType = std::map<std::string, std::map<std::string, std::vector<uint8_t>>>;
    using RuleTableType = std::map<uint64_t, SSubscribeRule>;
    using RuleIndexType = std::map<std::string, std::set<uint64_t>>;
    using RuleReverseType = std::map<uint64_t, std::set<uint64_t>>;

private:
    struct SRuleInput {
        ESubscribeScope scopeType;
        std::string key;
        std::string channel;
    };

private:
    bool CheckRuleValid(const SSubscribeRule& rule) const;
    bool HasSubscriberRules(uint64_t subscriberId) const;
    bool IsRuleMatchedByDeleteItem(const SSubscribeRule& rule,
                                   const std::string& key,
                                   const std::string& channel) const;
    bool IsSignalMatchedByRule(const SSubscribeRule& rule,
                               const std::string& key,
                               const std::string& channel) const;

    uint64_t GenerateRuleId();
    int32_t SubscribeSignalsWithRuleIds(const std::vector<std::string>& keys,
                                        const std::vector<std::string>& channels,
                                        ESignalNotifyTrigger trigger,
                                        bool withSnapshot,
                                        uint64_t& subscriptionId,
                                        std::vector<uint64_t>& createdRuleIds);
    int32_t AddSubscribeSignalsWithRuleIds(uint64_t subscriptionId,
                                           const std::vector<KCPairType>& keyChannels,
                                           ESignalNotifyTrigger trigger,
                                           bool withSnapshot,
                                           size_t& addedCount,
                                           std::vector<uint64_t>& createdRuleIds);

    int32_t AddSubscribeRule(const SSubscribeRule& rule);
    int32_t DelSubscribeRule(uint64_t ruleId);
    int32_t CollectSnapshotByRules(uint64_t subscriberId,
                                   const std::vector<uint64_t>& ruleIds,
                                   std::vector<SSignalValue>& snapshotSignals) const;

    int32_t GetRuleIndexKey(const SSubscribeRule& rule, std::string& indexKey) const;
    int32_t ParseRuleInput(const std::string& key, const std::string& channel, SRuleInput& input) const;

    std::string BuildIndexKeyByChannel(const std::string& channel) const;
    std::string BuildIndexKeyByChannelKey(const std::string& channel, const std::string& key) const;
    std::string BuildIndexKeyByKey(const std::string& key) const;

private:
    mutable std::mutex mSignalMutex;
    mutable std::mutex mRuleMutex;
    std::atomic<uint64_t> mNextRuleId;

    // table 1: signal store table, key = channel/key, value = current bytes
    SignalTableType mSignalStore;

    // table 2: subscribe rule table, key = ruleId, value = rule detail
    RuleTableType mRuleTable;

    // table 3: match index table, key = CH/CK/KG, value = rule id set
    RuleIndexType mRuleMatchIndex;

    // table 4: reverse index table, key = subscriberId, value = rule id set
    RuleReverseType mRuleReverseIndex;
};

#endif // __SIGNAL_BUS_TABLE_H__
