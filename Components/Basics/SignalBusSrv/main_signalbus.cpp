/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : main_signalbus.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2026/12/12
 *---------------------------------------------------------------------------------------------------------------------
 */
#include "SprLog.h"
#include "CommonMacros.h"
#include "SignalBusManager.h"
#include "SignalBusHub.h"
#include "SprMainInterface.h"

#define LOG_TAG "MainSigBus"

SPR_MAIN(
    SPR_LOGI("Main start!\n");
    SignalBusManager theSigBusManager;
    theSigBusManager.Initialize();

    SignalBusHub theSigBusHub(SRV_NAME_SIGNAL_BUS, &theSigBusManager);
    theSigBusHub.InitializeHub();
);
