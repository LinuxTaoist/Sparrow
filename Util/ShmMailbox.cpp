/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : ShmMailbox.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2024/03/26
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <limits>
#include <vector>
#include <stdio.h>
#include <time.h>
#include <errno.h>
#include <string.h>
#include <arpa/inet.h>
#include "ShmMailbox.h"

#define SPR_LOG(fmt, args...)   printf(fmt, ##args)
#define SPR_LOGD(fmt, args...)  printf("%4d ShmMailbox D: [%c] " fmt, __LINE__, mMaster ? 'm' : 's', ##args)
#define SPR_LOGE(fmt, args...)  printf("%4d ShmMailbox E: [%c] " fmt, __LINE__, mMaster ? 'm' : 's', ##args)

typedef  uint16_t       NODE_LENGTH_T;

#define  SHM_ROOT_PATH  "/tmp/"

const int ERR_PARCEL_SUCCESS        = 0;
const int ERR_PARCEL_WAIT_FAILED    = -300;
const int ERR_PARCEL_WAIT_TIMEOUT   = -301;
const int ERR_PARCEL_POST_FAILED    = -302;
const int ERR_PARCEL_WRITE_FAILED   = -303;
const int ERR_PARCEL_READ_FAILED    = -304;
const int SHM_MAX_SIZE              = 10 * 1024;    // 10KB

ShmMailbox::ShmMailbox(const std::string& path, int key, bool master) : mMaster(master), mShmKey(key), mShmPath(path) {
    mRingBuffer = new (std::nothrow)SharedRingBuffer(std::string(SHM_ROOT_PATH) + path, SHM_MAX_SIZE);
    if (mRingBuffer == nullptr) {
        SPR_LOGE("mRingBuffer is nullptr!\n");
    }

    mSem = sem_open((mShmPath + std::to_string(mShmKey)).c_str(), O_CREAT, 0666, 0);
    if (mSem == SEM_FAILED) {
        SPR_LOGE("sem_open %s failed! (%s)\n", (mShmPath + std::to_string(mShmKey)).c_str(), strerror(errno));
    }
}

ShmMailbox::~ShmMailbox() {
    if (SEM_FAILED != mSem) {
        if (sem_close(mSem) != 0) {
            SPR_LOGE("sem_close failed! (%s)\n", strerror(errno));
        }

        // delete semaphore only when master
        if (mMaster) {
            std::string semPath = mShmPath + std::to_string(mShmKey);
            if (sem_unlink(semPath.c_str()) != 0) {
                SPR_LOGE("sem_unlink %s failed! (%s)\n", semPath.c_str(), strerror(errno));
            }
        }
    }

    if (mRingBuffer != nullptr) {
        delete mRingBuffer;
        mRingBuffer = nullptr;
    }
}

int ShmMailbox::WriteBool(bool value) {
    NODE_LENGTH_T len = sizeof(value);
    if (ERR_PARCEL_SUCCESS != mRingBuffer->Write(&len, sizeof(NODE_LENGTH_T)) ) {
        return ERR_PARCEL_WRITE_FAILED;
    }

    uint8_t data = value ? 1 : 0;
    if (ERR_PARCEL_SUCCESS != mRingBuffer->Write(&data, len)) {
        return ERR_PARCEL_WRITE_FAILED;
    }

    return ERR_PARCEL_SUCCESS;
}

int ShmMailbox::ReadBool(bool& value) {
    NODE_LENGTH_T len = 0;
    if (ERR_PARCEL_SUCCESS != mRingBuffer->Read(&len, sizeof(NODE_LENGTH_T))) {
        return ERR_PARCEL_READ_FAILED;
    }

    uint8_t data = 0;
    if (ERR_PARCEL_SUCCESS != mRingBuffer->Read(&data, len)) {
        return ERR_PARCEL_READ_FAILED;
    }

    value = data ? true : false;
    return ERR_PARCEL_SUCCESS;
}

int ShmMailbox::WriteInt(int value) {
    int netValue = htonl(value);
    NODE_LENGTH_T len = sizeof(netValue);
    if (ERR_PARCEL_SUCCESS != mRingBuffer->Write(&len, sizeof(NODE_LENGTH_T))) {
        return ERR_PARCEL_WRITE_FAILED;
    }

    uint8_t* data = reinterpret_cast<uint8_t*>(&netValue);
    if (ERR_PARCEL_SUCCESS != mRingBuffer->Write(data, len)) {
        return ERR_PARCEL_WRITE_FAILED;
    }

    return ERR_PARCEL_SUCCESS;
}

int ShmMailbox::ReadInt(int& value) {
    NODE_LENGTH_T len = 0;
    if (ERR_PARCEL_SUCCESS != mRingBuffer->Read(&len, sizeof(NODE_LENGTH_T))) {
        return ERR_PARCEL_READ_FAILED;
    }

    uint8_t data[sizeof(int)];
    if (ERR_PARCEL_SUCCESS != mRingBuffer->Read(data, len)) {
        return ERR_PARCEL_READ_FAILED;
    }

    int temp;
    memcpy(&temp, data, sizeof(int));
    value = ntohl(temp);

    return ERR_PARCEL_SUCCESS;
}

