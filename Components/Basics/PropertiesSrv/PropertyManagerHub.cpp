/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : PropertyManagerHub.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2024/05/17
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <stdio.h>
#include "SprLog.h"
#include "CommonMacros.h"
#include "CoreTypeDefs.h"
#include "BinderLog.h"
#include "PropertyManagerHub.h"

#define LOG_TAG "PropertyHub"

using namespace InternalDefs;

PropertyManagerHub::PropertyManagerHub(const std::string& srvName, PropertyManager* powerManager)
    : mSrvName(srvName), mPropertyManager(powerManager) {
}

PropertyManagerHub::~PropertyManagerHub() {
    DestroyHub();
}

int32_t PropertyManagerHub::InitializeHub() {
    if (!mPropertyManager) {
        SPR_LOGE("PropertyManager is nullptr!\n");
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

int32_t PropertyManagerHub::DestroyHub() {
    return DelService();
}

void PropertyManagerHub::RegisterBinderLog() {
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

int32_t PropertyManagerHub::OnTransact(Parcel& data, Parcel& reply) {
    int32_t cmd = 0;
    NONZERO_CHECK_RET(data.ReadInt32(cmd));

    int32_t status = BINDER_STATUS_OK;
    int32_t ret = 0;
    switch (cmd) {
        case PROPERTY_CMD_SET_PROPERTY: {
            std::string key;
            std::string value;
            NONZERO_CHECK_RET(data.ReadString(key));
            NONZERO_CHECK_RET(data.ReadString(value));
            ret = mPropertyManager->SetProperty(key, value);

            NONZERO_CHECK_RET(reply.WriteInt32(ret));
            break;
        }
        case PROPERTY_CMD_GET_PROPERTY: {
            std::string key;
            std::string value;
            std::string defaultValue;
            NONZERO_CHECK_RET(data.ReadString(key));
            NONZERO_CHECK_RET(data.ReadString(defaultValue));
            ret = mPropertyManager->GetProperty(key, value, defaultValue);

            NONZERO_CHECK_RET(reply.WriteString(value));
            NONZERO_CHECK_RET(reply.WriteInt32(ret));
            break;
        }
        case PROPERTY_CMD_GET_PROPERTIES: {
            std::map<std::string, std::string> properties;
            ret = mPropertyManager->GetProperties(properties);

            NONZERO_CHECK_RET(reply.WriteInt32(ret));
            if (ret == 0) {
                NONZERO_CHECK_RET(reply.WriteInt32(static_cast<int32_t>(properties.size())));
                for (auto& item : properties) {
                    NONZERO_CHECK_RET(reply.WriteString(item.first));
                    NONZERO_CHECK_RET(reply.WriteString(item.second));
                }
            }
            break;
        }

        case PROPERTY_CMD_DUMP_PROPERTIES: {
            mPropertyManager->DumpProperties();
            NONZERO_CHECK_RET(reply.WriteInt32(0));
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
