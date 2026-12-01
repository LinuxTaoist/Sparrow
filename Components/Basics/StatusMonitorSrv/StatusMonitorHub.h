/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : StatusMonitorHub.h
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2026/10/12
 *---------------------------------------------------------------------------------------------------------------------
 */
#ifndef __STATUS_MONITOR_HUB_H__
#define __STATUS_MONITOR_HUB_H__

#include <string>
#include "StatusMonitorManager.h"
#include "BinderInterface.h"

class StatusMonitorHub : public BinderInterface {
public:
    StatusMonitorHub(const std::string& srvName, StatusMonitorManager* statusMonitorManager);
    ~StatusMonitorHub() override;

    int32_t OnTransact(Parcel& data, Parcel& reply) override;
    int32_t InitializeHub();
    int32_t DestroyHub();

private:
    void RegisterBinderLog();

private:
    std::string mSrvName;
    StatusMonitorManager* mStatusMonitorManager;
};

#endif // __STATUS_MONITOR_HUB_H__
