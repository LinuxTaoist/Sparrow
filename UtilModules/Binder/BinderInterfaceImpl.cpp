/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : BinderInterfaceImpl.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2026/11/21
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <map>
#include <cstring>
#include <cerrno>
#include <cstddef>
#include <algorithm>
#include <iterator>
#include <poll.h>
#include <unistd.h>
#include <sys/un.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <sys/eventfd.h>
#include "BinderDefs.h"
#include "BinderLog.h"
#include "BinderInterfaceImpl.h"

#define BLOG_TAG "BinderImpl"

BinderInterfaceImpl::BinderInterfaceImpl()
    : mWakeFd    (-1),
      mListenFd  (-1),
      mPathDevice(0),
      mPathInode (0),
      mRunning   (false) {
}

BinderInterfaceImpl::~BinderInterfaceImpl() {
    DelService();
}

int32_t BinderInterfaceImpl::AddService(const std::string& path, const SocketDataCallback& callback) {
    if (path.empty() || path.size() >= sizeof(sockaddr_un::sun_path) ||
        path.find('\0') != std::string::npos || !callback) {
        BLOGE("AddService invalid argument\n");
        return BINDER_STATUS_INVALID_ARGUMENT;
    }
    if (IsWorkerThread()) {
        BLOGE("AddService called from worker thread\n");
        return BINDER_STATUS_INVALID_ARGUMENT;
    }

    std::lock_guard<std::mutex> lifeLock(mLifeMutex);
    if (mThread.joinable()) {
        BLOGE("AddService duplicated start\n");
        return BINDER_STATUS_INVALID_ARGUMENT;
    }

    unlink(path.c_str());

    sockaddr_un address = {};
    address.sun_family = AF_UNIX;
    std::memcpy(address.sun_path, path.c_str(), path.size() + 1);
    int32_t fd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        BLOGE("socket failed, errno=%d\n", errno);
        return BINDER_STATUS_IO_ERROR;
    }

    socklen_t addressSize = static_cast<socklen_t>(offsetof(sockaddr_un, sun_path) + path.size() + 1);
    if (bind(fd, reinterpret_cast<sockaddr*>(&address), addressSize) < 0) {
        BLOGE("bind failed, path=%s, errno=%d\n", path.c_str(), errno);
        close(fd);
        return BINDER_STATUS_IO_ERROR;
    }

    struct stat pathStatus = {};
    if (lstat(path.c_str(), &pathStatus) < 0 || !S_ISSOCK(pathStatus.st_mode)) {
        BLOGE("lstat socket path failed, path=%s, errno=%d\n", path.c_str(), errno);
        close(fd);
        return BINDER_STATUS_IO_ERROR;
    }
    mPath = path;
    mPathDevice = pathStatus.st_dev;
    mPathInode = pathStatus.st_ino;
    int32_t wakeFd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if (wakeFd < 0 || listen(fd, SOMAXCONN) < 0) {
        BLOGE("eventfd/listen failed, wakeFd=%d, errno=%d\n", wakeFd, errno);
        if (wakeFd >= 0) {
            close(wakeFd);
        }
        close(fd);
        RemovePath();
        return BINDER_STATUS_IO_ERROR;
    }

    std::lock_guard<std::mutex> lock(mMutex);
    mListenFd = fd;
    mWakeFd = wakeFd;
    mCallback = callback;
    mRunning.store(true);
    mThread = std::thread(&BinderInterfaceImpl::Run, this);
    mThreadId = mThread.get_id();
    return BINDER_STATUS_OK;
}

int32_t BinderInterfaceImpl::DelService() {
    if (IsWorkerThread()) {
        BLOGE("DelService called from worker thread\n");
        return BINDER_STATUS_INVALID_ARGUMENT;
    }

    std::lock_guard<std::mutex> lifeLock(mLifeMutex);
    {
        std::lock_guard<std::mutex> lock(mMutex);
        mRunning.store(false);
        if (mWakeFd >= 0) {
            uint64_t wake = 1;
            ssize_t result = 0;
            do {
                result = write(mWakeFd, &wake, sizeof(wake));
            } while (result < 0 && errno == EINTR);
        }
    }
    if (mThread.joinable()) {
        mThread.join();
    }

    std::lock_guard<std::mutex> lock(mMutex);
    for (int32_t fd : mClients) {
        close(fd);
    }
    mClients.clear();
    if (mListenFd >= 0) {
        close(mListenFd);
        mListenFd = -1;
    }
    if (mWakeFd >= 0) {
        close(mWakeFd);
        mWakeFd = -1;
    }
    RemovePath();
    mCallback = nullptr;
    mThreadId = std::thread::id();
    return BINDER_STATUS_OK;
}

int32_t BinderInterfaceImpl::Write(int32_t fd, const std::vector<uint8_t>& data) {
    std::lock_guard<std::mutex> lock(mMutex);
    if (!mRunning.load() || std::find(mClients.begin(), mClients.end(), fd) == mClients.end()) {
        BLOGE("Write disconnected, fd=%d\n", fd);
        return BINDER_STATUS_DISCONNECTED;
    }

    return WriteClient(fd, data);
}

