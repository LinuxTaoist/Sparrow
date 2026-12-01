/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : Config.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2026/06/20
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <atomic>
#include <memory>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include "Config.h"
#include "CommonMacros.h"
#include "CoreTypeDefs.h"
#include "IBinderInterface.h"
#include "GeneralUtils.h"

using namespace InternalDefs;
using namespace GeneralUtils;

#define SPR_LOGI(fmt, args...) printf("%s %6d %-12s I: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "Config", __LINE__, ##args)
#define SPR_LOGD(fmt, args...) printf("%s %6d %-12s D: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "Config", __LINE__, ##args)
#define SPR_LOGW(fmt, args...) printf("%s %6d %-12s W: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "Config", __LINE__, ##args)
#define SPR_LOGE(fmt, args...) printf("%s %6d %-12s E: %4d " fmt, GetCurTimeStr().c_str(), getpid(), "Config", __LINE__, ##args)

static std::atomic<bool> gObjAlive(true);
static std::shared_ptr<IBinderInterface> pIBinder = nullptr;

Config::Config() {
    mEnable = false;
    pIBinder = std::make_shared<IBinderInterface>();
}

Config::~Config() {
    if (mEnable) {
        Deinit();
    }

    gObjAlive = false;
}

Config* Config::GetInstance() {
    if (!gObjAlive) {
        return nullptr;
    }

    static Config instance;
    return &instance;
}

int Config::Init() {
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

    int32_t ret = pIBinder->GetService(SRV_NAME_CONFIG_MANAGER);
    if (ret != BINDER_STATUS_OK) {
        SPR_LOGE("GetService failed: %d\n", ret);
        mEnable = false;
        return -1;
    }

    mEnable = true;
    return 0;
}

int Config::Deinit() {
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

bool Config::EnsureConnected() const {
    if (mEnable && pIBinder) {
        return true;
    }

    SPR_LOGE("Config service is disable!\n");
    return false;
}

int Config::SetValue(const std::string& nameSpace, const std::string& key, const std::string& value) {
    return SetValueWithScope(nameSpace, key, value, ::CONFIG_SCOPE_USER);
}

int Config::SetValue(const std::string& key, const std::string& value) {
    return SetValue(DEFAULT_NAMESPACE, key, value);
}

int Config::SetStrValue(const std::string& key, const std::string& value,
                        int32_t scope, const std::string& nameSpace) {
    return SetValueWithScope(nameSpace, key, value, scope);
}

int Config::SetBoolValue(const std::string& key, bool value,
                         int32_t scope, const std::string& nameSpace) {
    int32_t revision = 0;
    return SetTypedValueWithScope(nameSpace, key, &value, static_cast<int32_t>(sizeof(bool)),
                                  ::CONFIG_VALUE_TYPE_BOOL, scope, revision);
}

int Config::SetIntValue(const std::string& key, int32_t value,
                        int32_t scope, const std::string& nameSpace) {
    int32_t revision = 0;
    return SetTypedValueWithScope(nameSpace, key, &value, static_cast<int32_t>(sizeof(int32_t)),
                                  ::CONFIG_VALUE_TYPE_INT32, scope, revision);
}

int Config::SetInt64Value(const std::string& key, int64_t value,
                          int32_t scope, const std::string& nameSpace) {
    int32_t revision = 0;
    return SetTypedValueWithScope(nameSpace, key, &value, static_cast<int32_t>(sizeof(int64_t)),
                                  ::CONFIG_VALUE_TYPE_INT64, scope, revision);
}

int Config::SetFloatValue(const std::string& key, float value,
                          int32_t scope, const std::string& nameSpace) {
    int32_t revision = 0;
    return SetTypedValueWithScope(nameSpace, key, &value, static_cast<int32_t>(sizeof(float)),
                                  ::CONFIG_VALUE_TYPE_FLOAT, scope, revision);
}

int Config::SetDoubleValue(const std::string& key, double value,
                           int32_t scope, const std::string& nameSpace) {
    int32_t revision = 0;
    return SetTypedValueWithScope(nameSpace, key, &value, static_cast<int32_t>(sizeof(double)),
                                  ::CONFIG_VALUE_TYPE_DOUBLE, scope, revision);
}

int Config::SetValueWithScope(const std::string& nameSpace, const std::string& key,
                              const std::string& value, int32_t scope, int32_t& revision) {
    if (!EnsureConnected()) {
        SPR_LOGE("Config service is disable!\n");
        return -1;
    }

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(CONFIG_CMD_SET_VALUE));
    NONZERO_CHECK_RET(reqParcel.WriteString(nameSpace));
    NONZERO_CHECK_RET(reqParcel.WriteString(key));
    NONZERO_CHECK_RET(reqParcel.WriteString(value));
    NONZERO_CHECK_RET(reqParcel.WriteInt32(scope));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int ret = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(revision));
    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));
    return ret;
}

