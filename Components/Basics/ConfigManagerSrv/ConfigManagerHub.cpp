/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : ConfigManagerHub.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2026/06/20
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <stdio.h>
#include <string.h>
#include "SprLog.h"
#include "CommonMacros.h"
#include "CommonTypeDefs.h"
#include "CoreTypeDefs.h"
#include "BinderLog.h"
#include "ConfigManagerHub.h"

#define LOG_TAG "ConfigHub"

using namespace InternalDefs;

static int32_t ConfigValueTypeSize(int valueType) {
    switch (valueType) {
        case CONFIG_VALUE_TYPE_BOOL:
            return static_cast<int32_t>(sizeof(bool));
        case CONFIG_VALUE_TYPE_INT32:
            return static_cast<int32_t>(sizeof(int32_t));
        case CONFIG_VALUE_TYPE_INT64:
            return static_cast<int32_t>(sizeof(int64_t));
        case CONFIG_VALUE_TYPE_FLOAT:
            return static_cast<int32_t>(sizeof(float));
        case CONFIG_VALUE_TYPE_DOUBLE:
            return static_cast<int32_t>(sizeof(double));
        default:
            return 0;
    }
}

ConfigManagerHub::ConfigManagerHub(const std::string& srvName, ConfigManager* pManager)
    : mSrvName(srvName), mConfigManager(pManager) {
}

ConfigManagerHub::~ConfigManagerHub() {
    DestroyHub();
}

int32_t ConfigManagerHub::InitializeHub() {
    if (!mConfigManager) {
        SPR_LOGE("ConfigManager is nullptr!\n");
        return BINDER_STATUS_INVALID_ARGUMENT;
    }

    RegisterBinderLog();

    int32_t ret = AddService(mSrvName);
    if (ret != BINDER_STATUS_OK) {
        SPR_LOGE("AddService failed: %d\n", ret);
        return ret;
    }

    return BINDER_STATUS_OK;
}

int32_t ConfigManagerHub::DestroyHub() {
    return DelService();
}

void ConfigManagerHub::RegisterBinderLog() {
    BinderLog& theLog = BinderLog::GetInstance();
    theLog.RegisterPrintCallback([](int level, int line, const char* tag, const char* fmt, va_list ap) {
        char logBuf[1024] = {0};
        vsnprintf(logBuf, sizeof(logBuf), fmt, ap);
        switch (level) {
            case BinderLogLevel::BLOG_LEVEL_DEBUG:
                SprLog::GetInstance()->d(tag, "%4d %s", line, logBuf);
                break;
            case BinderLogLevel::BLOG_LEVEL_INFO:
                SprLog::GetInstance()->i(tag, "%4d %s", line, logBuf);
                break;
            case BinderLogLevel::BLOG_LEVEL_ERROR:
                SprLog::GetInstance()->e(tag, "%4d %s", line, logBuf);
                break;
            case BinderLogLevel::BLOG_LEVEL_WARN:
                SprLog::GetInstance()->w(tag, "%4d %s", line, logBuf);
                break;
            default:
                SprLog::GetInstance()->i(tag, "%4d %s", line, logBuf);
                break;
        }
    });
}

