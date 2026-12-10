/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : ConfigManagerHub.h
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2026/06/20
 *---------------------------------------------------------------------------------------------------------------------
 */
#ifndef __CONFIG_MANAGER_HUB_H__
#define __CONFIG_MANAGER_HUB_H__

#include <string>
#include "ConfigManager.h"
#include "BinderInterface.h"

class ConfigManagerHub : public BinderInterface {
public:
    ConfigManagerHub(const std::string& srvName, ConfigManager* pManager);
    ~ConfigManagerHub() override;

    int32_t OnTransact(Parcel& data, Parcel& reply) override;
    int32_t InitializeHub();
    int32_t DestroyHub();

private:
    void RegisterBinderLog();

private:
    std::string mSrvName;
    ConfigManager* mConfigManager;
};

#endif // __CONFIG_MANAGER_HUB_H__