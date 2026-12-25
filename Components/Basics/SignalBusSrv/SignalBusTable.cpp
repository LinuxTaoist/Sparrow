/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : SignalBusTable.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Signal bus table model.
 *  @date       : 2026/12/12
 *---------------------------------------------------------------------------------------------------------------------
 */
#include "SprLog.h"
#include "SprProcInfo.h"
#include "SignalBusTable.h"
#include "GeneralConversions.h"

#define LOG_TAG "SignalBusT"

SignalBusTable::SignalBusTable()
    : mNextRuleId(0) {
}

int32_t SignalBusTable::SetSignal(const std::string& key,
                                  const std::vector<uint8_t>& value,
                                  bool& isChanged,
                                  const std::string& channel) {
    if (key.empty()) {
        return -1;
    }

    std::lock_guard<std::mutex> lock(mSignalMutex);

    std::vector<uint8_t>& oldValue = mSignalStore[channel][key];
    isChanged = (oldValue != value);
    oldValue = value;
    return 0;
}

int32_t SignalBusTable::GetSignal(const std::string& key,
                                  std::vector<uint8_t>& value,
                                  const std::string& channel) const {
    if (key.empty()) {
        return -1;
    }

    std::lock_guard<std::mutex> lock(mSignalMutex);

    auto channelIt = mSignalStore.find(channel);
    if (channelIt == mSignalStore.end()) {
        return -1;
    }

    auto keyIt = channelIt->second.find(key);
    if (keyIt == channelIt->second.end()) {
        return -1;
    }

    value = keyIt->second;
    return 0;
}

int32_t SignalBusTable::ClearSignalAll() {
    std::lock_guard<std::mutex> lock(mSignalMutex);
    mSignalStore.clear();
    return 0;
}

int32_t SignalBusTable::ClearSignalByChannel(const std::vector<std::string>& channels) {
    std::lock_guard<std::mutex> lock(mSignalMutex);

    for (const std::string& channel : channels) {
        if (channel.empty()) {
            continue;
        }

        mSignalStore.erase(channel);
    }

    return 0;
}

int32_t SignalBusTable::ClearSignalByKey(const std::vector<std::string>& keys) {
    std::lock_guard<std::mutex> lock(mSignalMutex);

    for (auto channelIt = mSignalStore.begin(); channelIt != mSignalStore.end();) {
        for (const std::string& key : keys) {
            if (key.empty()) {
                continue;
            }

            channelIt->second.erase(key);
        }

        if (channelIt->second.empty()) {
            channelIt = mSignalStore.erase(channelIt);
            continue;
        }

        ++channelIt;
    }

    return 0;
}

int32_t SignalBusTable::SubscribeSignals(const std::vector<std::string>& keys,
                                         const std::vector<std::string>& channels,
                                         ESignalNotifyTrigger trigger,
                                         bool withSnapshot,
                                         uint64_t& subscriptionId,
                                         std::vector<SSignalValue>& snapshotSignals) {
    snapshotSignals.clear();
    std::vector<uint64_t> createdRuleIds;
    int32_t ret = SubscribeSignalsWithRuleIds(keys, channels, trigger, withSnapshot, subscriptionId, createdRuleIds);
    if (ret != 0 || !withSnapshot) {
        return ret;
    }

    return CollectSnapshotByRules(subscriptionId, createdRuleIds, snapshotSignals);
}

