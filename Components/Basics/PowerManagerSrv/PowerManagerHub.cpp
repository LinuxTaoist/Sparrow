/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : PowerManagerHub.cpp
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
#include "PowerManagerHub.h"

#define LOG_TAG "PowerHub"

using namespace InternalDefs;

PowerManagerHub::PowerManagerHub(const std::string& srvName, PowerManager* powerManager)
    : mSrvName(srvName), mPowerManager(powerManager) {
}

PowerManagerHub::~PowerManagerHub() {
    DestroyHub();
}

int32_t PowerManagerHub::InitializeHub() {
    if (!mPowerManager) {
        SPR_LOGE("PowerManager is nullptr!");
        return BINDER_STATUS_INVALID_ARGUMENT;
    }

    RegisterBinderLog();

    int32_t ret = AddService(mSrvName);
    if (ret != BINDER_STATUS_OK) {
        SPR_LOGE("AddService failed: %d\n", ret);
        return ret;
    }

    mPowerManager->RegisterPostAEvent([this](uint32_t event, void* args, uint32_t size) {
        PostAEvent(event, args, size);
    });

    return BINDER_STATUS_OK;
}

int32_t PowerManagerHub::DestroyHub() {
    return DelService();
}

void PowerManagerHub::RegisterBinderLog() {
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

int32_t PowerManagerHub::OnTransact(Parcel& data, Parcel& reply) {
    int32_t cmd = 0;
    NONZERO_CHECK_RET(data.ReadInt32(cmd));

    SPR_LOGI("PowerManagerHub::OnTransact cmd: 0x%x\n", cmd);
    int32_t ret = BINDER_STATUS_OK;
    switch(cmd) {
        case POWERM_CMD_POWER_ON: {
            SprMsg msg(SIG_ID_POWER_ON);
            msg.SetI32Value(STARTUP_WARM_BOOT);
            msg.SetU32Value(WAKEUP_SOURCE_USER);
            mPowerManager->SendMsg(msg);

            ret = reply.WriteInt32(0);
            break;
        }
        case POWERM_CMD_POWER_OFF: {
            SprMsg msg(SIG_ID_POWER_OFF);
            msg.SetI32Value(STANDBY_REASON_USER);
            mPowerManager->SendMsg(msg);

            ret = reply.WriteInt32(0);
            break;
        }
        default: {
            SPR_LOGE("Unknown cmd: 0x%x\n", cmd);
            ret = BINDER_STATUS_UNKNOWN_TRANSACTION;
            break;
        }
    }

    return ret;
}
