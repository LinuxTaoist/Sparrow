/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : SprMediatorHub.h
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2024/09/08
 *---------------------------------------------------------------------------------------------------------------------
 */
#ifndef __SPR_MEDIATOR_HUB_H__
#define __SPR_MEDIATOR_HUB_H__

#include <string>
#include "SprMediator.h"
#include "BinderInterface.h"

class SprMediatorHub : public BinderInterface {
public:
    SprMediatorHub(const std::string& srvName, SprMediator* mediator);
    ~SprMediatorHub() override;

    int32_t OnTransact(Parcel& data, Parcel& reply) override;
    int32_t InitializeHub();
    int32_t DestroyHub();

private:
    void RegisterBinderLog();

private:
    std::string mSrvName;
    SprMediator* mSprMediator;
};

#endif // __SPR_MEDIATOR_HUB_H__