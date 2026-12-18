/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : CommonTypeDefs.h
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2024/04/25
 *
 *  This header file serves as a repository for shared data structure types utilized by both client and server code.
 *  All common data structure definitions intended for use across both client and server should be encapsulated herein.
 *---------------------------------------------------------------------------------------------------------------------
 */
#ifndef __COMMON_TYPE_DEFS_H__
#define __COMMON_TYPE_DEFS_H__

#include <string>
#include <vector>
#include <functional>
#include <time.h>
#include <stdint.h>
#include <mqueue.h>

// --------------------------------------------------------------------------------------------------------------------
// - Common macros for CommonTypeDefs.h version
// --------------------------------------------------------------------------------------------------------------------
#define COMMON_TYPE_DEFS_VERSION   "COMMON_TYPE_DEFS_VERSION_N1002"

// --------------------------------------------------------------------------------------------------------------------
// - Common defines for PowerManager
// --------------------------------------------------------------------------------------------------------------------
enum EPowerManagerEvent {
    POWER_MGR_ACTIVE = 0,
    POWER_MGR_STANDBY,
    POWER_MGR_SLEEP,
    POWER_MGR_WAKEUP,
    POWER_MGR_BUTT
};

// --------------------------------------------------------------------------------------------------------------------
// - Common defines for MQ
// --------------------------------------------------------------------------------------------------------------------
#define MQ_NAME_MAX_LENGTH  30
struct SMQueueDetails {
    int32_t handle;
    int32_t msgLenPeak;
    int32_t msgTotal;
    uint32_t lastMsgID;
    int32_t usedPeak;
    char mqName[MQ_NAME_MAX_LENGTH];
    mq_attr mqAttr;
};

// --------------------------------------------------------------------------------------------------------------------
// - Common defines for StatusMonitor
// --------------------------------------------------------------------------------------------------------------------
struct StatusEvent {
    int32_t sModuleID;
    time_t sTime;
    int32_t sErrorCode;
    std::string sText;

    StatusEvent() : sModuleID(0), sTime(0), sErrorCode(0), sText() {}
    StatusEvent(int32_t moduleID, time_t time, int32_t errorCode, const std::string& text)
        : sModuleID(moduleID), sTime(time), sErrorCode(errorCode), sText(text) {}
};

// --------------------------------------------------------------------------------------------------------------------
// - Common defines for ConfigManager
// --------------------------------------------------------------------------------------------------------------------
enum EConfigScope {
    CONFIG_SCOPE_DEFAULT = 0,
    CONFIG_SCOPE_FACTORY,
    CONFIG_SCOPE_USER,
    CONFIG_SCOPE_BUTT
};

enum EConfigValueType {
    CONFIG_VALUE_TYPE_STRING = 0,
    CONFIG_VALUE_TYPE_BOOL,
    CONFIG_VALUE_TYPE_INT32,
    CONFIG_VALUE_TYPE_INT64,
    CONFIG_VALUE_TYPE_FLOAT,
    CONFIG_VALUE_TYPE_DOUBLE,
    CONFIG_VALUE_TYPE_BUTT
};

// --------------------------------------------------------------------------------------------------------------------
// - Common defines for SignalBus
// --------------------------------------------------------------------------------------------------------------------
enum ESignalNotifyTrigger {
    NOTIFY_TRIGGER_UPDATE = 0,
    NOTIFY_TRIGGER_CHANGE,
    NOTIFY_TRIGGER_BUTT
};

enum ESignalBusEvent {
    SIGNAL_BUS_EVENT_NOTIFY = 1,
    SIGNAL_BUS_EVENT_BUTT
};

#define SBUS_CHANNEL_MAX_SIZE 256
#define SBUS_KEY_MAX_SIZE     256
#define SBUS_VALUE_MAX_SIZE   (4 * 1024)
struct SBusDetail {
    uint64_t subscriptionId;
    uint32_t channelSize;
    uint32_t keySize;
    uint32_t valueSize;
    char channel[SBUS_CHANNEL_MAX_SIZE];
    char key[SBUS_KEY_MAX_SIZE];
    uint8_t value[SBUS_VALUE_MAX_SIZE];
};

#define SBUS_MAX_ITEMS 10
struct SBusPacket {
    uint32_t num;
    SBusDetail signal[SBUS_MAX_ITEMS];
};

#endif // __COMMON_TYPE_DEFS_H__