int ShmMailbox::WriteString(const std::string& value) {
    NODE_LENGTH_T len = value.length();
    if (ERR_PARCEL_SUCCESS != mRingBuffer->Write(&len, sizeof(NODE_LENGTH_T))) {
        SPR_LOGE("Write string len failed!\n");
        return ERR_PARCEL_WRITE_FAILED;
    }

    if (len == 0) {
        return ERR_PARCEL_SUCCESS;
    }

    if (ERR_PARCEL_SUCCESS != mRingBuffer->Write(value.c_str(), len)) {
        SPR_LOGE("Write string failed!\n");
        return ERR_PARCEL_WRITE_FAILED;
    }

    return ERR_PARCEL_SUCCESS;
}

int ShmMailbox::ReadString(std::string& value) {
    int ret = 0;
    NODE_LENGTH_T len = 0;

    ret = mRingBuffer->Read(&len, sizeof(NODE_LENGTH_T));
    if (ret != ERR_PARCEL_SUCCESS) {
        SPR_LOGE("Read string len failed! len = %d, ret = %d\n", len, ret);
        return ERR_PARCEL_READ_FAILED;
    }

    if (len == 0) {
        value.clear();
        return ERR_PARCEL_SUCCESS;
    }

    value.resize(len);
    char* data = &value[0];
    if (ERR_PARCEL_SUCCESS != mRingBuffer->Read(data, len)) {
        SPR_LOGE("Read string failed!\n");
        return ERR_PARCEL_READ_FAILED;
    }

    return ERR_PARCEL_SUCCESS;
}

int ShmMailbox::WriteData(void* data, int size) {
    if (!IsReady() || data == nullptr || size <= 0 ||
        static_cast<size_t>(size) > std::numeric_limits<NODE_LENGTH_T>::max()) {
        return ERR_PARCEL_WRITE_FAILED;
    }

    NODE_LENGTH_T len = static_cast<NODE_LENGTH_T>(size);
    std::vector<uint8_t> frame(sizeof(len) + static_cast<size_t>(size));
    memcpy(frame.data(), &len, sizeof(len));
    memcpy(frame.data() + sizeof(len), data, static_cast<size_t>(size));

    if (ERR_PARCEL_SUCCESS != mRingBuffer->Write(frame.data(), static_cast<int32_t>(frame.size()))) {
        return ERR_PARCEL_WRITE_FAILED;
    }

    return ERR_PARCEL_SUCCESS;
}

int ShmMailbox::ReadData(void* data, int& size) {
    return ReadData(data, size, std::numeric_limits<NODE_LENGTH_T>::max());
}

int ShmMailbox::ReadData(void* data, int& size, int capacity) {
    if (!IsReady() || data == nullptr || capacity <= 0) {
        return ERR_PARCEL_READ_FAILED;
    }

    int ret = 0;
    NODE_LENGTH_T len = 0;
    ret = mRingBuffer->Read(&len, sizeof(NODE_LENGTH_T));
    if (len == 0 || static_cast<int>(len) > capacity || ERR_PARCEL_SUCCESS != ret) {
        return ERR_PARCEL_READ_FAILED;
    }

    size = len;
    if (ERR_PARCEL_SUCCESS != mRingBuffer->Read(data, len)) {
        return ERR_PARCEL_READ_FAILED;
    }

    return ERR_PARCEL_SUCCESS;
}

int ShmMailbox::Wait() {
    while (!mRingBuffer->IsReadable()) {
        if (sem_wait(mSem) != 0) {
            SPR_LOGE("sem_wait failed! (%s)\n", strerror(errno));
            return ERR_PARCEL_WAIT_FAILED;
        }
    }

    return ERR_PARCEL_SUCCESS;
}

int ShmMailbox::TimedWait(int timeout) {
    while (!mRingBuffer->IsReadable()) {
        struct timespec ts;
        if (clock_gettime(CLOCK_REALTIME, &ts) != 0) {
            SPR_LOGE("clock_gettime failed! (%s)\n", strerror(errno));
            return ERR_PARCEL_WAIT_FAILED;
        }
        ts.tv_sec += timeout / 1000;
        ts.tv_nsec += (timeout % 1000) * 1000000;
        if (ts.tv_nsec >= 1000000000) {
            ts.tv_sec += ts.tv_nsec / 1000000000;
            ts.tv_nsec %= 1000000000;
        }
        if (sem_timedwait(mSem, &ts) != 0) {
            int waitError = errno;
            if (waitError != ETIMEDOUT) {
                SPR_LOGE("sem_timedwait failed! (%s)\n", strerror(waitError));
            }
            int ret = (waitError == ETIMEDOUT) ? ERR_PARCEL_WAIT_TIMEOUT : ERR_PARCEL_WAIT_FAILED;
            return ret;
        }
    }

    return ERR_PARCEL_SUCCESS;
}

int ShmMailbox::Post() {
    if (sem_post(mSem) != 0) {
        SPR_LOGE("sem_post failed! (%s)\n", strerror(errno));
        return ERR_PARCEL_POST_FAILED;
    }

    return ERR_PARCEL_SUCCESS;
}

bool ShmMailbox::IsReady() const {
    return mRingBuffer != nullptr && mRingBuffer->IsEnabled() && mSem != SEM_FAILED;
}
