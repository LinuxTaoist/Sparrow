/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : PowerManagerWatch.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2024/04/23
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <stdio.h>
#include "InfraCommon.h"
#include "PowerManagerInterface.h"
#include "PowerManagerWatch.h"

#define SPR_LOG(fmt, args...)  printf(fmt, ##args)

static void OnPowerManagerEvent(int32_t eventID, void* data, int32_t size) {
    SPR_LOG("Recv eventId: %d\n", eventID);
}

PowerManagerWatch& PowerManagerWatch::GetInstance() {
    static PowerManagerWatch instance;
    return instance;
}

void PowerManagerWatch::SetUp() {
    PowerManagerInterface::GetInstance()->Init();
    PowerManagerInterface::GetInstance()->RegisterCallback(OnPowerManagerEvent);
}

void PowerManagerWatch::TearDown() {
    PowerManagerInterface::GetInstance()->UnRegisterCallback(OnPowerManagerEvent);
    PowerManagerInterface::GetInstance()->Deinit();
}

void PowerManagerWatch::Usage() {
    InfraWatch::ClearScreen();
    SPR_LOG("================================  Power Manager  ================================\n"
            "\n"
            "    1. PowerOn  \n"
            "    2. PowerOff \n"
            "\n"
            "    [Q] Quit\n"
            "\n"
            "=================================================================================\n");
}

void PowerManagerWatch::Menu(char input) {
    switch(input) {
        case '1': {
            PowerManagerInterface::GetInstance()->PowerOn();
            break;
        }
        case '2': {
            PowerManagerInterface::GetInstance()->PowerOff();
            break;
        }
        case 'q':
        case 'Q': {
            PowerManagerInterface::GetInstance()->Deinit();
            break;
        }
        default:
            Usage();
            break;
    }
}