int32_t SignalBusTable::SubscribeSignalsWithRuleIds(const std::vector<std::string>& keys,
                                                    const std::vector<std::string>& channels,
                                                    ESignalNotifyTrigger trigger,
                                                    bool withSnapshot,
                                                    uint64_t& subscriptionId,
                                                    std::vector<uint64_t>& createdRuleIds) {
    if (trigger < NOTIFY_TRIGGER_UPDATE || trigger >= NOTIFY_TRIGGER_BUTT) {
        return -1;
    }

    if (keys.empty() && channels.empty()) {
        return -1;
    }

    std::vector<SRuleInput> ruleInputs;
    if (!keys.empty() && !channels.empty()) {
        ruleInputs.reserve(keys.size() * channels.size());
        for (const std::string& channel : channels) {
            for (const std::string& key : keys) {
                ruleInputs.push_back({SUB_SCOPE_CHANNEL_KEY, key, channel});
            }
        }
    } else if (!keys.empty()) {
        ruleInputs.reserve(keys.size());
        for (const std::string& key : keys) {
            ruleInputs.push_back({SUB_SCOPE_KEY_ONLY, key, ""});
        }
    } else {
        ruleInputs.reserve(channels.size());
        for (const std::string& channel : channels) {
            ruleInputs.push_back({SUB_SCOPE_CHANNEL_ONLY, "", channel});
        }
    }

    uint64_t subscriberId = GenerateRuleId();
    createdRuleIds.clear();
    for (const SRuleInput& input : ruleInputs) {
        uint64_t ruleId = GenerateRuleId();
        SSubscribeRule rule(ruleId,
                            subscriberId,
                            input.scopeType,
                            trigger,
                            input.channel,
                            input.key,
                            withSnapshot);

        int32_t ret = AddSubscribeRule(rule);
        if (ret != 0) {
            for (uint64_t id : createdRuleIds) {
                DelSubscribeRule(id);
            }
            return -1;
        }

        createdRuleIds.push_back(ruleId);
    }

    subscriptionId = subscriberId;
    return 0;
}

int32_t SignalBusTable::AddSubscribeSignals(uint64_t subscriptionId,
                                            const std::vector<KCPairType>& keyChannels,
                                            ESignalNotifyTrigger trigger,
                                            bool withSnapshot,
                                            size_t& addedCount,
                                            std::vector<SSignalValue>& snapshotSignals) {
    snapshotSignals.clear();
    std::vector<uint64_t> createdRuleIds;
    int32_t ret = AddSubscribeSignalsWithRuleIds(subscriptionId,
                                                 keyChannels,
                                                 trigger,
                                                 withSnapshot,
                                                 addedCount,
                                                 createdRuleIds);
    if (ret != 0 || !withSnapshot) {
        return ret;
    }

    return CollectSnapshotByRules(subscriptionId, createdRuleIds, snapshotSignals);
}

int32_t SignalBusTable::AddSubscribeSignalsWithRuleIds(uint64_t subscriptionId,
                                                       const std::vector<KCPairType>& keyChannels,
                                                       ESignalNotifyTrigger trigger,
                                                       bool withSnapshot,
                                                       size_t& addedCount,
                                                       std::vector<uint64_t>& createdRuleIds) {
    if (subscriptionId == 0 || keyChannels.empty()) {
        return -1;
    }

    if (trigger < NOTIFY_TRIGGER_UPDATE || trigger >= NOTIFY_TRIGGER_BUTT) {
        return -1;
    }

    if (!HasSubscriberRules(subscriptionId)) {
        return -1;
    }

    std::vector<SSubscribeRule> pendingRules;
    for (const KCPairType& item : keyChannels) {
        SRuleInput input = {};
        if (ParseRuleInput(item.first, item.second, input) != 0) {
            return -1;
        }

        uint64_t ruleId = GenerateRuleId();
        pendingRules.push_back(SSubscribeRule(ruleId, subscriptionId, input.scopeType,
                                              trigger, input.channel, input.key, withSnapshot));
    }

    createdRuleIds.clear();
    createdRuleIds.reserve(pendingRules.size());
    for (const SSubscribeRule& rule : pendingRules) {
        if (AddSubscribeRule(rule) != 0) {
            for (uint64_t id : createdRuleIds) {
                DelSubscribeRule(id);
            }
            return -1;
        }

        createdRuleIds.push_back(rule.ruleId);
    }

    addedCount = createdRuleIds.size();
    return 0;
}

