/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : PowerManager.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2023/12/21
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <vector>
#include <algorithm>
#include "SprLog.h"
#include "SprDebugNode.h"
#include "PowerManager.h"
#include "SprEnumHelper.h"
#include "CommonErrorCodes.h"
#include "HwInterfaceHub.h"
#include "IHwPower.h"

using namespace std;
using namespace InternalDefs;

#define LOG_TAG "PowerM"

#define STANDBY_RESPONSE_TIMEOUT        2000
#define STANDBY_RESPONSE_TIMEOUT_TOTAL  6000
#define STANDBY_POLL_EVENT_400MS        400
#define STANDBY_ENTER_SLEEP_TIMEOUT     5000

vector <StateTransition <   EPowerLev1State,
                            EPowerLev2State,
                            ESprSigId,
                            PowerManager,
                            SprMsg> >
PowerManager::mStateTable = {
    // =============================================================
    // All States for SIG_ID_POWER_OBSERVER_REGISTER
    // =============================================================
    { LEV1_POWER_ANY, LEV2_POWER_ANY,
      SIG_ID_POWER_OBSERVER_REGISTER,
      &PowerManager::MsgRespondObserverRegister
    },

    // =============================================================
    // All States for SIG_ID_POWER_ON
    // =============================================================
    { LEV1_POWER_INIT, LEV2_POWER_ANY,
      SIG_ID_POWER_ON,
      &PowerManager::MsgRespondPowerOn
    },

    { LEV1_POWER_ACTIVE, LEV2_POWER_TO_STANDBY_ING,
      SIG_ID_POWER_ON,
      &PowerManager::MsgRespondPowerOn
    },

    { LEV1_POWER_STANDBY, LEV2_POWER_ANY,
      SIG_ID_POWER_ON,
      &PowerManager::MsgRespondPowerOn
    },

    { LEV1_POWER_SLEEP, LEV2_POWER_ANY,
      SIG_ID_POWER_ON,
      &PowerManager::MsgRespondPowerOn
    },

    { LEV1_POWER_ANY, LEV2_POWER_ANY,
      SIG_ID_POWER_ON,
      &PowerManager::MsgRespondUnexpectedState
    },

    // =============================================================
    // All States for SIG_ID_POWER_STARTUP_POLL_TIMER_EVENT
    // =============================================================
    { LEV1_POWER_ACTIVE, LEV2_POWER_ANY,
      SIG_ID_POWER_STARTUP_POLL_TIMER_EVENT,
      &PowerManager::MsgRespondStartupPollTimerEvent
    },

    { LEV1_POWER_ANY, LEV2_POWER_ANY,
      SIG_ID_POWER_STARTUP_POLL_TIMER_EVENT,
      &PowerManager::MsgRespondStartupPollTimerEventUnexpected
    },

    // =============================================================
    // All States for SIG_ID_POWER_OFF
    // =============================================================
    { LEV1_POWER_ACTIVE, LEV2_POWER_ANY,
      SIG_ID_POWER_OFF,
      &PowerManager::MsgRespondPowerOff
    },

    { LEV1_POWER_ANY, LEV2_POWER_ANY,
      SIG_ID_POWER_OFF,
      &PowerManager::MsgRespondUnexpectedState
    },

    // =============================================================
    // All States for SIG_ID_POWER_STANDBY_RESPONSE
    // =============================================================
    { LEV1_POWER_ACTIVE, LEV2_POWER_TO_STANDBY_ING,
      SIG_ID_POWER_PRE_STANDBY_RESPONSE,
      &PowerManager::MsgRespondPreStandbyResponse
    },

    { LEV1_POWER_ANY, LEV2_POWER_ANY,
      SIG_ID_POWER_PRE_STANDBY_RESPONSE,
      &PowerManager::MsgRespondUnexpectedState
    },

    // =============================================================
    // All States for SIG_ID_POWER_PRE_STANDBY_RESPONSE_TIMEOUT
    // =============================================================
    { LEV1_POWER_ACTIVE, LEV2_POWER_TO_STANDBY_ING,
      SIG_ID_POWER_PRE_STANDBY_RESPONSE_TIMEOUT,
      &PowerManager::MsgRespondPreStandbyResponseTimeout
    },

    { LEV1_POWER_ANY, LEV2_POWER_ANY,
      SIG_ID_POWER_PRE_STANDBY_RESPONSE_TIMEOUT,
      &PowerManager::MsgRespondPreStandbyResponseUnexpected
    },

    // =============================================================
    // All States for SIG_ID_POWER_STANDBY_POLL_TIMER_EVENT
    // =============================================================
    { LEV1_POWER_ACTIVE, LEV2_POWER_TO_STANDBY_ING,
      SIG_ID_POWER_STANDBY_POLL_TIMER_EVENT,
      &PowerManager::MsgRespondStandbyPollTimerEvent
    },

    { LEV1_POWER_ANY, LEV2_POWER_ANY,
      SIG_ID_POWER_STANDBY_POLL_TIMER_EVENT,
      &PowerManager::MsgRespondStandbyPollTimerEventUnexpected
    },

    // =============================================================
    // All States for SIG_ID_POWER_ENTER_SLEEP_TIMER_EVENT
    { LEV1_POWER_STANDBY, LEV2_POWER_ANY,
      SIG_ID_POWER_ENTER_SLEEP_TIMER_EVENT,
      &PowerManager::MsgRespondEnterSleepTimerEvent
    },

    { LEV1_POWER_ANY, LEV2_POWER_ANY,
      SIG_ID_POWER_ENTER_SLEEP_TIMER_EVENT,
      &PowerManager::MsgRespondUnexpectedState
    },

    // =============================================================
    // Default case for handling unexpected messages,
    // mandatory to denote end of message table.
    // =============================================================
    { LEV1_POWER_ANY, LEV2_POWER_ANY,
      SIG_ID_ANY,
      &PowerManager::MsgRespondUnexpectedMsg
    }
};