int32_t BinderInterfaceImpl::PostEvent(const std::vector<uint8_t>& data) {
    std::lock_guard<std::mutex> lock(mMutex);
    if (!mRunning.load() || mClients.empty()) {
        BLOGE("PostEvent disconnected or no clients\n");
        return BINDER_STATUS_DISCONNECTED;
    }

    int32_t ret = BINDER_STATUS_OK;
    for (int32_t fd : mClients) {
        int32_t result = WriteClient(fd, data);
        if (result != BINDER_STATUS_OK) {
            ret = result;
        }
    }
    return ret;
}

int32_t BinderInterfaceImpl::WriteClient(int32_t fd, const std::vector<uint8_t>& data) {
    size_t position = 0;
    while (position < data.size()) {
        ssize_t count = send(fd, data.data() + position, data.size() - position, MSG_DONTWAIT | MSG_NOSIGNAL);
        if (count > 0) {
            position += static_cast<size_t>(count);
            continue;
        }
        if (count < 0 && errno == EINTR) {
            continue;
        }

        BLOGE("send failed, fd=%d, errno=%d\n", fd, errno);
        shutdown(fd, SHUT_RDWR);
        return BINDER_STATUS_IO_ERROR;
    }
    return BINDER_STATUS_OK;
}

void BinderInterfaceImpl::Run() {
    std::map<int32_t, std::vector<uint8_t>> buffers;
    while (mRunning.load()) {
        std::vector<pollfd> events;
        {
            std::lock_guard<std::mutex> lock(mMutex);
            events.reserve(mClients.size() + 2);
            events.push_back({mListenFd, POLLIN, 0});
            events.push_back({mWakeFd, POLLIN, 0});
            std::transform(mClients.begin(), mClients.end(), std::back_inserter(events),
                [](int32_t fd) {
                    return pollfd{fd, POLLIN, 0};
                });
        }

        int32_t ready = poll(events.data(), events.size(), -1);
        if (ready < 0) {
            if (errno == EINTR) {
                continue;
            }
            BLOGE("poll failed, errno=%d\n", errno);
            break;
        }
        if (!mRunning.load() || events[1].revents != 0) {
            break;
        }
        if (events[0].revents & (POLLERR | POLLHUP | POLLNVAL)) {
            BLOGE("listen fd error, revents=0x%x\n", events[0].revents);
            break;
        }
        if (events[0].revents & POLLIN) {
            int32_t fd = accept4(mListenFd, nullptr, nullptr, SOCK_NONBLOCK | SOCK_CLOEXEC);
            if (fd < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
                BLOGE("accept4 failed, errno=%d\n", errno);
                break;
            }
            if (fd >= 0) {
                std::lock_guard<std::mutex> lock(mMutex);
                if (!mRunning.load()) {
                    close(fd);
                } else {
                    mClients.push_back(fd);
                }
            }
        }

        for (size_t i = 2; i < events.size(); ++i) {
            if (!mRunning.load()) {
                break;
            }
            if (events[i].revents == 0) {
                continue;
            }
            int32_t fd = events[i].fd;
            std::vector<uint8_t>& buffer = buffers[fd];
            int32_t ret = Read(fd, buffer);
            if (ret == BINDER_STATUS_OK) {
                mCallback(fd, buffer);
                continue;
            }
            if (ret == BINDER_STATUS_TIMEOUT && !(events[i].revents & (POLLERR | POLLHUP | POLLNVAL))) {
                continue;
            }
            RemoveClient(fd);
            buffers.erase(fd);
        }
    }

    mRunning.store(false);
}

int32_t BinderInterfaceImpl::Read(int32_t fd, std::vector<uint8_t>& data) {
    uint8_t buffer[4096] = {};
    ssize_t count = 0;
    do {
        count = recv(fd, buffer, sizeof(buffer), 0);
    } while (count < 0 && errno == EINTR);
    if (count == 0) {
        return BINDER_STATUS_DISCONNECTED;
    }
    if (count < 0) {
        return (errno == EAGAIN || errno == EWOULDBLOCK) ? BINDER_STATUS_TIMEOUT : BINDER_STATUS_IO_ERROR;
    }
    data.insert(data.end(), buffer, buffer + count);
    return BINDER_STATUS_OK;
}

void BinderInterfaceImpl::RemoveClient(int32_t fd) {
    std::lock_guard<std::mutex> lock(mMutex);
    auto it = std::find(mClients.begin(), mClients.end(), fd);
    if (it == mClients.end()) {
        return;
    }
    close(*it);
    mClients.erase(it);
}

void BinderInterfaceImpl::RemovePath() {
    struct stat pathStatus = {};
    if (!mPath.empty()                          &&
        lstat(mPath.c_str(), &pathStatus) == 0  &&
        pathStatus.st_dev == mPathDevice        &&
        pathStatus.st_ino == mPathInode         &&
        S_ISSOCK(pathStatus.st_mode)) {
        unlink(mPath.c_str());
    }

    mPath.clear();
    mPathDevice = 0;
    mPathInode = 0;
}

bool BinderInterfaceImpl::IsWorkerThread() {
    std::lock_guard<std::mutex> lock(mMutex);
    return mThreadId == std::this_thread::get_id();
}
