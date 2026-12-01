/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : PowerManagerInterface.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2024/05/11
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <mutex>
#include <atomic>
#include <memory>
#include <vector>
#include <algorithm>
#include <stdio.h>
#include <unistd.h>
#include "IBinderInterface.h"
#include "ProcMutex.h"
#include "CoreTypeDefs.h"
#include "CommonMacros.h"
#include "GeneralUtils.h"
#include "PowerManagerInterface.h"

using namespace InternalDefs;
using namespace GeneralUtils;

#define SPR_LOGI(fmt, args...) printf("%s %6d %-12s I: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "IPowerMgr", __LINE__, ##args)
#define SPR_LOGD(fmt, args...) printf("%s %6d %-12s D: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "IPowerMgr", __LINE__, ##args)
#define SPR_LOGW(fmt, args...) printf("%s %6d %-12s W: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "IPowerMgr", __LINE__, ##args)
#define SPR_LOGE(fmt, args...) printf("%s %6d %-12s E: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "IPowerMgr", __LINE__, ##args)

static bool mEnable;
static std::mutex gEventMutex;
static std::atomic<bool> gObjAlive(true);
static std::vector<CallbackType> gCallbacks;
static std::shared_ptr<IBinderInterface> pIBinder = nullptr;

static void PowerManagerEventCallback(Parcel& data) {
    uint32_t eventID = 0;
    int ret = data.ReadUint32(eventID);
    if (ret != BINDER_STATUS_OK) {
        SPR_LOGE("Read eventID failed: %d\n", ret);
        return;
    }

    uint32_t size = 0;
    uint8_t payload[1024] = {};
    uint8_t* pPayload = payload;
    data.ReadData(pPayload, size, sizeof(payload));
    if (size == 0) {
        pPayload = nullptr;
    }

    std::lock_guard<std::mutex> eventLock(gEventMutex);
    for (const auto& callback : gCallbacks) {
        callback(static_cast<int32_t>(eventID), pPayload, size);
    }
}

PowerManagerInterface::PowerManagerInterface() {
    mEnable = false;
    pIBinder = std::make_shared<IBinderInterface>();
}

PowerManagerInterface::~PowerManagerInterface() {
    if (mEnable) {
        mEnable = false;
        Deinit();
    }

    gObjAlive = false;
}

PowerManagerInterface* PowerManagerInterface::GetInstance() {
    if (!gObjAlive) {
        return nullptr;
    }

    static PowerManagerInterface instance;
    return &instance;
}

int PowerManagerInterface::Init() {
    if (!pIBinder) {
        SPR_LOGE("pIBinder is nullptr!\n");
        return -1;
    }
    if (mEnable) {
        // SPR_LOGW("Already initialized!\n");
        return 0;
    }

    int32_t ret = pIBinder->GetService(SRV_NAME_POWER_MANAGER);
    if (ret != BINDER_STATUS_OK) {
        SPR_LOGE("GetService failed: %d\n", ret);
        mEnable = false;
        return -1;
    }

    mEnable = true;
    ret = pIBinder->RegisterEventCallback(PowerManagerEventCallback);
    if (ret != BINDER_STATUS_OK) {
        SPR_LOGE("Register failed: %d\n", ret);
        mEnable = false;
        return -1;
    }

    return 0;
}

int PowerManagerInterface::Deinit() {
    if (!pIBinder) {
        SPR_LOGE("pIBinder is nullptr!\n");
        return -1;
    }
    if (!mEnable) {
        SPR_LOGW("Already deinitialized!\n");
        return 0;
    }

    int32_t ret = pIBinder->UnregisterEventCallback(PowerManagerEventCallback);
    if (ret != BINDER_STATUS_OK && ret != BINDER_STATUS_INVALID_ARGUMENT) {
        SPR_LOGE("UnregisterEventCallback failed: %d\n", ret);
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
        gCallbacks.clear();
    }
    return 0;
}

int PowerManagerInterface::PowerOn() {
    if (!mEnable) {
        SPR_LOGE("PowerManager is disable!\n");
        return -1;
    }

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(POWERM_CMD_POWER_ON));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int ret = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));
    SPR_LOGD("ret: %d\n", ret);
    return ret;
}

int PowerManagerInterface::PowerOff() {
    if (!mEnable) {
        SPR_LOGE("PowerManager is disable!\n");
        return -1;
    }

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(POWERM_CMD_POWER_OFF));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int ret = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));

    SPR_LOGD("ret: %d\n", ret);
    return ret;
}

int PowerManagerInterface::RegisterCallback(const CallbackType& callback) {
    if (!mEnable) {
        SPR_LOGE("PowerManager is disable!\n");
        return -1;
    }
    if (callback == nullptr) {
        SPR_LOGE("Callback is nullptr!\n");
        return -1;
    }

    std::lock_guard<std::mutex> eventLock(gEventMutex);
    if (std::find(gCallbacks.begin(), gCallbacks.end(), callback) != gCallbacks.end()) {
        SPR_LOGW("Callback is already registered!\n");
        return 0;
    }

    gCallbacks.push_back(callback);
    SPR_LOGD("ret: %d\n", 0);
    return 0;
}

int PowerManagerInterface::UnRegisterCallback(const CallbackType& callback) {
    if (!mEnable) {
        SPR_LOGE("PowerManager is disable!\n");
        return -1;
    }

    std::lock_guard<std::mutex> eventLock(gEventMutex);
    auto it = std::find(gCallbacks.begin(), gCallbacks.end(), callback);
    if (it == gCallbacks.end()) {
        SPR_LOGW("Callback is not registered!\n");
        return 0;
    }

    gCallbacks.erase(it);
    SPR_LOGD("ret: %d\n", 0);
    return 0;
}