PowerManager::PowerManager()
                        : SprObserverWithMQueue(MODULE_POWERM, "PowerM"),
                            mPreStandbyResponseTimer(false),
                            mStandbyTimerCnt(0),
                            mCurNotifyStartupEvent(SIG_ID_ANY),
                            mCurNotifyStandbyEvent(SIG_ID_ANY),
                            mCurLev1State(LEV1_POWER_INIT),
                            mCurLev2State(LEV2_POWER_ANY),
                            mStartupType(STARTUP_BUTT),
                            mWakeupSourceType(WAKEUP_SOURCE_BUTT),
                            mStandbyReason(STANDBY_REASON_BUTT) {
}

PowerManager::~PowerManager() {
    UnregisterDebugFuncs();
}

int32_t PowerManager::Init() {
    RegisterDebugFuncs();
    HWPowerInit();
    return 0;
}

std::string PowerManager::GetLev1String(EPowerLev1State state) {
    #ifdef ENUM_OR_STRING
    #undef ENUM_OR_STRING
    #endif
    #define ENUM_OR_STRING(x) #x

    static std::vector<std::string> Lev1Strings = {
        POWER_LEV1_MACROS
    };

    return (Lev1Strings.size() > state) ? Lev1Strings[state] : "UNDEFINED";
}

std::string PowerManager::GetLev2String(EPowerLev2State state) {
    #ifdef ENUM_OR_STRING
    #undef ENUM_OR_STRING
    #endif
    #define ENUM_OR_STRING(x) #x

    static std::vector<std::string> Lev2Strings = {
        POWER_LEV2_MACROS
    };

    return (Lev2Strings.size() > state) ? Lev2Strings[state] : "UNDEFINED";
}

