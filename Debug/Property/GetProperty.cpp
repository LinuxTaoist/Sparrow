/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : GetProperty.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2024/04/01
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <string>
#include <stdio.h>
#include "PropertyInterface.h"

#define SPR_LOG(fmt, args...)  printf(fmt, ##args)

int main(int argc, const char* argv[]) {
    if (argc > 3) {
        SPR_LOG("Usage:%s <property name>\n", argv[0]);
        return -1;
    }

    PropertyInterface* pProperty = PropertyInterface::GetInstance();
    if (pProperty == nullptr || pProperty->Init() != 0) {
        SPR_LOG("Init property failed\n");
        return -1;
    }

    if (argc == 2) {
        std::string propertyName = argv[1];
        std::string propertyValue;
        pProperty->GetProperty(propertyName, propertyValue, "null");
        SPR_LOG("%s\n", propertyValue.c_str());
    } else {
        std::map<std::string, std::string> properties;
        pProperty->GetProperties(properties);
        for (auto& item : properties) {
            SPR_LOG("%s=%s\n", item.first.c_str(), item.second.c_str());
        }
    }

    (void)pProperty->Deinit();

    return 0;
}
