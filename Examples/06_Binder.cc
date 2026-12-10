/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : 06_Binder.cc
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Binder RPC service and client example.
 *  @date       : 2026/12/10
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <string>
#include <stdio.h>
#include <unistd.h>
#include "BinderInterface.h"
#include "IBinderInterface.h"

#define SPR_LOGD(fmt, args...) printf("%4d Binder D: " fmt, __LINE__, ##args)
#define SPR_LOGE(fmt, args...) printf("%4d Binder E: " fmt, __LINE__, ##args)

#define SERVICE_NAME "example06"

enum CmdId : int32_t {
    CMD_ID_SAY_HELLO         = 1,
    CMD_ID_CALCULATE    = 2,
    CMD_ID_BUTT
};

class EchoService final : public BinderInterface {
public:
    int32_t OnTransact(Parcel& request, Parcel& reply) override {
        int32_t cmd = 0;
        int32_t ret = request.ReadInt32(cmd);
        if (ret != BINDER_STATUS_OK) {
            SPR_LOGE("ReadInt32 failed: %d\n", ret);
            return ret;
        }

        switch (cmd) {
            case CMD_ID_SAY_HELLO: {
                std::string response = SayHello();
                reply.WriteString(response);
                break;
            }
            case CMD_ID_CALCULATE: {
                int32_t a = 0;
                int32_t b = 0;
                request.ReadInt32(a);
                request.ReadInt32(b);
                reply.WriteInt32(Calculate(a, b));
                break;
            }
            default:
                SPR_LOGE("Invalid cmd! cmd = %d\n", cmd);
                break;
        }

        return ret;
    }

private:
    std::string SayHello() {
        return "hello";
    }

    int32_t Calculate(int32_t a, int32_t b) {
        return a + b;
    }
};

class EchoClient {
public:
    EchoClient() : mConnected(false) {}

    int32_t Init() {
        int32_t ret = mBinder.GetService(SERVICE_NAME);
        if (ret == BINDER_STATUS_OK) {
            mConnected = true;
        }

        return ret == (BINDER_STATUS_OK) ? 0 : -1;
    }

    int32_t Deinit() {
        return mBinder.ReleaseService();
    }

    std::string SayHello() {
        Parcel data;
        Parcel reply;
        std::string response;
        data.WriteInt32(CMD_ID_SAY_HELLO);
        int32_t ret = mBinder.Transact(data, reply);
        if (ret == BINDER_STATUS_OK) {
            ret = reply.ReadString(response);
        }

        return response;
    }

    int32_t Calculate(int32_t a, int32_t b) {
        Parcel data;
        Parcel reply;
        data.WriteInt32(CMD_ID_CALCULATE);
        data.WriteInt32(a);
        data.WriteInt32(b);

        int32_t ret = mBinder.Transact(data, reply);
        if (ret == BINDER_STATUS_OK) {
            int32_t result = 0;
            ret = reply.ReadInt32(result);
            if (ret == BINDER_STATUS_OK) {
                return result;
            }
        }

        return -1;
    }


    int32_t Disconnect() {
        return mBinder.ReleaseService();
    }

private:
    bool mConnected;
    IBinderInterface mBinder;
};

int main(int argc, const char* argv[]) {
    EchoService service;
    service.AddService(SERVICE_NAME);

    EchoClient client;
    int32_t ret = client.Init();
    if (ret != 0) {
        SPR_LOGE("Client Init failed: %d\n", ret);
        return -1;
    }

    SPR_LOGD("SayHello : %s\n", client.SayHello().c_str());
    SPR_LOGD("Calculate: 3 + 5 = %d\n", client.Calculate(3, 5));
    client.Deinit();
    sleep(2);

    return 0;
}
