/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : BinderInterfaceImpl.h
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2026/11/21
 *---------------------------------------------------------------------------------------------------------------------
 */
#ifndef __BINDER_INTERFACE_IMPL_H__
#define __BINDER_INTERFACE_IMPL_H__

#include <mutex>
#include <atomic>
#include <string>
#include <thread>
#include <vector>
#include <functional>
#include <stdint.h>
#include <sys/types.h>

using SocketDataCallback = std::function<void(int32_t, std::vector<uint8_t>&)>;

class BinderInterfaceImpl {
public:
    BinderInterfaceImpl();
    ~BinderInterfaceImpl();

    int32_t AddService(const std::string& path, const SocketDataCallback& callback);
    int32_t DelService();
    int32_t Write(int32_t fd, const std::vector<uint8_t>& data);
    int32_t PostEvent(const std::vector<uint8_t>& data);

private:
    void Run();
    void RemoveClient(int32_t fd);
    void RemovePath();
    bool IsWorkerThread();

    int32_t WriteClient(int32_t fd, const std::vector<uint8_t>& data);
    int32_t Read(int32_t fd, std::vector<uint8_t>& data);

private:
    int32_t              mWakeFd;
    int32_t              mListenFd;
    dev_t                mPathDevice;
    ino_t                mPathInode;
    std::string          mPath;
    std::vector<int32_t> mClients;
    SocketDataCallback   mCallback;

    std::atomic<bool>    mRunning;
    std::mutex           mMutex;
    std::mutex           mLifeMutex;
    std::thread          mThread;
    std::thread::id      mThreadId;
};

#endif // __BINDER_INTERFACE_IMPL_H__
