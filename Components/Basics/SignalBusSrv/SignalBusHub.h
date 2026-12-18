/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : SignalBusHub.h
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : SignalBus RPC hub.
 *  @date       : 2026/12/12
 *---------------------------------------------------------------------------------------------------------------------
 */
#ifndef __SIGNAL_BUS_HUB_H__
#define __SIGNAL_BUS_HUB_H__

#include <string>
#include "BinderInterface.h"
#include "SignalBusManager.h"

class SignalBusHub : public BinderInterface {
public:
	SignalBusHub(const std::string& srvName, SignalBusManager* signalBusManager);
	~SignalBusHub() override;

	int32_t OnTransact(Parcel& data, Parcel& reply) override;
	int32_t InitializeHub();
	int32_t DestroyHub();

private:
	void RegisterBinderLog();

private:
	std::string mSrvName;
	SignalBusManager* mSignalBusManager;
};

#endif // __SIGNAL_BUS_HUB_H__
