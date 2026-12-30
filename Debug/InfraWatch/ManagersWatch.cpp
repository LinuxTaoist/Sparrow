/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : ManagersWatch.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2024/04/23
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <stdio.h>
#include "InfraCommon.h"
#include "ManagersWatch.h"
#include "PowerManagerWatch.h"
#include "ConfigManagerWatch.h"
#include "StatusMonitorWatch.h"

#define SPR_LOG(fmt, args...)  printf(fmt, ##args)

ManagersWatch& ManagersWatch::GetInstance() {
    static ManagersWatch instance;
    return instance;
}

void ManagersWatch::Usage() {
    InfraWatch::ClearScreen();
    SPR_LOG("============================   Manager's  Entrance   ============================\n"
            "\n"
            "    1. PowerManager \n"
            "    2. ConfigManager \n"
            "    3. StatusMonitor \n"
            "\n"
            "    [Q] Quit \n"
            "\n"
            "=================================================================================\n");
}

void ManagersWatch::Menu(char input) {
    switch(input) {
        case '1': {
            PowerManagerWatch::GetInstance().Entry();
            break;
        }
        case '2': {
            ConfigManagerWatch::GetInstance().Entry();
            break;
        }
        case '3': {
            StatusMonitorWatch::GetInstance().Entry();
            break;
        }
        case 'q':
        case 'Q': {
            break;
        }
        default:
            Usage();
            break;
    }
}