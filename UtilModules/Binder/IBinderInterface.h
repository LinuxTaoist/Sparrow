/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : IBinderInterface.h
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2026/11/21
 *---------------------------------------------------------------------------------------------------------------------
 */
#ifndef __IBINDER_INTERFACE_H__
#define __IBINDER_INTERFACE_H__

#include <string>
#include <memory>
#include <stdint.h>
#include "Parcel.h"

class IBinderInterfaceImpl;

using BinderEventCallback = void (*)(Parcel&);
using BinderDeathCallback = void (*)();

class IBinderInterface {
public:
    IBinderInterface();
    ~IBinderInterface();

    IBinderInterface(const IBinderInterface&) = delete;
    IBinderInterface& operator=(const IBinderInterface&) = delete;

    int32_t GetService(const std::string& name, int32_t retryIntervalMs = 1000);
    int32_t ReleaseService();
    int32_t Transact(const Parcel& data, Parcel& reply, int32_t timeoutMs = 3000);
    int32_t RegisterEventCallback(BinderEventCallback callback);
    int32_t UnregisterEventCallback(BinderEventCallback callback);
    int32_t RegisterDeathCallback(BinderDeathCallback callback);
    int32_t UnregisterDeathCallback(BinderDeathCallback callback);

private:
    std::unique_ptr<IBinderInterfaceImpl> mImpl;
};

#endif // __IBINDER_INTERFACE_H__
