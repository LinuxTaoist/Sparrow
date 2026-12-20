/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : BinderInterface.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2026/11/21
 *---------------------------------------------------------------------------------------------------------------------
 */
#include "BinderInterface.h"
#include "BinderInterfaceImpl.h"
#include "BinderLog.h"

#define BLOG_TAG "BinderIf"

BinderInterface::BinderInterface()
    : mImpl(new (std::nothrow) BinderInterfaceImpl()) {
}

BinderInterface::~BinderInterface() {
}

int32_t BinderInterface::AddService(const std::string& name) {
    if (name.empty()) {
        BLOGE("AddService invalid name\n");
        return BINDER_STATUS_INVALID_ARGUMENT;
    }

    std::string path = std::string(BINDER_USOCKET_ROOT_PATH) + name + BINDER_USOCKET_FILE_SUFFIX;
    return mImpl->AddService(path, [this](int32_t fd, std::vector<uint8_t>& buffer) {
        while (!buffer.empty()) {
            Parcel parcel;
            uint32_t consumed = 0;
            int32_t ret = parcel.Decode(buffer, consumed);
            if (ret == BINDER_STATUS_TIMEOUT) {
                break;
            }
            if (consumed == 0) {
                if (ret < 0) {
                    BLOGE("decode request failed, ret=%d, consumed=%u\n", ret, consumed);
                }
                break;
            }
            buffer.erase(buffer.begin(),
                         buffer.begin() + static_cast<std::vector<uint8_t>::difference_type>(consumed));
            if (ret < 0 || parcel.GetMessageType() != PMSG_REQUEST) {
                if (ret < 0) {
                    BLOGE("decode request failed, ret=%d, consumed=%u\n", ret, consumed);
                }
                continue;
            }
            uint64_t transactionId = parcel.GetTransactionId();
            Parcel reply;
            ret = OnTransact(parcel, reply);
            if (transactionId == 0) {
                continue;
            }
            std::vector<uint8_t> replyData;
            reply.SetMessageType(PMSG_REPLY);
            reply.SetTransaction(transactionId, ret);
            ret = reply.Encode(replyData);
            if (ret < 0) {
                BLOGE("encode reply failed, ret=%d, fallback to status only\n", ret);
                reply = Parcel(PMSG_REPLY, transactionId, ret);
                ret = reply.Encode(replyData);
            }
            if (ret >= 0) {
                int32_t writeRet = mImpl->Write(fd, replyData);
                if (writeRet < 0) {
                    BLOGE("write reply failed, ret=%d\n", writeRet);
                }
            } else {
                BLOGE("encode fallback reply failed, ret=%d\n", ret);
            }
        }
    });
}

int32_t BinderInterface::DelService() {
    return mImpl->DelService();
}

int32_t BinderInterface::PostAEvent(uint32_t event, void* args, uint32_t size) {
    if (size > 0 && args == nullptr) {
        BLOGE("PostAEvent invalid args, size=%u\n", size);
        return BINDER_STATUS_INVALID_ARGUMENT;
    }
    if (size >= BINDER_MAX_FRAME_SIZE) {
        BLOGE("PostAEvent invalid size=%u\n", size);
        return BINDER_STATUS_INVALID_DATA;
    }

    Parcel data(PMSG_EVENT);
    data.WriteUint32(event);

    if (args != nullptr && size > 0) {
        data.WriteData(args, size);
    }

    std::vector<uint8_t> bytes;
    int32_t ret = data.Encode(bytes);
    if (ret < 0) {
        BLOGE("PostAEvent encode failed, ret=%d\n", ret);
        return ret;
    }

    ret = mImpl->PostEvent(bytes);
    if (ret < 0) {
        BLOGE("PostAEvent send failed, ret=%d\n", ret);
    }

    return ret;
}
