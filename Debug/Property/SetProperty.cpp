/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : SetProperty.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2024/04/01
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <stdio.h>
#include "PropertyInterface.h"

#define SPR_LOG(fmt, args...)  printf(fmt, ##args)

int main(int argc, const char* argv[]) {
    if (argc != 3) {
        SPR_LOG("Usage:%s <property name> <property value>", argv[0]);
        return -1;
    }

    std::string propertyName = argv[1];
    std::string propertyValue = argv[2];
    PropertyInterface* pProperty = PropertyInterface::GetInstance();
    if (pProperty == nullptr || pProperty->Init() != 0) {
        SPR_LOG("Init property failed\n");
        return -1;
    }

    int ret = pProperty->SetProperty(propertyName, propertyValue);
    pProperty->Deinit();
    SPR_LOG("Set property %s=%s %s\n", propertyName.c_str(), propertyValue.c_str(), (ret == 0) ? "success" : "failed");

    return 0;
}
