/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : IBinderInterfaceImpl.h
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2026/11/21
 *---------------------------------------------------------------------------------------------------------------------
 */
#ifndef __IBINDER_INTERFACE_IMPL_H__
#define __IBINDER_INTERFACE_IMPL_H__

#include <map>
#include <mutex>
#include <string>
#include <deque>
#include <vector>
#include <memory>
#include <thread>
#include <atomic>
#include <condition_variable>
#include <stdint.h>
#include "IBinderInterface.h"

class IBinderInterfaceImpl {
public:
    IBinderInterfaceImpl();
    ~IBinderInterfaceImpl();

    int32_t GetService(const std::string& path, int32_t retrylMs);
    int32_t ReleaseService();
    int32_t Transact(const Parcel& data, Parcel& reply, int32_t timeoutMs);
    int32_t RegisterEventCallback(BinderEventCallback callback);
    int32_t UnregisterEventCallback(BinderEventCallback callback);
    int32_t RegisterDeathCallback(BinderDeathCallback callback);
    int32_t UnregisterDeathCallback(BinderDeathCallback callback);

private:
    int32_t Send(const std::vector<uint8_t>& data, uint64_t generation);
    int32_t Connect();
    void Run();
    void ProcessData(std::vector<uint8_t>& buffer);
    void DispatchEvents();
    void Disconnect();
    bool IsWorkerThread();

private:
    struct PendingTransaction {
        bool    complete;
        int32_t status;
        Parcel  reply;
        std::condition_variable changed;
    };
    struct Event {
        Parcel data;
        size_t size;
    };

private:
    int32_t     mSocketFd;
    int32_t     mRetryMs;
    bool        mConnected;
    uint64_t    mGeneration;
    uint64_t    mNextTransactionId;
    std::string mPath;
    std::map<uint64_t, std::shared_ptr<PendingTransaction>> mPending;

    std::atomic<bool>       mRunning;
    std::mutex              mMutex;
    std::mutex              mLifecycleMutex;
    std::condition_variable mConnectionChanged;
    std::thread             mThread;
    std::thread::id         mThreadId;

    size_t                  mEventBytes;
    size_t                  mPendingDeaths;
    std::vector<BinderEventCallback> mEventCallbacks;
    std::vector<BinderDeathCallback> mDeathCallbacks;
    std::deque<Event>       mEvents;
    std::condition_variable mEventChanged;
    std::thread             mEventThread;
    std::thread::id         mEventThreadId;
};

#endif // __IBINDER_INTERFACE_IMPL_H__