void PowerManager::SetLev1State(EPowerLev1State state) {
    SPR_LOGD("Lev1 state changed: %s -> %s\n",
        GetLev1String(mCurLev1State).c_str(), GetLev1String(state).c_str());

    mCurLev1State = state;
}

void PowerManager::SetLev2State(EPowerLev2State state) {
    SPR_LOGD("Lev2 state changed: %s -> %s\n",
        GetLev2String(mCurLev2State).c_str(), GetLev2String(state).c_str());

    mCurLev2State = state;
}

void PowerManager::HWPowerInit() {
    IHwPower *pHwPower = HwInterfaceHub::GetPower();
    if (!pHwPower) {
        SPR_LOGE("pHwPower is nullptr!\n");
        return;
    }

    SPR_LOGD("Init hardware!\n");
    pHwPower->RegisterWakeupSourceCallback([this](EHwWakeupSource source) {
        SPR_LOGD("Receive wakeup source: 0x%x\n", source);
        mWakeupSourceType = (EWakeupSourceType)source;
        SetLev1State(LEV1_POWER_ACTIVE);
        SetLev2State(LEV2_POWER_ANY);
    });

    pHwPower->RegisterWakeupEdgeCallback([this](EHwLpmEdge edge) {
        SPR_LOGD("Receive wakeup in edge: 0x%x\n", edge);
        if (edge == HW_LPM_EDGE_FALLING) {
            SPR_LOGD("Send poweroff (With reason: WakeupIn)\n");
            SprMsg msg(SIG_ID_POWER_ON);
            msg.SetI32Value(STANDBY_REASON_WAKEUPIN);
            SendMsg(msg);
        }
    });

    pHwPower->Init();
}

void PowerManager::HWPowerSetMode(int32_t mode) {
    IHwPower *pHwPower = HwInterfaceHub::GetPower();
    if (!pHwPower) {
        SPR_LOGE("pHwPower is nullptr!\n");
        return;
    }

    pHwPower->SetMode((EHwPowerMode)mode);
}

void PowerManager::DoBootBusiness() {
    SPR_LOGD("Do boot business!\n");
}

void PowerManager::DoResumeBusiness() {
    SPR_LOGD("Do resume business!\n");
}

void PowerManager::EnterActive() {
    SPR_LOGD("Enter active!\n");
    SetLev1State(LEV1_POWER_ACTIVE);
    SetLev2State(LEV2_POWER_ANY);
    NotifyAllWithStartup();

    // Post active event to external
    PostAEvent(POWER_MGR_ACTIVE);

    SPR_LOGD("Call hardware to active!\n");
    HWPowerSetMode(HW_POWER_ACTIVE);
}

void PowerManager::EnterStandby() {
    SPR_LOGD("Enter standby!\n");
    SetLev1State(LEV1_POWER_STANDBY);
    SetLev2State(LEV2_POWER_TO_SLEEP_ING);

    // Post standby event to external
    PostAEvent(POWER_MGR_STANDBY);

    // Enter sleep after 5s in standby state
    RegisterTimer(STANDBY_ENTER_SLEEP_TIMEOUT, STANDBY_ENTER_SLEEP_TIMEOUT, SIG_ID_POWER_ENTER_SLEEP_TIMER_EVENT, 1);

    SPR_LOGD("Call hardware to standby!\n");
    HWPowerSetMode(HW_POWER_STANDBY);
}

void PowerManager::EnterSleep() {
    SPR_LOGD("Enter sleep!\n");
    SetLev1State(LEV1_POWER_SLEEP);
    SetLev2State(LEV2_POWER_ANY);
    NotifyAllWithSleep();

    // Post sleep event to external
    PostAEvent(POWER_MGR_SLEEP);

    SPR_LOGD("Call hardware to sleep!\n");
    HWPowerSetMode(HW_POWER_SLEEP);
}

