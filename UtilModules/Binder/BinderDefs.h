/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : BinderDefs.h
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2026/11/21
 *---------------------------------------------------------------------------------------------------------------------
 */
#ifndef __BINDER_DEFS_H__
#define __BINDER_DEFS_H__

#include <stdint.h>

#define BINDER_MAX_FRAME_SIZE (16 * 1024 * 1024)    // 16MB
#define BINDER_USOCKET_ROOT_PATH    "/tmp/"
#define BINDER_USOCKET_FILE_SUFFIX  ".sock"

enum ParcelMessageType : uint8_t {
    PMSG_REQUEST = 1,
    PMSG_REPLY,
    PMSG_EVENT,
};

enum BinderStatus : int32_t {
    BINDER_STATUS_OK = 0,
    BINDER_STATUS_INVALID_ARGUMENT = -1,
    BINDER_STATUS_INVALID_DATA = -2,
    BINDER_STATUS_UNKNOWN_TRANSACTION = -3,
    BINDER_STATUS_DISCONNECTED = -4,
    BINDER_STATUS_TIMEOUT = -5,
    BINDER_STATUS_NO_MEMORY = -6,
    BINDER_STATUS_IO_ERROR = -7,
};

#endif // __BINDER_DEFS_H__
