/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : IBinderInterfaceImpl.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2026/11/21
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <cerrno>
#include <chrono>
#include <cstddef>
#include <cstring>
#include <algorithm>
#include <utility>
#include <fcntl.h>
#include <unistd.h>
#include <sys/un.h>
#include <sys/socket.h>
#include "BinderLog.h"
#include "IBinderInterfaceImpl.h"

#define BLOG_TAG "IBinderImpl"

namespace {
const size_t MAX_PENDING_EVENTS = 256;
}

IBinderInterfaceImpl::IBinderInterfaceImpl()
    : mSocketFd         (-1),
      mRetryMs          (1000),
      mConnected        (false),
      mGeneration       (0),
      mNextTransactionId(0),
      mRunning          (false),
      mEventBytes       (0),
      mPendingDeaths    (0) {
}

IBinderInterfaceImpl::~IBinderInterfaceImpl() {
    ReleaseService();
}

int32_t IBinderInterfaceImpl::GetService(const std::string& path, int32_t retrylMs) {
    if (path.empty() || path.size() >= sizeof(sockaddr_un::sun_path) ||
        path.find('\0') != std::string::npos || retrylMs <= 0) {
        BLOGE("GetService invalid argument\n");
        return BINDER_STATUS_INVALID_ARGUMENT;
    }
    if (IsWorkerThread()) {
        BLOGE("GetService called from worker thread\n");
        return BINDER_STATUS_INVALID_ARGUMENT;
    }

    std::lock_guard<std::mutex> lifecycleLock(mLifecycleMutex);
    if (mThread.joinable()) {
        BLOGE("GetService duplicated start\n");
        return BINDER_STATUS_INVALID_ARGUMENT;
    }
    std::lock_guard<std::mutex> lock(mMutex);
    mPath = path;
    mRetryMs = retrylMs;
    mSocketFd = Connect();
    mConnected = mSocketFd >= 0;
    if (mConnected) {
        ++mGeneration;
    }
    mRunning.store(true);
    mThread = std::thread(&IBinderInterfaceImpl::Run, this);
    mThreadId = mThread.get_id();
    mEventThread = std::thread(&IBinderInterfaceImpl::DispatchEvents, this);
    mEventThreadId = mEventThread.get_id();
    return BINDER_STATUS_OK;
}

int32_t IBinderInterfaceImpl::ReleaseService() {
    if (IsWorkerThread()) {
        BLOGE("ReleaseService called from worker thread\n");
        return BINDER_STATUS_INVALID_ARGUMENT;
    }

    std::lock_guard<std::mutex> lifecycleLock(mLifecycleMutex);
    {
        std::lock_guard<std::mutex> lock(mMutex);
        mRunning.store(false);
        mPendingDeaths = 0;
        mEvents.clear();
        mEventBytes = 0;
        Disconnect();
        mConnectionChanged.notify_all();
        mEventChanged.notify_all();
    }
    if (mThread.joinable()) {
        mThread.join();
    }
    if (mEventThread.joinable()) {
        mEventThread.join();
    }

    std::lock_guard<std::mutex> lock(mMutex);
    if (mSocketFd >= 0) {
        close(mSocketFd);
        mSocketFd = -1;
    }

    mThreadId = std::thread::id();
    mEventThreadId = std::thread::id();
    return BINDER_STATUS_OK;
}

int32_t IBinderInterfaceImpl::Transact(const Parcel& data, Parcel& reply, int32_t timeoutMs) {
    if (timeoutMs < 0) {
        BLOGE("Transact invalid timeoutMs=%d\n", timeoutMs);
        return BINDER_STATUS_INVALID_ARGUMENT;
    }

    uint64_t id = 0;
    uint64_t generation = 0;
    std::shared_ptr<PendingTransaction> pending;
    {
        std::lock_guard<std::mutex> lock(mMutex);
        if (!mConnected) {
            BLOGE("Transact disconnected\n");
            return BINDER_STATUS_DISCONNECTED;
        }
        generation = mGeneration;
        if (timeoutMs > 0) {
            do {
                id = ++mNextTransactionId;
            } while (id == 0 || mPending.find(id) != mPending.end());
            pending = std::make_shared<PendingTransaction>();
            pending->complete = false;
            pending->status = BINDER_STATUS_DISCONNECTED;
            mPending.emplace(id, pending);
        }
    }

    Parcel request = data;
    request.SetMessageType(PMSG_REQUEST);
    request.SetTransaction(id, BINDER_STATUS_OK);
    std::vector<uint8_t> bytes;
    int32_t ret = request.Encode(bytes);
    if (ret >= 0) {
        ret = Send(bytes, generation);
    } else {
        BLOGE("Transact encode request failed, ret=%d\n", ret);
    }
    if (timeoutMs == 0) {
        return ret;
    }

    std::unique_lock<std::mutex> lock(mMutex);
    if (ret >= 0) {
        bool complete = pending->changed.wait_for(
            lock, std::chrono::milliseconds(timeoutMs), [&pending]() { return pending->complete; });
        ret = complete ? pending->status : BINDER_STATUS_TIMEOUT;
    }

    mPending.erase(id);
    if (ret >= 0) {
        reply = pending->reply;
    }

    return ret;
}

