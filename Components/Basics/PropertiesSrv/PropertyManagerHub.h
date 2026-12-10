/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : PropertyManagerHub.h
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2024/03/13
 *---------------------------------------------------------------------------------------------------------------------
 */
#ifndef __PROPERTY_MANAGER_HUB_H__
#define __PROPERTY_MANAGER_HUB_H__

#include <string>
#include "PropertyManager.h"
#include "BinderInterface.h"

class PropertyManagerHub : public BinderInterface {
public:
    PropertyManagerHub(const std::string& srvName, PropertyManager* powerManager);
    ~PropertyManagerHub() override;

    int32_t OnTransact(Parcel& data, Parcel& reply) override;
    int32_t InitializeHub();
    int32_t DestroyHub();

private:
    void RegisterBinderLog();

private:
    std::string mSrvName;
    PropertyManager* mPropertyManager;
};

#endif // __PROPERTY_MANAGER_HUB_H__