int32_t SignalBusTable::DelSubscribeSignals(uint64_t subscriptionId,
                                            const std::vector<KCPairType>& keyChannels,
                                            size_t& removedCount) {
    if (subscriptionId == 0 || keyChannels.empty()) {
        return -1;
    }

    std::vector<uint64_t> removeRuleIds;
    {
        std::lock_guard<std::mutex> lock(mRuleMutex);

        auto reverseIt = mRuleReverseIndex.find(subscriptionId);
        if (reverseIt == mRuleReverseIndex.end()) {
            return -1;
        }

        for (uint64_t ruleId : reverseIt->second) {
            auto ruleIt = mRuleTable.find(ruleId);
            if (ruleIt == mRuleTable.end()) {
                continue;
            }

            bool needRemove = false;
            for (const KCPairType& item : keyChannels) {
                bool ret = IsRuleMatchedByDeleteItem(ruleIt->second, item.first, item.second);
                if (ret) {
                    needRemove = true;
                    break;
                }
            }

            if (needRemove) {
                removeRuleIds.push_back(ruleId);
            }
        }
    }

    for (uint64_t ruleId : removeRuleIds) {
        if (DelSubscribeRule(ruleId) != 0) {
            return -1;
        }
    }

    removedCount = removeRuleIds.size();
    return 0;
}

int32_t SignalBusTable::AddSubscribeRule(const SSubscribeRule& rule) {
    if (!CheckRuleValid(rule)) {
        return -1;
    }

    std::string indexKey;
    int32_t ret = GetRuleIndexKey(rule, indexKey);
    if (ret != 0) {
        return ret;
    }

    std::lock_guard<std::mutex> lock(mRuleMutex);
    if (mRuleTable.find(rule.ruleId) != mRuleTable.end()) {
        return -1;
    }

    mRuleTable[rule.ruleId] = rule;
    mRuleReverseIndex[rule.subscriberId].insert(rule.ruleId);
    mRuleMatchIndex[indexKey].insert(rule.ruleId);

    return 0;
}

int32_t SignalBusTable::DelSubscribeRule(uint64_t ruleId) {
    std::lock_guard<std::mutex> lock(mRuleMutex);
    auto ruleIt = mRuleTable.find(ruleId);
    if (ruleIt == mRuleTable.end()) {
        return 0;
    }

    std::string indexKey;
    int32_t ret = GetRuleIndexKey(ruleIt->second, indexKey);
    if (ret != 0) {
        return ret;
    }

    auto indexIt = mRuleMatchIndex.find(indexKey);
    if (indexIt != mRuleMatchIndex.end()) {
        indexIt->second.erase(ruleId);
        if (indexIt->second.empty()) {
            mRuleMatchIndex.erase(indexIt);
        }
    }

    auto reverseIt = mRuleReverseIndex.find(ruleIt->second.subscriberId);
    if (reverseIt != mRuleReverseIndex.end()) {
        reverseIt->second.erase(ruleId);
        if (reverseIt->second.empty()) {
            mRuleReverseIndex.erase(reverseIt);
        }
    }

    mRuleTable.erase(ruleIt);
    return 0;
}

int32_t SignalBusTable::DelSubscriberRules(uint64_t subscriberId) {
    std::vector<uint64_t> ruleIds;
    {
        std::lock_guard<std::mutex> lock(mRuleMutex);

        auto reverseIt = mRuleReverseIndex.find(subscriberId);
        if (reverseIt == mRuleReverseIndex.end()) {
            return 0;
        }

        ruleIds.assign(reverseIt->second.begin(), reverseIt->second.end());
    }

    for (uint64_t ruleId : ruleIds) {
        int32_t ret = DelSubscribeRule(ruleId);
        if (ret != 0) {
            return ret;
        }
    }

    return 0;
}

int32_t SignalBusTable::MatchNotifySubscribers(const std::string& key,
                                               const std::string& channel,
                                               bool isChanged,
                                               std::vector<uint64_t>& subscriberIds) const {
    if (key.empty()) {
        return -1;
    }

    std::set<uint64_t> ruleIdSet;
    auto insertRuleIds = [&](const std::string& indexKey) {
        auto indexIt = mRuleMatchIndex.find(indexKey);
        if (indexIt == mRuleMatchIndex.end()) {
            return;
        }

        ruleIdSet.insert(indexIt->second.begin(), indexIt->second.end());
    };

    std::lock_guard<std::mutex> lock(mRuleMutex);
    insertRuleIds(BuildIndexKeyByChannel(channel));
    insertRuleIds(BuildIndexKeyByChannelKey(channel, key));
    insertRuleIds(BuildIndexKeyByKey(key));

    std::set<uint64_t> subscriberIdSet;
    for (uint64_t ruleId : ruleIdSet) {
        auto ruleIt = mRuleTable.find(ruleId);
        if (ruleIt == mRuleTable.end()) {
            continue;
        }

        if (!isChanged &&
            ruleIt->second.triggerType == NOTIFY_TRIGGER_CHANGE) {
            continue;
        }

        subscriberIdSet.insert(ruleIt->second.subscriberId);
    }

    subscriberIds.assign(subscriberIdSet.begin(), subscriberIdSet.end());

    return 0;
}