int32_t IBinderInterfaceImpl::RegisterEventCallback(BinderEventCallback callback) {
    if (!callback) {
        BLOGE("RegisterEventCallback invalid callback\n");
        return BINDER_STATUS_INVALID_ARGUMENT;
    }

    std::lock_guard<std::mutex> lock(mMutex);
    if (std::find(mEventCallbacks.begin(), mEventCallbacks.end(), callback) != mEventCallbacks.end()) {
        BLOGE("RegisterEventCallback duplicated callback\n");
        return BINDER_STATUS_INVALID_ARGUMENT;
    }

    mEventCallbacks.push_back(callback);
    return BINDER_STATUS_OK;
}

int32_t IBinderInterfaceImpl::UnregisterEventCallback(BinderEventCallback callback) {
    std::lock_guard<std::mutex> lock(mMutex);
    auto it = std::find(mEventCallbacks.begin(), mEventCallbacks.end(), callback);
    if (it == mEventCallbacks.end()) {
        BLOGE("UnregisterEventCallback callback not found\n");
        return BINDER_STATUS_INVALID_ARGUMENT;
    }

    mEventCallbacks.erase(it);
    return BINDER_STATUS_OK;
}

int32_t IBinderInterfaceImpl::RegisterDeathCallback(BinderDeathCallback callback) {
    if (!callback) {
        BLOGE("RegisterDeathCallback invalid callback\n");
        return BINDER_STATUS_INVALID_ARGUMENT;
    }

    std::lock_guard<std::mutex> lock(mMutex);
    if (std::find(mDeathCallbacks.begin(), mDeathCallbacks.end(), callback) != mDeathCallbacks.end()) {
        BLOGE("RegisterDeathCallback duplicated callback\n");
        return BINDER_STATUS_INVALID_ARGUMENT;
    }

    mDeathCallbacks.push_back(callback);
    return BINDER_STATUS_OK;
}

int32_t IBinderInterfaceImpl::UnregisterDeathCallback(BinderDeathCallback callback) {
    std::lock_guard<std::mutex> lock(mMutex);
    auto it = std::find(mDeathCallbacks.begin(), mDeathCallbacks.end(), callback);
    if (it == mDeathCallbacks.end()) {
        BLOGE("UnregisterDeathCallback callback not found\n");
        return BINDER_STATUS_INVALID_ARGUMENT;
    }

    mDeathCallbacks.erase(it);
    return BINDER_STATUS_OK;
}

int32_t IBinderInterfaceImpl::Send(const std::vector<uint8_t>& data, uint64_t generation) {
    std::lock_guard<std::mutex> lock(mMutex);
    if (!mConnected || generation != mGeneration) {
        BLOGE("Send disconnected, generation=%llu, current=%llu\n",
            static_cast<unsigned long long>(generation), static_cast<unsigned long long>(mGeneration));
        return BINDER_STATUS_DISCONNECTED;
    }

    size_t position = 0;
    while (position < data.size()) {
        ssize_t count = send(mSocketFd, data.data() + position, data.size() - position, MSG_DONTWAIT | MSG_NOSIGNAL);
        if (count > 0) {
            position += static_cast<size_t>(count);
            continue;
        }

        if (count < 0 && errno == EINTR) {
            continue;
        }

        BLOGE("send failed, errno=%d\n", errno);
        Disconnect();
        return BINDER_STATUS_IO_ERROR;
    }

    return BINDER_STATUS_OK;
}

int32_t IBinderInterfaceImpl::Connect() {
    int32_t fd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        BLOGE("socket failed, errno=%d\n", errno);
        return -1;
    }

    sockaddr_un address = {};
    address.sun_family = AF_UNIX;
    std::memcpy(address.sun_path, mPath.c_str(), mPath.size() + 1);
    socklen_t addressSize = static_cast<socklen_t>(offsetof(sockaddr_un, sun_path) + mPath.size() + 1);
    if (connect(fd, reinterpret_cast<sockaddr*>(&address), addressSize) < 0) {
        BLOGE("connect failed, path=%s, errno=%d\n", mPath.c_str(), errno);
        close(fd);
        return -1;
    }

    int32_t flags = fcntl(fd, F_GETFL);
    if (flags < 0 || fcntl(fd, F_SETFL, flags & ~O_NONBLOCK) < 0) {
        BLOGE("fcntl failed, errno=%d\n", errno);
        close(fd);
        return -1;
    }

    return fd;
}

