/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : IBinderInterface.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2026/11/21
 *---------------------------------------------------------------------------------------------------------------------
 */
#include "IBinderInterface.h"
#include "IBinderInterfaceImpl.h"
#include "BinderLog.h"

#define BLOG_TAG "IBinderIf"

IBinderInterface::IBinderInterface()
    : mImpl(new (std::nothrow) IBinderInterfaceImpl()) {
}

IBinderInterface::~IBinderInterface() {
}

int32_t IBinderInterface::GetService(const std::string& name, int32_t retryIntervalMs) {
    if (name.empty()) {
        BLOGE("GetService invalid name\n");
        return BINDER_STATUS_INVALID_ARGUMENT;
    }

    std::string path = std::string(BINDER_USOCKET_ROOT_PATH) + name + BINDER_USOCKET_FILE_SUFFIX;
    int32_t ret = mImpl->GetService(path, retryIntervalMs);
    if (ret < 0) {
        BLOGE("GetService failed, name=%s, ret=%d\n", name.c_str(), ret);
    }
    return ret;
}

int32_t IBinderInterface::ReleaseService() {
    return mImpl->ReleaseService();
}

int32_t IBinderInterface::Transact(const Parcel& data, Parcel& reply, int32_t timeoutMs) {
    int32_t ret = mImpl->Transact(data, reply, timeoutMs);
    if (ret < 0) {
        BLOGE("Transact failed, ret=%d\n", ret);
    }
    return ret;
}

int32_t IBinderInterface::RegisterEventCallback(BinderEventCallback callback) {
    int32_t ret = mImpl->RegisterEventCallback(callback);
    if (ret < 0) {
        BLOGE("RegisterEventCallback failed, ret=%d\n", ret);
    }
    return ret;
}

int32_t IBinderInterface::UnregisterEventCallback(BinderEventCallback callback) {
    int32_t ret = mImpl->UnregisterEventCallback(callback);
    if (ret < 0) {
        BLOGE("UnregisterEventCallback failed, ret=%d\n", ret);
    }
    return ret;
}

int32_t IBinderInterface::RegisterDeathCallback(BinderDeathCallback callback) {
    int32_t ret = mImpl->RegisterDeathCallback(callback);
    if (ret < 0) {
        BLOGE("RegisterDeathCallback failed, ret=%d\n", ret);
    }
    return ret;
}

int32_t IBinderInterface::UnregisterDeathCallback(BinderDeathCallback callback) {
    int32_t ret = mImpl->UnregisterDeathCallback(callback);
    if (ret < 0) {
        BLOGE("UnregisterDeathCallback failed, ret=%d\n", ret);
    }
    return ret;
}
