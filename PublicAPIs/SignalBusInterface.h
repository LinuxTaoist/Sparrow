/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : SignalBusInterface.h
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Signal bus public API.
 *  @date       : 2026/12/14
 *---------------------------------------------------------------------------------------------------------------------
 */
#ifndef __SIGNAL_BUS_INTERFACE_H__
#define __SIGNAL_BUS_INTERFACE_H__

#include <string>
#include <vector>
#include <utility>
#include <stdint.h>
#include "CommonTypeDefs.h"

/**
 * @param channel Signal channel.
 * @param key     Signal key.
 * @param value   Signal value bytes.
 */
using SignalBusCallbackType = void (*)(const std::string& channel,
                                       const std::string& key,
                                       const std::vector<uint8_t>& value);

class SignalBusInterface {
public:
    using KCPairType = std::pair<std::string, std::string>;

    static SignalBusInterface* GetInstance();

    int Init();
    int Deinit();

    /**
     * @brief Set signal value.
     *
    * @param key      Signal key, cannot be empty.
    * @param value    Signal bytes.
    * @param channel  Signal channel; empty selects the default channel.
     * @return 0 if success, -1 if failed.
     */
    int SetSignalValue(const std::string& key, const std::vector<uint8_t>& value, const std::string& channel = "");
    int SetSignalValue(const std::string& key, const std::string& value, const std::string& channel = "");
    int SetSignalValue(const std::string& key, bool value, const std::string& channel = "");
    int SetSignalValue(const std::string& key, int8_t value, const std::string& channel = "");
    int SetSignalValue(const std::string& key, uint8_t value, const std::string& channel = "");
    int SetSignalValue(const std::string& key, int16_t value, const std::string& channel = "");
    int SetSignalValue(const std::string& key, uint16_t value, const std::string& channel = "");
    int SetSignalValue(const std::string& key, int32_t value, const std::string& channel = "");
    int SetSignalValue(const std::string& key, uint32_t value, const std::string& channel = "");
    int SetSignalValue(const std::string& key, int64_t value, const std::string& channel = "");
    int SetSignalValue(const std::string& key, uint64_t value, const std::string& channel = "");
    int SetSignalValue(const std::string& key, float value, const std::string& channel = "");
    int SetSignalValue(const std::string& key, double value, const std::string& channel = "");

    /**
     * @brief Get signal value.
     *
    * @param key      Signal key, cannot be empty.
    * @param value    Output signal bytes.
    * @param channel  Signal channel; empty selects the default channel.
     * @return 0 if success, -1 if failed.
     */
    int GetSignalValue(const std::string& key, std::vector<uint8_t>& value, const std::string& channel = "");
    int GetSignalValue(const std::string& key, std::string& value, const std::string& channel = "");
    int GetSignalValue(const std::string& key, bool& value, const std::string& channel = "");
    int GetSignalValue(const std::string& key, int8_t& value, const std::string& channel = "");
    int GetSignalValue(const std::string& key, uint8_t& value, const std::string& channel = "");
    int GetSignalValue(const std::string& key, int16_t& value, const std::string& channel = "");
    int GetSignalValue(const std::string& key, uint16_t& value, const std::string& channel = "");
    int GetSignalValue(const std::string& key, int32_t& value, const std::string& channel = "");
    int GetSignalValue(const std::string& key, uint32_t& value, const std::string& channel = "");
    int GetSignalValue(const std::string& key, int64_t& value, const std::string& channel = "");
    int GetSignalValue(const std::string& key, uint64_t& value, const std::string& channel = "");
    int GetSignalValue(const std::string& key, float& value, const std::string& channel = "");
    int GetSignalValue(const std::string& key, double& value, const std::string& channel = "");

    /**
     * @brief Subscribe signal notify in batch.
     *
     * Scope contract:
     * 1) channels not empty + keys not empty : subscribe all channel-key combinations.
     * 2) channels empty     + keys not empty : subscribe keys globally across channels.
     * 3) channels not empty + keys empty     : subscribe all keys in each channel.
     * 4) channels empty     + keys empty     : invalid, return -1.
     *
     * @param keys             Signal key list.
     * @param callback         Notify callback, cannot be nullptr.
     * @param subscriptionId   Output subscription id used by UnsubscribeSignals.
     * @param channels         Signal channel list, optional.
     * @param trigger          Notify trigger policy.
     * @param withSnapshot     Whether to include snapshot on subscribe.
     * @return 0 if success, -1 if failed.
     *
     * @note Minimal usage:
     *       std::vector<std::string> keys = {"speed", "rpm"};
     *       std::vector<std::string> channels = {"vehicle"};
     *       uint64_t subscriptionId = 0;
     *       SubscribeSignals(keys, OnSignal, subscriptionId, channels, NOTIFY_TRIGGER_UPDATE, false);
     */
    int SubscribeSignals(const std::vector<std::string>& keys,
                         const SignalBusCallbackType& callback,
                         uint64_t& subscriptionId,
                         const std::vector<std::string>& channels = {},
                         ESignalNotifyTrigger trigger = NOTIFY_TRIGGER_UPDATE,
                         bool withSnapshot = false);

    /**
     * @brief Unsubscribe signal notify by subscription id.
     *
     * @param subscriptionId  Subscription id returned by SubscribeSignals.
     * @return 0 if success, -1 if failed.
     */
    int UnsubscribeSignals(uint64_t subscriptionId);

    /**
     * @brief Add signal subscriptions to an existing subscription id.
     *
     * Each item is a (key, channel) pair. An empty channel subscribes the key
     * across channels; an empty key subscribes all keys in the channel.
     * Both values cannot be empty.
     *
     * @param subscriptionId  Subscription id returned by SubscribeSignals.
     * @param keyChannels     Signal key and channel pairs.
     * @param trigger         Notify trigger policy for the added items.
     * @param withSnapshot    Whether to include snapshot on subscribe.
     * @return 0 if success, -1 if failed.
     */
    int AddSubscribeSignal(uint64_t subscriptionId,
                           const std::vector<KCPairType>& keyChannels,
                           ESignalNotifyTrigger trigger = NOTIFY_TRIGGER_UPDATE,
                           bool withSnapshot = false);

    /**
     * @brief Delete signal subscriptions from an existing subscription id.
     *
     * Each item is a (key, channel) pair. An empty channel deletes rules for
     * the key across channels; an empty key deletes rules for the channel.
     * Both values empty delete all rules. Existing channel-wide rules are not
     * split into individual key rules.
     *
     * @param subscriptionId  Subscription id returned by SubscribeSignals.
     * @param keyChannels     Signal key and channel pairs to delete.
     * @return 0 if success, -1 if failed.
     * @note Once all rules are deleted, the id cannot be used to add rules.
     *       Call UnsubscribeSignals to release its callback.
     */
    int DelSubscribeSignal(uint64_t subscriptionId, const std::vector<KCPairType>& keyChannels);

private:
    SignalBusInterface();
    ~SignalBusInterface();
};

#endif // __SIGNAL_BUS_INTERFACE_H__
