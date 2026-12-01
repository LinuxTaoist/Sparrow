/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : PowerManagerHub.h
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2024/05/17
 *---------------------------------------------------------------------------------------------------------------------
 */
#ifndef __POWER_MANAGER_HUB_H__
#define __POWER_MANAGER_HUB_H__

#include <string>
#include "PowerManager.h"
#include "BinderInterface.h"

class PowerManagerHub : public BinderInterface {
public:
    PowerManagerHub(const std::string& srvName, PowerManager* powerManager);
    ~PowerManagerHub() override;

    int32_t OnTransact(Parcel& data, Parcel& reply) override;
    int32_t InitializeHub();
    int32_t DestroyHub();

private:
    void RegisterBinderLog();

private:
    std::string mSrvName;
    PowerManager* mPowerManager;
};

#endif // __POWER_MANAGER_HUB_H__
