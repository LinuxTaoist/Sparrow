/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : SprMediatorInterface.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2024/04/25
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <atomic>
#include <memory>
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/types.h>
#include "CommonMacros.h"
#include "CoreTypeDefs.h"
#include "IBinderInterface.h"
#include "GeneralUtils.h"
#include "SprMediatorInterface.h"

using namespace InternalDefs;
using namespace GeneralUtils;

#define SPR_LOGI(fmt, args...) printf("%s %6d %-12s I: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "IMediator", __LINE__, ##args)
#define SPR_LOGD(fmt, args...) printf("%s %6d %-12s D: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "IMediator", __LINE__, ##args)
#define SPR_LOGW(fmt, args...) printf("%s %6d %-12s W: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "IMediator", __LINE__, ##args)
#define SPR_LOGE(fmt, args...) printf("%s %6d %-12s E: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "IMediator", __LINE__, ##args)

static bool mEnable;
static std::atomic<bool> gObjAlive(true);
static std::shared_ptr<IBinderInterface> pIBinder = nullptr;

SprMediatorInterface::SprMediatorInterface() {
    mEnable = false;
    pIBinder = std::make_shared<IBinderInterface>();
}

SprMediatorInterface::~SprMediatorInterface() {
    if (mEnable) {
        Deinit();
    }

    gObjAlive = false;
}

SprMediatorInterface* SprMediatorInterface::GetInstance() {
    if (!gObjAlive) {
        return nullptr;
    }

    static SprMediatorInterface instance;
    return &instance;
}

int SprMediatorInterface::Init() {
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

    int32_t ret = pIBinder->GetService(SRV_NAME_MEDIATOR);
    if (ret != BINDER_STATUS_OK) {
        SPR_LOGE("GetService failed: %d\n", ret);
        mEnable = false;
        return -1;
    }

    mEnable = true;
    return 0;
}

int SprMediatorInterface::Deinit() {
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

int SprMediatorInterface::GetAllMQStatus(std::vector<SMQueueDetails>& mqAttrVec) {
    if (!mEnable || !pIBinder) {
        SPR_LOGE("Property is disable!\n");
        return -1;
    }

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(PROXY_CMD_GET_ALL_MQ_ATTRS));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int ret = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));
    if (ret == 0) {
        int32_t count = 0;
        NONZERO_CHECK_RET(rspParcel.ReadInt32(count));
        mqAttrVec.clear();
        mqAttrVec.reserve(static_cast<size_t>(count));
        for (int32_t i = 0; i < count; ++i) {
            SMQueueDetails details = {};
            NONZERO_CHECK_RET(rspParcel.ReadInt32(details.handle));
            NONZERO_CHECK_RET(rspParcel.ReadInt32(details.msgLenPeak));
            NONZERO_CHECK_RET(rspParcel.ReadInt32(details.msgTotal));
            NONZERO_CHECK_RET(rspParcel.ReadUint32(details.lastMsgID));
            NONZERO_CHECK_RET(rspParcel.ReadInt32(details.usedPeak));

            std::string mqName;
            NONZERO_CHECK_RET(rspParcel.ReadString(mqName));
            memset(details.mqName, 0, sizeof(details.mqName));
            strncpy(details.mqName, mqName.c_str(), sizeof(details.mqName) - 1);

            uint32_t attrSize = 0;
            NONZERO_CHECK_RET(rspParcel.ReadData((void*)&details.mqAttr, attrSize, sizeof(details.mqAttr)));
            if (attrSize != sizeof(details.mqAttr)) {
                return -1;
            }

            mqAttrVec.push_back(details);
        }
    }

    SPR_LOGD("ret: %d\n", ret);
    return ret;
}

std::string SprMediatorInterface::GetSigalName(int sig) {
    if (!mEnable || !pIBinder) {
        SPR_LOGE("Property is disable!\n");
        return "";
    }

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_ERR(reqParcel.WriteInt32(PROXY_CMD_GET_SIGNAL_NAME), "");
    NONZERO_CHECK_ERR(reqParcel.WriteInt32(sig), "");
    NONZERO_CHECK_ERR(pIBinder->Transact(reqParcel, rspParcel, 1000), "");

    std::string name;
    NONZERO_CHECK_ERR(rspParcel.ReadString(name), "");
    return name;
}
