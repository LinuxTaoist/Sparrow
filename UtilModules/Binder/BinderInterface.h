/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : BinderInterface.h
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2026/11/21
 *---------------------------------------------------------------------------------------------------------------------
 */
#ifndef __BINDER_INTERFACE_H__
#define __BINDER_INTERFACE_H__

#include <memory>
#include <stdint.h>
#include "Parcel.h"

class BinderInterfaceImpl;

class BinderInterface {
public:
    BinderInterface();
    virtual ~BinderInterface();

    virtual int32_t OnTransact(Parcel& data, Parcel& reply) = 0;

    int32_t AddService(const std::string& name);
    int32_t DelService();
    int32_t PostAEvent(uint32_t event, void* args = nullptr, uint32_t size = 0);

private:
    std::unique_ptr<BinderInterfaceImpl> mImpl;
};

#endif // __BINDER_INTERFACE_H__