int32_t SignalBusTable::CollectSnapshotByRules(uint64_t subscriberId,
                                               const std::vector<uint64_t>& ruleIds,
                                               std::vector<SSignalValue>& snapshotSignals) const {
    snapshotSignals.clear();
    if (subscriberId == 0 || ruleIds.empty()) {
        return -1;
    }

    std::vector<SSubscribeRule> selectedRules;
    {
        std::lock_guard<std::mutex> lock(mRuleMutex);
        selectedRules.reserve(ruleIds.size());
        for (uint64_t ruleId : ruleIds) {
            auto ruleIt = mRuleTable.find(ruleId);
            if (ruleIt == mRuleTable.end() ||
                ruleIt->second.subscriberId != subscriberId) {
                continue;
            }

            selectedRules.push_back(ruleIt->second);
        }
    }

    if (selectedRules.empty()) {
        return 0;
    }

    std::vector<SSignalValue> allSignals;
    {
        std::lock_guard<std::mutex> lock(mSignalMutex);
        for (const auto& channelItem : mSignalStore) {
            for (const auto& keyItem : channelItem.second) {
                allSignals.emplace_back(channelItem.first, keyItem.first, keyItem.second);
            }
        }
    }

    std::set<std::string> seen;
    for (const SSignalValue& signal : allSignals) {
        bool matched = false;
        for (const SSubscribeRule& rule : selectedRules) {
            if (IsSignalMatchedByRule(rule, signal.key, signal.channel)) {
                matched = true;
                break;
            }
        }

        if (!matched) {
            continue;
        }

        std::string dedupKey = signal.channel + "\n" + signal.key;
        if (seen.insert(dedupKey).second) {
            snapshotSignals.push_back(signal);
        }
    }

    return 0;
}

bool SignalBusTable::CheckRuleValid(const SSubscribeRule& rule) const {
    if (rule.ruleId == 0 || rule.subscriberId == 0) {
        return false;
    }

    if (rule.scopeType >= SUB_SCOPE_BUTT || rule.triggerType >= NOTIFY_TRIGGER_BUTT) {
        return false;
    }

    if (rule.scopeType == SUB_SCOPE_CHANNEL_ONLY) {
        return true;
    }

    if (rule.scopeType == SUB_SCOPE_CHANNEL_KEY) {
        return !rule.key.empty();
    }

    if (rule.scopeType == SUB_SCOPE_KEY_ONLY) {
        return !rule.key.empty();
    }

    return false;
}

int32_t SignalBusTable::ParseRuleInput(const std::string& key,
                                       const std::string& channel,
                                       SRuleInput& input) const {
    if (!key.empty() && channel.empty()) {
        input.scopeType = SUB_SCOPE_KEY_ONLY;
        input.key = key;
        input.channel.clear();
        return 0;
    }

    if (key.empty() && !channel.empty()) {
        input.scopeType = SUB_SCOPE_CHANNEL_ONLY;
        input.key.clear();
        input.channel = channel;
        return 0;
    }

    if (!key.empty() && !channel.empty()) {
        input.scopeType = SUB_SCOPE_CHANNEL_KEY;
        input.key = key;
        input.channel = channel;
        return 0;
    }

    return -1;
}

bool SignalBusTable::HasSubscriberRules(uint64_t subscriberId) const {
    if (subscriberId == 0) {
        return false;
    }

    std::lock_guard<std::mutex> lock(mRuleMutex);
    auto reverseIt = mRuleReverseIndex.find(subscriberId);
    if (reverseIt == mRuleReverseIndex.end()) {
        return false;
    }

    return !reverseIt->second.empty();
}

