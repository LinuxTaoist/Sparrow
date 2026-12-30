/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : MediatorWatch.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2024/04/23
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <stdio.h>
#include "InfraCommon.h"
#include "SprMediatorInterface.h"
#include "MediatorWatch.h"

#define SPR_LOG(fmt, args...)  printf(fmt, ##args)

MediatorWatch& MediatorWatch::GetInstance() {
    static MediatorWatch instance;
    return instance;
}

void MediatorWatch::SetUp() {
    SprMediatorInterface* pMediator = SprMediatorInterface::GetInstance();
    if (pMediator == nullptr || pMediator->Init() != 0) {
        SPR_LOG("Mediator init failed!\n");
    }
}

void MediatorWatch::TearDown() {
    SprMediatorInterface* pMediator = SprMediatorInterface::GetInstance();
    if (pMediator != nullptr) {
        pMediator->Deinit();
    }
}

void MediatorWatch::Usage() {
    ShowMQStatus();
    SPR_LOG("Press 'S' to query signal\n");
    SPR_LOG("Press 'M' to see more \n");
    SPR_LOG("Press 'Q' to back \n");
}

void MediatorWatch::Menu(char input) {
    switch (toupper(input)) {
        case 'M': {
            ShowFieldDetails();
            break;
        }
        case 'S': {
            ShowSignalName();
            break;
        }
        case 'q':
        case 'Q': {
            break;
        }
        default: {
            Usage();
            break;
        }
    }
}

char MediatorWatch::ShowSignalName() {
    SPR_LOG("\n");
    SPR_LOG("Input Signal Information: \n");
    SPR_LOG("----------------------------------------------------------------------------------------------------\n");
    SPR_LOG("- Input sig id: ");
    int sig = 0;
    InfraWatch::ReadIntFromUserInput(sig);
    SprMediatorInterface* pMediator = SprMediatorInterface::GetInstance();
    if (pMediator == nullptr) {
        SPR_LOG("- Mediator instance is nullptr\n");
        return -1;
    }

    SPR_LOG("- Signal %d -> %s\n", sig, pMediator->GetSigalName(sig).c_str());
    SPR_LOG("----------------------------------------------------------------------------------------------------\n");
    SPR_LOG("Press 'S' continue \n");
    return 0;
}

char MediatorWatch::ShowMQStatus() {
    std::vector<SMQueueDetails> mqAttrVec;
    SprMediatorInterface* pMediator = SprMediatorInterface::GetInstance();
    if (pMediator == nullptr) {
        SPR_LOG("Mediator instance is nullptr\n");
        return -1;
    }

    pMediator->GetAllMQStatus(mqAttrVec);

    InfraWatch::ClearScreen();
    SPR_LOG("                                   Show All Message Queues                                          \n");
    SPR_LOG("----------------------------------------------------------------------------------------------------\n");
    //          %6d  %7ld  %7ld  %7ld  %s  %6ld %7u %7u  %6u  %s
    SPR_LOG(" HANDLE  MNLIMIT  MNPUSED  MNCUSED  BLOCK    MLLIMIT MLPUSED MIDLAST  MTOTAL  QNAME\n");
    SPR_LOG("----------------------------------------------------------------------------------------------------\n");
    for (const auto& mqInfo : mqAttrVec) {
        SPR_LOG(" %6d  %7ld  %7d  %7ld  %s  %6ld %7d %7u  %6d  %s\n", mqInfo.handle, mqInfo.mqAttr.mq_maxmsg, mqInfo.usedPeak,
                    mqInfo.mqAttr.mq_curmsgs, (mqInfo.mqAttr.mq_flags & O_NONBLOCK) ? "NONBLOCK" : "BLOCK  ",
                    mqInfo.mqAttr.mq_msgsize, mqInfo.msgLenPeak, mqInfo.lastMsgID, mqInfo.msgTotal % 100000, mqInfo.mqName);
    }
    SPR_LOG("----------------------------------------------------------------------------------------------------\n");
    return 0;
}

char MediatorWatch::ShowFieldDetails() {
    SPR_LOG("\n");
    SPR_LOG("Field Descriptions:\n");
    SPR_LOG("----------------------------------------------------------------------------------------------------\n");
    SPR_LOG("- HANDLE : MQ handle identifier                            \n");
    SPR_LOG("- MNLIMIT: Message number limit                            \n");
    SPR_LOG("- MNPUSED: Message number using peak                       \n");
    SPR_LOG("- MNCUSED: Message number current used                     \n");
    SPR_LOG("- BLOCK  : Blocking mode (NONBLOCK/BLOCK)                  \n");
    SPR_LOG("- MLLIMIT: Message length limit (bytes)                    \n");
    SPR_LOG("- MLPUSED: Message length using peak                       \n");
    SPR_LOG("- MIDLAST: Last message ID                                 \n");
    SPR_LOG("- MTOTAL : Total num of processed messages                 \n");
    SPR_LOG("- QNAME  : Message queue name                              \n");
    SPR_LOG("----------------------------------------------------------------------------------------------------\n");
    return 0;
}