void PowerManager::NotifyAllWithStartup() {
    // Notify startup event with priority
    mCurNotifyStartupEvent = SIG_ID_POWER_STARTUP_HIGHEST - 1;
    RegisterTimer(0, STANDBY_POLL_EVENT_400MS, SIG_ID_POWER_STARTUP_POLL_TIMER_EVENT, 0);
}

void PowerManager::NotifyAllWithStandby() {
    // Notify stanby event with priority
    mCurNotifyStandbyEvent = SIG_ID_POWER_STANDBY_HIGHEST - 1;
    RegisterTimer(0, STANDBY_POLL_EVENT_400MS, SIG_ID_POWER_STANDBY_POLL_TIMER_EVENT, 0);
}

void PowerManager::NotifyAllWithSleep() {
    NotifyEvent(SIG_ID_SIGNAL_BUS_CLEAR_ALL);
    NotifyEvent(SIG_ID_POWER_SLEEP);
}

void PowerManager::NotifyEvent(uint32_t event) {
    SprMsg msg(event);
    NotifyAllObserver(msg);
    SPR_LOGD("Broadcast power event: %s\n", GetSigName(event));
}

void PowerManager::RegisterPostAEvent(AEventCbType cb) {
    mPostAEventCallback = cb;
}

void PowerManager::PostAEvent(uint32_t event, void* args, uint32_t size) {
    SPR_LOGI("Post event (%u)!\n", event);
    if (mPostAEventCallback) {
        mPostAEventCallback(event, args, size);
    }
}

InternalDefs::EPreStandbyAck PowerManager::CheckPreStandbyAcks() {
    bool hasRefuse = false;
    bool hasDelay = false;
    bool hasInvalid = false;

    for (const auto& item : mStandbyObservers) {
        switch (item.second.preStandbyAck) {
            case PRE_STANDBY_ACK_REFUSE:
                hasRefuse = true;
                break;
            case PRE_STANDBY_ACK_DELAY:
                hasDelay = true;
                break;
            case PRE_STANDBY_ACK_ALLOW:
                break;
            case PRE_STANDBY_ACK_BUTT:
            default:
                hasInvalid = true;
                break;
        }

        if (hasRefuse) {
            SPR_LOGD("%s standby state = %s!\n",
                GetSprModuleIDText((int32_t)(item.first)).c_str(),
                GetSprPreStandbyAckText(item.second.preStandbyAck).c_str());
            return PRE_STANDBY_ACK_REFUSE;
        }
    }

    if (hasDelay) {
        return PRE_STANDBY_ACK_DELAY;
    }

    if (hasInvalid) {
        return PRE_STANDBY_ACK_BUTT;
    }

    return PRE_STANDBY_ACK_ALLOW;
}

void PowerManager::ResetAllObserverPreStandbyAck() {
    for (auto& observer : mStandbyObservers) {
        observer.second.preStandbyAck = PRE_STANDBY_ACK_BUTT;
    }
}

/**
 * @brief Process SIG_ID_POWER_OBSERVER_REGISTER
 *
 * @param[in] msg
 * @return none
 */
void PowerManager::MsgRespondObserverRegister(const SprMsg& msg) {
    StandbyDetail detail;
    detail.preStandbyAck = PRE_STANDBY_ACK_BUTT;
    detail.priority = (EModuleBootPriority)msg.GetI32Value();
    mStandbyObservers[msg.GetFrom()] = detail;

    SPR_LOGD("Register observer: module = %s, priority = %d (%s)\n",
        GetSprModuleIDText(msg.GetFrom()).c_str(),
        msg.GetI32Value(), GetSprModuleBootPriorityText(detail.priority).c_str());
}

/**
 * @brief Process SIG_ID_POWER_ON
 *
 * @param[in] msg
 * @return none
 */