uint64_t SignalBusTable::GenerateRuleId() {
    std::lock_guard<std::mutex> lock(mRuleIdMutex);
    uint64_t id = 0;
    do {
        id = ++mNextRuleId;
    } while (id == 0);

    return id;
}

bool SignalBusTable::IsRuleMatchedByDeleteItem(const SSubscribeRule& rule,
                                               const std::string& key,
                                               const std::string& channel) const {
    if (key.empty() && channel.empty()) {
        return true;
    }

    if (!key.empty() && channel.empty()) {
        if ((rule.scopeType == SUB_SCOPE_KEY_ONLY && rule.key == key) ||
            (rule.scopeType == SUB_SCOPE_CHANNEL_KEY && rule.key == key)) {
            return true;
        }
        return false;
    }

    if (key.empty() && !channel.empty()) {
        if ((rule.scopeType == SUB_SCOPE_CHANNEL_ONLY && rule.channel == channel) ||
            (rule.scopeType == SUB_SCOPE_CHANNEL_KEY && rule.channel == channel)) {
            return true;
        }
        return false;
    }

    return rule.scopeType == SUB_SCOPE_CHANNEL_KEY && rule.key == key && rule.channel == channel;
}

bool SignalBusTable::IsSignalMatchedByRule(const SSubscribeRule& rule,
                                           const std::string& key,
                                           const std::string& channel) const {
    if (key.empty()) {
        return false;
    }

    switch (rule.scopeType) {
        case SUB_SCOPE_CHANNEL_ONLY:
            return rule.channel == channel;
        case SUB_SCOPE_KEY_ONLY:
            return rule.key == key;
        case SUB_SCOPE_CHANNEL_KEY:
            return rule.key == key && rule.channel == channel;
        default:
            return false;
    }
}

int32_t SignalBusTable::GetRuleIndexKey(const SSubscribeRule& rule, std::string& indexKey) const {
    indexKey.clear();
    switch (rule.scopeType) {
        case SUB_SCOPE_CHANNEL_ONLY:
            indexKey = BuildIndexKeyByChannel(rule.channel);
            break;
        case SUB_SCOPE_CHANNEL_KEY:
            indexKey = BuildIndexKeyByChannelKey(rule.channel, rule.key);
            break;
        case SUB_SCOPE_KEY_ONLY:
            indexKey = BuildIndexKeyByKey(rule.key);
            break;
        default:
            return -1;
    }

    return 0;
}

std::string SignalBusTable::BuildIndexKeyByChannel(const std::string& channel) const {
    return std::string("CH:") + channel;
}

std::string SignalBusTable::BuildIndexKeyByChannelKey(const std::string& channel, const std::string& key) const {
    return std::string("CK:") + channel + "|" + key;
}

std::string SignalBusTable::BuildIndexKeyByKey(const std::string& key) const {
    return std::string("KG:") + key;
}


void SignalBusTable::DebugDumpSignalAll() const {
    std::vector<SSignalValue> signals;
    {
        std::lock_guard<std::mutex> lock(mSignalMutex);
        for (const auto& channelItem : mSignalStore) {
            for (const auto& keyItem : channelItem.second) {
                signals.emplace_back(channelItem.first, keyItem.first, keyItem.second);
            }
        }
    }

    SPR_LOGI("                      Show Signal Keys (%02zu)                                         ", signals.size());
    SPR_LOGI("---------------------------------------------------------------------------------------");
    SPR_LOGI(" [ ID ] CHANNEL         KEY                          VALUE(HEX)                        ");
    SPR_LOGI("---------------------------------------------------------------------------------------");

    for (size_t i = 0; i < signals.size(); ++i) {
        const SSignalValue& item = signals[i];
        std::string channelText = item.channel.empty() ? "-" : item.channel;
        std::string valueHex = GeneralConversions::ToHexString(item.value);
        std::string keyText = item.key + "[" + std::to_string(item.value.size()) + "]";
        SPR_LOGI(" [%04zu] %-15s %-27s  %-50.50s", i + 1, channelText.c_str(), keyText.c_str(), valueHex.c_str());
    }

    SPR_LOGI("---------------------------------------------------------------------------------------");
}

