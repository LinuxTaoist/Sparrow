/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : PowerManagerInterface.h
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2024/05/11
 *---------------------------------------------------------------------------------------------------------------------
 */
#ifndef __POWER_MANAGER_INTERFACE_H__
#define __POWER_MANAGER_INTERFACE_H__

using CallbackType = void (*)(int32_t eventID, void* data, int32_t size);

class PowerManagerInterface {
public:
    /**
     * @brief Get the Instance object
     *
     * @return  Single instance of PowerManagerInterface
     */
    static PowerManagerInterface* GetInstance();

    /**
     * @brief  Initialize PowerManagerInterface
     *
     * @return  0 if success, -1 if failed
     */
    int Init();

    /**
     * @brief  Uninitialize PowerManagerInterface
     *
     * @return  0 if success, -1 if failed
     */
    int Deinit();

    /**
     * @brief  Trigger power on
     *
     * @return  0 if success, -1 if failed
     */
    int PowerOn();

    /**
     * @brief  Trigger power off
     *
     * @return  0 if success, -1 if failed
     */
    int PowerOff();

    /**
     * @brief  Register callback function
     *
     * @param callback
     * @return int
     */
    int RegisterCallback(const CallbackType& callback);

    /**
     * @brief  Unregister callback function
     *
     * @param callback
     * @return int
     */
    int UnRegisterCallback(const CallbackType& callback);

private:
    /**
     * @brief Constructor
     */
    PowerManagerInterface();

    /**
     * @brief  Destructor
     */
    ~PowerManagerInterface();
};

#endif // __POWER_MANAGER_INTERFACE_H__
