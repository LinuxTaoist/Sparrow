/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : DebugModuleHub.h
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2024/05/28
 *---------------------------------------------------------------------------------------------------------------------
 */
#ifndef __DEBUG_MODULE_HUB_H__
#define __DEBUG_MODULE_HUB_H__

#include <string>
#include "DebugModule.h"
#include "BinderInterface.h"

class DebugModuleHub : public BinderInterface {
public:
    DebugModuleHub(const std::string& srvName, DebugModule* pDebugModule);
    ~DebugModuleHub() override;

    int32_t OnTransact(Parcel& data, Parcel& reply) override;
    int32_t InitializeHub();
    int32_t DestroyHub();

private:
    void RegisterBinderLog();

private:
    std::string mSrvName;
    DebugModule* mpDebugModule;
};

#endif // __DEBUG_MODULE_HUB_H__
