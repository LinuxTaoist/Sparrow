/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : DebugModuleHub.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2024/05/28
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <memory>
#include <stdio.h>
#include "SprLog.h"
#include "CommonMacros.h"
#include "CoreTypeDefs.h"
#include "BinderLog.h"
#include "DebugModuleHub.h"

using namespace std;
using namespace InternalDefs;

#define LOG_TAG "DebugModule"

DebugModuleHub::DebugModuleHub(const std::string& srvName, DebugModule* pDebugModule)
    : mSrvName(srvName), mpDebugModule(pDebugModule) {
}

DebugModuleHub::~DebugModuleHub() {
    DestroyHub();
}

int32_t DebugModuleHub::InitializeHub() {
    if (!mpDebugModule) {
        SPR_LOGE("DebugModule is nullptr!\n");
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

int32_t DebugModuleHub::DestroyHub() {
    return DelService();
}

void DebugModuleHub::RegisterBinderLog() {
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

int32_t DebugModuleHub::OnTransact(Parcel& data, Parcel& reply) {
    int32_t cmd = 0;
    NONZERO_CHECK_RET(data.ReadInt32(cmd));

    int32_t ret = BINDER_STATUS_OK;
    switch(cmd) {
        case DEBUG_CMD_ENABLE_REMOTE_PORT: {
            SprMsg msg(SIG_ID_DEBUG_ENABLE_REMOTE_SHELL);
            mpDebugModule->SendMsg(msg);
            ret = reply.WriteInt32(0);
            break;
        }
        case DEBUG_CMD_DISABLE_REMOTE_PORT: {
            SprMsg msg(SIG_ID_DEBUG_DISABLE_REMOTE_SHELL);
            mpDebugModule->SendMsg(msg);
            ret = reply.WriteInt32(0);
            break;
        }
        case DEBUG_CMD_TEST_ADD_1S_TIMER: {
            STimerInfo timeInfo = {MODULE_DEBUG, SIG_ID_DEBUG_TIMER_TEST_1S, 0, 0, 1000};
            auto pInfo = make_shared<STimerInfo>(timeInfo);
            SprMsg msg(MODULE_DEBUG, SIG_ID_TIMER_ADD_CUSTOM_TIMER);
            msg.SetDatas(pInfo, sizeof(STimerInfo));
            mpDebugModule->SendMsg(msg);

            ret = reply.WriteInt32(0);
            break;
        }
        case DEBUG_CMD_TEST_DEL_1S_TIMER: {
            STimerInfo timeInfo = {MODULE_DEBUG, SIG_ID_DEBUG_TIMER_TEST_1S, 0, 0, 0};
            auto pInfo = make_shared<STimerInfo>(timeInfo);
            SprMsg msg(MODULE_DEBUG, SIG_ID_TIMER_DEL_CUSTOM_TIMER);
            msg.SetDatas(pInfo, sizeof(STimerInfo));
            mpDebugModule->SendMsg(msg);

            ret = reply.WriteInt32(0);
            break;
        }
        case DEBUG_CMD_TEST_ADD_CUSTOM_TIMER: {
            int32_t repeatTimes = 0;
            int32_t delayInMilliSec = 0;
            int32_t intervalInMilliSec = 0;

            NONZERO_CHECK_RET(data.ReadInt32(repeatTimes));
            NONZERO_CHECK_RET(data.ReadInt32(delayInMilliSec));
            NONZERO_CHECK_RET(data.ReadInt32(intervalInMilliSec));

            STimerInfo timeInfo = { MODULE_DEBUG, SIG_ID_DEBUG_TIMER_TEST,
                                   static_cast<uint32_t>(repeatTimes), delayInMilliSec, intervalInMilliSec};
            auto pInfo = make_shared<STimerInfo>(timeInfo);
            SprMsg msg(MODULE_DEBUG, SIG_ID_TIMER_ADD_CUSTOM_TIMER);
            msg.SetDatas(pInfo, sizeof(STimerInfo));
            mpDebugModule->SendMsg(msg);

            ret = reply.WriteInt32(0);
            break;
        }
        case DEBUG_CMD_TEST_DEL_CUSTOM_TIMER: {
            STimerInfo timeInfo = {MODULE_DEBUG, SIG_ID_DEBUG_TIMER_TEST, 0, 0, 0};
            auto pInfo = make_shared<STimerInfo>(timeInfo);
            SprMsg msg(MODULE_DEBUG, SIG_ID_TIMER_DEL_CUSTOM_TIMER);
            msg.SetDatas(pInfo, sizeof(STimerInfo));
            mpDebugModule->SendMsg(msg);

            ret = reply.WriteInt32(0);
            break;
        }
        case DEBUG_CMD_ENABLE_REMOTE_SHELL: {
            SprMsg msg(MODULE_DEBUG, SIG_ID_DEBUG_ENABLE_REMOTE_SHELL);
            mpDebugModule->SendMsg(msg);
            ret = reply.WriteInt32(0);
            break;
        }
        case DEBUG_CMD_DISABLE_REMOTE_SHELL: {
            SprMsg msg(MODULE_DEBUG, SIG_ID_DEBUG_DISABLE_REMOTE_SHELL);
            mpDebugModule->SendMsg(msg);
            ret = reply.WriteInt32(0);
            break;
        }
        default: {
            SPR_LOGW("Unknown cmd: 0x%x\n", cmd);
            ret = BINDER_STATUS_UNKNOWN_TRANSACTION;
            break;
        }
    }

    return ret;
}
