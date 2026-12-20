/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : StatusMonitorHub.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2026/10/12
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <stdio.h>
#include "SprLog.h"
#include "CommonMacros.h"
#include "CommonErrorCodes.h"
#include "CoreTypeDefs.h"
#include "BinderLog.h"
#include "StatusMonitorHub.h"

using namespace InternalDefs;

#define LOG_TAG "MonHub"

StatusMonitorHub::StatusMonitorHub(const std::string& srvName, StatusMonitorManager* statusMonitorManager)
    : mSrvName(srvName), mStatusMonitorManager(statusMonitorManager) {
}

StatusMonitorHub::~StatusMonitorHub() {
    DestroyHub();
}

int32_t StatusMonitorHub::InitializeHub() {
    if (!mStatusMonitorManager) {
        SPR_LOGE("StatusMonitorManager is nullptr!\n");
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

int32_t StatusMonitorHub::DestroyHub() {
    return DelService();
}

void StatusMonitorHub::RegisterBinderLog() {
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

int32_t StatusMonitorHub::OnTransact(Parcel& data, Parcel& reply) {
    int32_t ret = 0;
    int32_t cmd = 0;
    int32_t status = data.ReadInt32(cmd);
    if (status != BINDER_STATUS_OK) {
        SPR_LOGE("Read cmd failed!\n");
        return status;
    }

    switch (cmd) {
        case STATUSMON_CMD_GET_ALL_EVENTS: {
            std::vector<StatusEvent> events;
            ret = mStatusMonitorManager->GetAllStatusEvents(events);
            NONZERO_CHECK_RET(reply.WriteInt32(ret));
            NONZERO_CHECK_RET(reply.WriteInt32(static_cast<int32_t>(events.size())));
            for (const auto& event : events) {
                NONZERO_CHECK_RET(reply.WriteInt32(event.sModuleID));
                NONZERO_CHECK_RET(reply.WriteInt32(event.sErrorCode));
                NONZERO_CHECK_RET(reply.WriteString(event.sText));
                NONZERO_CHECK_RET(reply.WriteInt64(static_cast<int64_t>(event.sTime)));
            }
            break;
        }
        case STATUSMON_CMD_GET_EVENT: {
            int32_t moduleID = 0;
            int32_t level = ERR_EVENT_LEVEL_UNKNOWN;
            int32_t errCode = ERR_GENERAL_SUCCESS;

            if (data.ReadInt32(moduleID) != 0 ||
                data.ReadInt32(level) != 0 ||
                data.ReadInt32(errCode) != 0) {
                SPR_LOGE("Read filter failed!\n");
                NONZERO_CHECK_RET(reply.WriteInt32(-1));
                break;
            }

            std::vector<StatusEvent> events;
            ret = mStatusMonitorManager->GetStatusEventsWithFilter(moduleID, level, errCode, events);
            NONZERO_CHECK_RET(reply.WriteInt32(ret));
            NONZERO_CHECK_RET(reply.WriteInt32(static_cast<int32_t>(events.size())));
            for (const auto& event : events) {
                NONZERO_CHECK_RET(reply.WriteInt32(event.sModuleID));
                NONZERO_CHECK_RET(reply.WriteInt32(event.sErrorCode));
                NONZERO_CHECK_RET(reply.WriteString(event.sText));
                NONZERO_CHECK_RET(reply.WriteInt64(static_cast<int64_t>(event.sTime)));
            }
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
