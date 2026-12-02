/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : PropertyInterface.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2024/04/01
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <atomic>
#include <memory>
#include <unistd.h>
#include <sys/types.h>
#include "PropertyInterface.h"
#include "CommonMacros.h"
#include "CoreTypeDefs.h"
#include "IBinderInterface.h"
#include "GeneralUtils.h"

using namespace InternalDefs;
using namespace GeneralUtils;

#define SPR_LOGI(fmt, args...) printf("%s %6d %-12s I: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "Property", __LINE__, ##args)
#define SPR_LOGD(fmt, args...) printf("%s %6d %-12s D: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "Property", __LINE__, ##args)
#define SPR_LOGW(fmt, args...) printf("%s %6d %-12s W: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "Property", __LINE__, ##args)
#define SPR_LOGE(fmt, args...) printf("%s %6d %-12s E: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "Property", __LINE__, ##args)

static bool mEnable;
static std::atomic<bool> gObjAlive(true);
static std::shared_ptr<IBinderInterface> pIBinder = nullptr;

PropertyInterface::PropertyInterface() {
    mEnable = false;
    pIBinder = std::make_shared<IBinderInterface>();
}

PropertyInterface::~PropertyInterface() {
    if (mEnable) {
        Deinit();
    }

    gObjAlive = false;
}

PropertyInterface* PropertyInterface::GetInstance() {
    if (!gObjAlive) {
        return nullptr;
    }

    static PropertyInterface instance;
    return &instance;
}

int PropertyInterface::Init() {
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

    int32_t ret = pIBinder->GetService(SRV_NAME_PROPERTY);
    if (ret != BINDER_STATUS_OK) {
        SPR_LOGE("GetService failed: %d\n", ret);
        mEnable = false;
        return -1;
    }

    mEnable = true;
    return 0;
}

int PropertyInterface::Deinit() {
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

int PropertyInterface::SetProperty(const std::string& key, const std::string& value) {
    if (!mEnable || !pIBinder) {
        SPR_LOGE("Property is disable!\n");
        return -1;
    }

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(PROPERTY_CMD_SET_PROPERTY));
    NONZERO_CHECK_RET(reqParcel.WriteString(key));
    NONZERO_CHECK_RET(reqParcel.WriteString(value));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int ret = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));
    return ret;
}

int PropertyInterface::GetProperty(const std::string& key, std::string& value, const std::string& defaultValue) {
    if (!mEnable || !pIBinder) {
        SPR_LOGE("Property is disable!\n");
        return -1;
    }

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(PROPERTY_CMD_GET_PROPERTY));
    NONZERO_CHECK_RET(reqParcel.WriteString(key));
    NONZERO_CHECK_RET(reqParcel.WriteString(defaultValue));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int ret = 0;
    NONZERO_CHECK_RET(rspParcel.ReadString(value));
    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));
    return ret;
}

int PropertyInterface::GetProperties(std::map<std::string, std::string>& properties) {
    if (!mEnable || !pIBinder) {
        SPR_LOGE("Property is disable!\n");
        return -1;
    }

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(PROPERTY_CMD_GET_PROPERTIES));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int ret = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));
    if (ret == 0) {
        int32_t num = 0;
        properties.clear();
        NONZERO_CHECK_RET(rspParcel.ReadInt32(num));
        for (int32_t i = 0; i < num; i++) {
            std::string key;
            std::string value;
            NONZERO_CHECK_RET(rspParcel.ReadString(key));
            NONZERO_CHECK_RET(rspParcel.ReadString(value));
            properties[key] = value;
        }
    }

    return ret;
}

int PropertyInterface::DumpProperties() {
    if (!mEnable || !pIBinder) {
        SPR_LOGE("Property is disable!\n");
        return -1;
    }

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(PROPERTY_CMD_DUMP_PROPERTIES));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int ret = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));
    return ret;
}