int Config::SetTypedValueWithScope(const std::string& nameSpace, const std::string& key,
                                   const void* valueData, int32_t valueSize,
                                   int32_t valueType, int32_t scope, int32_t& revision) {
    if (!EnsureConnected()) {
        SPR_LOGE("Config service is disable!\n");
        return -1;
    }

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(CONFIG_CMD_SET_TYPED_VALUE));
    NONZERO_CHECK_RET(reqParcel.WriteString(nameSpace));
    NONZERO_CHECK_RET(reqParcel.WriteString(key));
    NONZERO_CHECK_RET(reqParcel.WriteInt32(valueType));
    NONZERO_CHECK_RET(reqParcel.WriteInt32(valueSize));
    NONZERO_CHECK_RET(reqParcel.WriteData(const_cast<void*>(valueData), static_cast<uint32_t>(valueSize)));
    NONZERO_CHECK_RET(reqParcel.WriteInt32(scope));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int ret = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(revision));
    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));
    return ret;
}

int Config::SetValueWithScope(const std::string& nameSpace, const std::string& key,
                              const std::string& value, int32_t scope) {
    int32_t revision = 0;
    return SetValueWithScope(nameSpace, key, value, scope, revision);
}

int Config::GetValue(const std::string& nameSpace, const std::string& key,
                     std::string& value, const std::string& defaultValue, int32_t& scope, int32_t& revision) {
    if (!EnsureConnected()) {
        value = defaultValue;
        SPR_LOGE("Config service is disable!\n");
        return -1;
    }

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(CONFIG_CMD_GET_VALUE));
    NONZERO_CHECK_RET(reqParcel.WriteString(nameSpace));
    NONZERO_CHECK_RET(reqParcel.WriteString(key));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int ret = 0;
    scope = ::CONFIG_SCOPE_DEFAULT;
    revision = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));
    if (ret == 0) {
        NONZERO_CHECK_RET(rspParcel.ReadString(value));
        NONZERO_CHECK_RET(rspParcel.ReadInt32(scope));
        NONZERO_CHECK_RET(rspParcel.ReadInt32(revision));
    } else {
        value = defaultValue;
    }
    return ret;
}

int Config::GetValue(const std::string& nameSpace, const std::string& key,
                     std::string& value, const std::string& defaultValue, int32_t& scope) {
    int32_t revision = 0;
    return GetValue(nameSpace, key, value, defaultValue, scope, revision);
}

int Config::GetValue(const std::string& nameSpace, const std::string& key,
                     std::string& value, const std::string& defaultValue) {
    int32_t scope = ::CONFIG_SCOPE_DEFAULT;
    int32_t revision = 0;
    return GetValue(nameSpace, key, value, defaultValue, scope, revision);
}

int Config::GetValue(const std::string& key, std::string& value, const std::string& defaultValue) {
    return GetValue(DEFAULT_NAMESPACE, key, value, defaultValue);
}

int Config::GetBoolValue(const std::string& key, bool& value,
                         bool defaultValue, const std::string& nameSpace) {
    int32_t scope = ::CONFIG_SCOPE_DEFAULT;
    int32_t revision = 0;
    int ret = GetTypedValue(nameSpace, key, &value, static_cast<int32_t>(sizeof(bool)),
                            ::CONFIG_VALUE_TYPE_BOOL, scope, revision);
    if (ret != 0) {
        value = defaultValue;
    }
    return ret;
}

int Config::GetIntValue(const std::string& key, int32_t& value,
                        int32_t defaultValue, const std::string& nameSpace) {
    int32_t scope = ::CONFIG_SCOPE_DEFAULT;
    int32_t revision = 0;
    int ret = GetTypedValue(nameSpace, key, &value, static_cast<int32_t>(sizeof(int32_t)),
                            ::CONFIG_VALUE_TYPE_INT32, scope, revision);
    if (ret != 0) {
        value = defaultValue;
    }
    return ret;
}

int Config::GetInt64Value(const std::string& key, int64_t& value,
                          int64_t defaultValue, const std::string& nameSpace) {
    int32_t scope = ::CONFIG_SCOPE_DEFAULT;
    int32_t revision = 0;
    int ret = GetTypedValue(nameSpace, key, &value, static_cast<int32_t>(sizeof(int64_t)),
                            ::CONFIG_VALUE_TYPE_INT64, scope, revision);
    if (ret != 0) {
        value = defaultValue;
    }
    return ret;
}

int Config::GetFloatValue(const std::string& key, float& value,
                          float defaultValue, const std::string& nameSpace) {
    int32_t scope = ::CONFIG_SCOPE_DEFAULT;
    int32_t revision = 0;
    int ret = GetTypedValue(nameSpace, key, &value, static_cast<int32_t>(sizeof(float)),
                            ::CONFIG_VALUE_TYPE_FLOAT, scope, revision);
    if (ret != 0) {
        value = defaultValue;
    }
    return ret;
}

