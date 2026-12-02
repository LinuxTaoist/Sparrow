/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : PropertyInterface.h
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2024/04/01
 *---------------------------------------------------------------------------------------------------------------------
 */
#ifndef __PROPERTY_INTERFACE_H__
#define __PROPERTY_INTERFACE_H__

#include <map>
#include <string>

class PropertyInterface {
public:
    /**
     * @brief Get the Instance object
     *
     * @return object
     */
    static PropertyInterface* GetInstance();

    /**
     * @brief  Initialize Property interface
     *
     * @return 0 if success, -1 if failed
     */
    int Init();

    /**
     * @brief  Uninitialize Property interface
     *
     * @return 0 if success, -1 if failed
     */
    int Deinit();

    /**
     * @brief SetProperty
     *
     * @param key
     * @param value
     * @return 0 on success, or -1 if an error occurred
     */
    int SetProperty(const std::string& key, const std::string& value);

    /**
     * @brief GetProperty
     *
     * @param key
     * @param value
     * @param defaultValue  The default value is returned when error
     * @return 0 on success, or -1 if an error occurred
     */
    int GetProperty(const std::string& key, std::string& value, const std::string& defaultValue);

    /**
     * @brief GetProperties
     *
     * @param properties
     * @return 0 on success, or -1 if an error occurred
     */
    int GetProperties(std::map<std::string, std::string>& properties);

    /**
     * @brief GetProperties
     *
     * @return 0 on success, or -1 if an error occurred
     *
     * Dump all properties to logs, only used for debug.
     */
    int DumpProperties();

private:
    /**
     * @brief Constructor
     */
    PropertyInterface();

    /**
     * @brief Destructor
     */
    ~PropertyInterface();
};

#endif // __PROPERTY_INTERFACE_H__
