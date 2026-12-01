/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : StatusMonitorInterface.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2026/10/12
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <atomic>
#include <memory>
#include <stdio.h>
#include <unistd.h>
#include <sys/types.h>
#include "CommonMacros.h"
#include "CoreTypeDefs.h"
#include "IBinderInterface.h"
#include "GeneralUtils.h"
#include "StatusMonitorInterface.h"

using namespace InternalDefs;
using namespace GeneralUtils;

#define SPR_LOGI(fmt, args...) printf("%s %6d %-12s I: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "IStatusMon", __LINE__, ##args)
#define SPR_LOGD(fmt, args...) printf("%s %6d %-12s D: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "IStatusMon", __LINE__, ##args)
#define SPR_LOGW(fmt, args...) printf("%s %6d %-12s W: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "IStatusMon", __LINE__, ##args)
#define SPR_LOGE(fmt, args...) printf("%s %6d %-12s E: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "IStatusMon", __LINE__, ##args)

static bool mEnable;
static std::atomic<bool> gObjAlive(true);
static std::shared_ptr<IBinderInterface> pIBinder = nullptr;

StatusMonitorInterface::StatusMonitorInterface() {
    mEnable = false;
    pIBinder = std::make_shared<IBinderInterface>();
}

StatusMonitorInterface::~StatusMonitorInterface() {
    if (mEnable) {
        Deinit();
    }
    mEnable = false;
    gObjAlive = false;
}

StatusMonitorInterface* StatusMonitorInterface::GetInstance() {
    if (!gObjAlive) {
        return nullptr;
    }

    static StatusMonitorInterface instance;
    return &instance;
}

int StatusMonitorInterface::Init() {
    if (!pIBinder) {
        pIBinder = std::make_shared<IBinderInterface>();
        if (!pIBinder) {
            SPR_LOGE("pIBinder is nullptr!\n");
            return -1;
        }
    }
    if (mEnable) {
        // SPR_LOGW("Already initialized!\n");
        return 0;
    }

    int32_t ret = pIBinder->GetService(SRV_NAME_STATUS_MONITOR);
    if (ret != BINDER_STATUS_OK) {
        SPR_LOGE("GetService failed: %d\n", ret);
        mEnable = false;
        return -1;
    }

    mEnable = true;
    return 0;
}

int StatusMonitorInterface::Deinit() {
    if (!pIBinder) {
        SPR_LOGE("pIBinder is nullptr!\n");
        return -1;
    }
    if (!mEnable) {
        SPR_LOGW("Already deinitialized!\n");
        return 0;
    }

    int32_t ret = pIBinder->ReleaseService();
    if (ret != BINDER_STATUS_OK) {
        SPR_LOGE("ReleaseService failed: %d\n", ret);
        return -1;
    }

    mEnable = false;
    return 0;
}

int StatusMonitorInterface::GetAllEvents(std::vector<StatusEvent>& events) {
    if (!mEnable || !pIBinder) {
        SPR_LOGE("StatusMonitor is disable!\n");
        return -1;
    }

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(STATUSMON_CMD_GET_ALL_EVENTS));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int ret = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));
    if (ret != 0) {
        return ret;
    }

    int32_t count = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(count));
    events.clear();
    for (int32_t i = 0; i < count; i++) {
        StatusEvent event;
        NONZERO_CHECK_RET(rspParcel.ReadInt32(event.sModuleID));
        NONZERO_CHECK_RET(rspParcel.ReadInt32(event.sErrorCode));
        NONZERO_CHECK_RET(rspParcel.ReadString(event.sText));
        int64_t eventTime = 0;
        NONZERO_CHECK_RET(rspParcel.ReadInt64(eventTime));
        event.sTime = static_cast<time_t>(eventTime);
        events.push_back(event);
    }

    return 0;
}

int StatusMonitorInterface::GetEvent(std::vector<StatusEvent>& events,
                                     int32_t moduleID,
                                     int32_t level,
                                     int32_t errCode) {
    if (!mEnable || !pIBinder) {
        SPR_LOGE("StatusMonitor is disable!\n");
        return -1;
    }

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(STATUSMON_CMD_GET_EVENT));
    NONZERO_CHECK_RET(reqParcel.WriteInt32(moduleID));
    NONZERO_CHECK_RET(reqParcel.WriteInt32(level));
    NONZERO_CHECK_RET(reqParcel.WriteInt32(errCode));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int ret = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));
    if (ret != 0) {
        return ret;
    }

    int32_t count = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(count));
    events.clear();
    for (int32_t i = 0; i < count; i++) {
        StatusEvent event;
        NONZERO_CHECK_RET(rspParcel.ReadInt32(event.sModuleID));
        NONZERO_CHECK_RET(rspParcel.ReadInt32(event.sErrorCode));
        NONZERO_CHECK_RET(rspParcel.ReadString(event.sText));
        int64_t eventTime = 0;
        NONZERO_CHECK_RET(rspParcel.ReadInt64(eventTime));
        event.sTime = static_cast<time_t>(eventTime);
        events.push_back(event);
    }

    return 0;
}
