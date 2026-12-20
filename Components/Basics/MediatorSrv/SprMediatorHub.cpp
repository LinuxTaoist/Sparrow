/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : SprMediatorHub.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2024/09/08
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <stdio.h>
#include <string.h>
#include "SprLog.h"
#include "CommonMacros.h"
#include "CoreTypeDefs.h"
#include "BinderLog.h"
#include "SprMediatorHub.h"

#define LOG_TAG "MediatorHub"

using namespace InternalDefs;

SprMediatorHub::SprMediatorHub(const std::string& srvName, SprMediator* SprMediator)
    : mSrvName(srvName), mSprMediator(SprMediator) {
}

SprMediatorHub::~SprMediatorHub() {
    DestroyHub();
}

int32_t SprMediatorHub::InitializeHub() {
    if (!mSprMediator) {
        SPR_LOGE("SprMediator is nullptr!\n");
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

int32_t SprMediatorHub::DestroyHub() {
    return DelService();
}

void SprMediatorHub::RegisterBinderLog() {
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

int32_t SprMediatorHub::OnTransact(Parcel& data, Parcel& reply) {
    int32_t cmd = 0;
    NONZERO_CHECK_RET(data.ReadInt32(cmd));

    int32_t ret = 0;
    int32_t status = BINDER_STATUS_OK;
    switch(cmd) {
        case PROXY_CMD_GET_ALL_MQ_ATTRS: {
            std::vector<SMQueueDetails> tmpMQAttrs;
            ret = mSprMediator->GetAllMQStatus(tmpMQAttrs);
            NONZERO_CHECK_RET(reply.WriteInt32(ret));
            if (ret == 0) {
                NONZERO_CHECK_RET(reply.WriteInt32(static_cast<int32_t>(tmpMQAttrs.size())));
                for (const auto& item : tmpMQAttrs) {
                    NONZERO_CHECK_RET(reply.WriteInt32(item.handle));
                    NONZERO_CHECK_RET(reply.WriteInt32(item.msgLenPeak));
                    NONZERO_CHECK_RET(reply.WriteInt32(item.msgTotal));
                    NONZERO_CHECK_RET(reply.WriteUint32(item.lastMsgID));
                    NONZERO_CHECK_RET(reply.WriteInt32(item.usedPeak));
                    NONZERO_CHECK_RET(reply.WriteString(std::string(item.mqName)));
                    NONZERO_CHECK_RET(reply.WriteData((void*)&item.mqAttr, sizeof(item.mqAttr)));
                }
            }
            break;
        }
        case PROXY_CMD_GET_SIGNAL_NAME: {
            int32_t id = 0;
            NONZERO_CHECK_RET(data.ReadInt32(id));

            std::string signalName = mSprMediator->GetSignalName(id);
            NONZERO_CHECK_RET(reply.WriteString(signalName));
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