int Config::GetDoubleValue(const std::string& key, double& value,
                           double defaultValue, const std::string& nameSpace) {
    int32_t scope = ::CONFIG_SCOPE_DEFAULT;
    int32_t revision = 0;
    int ret = GetTypedValue(nameSpace, key, &value, static_cast<int32_t>(sizeof(double)),
                            ::CONFIG_VALUE_TYPE_DOUBLE, scope, revision);
    if (ret != 0) {
        value = defaultValue;
    }
    return ret;
}

int Config::GetTypedValue(const std::string& nameSpace, const std::string& key,
                          void* valueData, int32_t valueSize,
                          int32_t valueType, int32_t& scope, int32_t& revision) {
    if (!EnsureConnected()) {
        SPR_LOGE("Config service is disable!\n");
        return -1;
    }

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(CONFIG_CMD_GET_TYPED_VALUE));
    NONZERO_CHECK_RET(reqParcel.WriteString(nameSpace));
    NONZERO_CHECK_RET(reqParcel.WriteString(key));
    NONZERO_CHECK_RET(reqParcel.WriteInt32(valueType));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int ret = 0;
    int dataType = ::CONFIG_VALUE_TYPE_STRING;
    int dataSize = 0;
    scope = ::CONFIG_SCOPE_DEFAULT;
    revision = 0;

    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));
    if (ret != 0) {
        return ret;
    }

    NONZERO_CHECK_RET(rspParcel.ReadInt32(dataType));
    NONZERO_CHECK_RET(rspParcel.ReadInt32(scope));
    NONZERO_CHECK_RET(rspParcel.ReadInt32(revision));
    NONZERO_CHECK_RET(rspParcel.ReadInt32(dataSize));
    if (dataType != valueType || dataSize != valueSize) {
        return -1;
    }

    uint32_t readSize = 0;
    NONZERO_CHECK_RET(rspParcel.ReadData(valueData, readSize, static_cast<uint32_t>(valueSize)));
    if (readSize != static_cast<uint32_t>(valueSize)) {
        return -1;
    }

    return 0;
}

int Config::ListNamespace(const std::string& nameSpace, std::map<std::string, std::string>& items) {
    if (!EnsureConnected()) {
        SPR_LOGE("Config service is disable!\n");
        return -1;
    }

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(CONFIG_CMD_LIST_NAMESPACE));
    NONZERO_CHECK_RET(reqParcel.WriteString(nameSpace));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int ret = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));
    if (ret == 0) {
        int32_t num = 0;
        items.clear();
        NONZERO_CHECK_RET(rspParcel.ReadInt32(num));
        for (int32_t i = 0; i < num; ++i) {
            std::string key;
            std::string value;
            NONZERO_CHECK_RET(rspParcel.ReadString(key));
            NONZERO_CHECK_RET(rspParcel.ReadString(value));
            items[key] = value;
        }
    }

    return ret;
}

int Config::DeleteValue(const std::string& nameSpace, const std::string& key,
                        int32_t scope, int32_t& revision) {
    if (!EnsureConnected()) {
        SPR_LOGE("Config service is disable!\n");
        return -1;
    }

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(CONFIG_CMD_DELETE_VALUE));
    NONZERO_CHECK_RET(reqParcel.WriteString(nameSpace));
    NONZERO_CHECK_RET(reqParcel.WriteString(key));
    NONZERO_CHECK_RET(reqParcel.WriteInt32(scope));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int ret = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(revision));
    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));
    return ret;
}

int Config::DeleteValue(const std::string& nameSpace, const std::string& key,
                        int32_t scope) {
    int32_t revision = 0;
    return DeleteValue(nameSpace, key, scope, revision);
}

int Config::GetMeta(const std::string& nameSpace, const std::string& key, int32_t& scope, int32_t& revision) {
    if (!EnsureConnected()) {
        SPR_LOGE("Config service is disable!\n");
        return -1;
    }

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(CONFIG_CMD_GET_META));
    NONZERO_CHECK_RET(reqParcel.WriteString(nameSpace));
    NONZERO_CHECK_RET(reqParcel.WriteString(key));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int ret = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(scope));
    NONZERO_CHECK_RET(rspParcel.ReadInt32(revision));
    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));
    return ret;
}

int Config::Backup() {
    if (!EnsureConnected()) {
        SPR_LOGE("Config service is disable!\n");
        return -1;
    }

    Parcel reqParcel;
    Parcel rspParcel;
    NONZERO_CHECK_RET(reqParcel.WriteInt32(CONFIG_CMD_BACKUP));
    NONZERO_CHECK_RET(pIBinder->Transact(reqParcel, rspParcel, 1000));

    int ret = 0;
    NONZERO_CHECK_RET(rspParcel.ReadInt32(ret));
    return ret;
}