void PowerManager::MsgRespondPowerOn(const SprMsg& msg) {
    if (mCurLev1State == LEV1_POWER_ACTIVE && mCurLev2State == LEV2_POWER_TO_STANDBY_ING) {
        mPreStandbyResponseTimer = false;
        ResetAllObserverPreStandbyAck();
    }

    mStartupType = (EStartupType)msg.GetI32Value();
    mWakeupSourceType = (EWakeupSourceType)msg.GetU32Value();
    SPR_LOGD("Receive power on, type = 0x%x (%s), source = 0x%x (%s)!\n",
            mStartupType, GetStartupTypeText(mStartupType).c_str(),
            mWakeupSourceType, GetWakeupSourceTypeText(mWakeupSourceType).c_str());

    if (mStartupType == STARTUP_COLD_BOOT) {
        DoBootBusiness();
    } else {
        DoResumeBusiness();
    }

    EnterActive();
}

/**
 * @brief Process SIG_ID_POWER_STARTUP_POLL_TIMER_EVENT
 *
 * @param[in] msg
 * @return none
 */
void PowerManager::MsgRespondStartupPollTimerEvent(const SprMsg& msg) {
    // Why mCurNotifyStartupEvent++ first, then send event:
    // When dump mCurNotifyStartupEvent, the value is the same as the event to be sent.
    mCurNotifyStartupEvent++;

    // Finish all priority startup events
    if (mCurNotifyStartupEvent > SIG_ID_POWER_STARTUP_LOWEST) {
        SPR_LOGD("Send all startup events finished!\n");
        UnregisterTimer(SIG_ID_POWER_STARTUP_POLL_TIMER_EVENT);
        return;
    }

    SPR_LOGD("Send startup event: %s\n", GetSigName(mCurNotifyStartupEvent));
    SprMsg msgEvent(mCurNotifyStartupEvent);
    msgEvent.SetI32Value(mStartupType);
    NotifyAllObserver(msgEvent);
}

/**
 * @brief Process unexpected SIG_ID_POWER_STARTUP_POLL_TIMER_EVENT
 *
 * @param[in] msg
 * @return none
 */
void PowerManager::MsgRespondStartupPollTimerEventUnexpected(const SprMsg& msg) {
    SPR_LOGD("Unregister %s on <Lev1: %s, Lev2: %s>\n",
        GetSigName(msg.GetMsgId()), GetLev1String(mCurLev1State).c_str(), GetLev2String(mCurLev2State).c_str());
    UnregisterTimer(SIG_ID_POWER_STARTUP_POLL_TIMER_EVENT);
}

/**
 * @brief Process SIG_ID_POWER_OFF
 *
 * @param[in] msg
 * @return none
 */
void PowerManager::MsgRespondPowerOff(const SprMsg& msg) {
    // 1. Send SIG_ID_POWER_PRE_STANDBY_REQUEST to all modules
    // 2. Wait SIG_ID_POWER_STANDBY_RESPONSE from all modules with stanby allowed in 2s timeout
    // 3. Receive SIG_ID_POWER_STANDBY_RESPONSE
    //    If refuse from some modules, unregister timer, not standby and over
    //    If delay from some modules, resend SIG_ID_POWER_PRE_STANDBY_REQUEST on 2s timeout
    //    If all modules are allowed to standby, unregister timer, send SIG_ID_POWER_STANDBY to
    //       all modules with priority
    // 4. If not received refuse and 6s timeout, unregister timer, send SIG_ID_POWER_STANDBY to
    //       all modules with priority
    // 5. After enter standby in n sec timeout, send SIG_ID_POWER_SLEEP to all modules
    mStandbyReason = (EStandbyReasonType)msg.GetI32Value();
    SPR_LOGD("Receive power off, reason = 0x%x (%s)!\n",
              mStandbyReason, GetStandbyReasonTypeText(mStandbyReason).c_str());

    mStandbyTimerCnt = 0;
    mPreStandbyResponseTimer = true;
    ResetAllObserverPreStandbyAck();
    SetLev2State(LEV2_POWER_TO_STANDBY_ING);
    NotifyEvent(SIG_ID_POWER_PRE_STANDBY_REQUEST);
    RegisterTimer(0, STANDBY_RESPONSE_TIMEOUT, SIG_ID_POWER_PRE_STANDBY_RESPONSE_TIMEOUT, 0);
}