int32_t ConfigManagerHub::OnTransact(Parcel& data, Parcel& reply) {
    int32_t cmd = 0;
    NONZERO_CHECK_RET(data.ReadInt32(cmd));

    int32_t status = BINDER_STATUS_OK;
    int32_t ret = 0;
    switch (cmd) {
        case CONFIG_CMD_SET_VALUE: {
            std::string nameSpace;
            std::string key;
            std::string value;
            int32_t scope = CONFIG_SCOPE_USER;
            int32_t revision = 0;
            NONZERO_CHECK_RET(data.ReadString(nameSpace));
            NONZERO_CHECK_RET(data.ReadString(key));
            NONZERO_CHECK_RET(data.ReadString(value));
            NONZERO_CHECK_RET(data.ReadInt32(scope));

            ret = mConfigManager->SetValue(nameSpace, key, value, scope, revision);
            NONZERO_CHECK_RET(reply.WriteInt32(revision));
            NONZERO_CHECK_RET(reply.WriteInt32(ret));
            break;
        }
        case CONFIG_CMD_GET_VALUE: {
            std::string nameSpace;
            std::string key;
            std::string value;
            int32_t scope = CONFIG_SCOPE_DEFAULT;
            int32_t revision = 0;
            NONZERO_CHECK_RET(data.ReadString(nameSpace));
            NONZERO_CHECK_RET(data.ReadString(key));

            ret = mConfigManager->GetValue(nameSpace, key, value, scope, revision);
            NONZERO_CHECK_RET(reply.WriteInt32(ret));
            if (ret == 0) {
                NONZERO_CHECK_RET(reply.WriteString(value));
                NONZERO_CHECK_RET(reply.WriteInt32(scope));
                NONZERO_CHECK_RET(reply.WriteInt32(revision));
            }
            break;
        }
        case CONFIG_CMD_SET_TYPED_VALUE: {
            std::string nameSpace;
            std::string key;
            int32_t valueType = CONFIG_VALUE_TYPE_STRING;
            int32_t valueSize = 0;
            int32_t scope = CONFIG_SCOPE_USER;
            int32_t revision = 0;
            std::vector<uint8_t> value;

            NONZERO_CHECK_RET(data.ReadString(nameSpace));
            NONZERO_CHECK_RET(data.ReadString(key));
            NONZERO_CHECK_RET(data.ReadInt32(valueType));
            NONZERO_CHECK_RET(data.ReadInt32(valueSize));
            if (valueSize <= 0 || valueType <= CONFIG_VALUE_TYPE_STRING || valueType >= CONFIG_VALUE_TYPE_BUTT) {
                NONZERO_CHECK_RET(reply.WriteInt32(revision));
                NONZERO_CHECK_RET(reply.WriteInt32(-1));
                break;
            }

            value.resize(static_cast<size_t>(valueSize));
            uint32_t readSize = 0;
            NONZERO_CHECK_RET(data.ReadData(reinterpret_cast<void*>(value.data()), readSize, value.size()));
            NONZERO_CHECK_RET(data.ReadInt32(scope));

            ret = -1;
            if (static_cast<int32_t>(readSize) == valueSize) {
                ret = mConfigManager->SetRawValue(nameSpace, key, value.data(), valueSize, valueType, scope, revision);
            }

            NONZERO_CHECK_RET(reply.WriteInt32(revision));
            NONZERO_CHECK_RET(reply.WriteInt32(ret));
            break;
        }
        case CONFIG_CMD_GET_TYPED_VALUE: {
            std::string nameSpace;
            std::string key;
            int32_t valueType = CONFIG_VALUE_TYPE_STRING;
            int32_t scope = CONFIG_SCOPE_DEFAULT;
            int32_t revision = 0;
            std::vector<uint8_t> value;

            NONZERO_CHECK_RET(data.ReadString(nameSpace));
            NONZERO_CHECK_RET(data.ReadString(key));
            NONZERO_CHECK_RET(data.ReadInt32(valueType));

            int32_t valueSize = ConfigValueTypeSize(valueType);
            ret = -1;
            if (valueSize > 0) {
                value.resize(static_cast<size_t>(valueSize));
                ret = mConfigManager->GetRawValue(nameSpace, key, value.data(), valueSize, valueType, scope, revision);
            }
            NONZERO_CHECK_RET(reply.WriteInt32(ret));
            if (ret == 0) {
                NONZERO_CHECK_RET(reply.WriteInt32(valueType));
                NONZERO_CHECK_RET(reply.WriteInt32(scope));
                NONZERO_CHECK_RET(reply.WriteInt32(revision));
                NONZERO_CHECK_RET(reply.WriteInt32(static_cast<int32_t>(value.size())));
                NONZERO_CHECK_RET(reply.WriteData(reinterpret_cast<void*>(value.data()), static_cast<uint32_t>(value.size())));
            }
            break;
        }
        case CONFIG_CMD_DELETE_VALUE: {
            std::string nameSpace;
            std::string key;
            int32_t scope = CONFIG_SCOPE_USER;
            int32_t revision = 0;
            NONZERO_CHECK_RET(data.ReadString(nameSpace));
            NONZERO_CHECK_RET(data.ReadString(key));
            NONZERO_CHECK_RET(data.ReadInt32(scope));

            ret = mConfigManager->DeleteValue(nameSpace, key, scope, revision);
            NONZERO_CHECK_RET(reply.WriteInt32(revision));
            NONZERO_CHECK_RET(reply.WriteInt32(ret));
            break;
        }
        case CONFIG_CMD_LIST_NAMESPACE: {
            std::string nameSpace;
            std::map<std::string, std::string> items;
            NONZERO_CHECK_RET(data.ReadString(nameSpace));
            ret = mConfigManager->ListNamespace(nameSpace, items);

            NONZERO_CHECK_RET(reply.WriteInt32(ret));
            if (ret == 0) {
                NONZERO_CHECK_RET(reply.WriteInt32(static_cast<int32_t>(items.size())));
                for (std::map<std::string, std::string>::const_iterator it = items.begin(); it != items.end(); ++it) {
                    NONZERO_CHECK_RET(reply.WriteString(it->first));
                    NONZERO_CHECK_RET(reply.WriteString(it->second));
                }
            }
            break;
        }
        case CONFIG_CMD_GET_META: {
            std::string nameSpace;
            std::string key;
            int32_t scope = CONFIG_SCOPE_DEFAULT;
            int32_t revision = 0;
            NONZERO_CHECK_RET(data.ReadString(nameSpace));
            NONZERO_CHECK_RET(data.ReadString(key));

            ret = mConfigManager->GetMeta(nameSpace, key, scope, revision);
            NONZERO_CHECK_RET(reply.WriteInt32(scope));
            NONZERO_CHECK_RET(reply.WriteInt32(revision));
            NONZERO_CHECK_RET(reply.WriteInt32(ret));
            break;
        }
        case CONFIG_CMD_BACKUP: {
            ret = mConfigManager->Backup();
            NONZERO_CHECK_RET(reply.WriteInt32(ret));
            break;
        }
        default: {
            SPR_LOGE("Unknown cmd: 0x%x\n", cmd);
            status = BINDER_STATUS_UNKNOWN_TRANSACTION;
            break;
        }
    }

    return status;
}