void IBinderInterfaceImpl::Run() {
    uint8_t bytes[4096] = {};
    std::vector<uint8_t> buffer;
    std::unique_lock<std::mutex> lock(mMutex);
    while (mRunning.load()) {
        if (mSocketFd < 0) {
            mConnectionChanged.wait_for(lock, std::chrono::milliseconds(mRetryMs),
                [this]() { return !mRunning.load(); });
            if (!mRunning.load()) {
                break;
            }

            lock.unlock();
            int32_t fd = Connect();
            lock.lock();
            if (!mRunning.load()) {
                if (fd >= 0) {
                    close(fd);
                }
                break;
            }

            if (fd < 0) {
                continue;
            }

            mSocketFd = fd;
            mConnected = true;
            ++mGeneration;
        }

        int32_t fd = mSocketFd;
        lock.unlock();
        ssize_t count = recv(fd, bytes, sizeof(bytes), 0);
        int32_t error = count < 0 ? errno : 0;
        if (count > 0) {
            buffer.insert(buffer.end(), bytes, bytes + count);
            ProcessData(buffer);
        }
        lock.lock();
        if (mRunning.load() && (count > 0 || (count < 0 && error == EINTR))) {
            continue;
        }

        // BLOGW("connection lost, recv = %zd, retryMs = %dms, errno = %s\n", count, mRetryMs, strerror(error));
        Disconnect();
        close(fd);
        mSocketFd = -1;
        buffer = std::vector<uint8_t>();
    }
}

void IBinderInterfaceImpl::ProcessData(std::vector<uint8_t>& buffer) {
    while (!buffer.empty() && mRunning.load()) {
        Parcel parcel;
        uint32_t consumed = 0;
        int32_t ret = parcel.Decode(buffer, consumed);
        if (ret == BINDER_STATUS_TIMEOUT) {
            break;
        }
        if (consumed == 0) {
            if (ret < 0) {
                BLOGE("decode message failed, ret=%d, consumed=%u\n", ret, consumed);
            }
            break;
        }
        buffer.erase(buffer.begin(),
                 buffer.begin() + static_cast<std::vector<uint8_t>::difference_type>(consumed));
        if (ret < 0) {
            BLOGE("decode message failed, ret=%d, consumed=%u\n", ret, consumed);
            continue;
        }

        std::lock_guard<std::mutex> lock(mMutex);
        if (!mConnected) {
            break;
        }

        if (parcel.GetMessageType() == PMSG_REPLY) {
            auto it = mPending.find(parcel.GetTransactionId());
            if (it != mPending.end() && !it->second->complete) {
                it->second->reply = parcel;
                it->second->status = parcel.GetStatus();
                it->second->complete = true;
                it->second->changed.notify_one();
            }
        } else if (parcel.GetMessageType() == PMSG_EVENT && !mEventCallbacks.empty()) {
            if (mEvents.size() >= MAX_PENDING_EVENTS || consumed > BINDER_MAX_FRAME_SIZE - mEventBytes) {
                BLOGE("event queue overflow, pending=%u, consumed=%u, bytes=%u\n",
                    static_cast<uint32_t>(mEvents.size()), consumed, mEventBytes);
                Disconnect();
                break;
            }
            mEvents.push_back({std::move(parcel), consumed});
            mEventBytes += consumed;
            mEventChanged.notify_one();
        }
    }
}

void IBinderInterfaceImpl::DispatchEvents() {
    while (true) {
        Parcel event;
        std::vector<BinderEventCallback> eventCallbacks;
        std::vector<BinderDeathCallback> deathCallbacks;
        {
            std::unique_lock<std::mutex> lock(mMutex);
            mEventChanged.wait(lock, [this]() {
                return !mRunning.load() || mPendingDeaths > 0 || !mEvents.empty();
            });
            if (!mRunning.load()) {
                return;
            }
            if (mPendingDeaths > 0) {
                --mPendingDeaths;
                deathCallbacks = mDeathCallbacks;
            } else {
                event = std::move(mEvents.front().data);
                mEventBytes -= mEvents.front().size;
                mEvents.pop_front();
                eventCallbacks = mEventCallbacks;
            }
        }

        for (BinderDeathCallback callback : deathCallbacks) {
            callback();
        }
        for (BinderEventCallback callback : eventCallbacks) {
            Parcel data = event;
            callback(data);
        }
    }
}

void IBinderInterfaceImpl::Disconnect() {
    if (!mConnected) {
        return;
    }

    mConnected = false;
    shutdown(mSocketFd, SHUT_RDWR);
    for (auto& entry : mPending) {
        if (entry.second->complete) {
            continue;
        }

        entry.second->status = BINDER_STATUS_DISCONNECTED;
        entry.second->complete = true;
        entry.second->changed.notify_one();
    }

    mPending.clear();
    if (mRunning.load() && !mDeathCallbacks.empty()) {
        ++mPendingDeaths;
        mEventChanged.notify_one();
    }
}

bool IBinderInterfaceImpl::IsWorkerThread() {
    std::lock_guard<std::mutex> lock(mMutex);
    std::thread::id current = std::this_thread::get_id();
    return current == mThreadId || current == mEventThreadId;
}