/**
 * @brief Process SIG_ID_POWER_PRE_STANDBY_RESPONSE
 *
 * @param[in] msg
 * @return none
 */
void PowerManager::MsgRespondPreStandbyResponse(const SprMsg& msg) {
    const uint32_t moduleID = msg.GetFrom();
    const int32_t ack = msg.GetI32Value();
    const string ackText = GetSprPreStandbyAckText(ack);
    const string moduleIDText = GetSprModuleIDText(moduleID);
    SPR_LOGD("Receive %s from %s!\n", ackText.c_str(), moduleIDText.c_str());

    auto observer = mStandbyObservers.find(moduleID);
    if (observer == mStandbyObservers.end()) {
        SPR_LOGW("Ignore observer: %s\n", moduleIDText.c_str());
        return;
    }

    bool unregisterTimer = false;
    switch (ack) {
        case PRE_STANDBY_ACK_ALLOW:
            SPR_LOGD("Allow standby from %s!\n", moduleIDText.c_str());
            observer->second.preStandbyAck = PRE_STANDBY_ACK_ALLOW;
            if (CheckPreStandbyAcks() == PRE_STANDBY_ACK_ALLOW) {
                SPR_LOGD("All observers allow to standby!\n");
                unregisterTimer = true;
                NotifyAllWithStandby();
            }
            break;
        case PRE_STANDBY_ACK_REFUSE:
            SPR_LOGD("Refuse standby from %s!\n", moduleIDText.c_str());
            unregisterTimer = true;
            SetLev2State(LEV2_POWER_ANY);
            observer->second.preStandbyAck = PRE_STANDBY_ACK_REFUSE;
            SendEventToMonitor(ERR_POWERM_REFUSE_STANDBY, "Refuse standby (from " + moduleIDText + ")");
            break;
        case PRE_STANDBY_ACK_DELAY:
            SPR_LOGD("Delay standby from %s!\n", moduleIDText.c_str());
            observer->second.preStandbyAck = PRE_STANDBY_ACK_DELAY;
            SendEventToMonitor(ERR_POWERM_DELAY_STANDBY, "Delay standby (from " + moduleIDText + ")");
            break;
        default:
            SPR_LOGE("Invalid ack %d from %s!\n", ack, moduleIDText.c_str());
            return;
    }

    // Unregister timer, when all modules are allowed to standby or
    // some modules refuse standby
    if (unregisterTimer) {
        mPreStandbyResponseTimer = false;
        UnregisterTimer(SIG_ID_POWER_PRE_STANDBY_RESPONSE_TIMEOUT);
    }
}

/**
 * @brief Process SIG_ID_POWER_PRE_STANDBY_RESPONSE_TIMEOUT
 *
 * @param[in] msg
 * @return none
 */
void PowerManager::MsgRespondPreStandbyResponseTimeout(const SprMsg& msg) {
    // 1. Request all observers to see if they are allowed to standby
    const auto standbyAckResult = CheckPreStandbyAcks();
    int32_t elapsedTimeout = mStandbyTimerCnt * STANDBY_RESPONSE_TIMEOUT;
    if (standbyAckResult != PRE_STANDBY_ACK_ALLOW &&
        elapsedTimeout <= STANDBY_RESPONSE_TIMEOUT_TOTAL) {
        mStandbyTimerCnt++;
        SPR_LOGD("Send SIG_ID_POWER_PRE_STANDBY_REQUEST [%d %dms], current result = %s\n",
            mStandbyTimerCnt, STANDBY_RESPONSE_TIMEOUT, GetSprPreStandbyAckText(standbyAckResult).c_str());

        NotifyEvent(SIG_ID_POWER_PRE_STANDBY_REQUEST);
        return;
    }

    // 2. If the response timeout reaches the configured total, start standby
    SPR_LOGD("Total timeout over %dms, do standby business\n", elapsedTimeout);
    NotifyAllWithStandby();
    mPreStandbyResponseTimer = false;
    UnregisterTimer(SIG_ID_POWER_PRE_STANDBY_RESPONSE_TIMEOUT);
}