void SignalBusTable::DebugDumpSignalKeys(const std::vector<std::string>& args) const {
    if (args.size() < 2) {
        std::string procName = SprProcInfo::GetInstance()->GetProcName();
        SPR_LOGI("Usage: echo DumpSignalKeys key1 key2 ... > /tmp/%s", procName.c_str());
        return;
    }

    std::vector<SSignalValue> signals;
    {
        std::lock_guard<std::mutex> lock(mSignalMutex);
        for (const auto& channelItem : mSignalStore) {
            for (const auto& keyItem : channelItem.second) {
                signals.emplace_back(channelItem.first, keyItem.first, keyItem.second);
            }
        }
    }

    SPR_LOGI("                      Show Signal Keys (%02zu)                                         ", args.size() - 1);
    SPR_LOGI("---------------------------------------------------------------------------------------");
    SPR_LOGI(" [ ID ] CHANNEL         KEY                          VALUE(HEX)                        ");
    SPR_LOGI("---------------------------------------------------------------------------------------");

    for (size_t i = 1; i < args.size(); ++i) {
        const std::string& key = args[i];
        bool found = false;
        for (const SSignalValue& item : signals) {
            if (item.key != key) {
                continue;
            }

            found = true;
            const char* channelText = item.channel.empty() ? "-" : item.channel.c_str();
            std::string valueHex = GeneralConversions::ToHexString(item.value);
            std::string keyText = item.key + "[" + std::to_string(item.value.size()) + "]";
            SPR_LOGI(" [%04zu] %-15s %-27s  %s", i, channelText, keyText.c_str(), valueHex.c_str());
        }

        if (!found) {
            std::string keyText = key + "[0]";
            SPR_LOGI(" [%04zu] %-15s %-27s  %-50.50s", i, "-", keyText.c_str(), "-");
        }
    }

    SPR_LOGI("---------------------------------------------------------------------------------------");
}

void SignalBusTable::DebugDumpAllRules() const {
    static const std::vector<std::string> scopeName = {
        "KEY_ONLY", "CHANNEL_ONLY", "CHANNEL_KEY", "UNKNOWN"
    };

    static const std::vector<std::string> triggerName = {
        "UPDATE", "CHANGE", "UNKNOWN"
    };

    std::vector<SSubscribeRule> rules;
    {
        std::lock_guard<std::mutex> lock(mRuleMutex);
        for (const auto& item : mRuleTable) {
            rules.push_back(item.second);
        }
    }

    SPR_LOGI("                        Signal Subscription Rules (%02zu)                              ", rules.size());
    SPR_LOGI("---------------------------------------------------------------------------------------");
    SPR_LOGI(" [ ID ]   RID   SID  TRIGGER   SNAPSHOT SCOPE           CHANNEL         KEY            ");
    SPR_LOGI("---------------------------------------------------------------------------------------");

    for (size_t idx = 0; idx < rules.size(); ++idx) {
        const SSubscribeRule& rule = rules[idx];

        std::string scopeText = scopeName[
            (rule.scopeType >= SUB_SCOPE_KEY_ONLY && rule.scopeType < SUB_SCOPE_BUTT)
            ? (int32_t)rule.scopeType : (int32_t)scopeName.size() - 1
        ];

        std::string triggerText = triggerName[
            (rule.triggerType >= NOTIFY_TRIGGER_UPDATE && rule.triggerType < NOTIFY_TRIGGER_BUTT)
            ? (int32_t)rule.triggerType : (int32_t)triggerName.size() - 1
        ];

        std::string channelText  = rule.channel.empty() ? "-" : rule.channel;
        std::string keyText      = rule.key.empty()     ? "*" : rule.key;
        std::string snapshotText = rule.withSnapshot ? "YES" : "NO";

        SPR_LOGI(" [%04zu] %5llu %5llu  %-9s %-8s %-15s %-15s %s",
                 idx + 1,
                 static_cast<unsigned long long>(rule.ruleId),
                 static_cast<unsigned long long>(rule.subscriberId),
                 triggerText.c_str(),
                 snapshotText.c_str(),
                 scopeText.c_str(),
                 channelText.c_str(),
                 keyText.c_str());
    }

    SPR_LOGI("---------------------------------------------------------------------------------------");
}
