/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : ShmMailbox.h
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2024/03/26
 *---------------------------------------------------------------------------------------------------------------------
 */
#ifndef __SHM_MAILBOX_H__
#define __SHM_MAILBOX_H__

#include <string>
#include <vector>
#include <fcntl.h>
#include <semaphore.h>
#include "SharedRingBuffer.h"

#define SHM_MAILBOX_TIMEOUT_MS 2000

class ShmMailbox {
public:
    ShmMailbox(const std::string& path, int key, bool master);
    ~ShmMailbox();
    ShmMailbox(const ShmMailbox& other) = delete;
    ShmMailbox& operator=(const ShmMailbox& other) = delete;
    ShmMailbox(ShmMailbox&& other) = delete;
    ShmMailbox& operator=(ShmMailbox&& other) = delete;

    int Wait();
    int TimedWait(int timeout = SHM_MAILBOX_TIMEOUT_MS);
    int Post();
    bool IsReady() const;
    int WriteBool(bool value);
    int ReadBool(bool& value);
    int WriteInt(int value);
    int ReadInt(int& value);
    int WriteString(const std::string& value);
    int ReadString(std::string& value);
    int WriteData(void* data, int size);
    int ReadData(void* data, int& size);
    int ReadData(void* data, int& size, int capacity);

    template<typename T>
    int WriteVector(const std::vector<T>& vec) {
        int size = vec.size() * sizeof(T);
        if (WriteInt(size) != 0) {
            return -1;
        }

        for (const auto& v : vec) {
            if (WriteData((void*)&v, (int)sizeof(T)) != 0) {
                return -1;
            }
        }

        return 0;
    }

    template<typename T>
    int ReadVector(std::vector<T>& vec) {
        int totalSize = 0;
        if (ReadInt(totalSize) != 0) {
            return -1;
        }

        unsigned capacity = totalSize / sizeof(T);
        vec.clear();
        for (unsigned i = 0; i < capacity; i++) {
            T value;
            int byteSize;
            if (ReadData((void*)&value, byteSize) != 0) {
                return -1;
            }
            vec.push_back(value);
        }

        return 0;
    }

private:
    bool                mMaster;
    int                 mShmKey;
    sem_t*              mSem;
    std::string         mShmPath;
    SharedRingBuffer*   mRingBuffer;
};

#endif // __SHM_MAILBOX_H__
