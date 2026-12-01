/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : DebugInterface.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2024/05/28
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <atomic>
#include <memory>
#include <stdio.h>
#include <unistd.h>
#include <sys/types.h>
#include "CoreTypeDefs.h"
#include "CommonMacros.h"
#include "IBinderInterface.h"
#include "GeneralUtils.h"
#include "CommonErrorCodes.h"
#include "DebugInterface.h"

using namespace InternalDefs;
using namespace GeneralUtils;

#define SPR_LOGI(fmt, args...) printf("%s %6d %-12s I: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "IDebug", __LINE__, ##args)
#define SPR_LOGD(fmt, args...) printf("%s %6d %-12s D: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "IDebug", __LINE__, ##args)
#define SPR_LOGW(fmt, args...) printf("%s %6d %-12s W: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "IDebug", __LINE__, ##args)
#define SPR_LOGE(fmt, args...) printf("%s %6d %-12s E: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "IDebug", __LINE__, ##args)

static bool mEnable;
static std::atomic<bool> gObjAlive(true);
static std::shared_ptr<IBinderInterface> pIBinder = nullptr;

DebugInterface::DebugInterface() {
    mEnable = false;
    pIBinder = std::make_shared<IBinderInterface>();
}

DebugInterface::~DebugInterface() {
    if (mEnable) {
        Deinit();
    }
    mEnable = false;
    gObjAlive = false;
}

DebugInterface* DebugInterface::GetInstance() {
    if (!gObjAlive) {
        return nullptr;
    }

    static DebugInterface instance;
    return &instance;
}

int DebugInterface::Init() {
    if (!pIBinder) {
        pIBinder = std::make_shared<IBinderInterface>();
        if (!pIBinder) {
            SPR_LOGE("pIBinder is nullptr!\n");
            return -1;
        }
    }
    if (mEnable) {
        SPR_LOGW("Already initialized!\n");
        return 0;
    }

    int32_t ret = pIBinder->GetService(SRV_NAME_DEBUG_MODULE);
    if (ret != BINDER_STATUS_OK) {
        SPR_LOGE("GetService failed: %d\n", ret);
        mEnable = false;
        return -1;
    }

    mEnable = true;
    return 0;
}

int DebugInterface::Deinit() {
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

int DebugInterface::AddTimerInOneSec() {
    NONTRUE_CHECK_ERR(mEnable, ERR_BINDER_INIT_FAILED);
    POINTER_CHECK_ERR(pIBinder, ERR_BINDER_INVALID_POINTER);

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(DEBUG_CMD_TEST_ADD_1S_TIMER));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int ret = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));

    SPR_LOGD("ret: %d\n", ret);
    return ret;
}

int DebugInterface::DelTimerInOneSec() {
    NONTRUE_CHECK_ERR(mEnable, ERR_BINDER_INIT_FAILED);
    POINTER_CHECK_ERR(pIBinder, ERR_BINDER_INVALID_POINTER);

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(DEBUG_CMD_TEST_DEL_1S_TIMER));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int ret = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));

    SPR_LOGD("ret: %d\n", ret);
    return ret;
}

int DebugInterface::AddCustomTimer(uint32_t RepeatTimes, int32_t DelayInMilliSec, int32_t IntervalInMilliSec) {
    NONTRUE_CHECK_ERR(mEnable, ERR_BINDER_INIT_FAILED);
    POINTER_CHECK_ERR(pIBinder, ERR_BINDER_INVALID_POINTER);

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(DEBUG_CMD_TEST_ADD_CUSTOM_TIMER));
    NONZERO_CHECK_RET(reqParcel.WriteInt32(static_cast<int32_t>(RepeatTimes)));
    NONZERO_CHECK_RET(reqParcel.WriteInt32(DelayInMilliSec));
    NONZERO_CHECK_RET(reqParcel.WriteInt32(IntervalInMilliSec));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int ret = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));

    SPR_LOGD("ret: %d\n", ret);
    return ret;
}

int DebugInterface::DelCustomTimer() {
    NONTRUE_CHECK_ERR(mEnable, ERR_BINDER_INIT_FAILED);
    POINTER_CHECK_ERR(pIBinder, ERR_BINDER_INVALID_POINTER);

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(DEBUG_CMD_TEST_DEL_CUSTOM_TIMER));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int ret = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));

    SPR_LOGD("ret: %d\n", ret);
    return ret;
}

int DebugInterface::EnableRemoteShell() {
    NONTRUE_CHECK_ERR(mEnable, ERR_BINDER_INIT_FAILED);
    POINTER_CHECK_ERR(pIBinder, ERR_BINDER_INVALID_POINTER);

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(DEBUG_CMD_ENABLE_REMOTE_SHELL));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int ret = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));

    SPR_LOGD("ret: %d\n", ret);
    return ret;
}

int DebugInterface::DisableRemoteShell() {
    NONTRUE_CHECK_ERR(mEnable, ERR_BINDER_INIT_FAILED);
    POINTER_CHECK_ERR(pIBinder, ERR_BINDER_INVALID_POINTER);

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(DEBUG_CMD_DISABLE_REMOTE_SHELL));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int ret = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));

    SPR_LOGD("ret: %d\n", ret);
    return ret;
}

