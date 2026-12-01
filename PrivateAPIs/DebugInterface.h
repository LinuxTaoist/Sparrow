/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : DebugInterface.h
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2024/05/28
 *---------------------------------------------------------------------------------------------------------------------
 */
#ifndef __DEBUG_INTERFACE_H__
#define __DEBUG_INTERFACE_H__

#include <stdint.h>

class DebugInterface {
public:
    static DebugInterface* GetInstance();

    int Init();
    int Deinit();

    int AddTimerInOneSec();
    int DelTimerInOneSec();
    int AddCustomTimer(uint32_t RepeatTimes, int32_t DelayInMilliSec, int32_t IntervalInMilliSec);
    int DelCustomTimer();
    int EnableRemoteShell();
    int DisableRemoteShell();

private:
    DebugInterface();
    ~DebugInterface();
};

#endif // __DEBUG_INTERFACE_H__