/**
 * @brief Process unexpected SIG_ID_POWER_PRE_STANDBY_RESPONSE
 *
 * @param[in] msg
 * @return none
 */
void PowerManager::MsgRespondPreStandbyResponseUnexpected(const SprMsg& msg) {
    SPR_LOGD("Unregister %s on <Lev1: %s, Lev2: %s>\n",
        GetSigName(msg.GetMsgId()), GetLev1String(mCurLev1State).c_str(), GetLev2String(mCurLev2State).c_str());
    UnregisterTimer(SIG_ID_POWER_PRE_STANDBY_RESPONSE_TIMEOUT);
}

/**
 * @brief Process SIG_ID_POWER_STANDBY_POLL_TIMER_EVENT
 *
 * @param[in] msg
 * @return none
 */
void PowerManager::MsgRespondStandbyPollTimerEvent(const SprMsg& msg) {
    // Why mCurNotifyStandbyEvent++ first, then send event:
    // When dump mCurNotifyStandbyEvent, the value is the same as the event to be sent.
    mCurNotifyStandbyEvent++;

    // Finish all priority standby events
    if (mCurNotifyStandbyEvent > SIG_ID_POWER_STANDBY_LOWEST) {
        SPR_LOGD("Enter standby after send all standby events!\n");
        EnterStandby();
        return;
    }

    SPR_LOGD("Send standby event: %s\n", GetSigName(mCurNotifyStandbyEvent));
    SprMsg msgEvent(mCurNotifyStandbyEvent);
    NotifyAllObserver(msgEvent);
}

/**
 * @brief Process SIG_ID_POWER_STANDBY_POLL_TIMER_EVENT
 *
 * @param[in] msg
 * @return none
 */
void PowerManager::MsgRespondStandbyPollTimerEventUnexpected(const SprMsg& msg) {
    SPR_LOGD("Unregister %s on <Lev1: %s Lev2: %s>", GetSigName(msg.GetMsgId()),
        GetLev1String(mCurLev1State).c_str(), GetLev2String(mCurLev2State).c_str());
    UnregisterTimer(SIG_ID_POWER_STANDBY_POLL_TIMER_EVENT);
}

/**
 * @brief Process SIG_ID_POWER_ENTER_SLEEP_TIMER_EVENT
 *
 * @param msg
 */
void PowerManager::MsgRespondEnterSleepTimerEvent(const SprMsg& msg) {
    EnterSleep();
}

/**
 * @brief Process
 *
 * @param[in] msg
 * @return none
 */
void PowerManager::MsgRespondUnexpectedState(const SprMsg& msg) {
    SPR_LOGW("Unexpected state: msg = %s on %s\n",
        GetSigName(msg.GetMsgId()), GetLev1String(mCurLev1State).c_str());
}

/**
 * @brief Process
 *
 * @param[in] msg
 * @return none
 */
void PowerManager::MsgRespondUnexpectedMsg(const SprMsg& msg) {
    SPR_LOGW("Unexpected msg: msg = %s on %s\n",
                GetSigName(msg.GetMsgId()), GetLev1String(mCurLev1State).c_str());
}

int32_t PowerManager::ProcessMsg(const SprMsg& msg) {
    // SPR_LOGD("Recv msg: %s on %s\n", GetSigName(msg.GetMsgId()), GetLev1String(mCurLev1State).c_str());
    auto stateEntry = std::find_if(mStateTable.begin(), mStateTable.end(),
        [this, &msg](const StateTransitionType& entry) {
            return ((entry.lev1State  == mCurLev1State  || entry.lev1State  == LEV1_POWER_ANY) &&
                    (entry.lev2State  == mCurLev2State  || entry.lev2State  == LEV2_POWER_ANY) &&
                    (entry.sigId      == msg.GetMsgId() || entry.sigId      == SIG_ID_ANY) );
        });

    if (stateEntry != mStateTable.end()) {
        (this->*(stateEntry->callback))(msg);
    }

    return 0;
}

void PowerManager::RegisterDebugFuncs() {
    SprDebugNode* p = SprDebugNode::GetInstance();
    if (!p) {
        SPR_LOGE("p is nullptr!\n");
        return;
    }

    p->RegisterCmd(mModuleName, "PowerOn",          "Send power on",        std::bind(&PowerManager::DebugSendPowerOn,   this, std::placeholders::_1));
    p->RegisterCmd(mModuleName, "PowerOff",         "Send power off",       std::bind(&PowerManager::DebugSendPowerOff,  this, std::placeholders::_1));
    p->RegisterCmd(mModuleName, "DumpCurState",     "Dump current state",   std::bind(&PowerManager::DebugDumpCurState,  this, std::placeholders::_1));
    p->RegisterCmd(mModuleName, "DumpObservers",    "Dump observers",       std::bind(&PowerManager::DebugDumpObservers, this, std::placeholders::_1));
}

void PowerManager::UnregisterDebugFuncs() {
    SprDebugNode* p = SprDebugNode::GetInstance();
    if (!p) {
        SPR_LOGE("p is nullptr!\n");
        return;
    }

    SPR_LOGD("Unregister %s all debug funcs\n", mModuleName.c_str());
    p->UnregisterCmd(mModuleName);
}

void PowerManager::DebugSendPowerOn(const std::vector<std::string>& args) {
    SprMsg msg(SIG_ID_POWER_ON);
    msg.SetI32Value(STARTUP_WARM_BOOT);
    msg.SetU32Value(WAKEUP_SOURCE_USER);
    SendMsg(msg);
}

void PowerManager::DebugSendPowerOff(const std::vector<std::string>& args) {
    SprMsg msg(SIG_ID_POWER_OFF);
    msg.SetI32Value(STANDBY_REASON_USER);
    SendMsg(msg);
}

void PowerManager::DebugDumpCurState(const std::vector<std::string>& args) {
    SPR_LOGI("mCurLev1State    : %s\n", GetLev1String(mCurLev1State).c_str());
    SPR_LOGI("mCurLev2State    : %s\n", GetLev2String(mCurLev2State).c_str());
    SPR_LOGI("mStartupType     : %s\n", GetStartupTypeText(mStartupType).c_str());
    SPR_LOGI("mWakeupSourceType: %s\n", GetWakeupSourceTypeText(mWakeupSourceType).c_str());
    SPR_LOGI("mStandbyReason   : %s\n", GetStandbyReasonTypeText(mStandbyReason).c_str());
}

void PowerManager::DebugDumpObservers(const std::vector<std::string>& args) {
    SPR_LOGI("                   Show  Observers Details (%02d)                                              \n", mStandbyObservers.size());
    SPR_LOGI("-----------------------------------------------------------------------------------------------\n");
    SPR_LOGI("  ID  PRIORITY               ACK                     MODULE                                    \n");
    SPR_LOGI("-----------------------------------------------------------------------------------------------\n");

    for (auto& observer : mStandbyObservers) {
        const uint32_t& id = observer.first;
        const StandbyDetail& detail = observer.second;
        SPR_LOGI("  %02d  %-21s  %-22s  %s\n", id,
            GetSprModuleBootPriorityText(detail.priority).c_str(),
            GetSprPreStandbyAckText(detail.preStandbyAck).c_str(),
            GetSprModuleIDText(id).c_str());
    }
}
