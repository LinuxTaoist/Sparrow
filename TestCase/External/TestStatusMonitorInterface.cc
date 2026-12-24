/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2026  <dx_65535@163.com>.
 *
 *  @file       : TestStatusMonitorInterface.cc
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : External tests for StatusMonitorInterface.
 *  @date       : 2026/12/07
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <fcntl.h>
#include <vector>
#include <ctime>
#include <cstring>
#include <thread>
#include <atomic>
#include <cstdint>
#include <sys/wait.h>
#include <unistd.h>
#include "CommonErrorCodes.h"
#include "StatusMonitorInterface.h"
#include "gtest/gtest.h"

namespace {
int64_t GetMonotonicMs() {
    struct timespec ts = {};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<int64_t>(ts.tv_sec) * 1000 + static_cast<int64_t>(ts.tv_nsec) / 1000000;
}

bool SendStatusDebugCommand(const char* command) {
    const int32_t fd = open("/tmp/statusmonitorsrv", O_WRONLY | O_NONBLOCK);
    if (fd < 0) {
        return false;
    }

    const size_t commandSize = std::strlen(command);
    const ssize_t writeSize = write(fd, command, commandSize);
    const int32_t closeRet = close(fd);
    return writeSize == static_cast<ssize_t>(commandSize) && closeRet == 0;
}
}

class External_StatusMonitorInterface : public ::testing::Test {
protected:
    void SetUp() override {
        mApi = StatusMonitorInterface::GetInstance();
        ASSERT_NE(mApi, nullptr);
        mApi->Deinit();
    }

    void TearDown() override {
        if (mApi != nullptr) {
            mApi->Deinit();
        }
    }

    StatusMonitorInterface* mApi = nullptr;
};

// 用例说明：单例与生命周期操作可重复执行，保证接入方频繁启停时稳定。
TEST_F(External_StatusMonitorInterface, SingletonAndLifecycleStability) {
    StatusMonitorInterface* instance1 = StatusMonitorInterface::GetInstance();
    StatusMonitorInterface* instance2 = StatusMonitorInterface::GetInstance();
    ASSERT_NE(instance1, nullptr);
    ASSERT_NE(instance2, nullptr);
    EXPECT_EQ(instance1, instance2);

    EXPECT_EQ(mApi->Deinit(), 0);

    int initRet = mApi->Init();
    ASSERT_TRUE(initRet == 0 || initRet == -1);
    if (initRet == 0) {
        EXPECT_EQ(mApi->Init(), 0);
    }

    EXPECT_EQ(mApi->Deinit(), 0);
    EXPECT_EQ(mApi->Deinit(), 0);
}

// 用例说明：服务未连接时，事件查询接口返回失败，避免业务误判正常数据。
TEST_F(External_StatusMonitorInterface, ReturnsErrorWhenServiceUnavailable) {
    mApi->Deinit();

    std::vector<StatusEvent> events;
    EXPECT_EQ(mApi->GetAllEvents(events), -1);
    EXPECT_EQ(mApi->GetEvent(events), -1);
}

// 用例说明：全量查询和筛选查询接口可用，且筛选结果满足过滤条件。
TEST_F(External_StatusMonitorInterface, QueryAllAndFilterEvents) {
    if (mApi->Init() != 0) {
        GTEST_SKIP() << "StatusMonitor service unavailable in current environment.";
    }

    std::vector<StatusEvent> allEvents;
    allEvents.push_back(StatusEvent(-2026, 0, -1, "stale_event"));
    ASSERT_EQ(mApi->GetAllEvents(allEvents), 0);
    for (size_t i = 0; i < allEvents.size(); ++i) {
        EXPECT_NE(allEvents[i].sText, "stale_event");
    }

    std::vector<StatusEvent> filteredByDefault;
    filteredByDefault.push_back(StatusEvent(-2026, 0, -1, "stale_event"));
    ASSERT_EQ(mApi->GetEvent(filteredByDefault), 0);

    for (size_t i = 0; i < filteredByDefault.size(); ++i) {
        EXPECT_NE(filteredByDefault[i].sTime, static_cast<time_t>(0));
        EXPECT_NE(filteredByDefault[i].sText, "stale_event");
    }

    if (!allEvents.empty()) {
        const int32_t targetModule = allEvents[0].sModuleID;
        const int32_t targetCode = allEvents[0].sErrorCode;
        std::vector<StatusEvent> filteredByModuleAndCode;
        ASSERT_EQ(mApi->GetEvent(filteredByModuleAndCode, targetModule, ERR_EVENT_LEVEL_UNKNOWN, targetCode), 0);
        for (size_t i = 0; i < filteredByModuleAndCode.size(); ++i) {
            EXPECT_EQ(filteredByModuleAndCode[i].sModuleID, targetModule);
            EXPECT_EQ(filteredByModuleAndCode[i].sErrorCode, targetCode);
        }
    }
}

// 用例说明：通过服务已有调试入口产生状态事件，验证公开接口完整解码并按模块和错误码筛选。
TEST_F(External_StatusMonitorInterface, QueryInjectedEventFieldsAndFilters) {
    if (mApi->Init() != 0) {
        GTEST_SKIP() << "StatusMonitor service unavailable in current environment.";
    }

    std::vector<StatusEvent> events;
    ASSERT_EQ(mApi->GetAllEvents(events), 0);
    size_t previousCount = 0;
    for (size_t i = 0; i < events.size(); ++i) {
        if (events[i].sErrorCode == ERR_GENERAL_ERROR && events[i].sText == "For test") {
            ++previousCount;
        }
    }

    ASSERT_TRUE(SendStatusDebugCommand("AddStatusEvent\n"));
    const int64_t deadlineMs = GetMonotonicMs() + 3000;
    StatusEvent injectedEvent;
    bool found = false;
    while (GetMonotonicMs() < deadlineMs) {
        ASSERT_EQ(mApi->GetAllEvents(events), 0);
        size_t currentCount = 0;
        for (size_t i = 0; i < events.size(); ++i) {
            if (events[i].sErrorCode == ERR_GENERAL_ERROR && events[i].sText == "For test") {
                ++currentCount;
                injectedEvent = events[i];
            }
        }
        if (currentCount > previousCount) {
            found = true;
            break;
        }
        usleep(1000);
    }

    ASSERT_TRUE(found);
    EXPECT_NE(injectedEvent.sModuleID, 0);
    EXPECT_NE(injectedEvent.sTime, static_cast<time_t>(0));

    std::vector<StatusEvent> filtered;
    ASSERT_EQ(mApi->GetEvent(filtered, injectedEvent.sModuleID,
                             ERR_EVENT_LEVEL_UNKNOWN, ERR_GENERAL_ERROR), 0);
    bool filteredEventFound = false;
    for (size_t i = 0; i < filtered.size(); ++i) {
        if (filtered[i].sModuleID == injectedEvent.sModuleID &&
            filtered[i].sErrorCode == ERR_GENERAL_ERROR && filtered[i].sText == "For test") {
            filteredEventFound = true;
        }
    }
    EXPECT_TRUE(filteredEventFound);
}

// 用例说明：高频查询场景下接口稳定，不出现随机失败或返回异常结构。
TEST_F(External_StatusMonitorInterface, RepeatedQueryStability) {
    if (mApi->Init() != 0) {
        GTEST_SKIP() << "StatusMonitor service unavailable in current environment.";
    }

    for (int32_t i = 0; i < 30; ++i) {
        std::vector<StatusEvent> events;
        EXPECT_EQ(mApi->GetAllEvents(events), 0);

        std::vector<StatusEvent> filteredEvents;
        EXPECT_EQ(mApi->GetEvent(filteredEvents, 0, ERR_EVENT_LEVEL_UNKNOWN, ERR_GENERAL_SUCCESS), 0);
    }
}

// 用例说明：服务不可用时查询接口应快速失败，防止状态查询线程长期阻塞。
TEST_F(External_StatusMonitorInterface, NoServiceCallsReturnQuickly) {
    mApi->Deinit();
    const int64_t maxSingleCallMs = 200;

    for (int32_t i = 0; i < 20; ++i) {
        std::vector<StatusEvent> events;

        int64_t startMs = GetMonotonicMs();
        EXPECT_EQ(mApi->GetAllEvents(events), -1);
        EXPECT_LT(GetMonotonicMs() - startMs, maxSingleCallMs);

        startMs = GetMonotonicMs();
        EXPECT_EQ(mApi->GetEvent(events), -1);
        EXPECT_LT(GetMonotonicMs() - startMs, maxSingleCallMs);
    }
}

// 用例说明：复杂筛选场景长期运行保持稳定，且每轮调用耗时受控。
TEST_F(External_StatusMonitorInterface, LongRunMixedFilterQueriesStability) {
    if (mApi->Init() != 0) {
        GTEST_SKIP() << "StatusMonitor service unavailable in current environment.";
    }

    const int64_t maxRoundMs = 3000;
    for (int32_t i = 0; i < 80; ++i) {
        int64_t startMs = GetMonotonicMs();
        std::vector<StatusEvent> events;
        ASSERT_EQ(mApi->GetAllEvents(events), 0);

        std::vector<StatusEvent> filteredByAll;
        ASSERT_EQ(mApi->GetEvent(filteredByAll, 0, ERR_EVENT_LEVEL_UNKNOWN, ERR_GENERAL_SUCCESS), 0);

        std::vector<StatusEvent> filteredByWarn;
        ASSERT_EQ(mApi->GetEvent(filteredByWarn, 0, ERR_EVENT_LEVEL_WARNNING, ERR_GENERAL_SUCCESS), 0);

        if (!events.empty()) {
            std::vector<StatusEvent> byModule;
            ASSERT_EQ(mApi->GetEvent(byModule, events[0].sModuleID, ERR_EVENT_LEVEL_UNKNOWN, ERR_GENERAL_SUCCESS), 0);
        }

        EXPECT_LT(GetMonotonicMs() - startMs, maxRoundMs);
    }
}

// 用例说明：同一进程多线程并发查询状态事件，接口应稳定且不出现阻塞卡死。
TEST_F(External_StatusMonitorInterface, MultiThreadedQueryStability) {
    if (mApi->Init() != 0) {
        GTEST_SKIP() << "StatusMonitor service unavailable in current environment.";
    }

    const int32_t threadCount = 6;
    const int32_t roundsPerThread = 30;
    std::atomic<int32_t> failures(0);
    std::vector<std::thread> threads;

    for (int32_t t = 0; t < threadCount; ++t) {
        threads.emplace_back([this, roundsPerThread, &failures]() {
            for (int32_t i = 0; i < roundsPerThread; ++i) {
                std::vector<StatusEvent> events;
                if (mApi->GetAllEvents(events) != 0) {
                    ++failures;
                }

                std::vector<StatusEvent> filtered;
                if (mApi->GetEvent(filtered, 0, ERR_EVENT_LEVEL_UNKNOWN, ERR_GENERAL_SUCCESS) != 0) {
                    ++failures;
                }
            }
        });
    }

    for (size_t i = 0; i < threads.size(); ++i) {
        threads[i].join();
    }

    EXPECT_EQ(failures.load(), 0);
}

// 用例说明：多进程并发查询状态事件，接口行为应稳定且对用户保持一致。
TEST_F(External_StatusMonitorInterface, MultiProcessQueryStability) {
    if (mApi->Init() != 0) {
        GTEST_SKIP() << "StatusMonitor service unavailable in current environment.";
    }
    ASSERT_EQ(mApi->Deinit(), 0);

    const int32_t childCount = 3;
    std::vector<pid_t> children;
    children.reserve(childCount);

    for (int32_t i = 0; i < childCount; ++i) {
        pid_t pid = fork();
        if (pid == 0) {
            StatusMonitorInterface* api = StatusMonitorInterface::GetInstance();
            if (api == nullptr) {
                _exit(41);
            }
            if (api->Init() != 0) {
                _exit(42);
            }

            for (int32_t r = 0; r < 20; ++r) {
                std::vector<StatusEvent> events;
                if (api->GetAllEvents(events) != 0) {
                    _exit(43);
                }

                std::vector<StatusEvent> filtered;
                if (api->GetEvent(filtered, 0, ERR_EVENT_LEVEL_UNKNOWN, ERR_GENERAL_SUCCESS) != 0) {
                    _exit(44);
                }
            }

            if (api->Deinit() != 0) {
                _exit(45);
            }
            _exit(0);
        }

        ASSERT_GT(pid, 0);
        children.push_back(pid);
    }

    for (size_t i = 0; i < children.size(); ++i) {
        int status = 0;
        ASSERT_EQ(waitpid(children[i], &status, 0), children[i]);
        ASSERT_TRUE(WIFEXITED(status));
        EXPECT_EQ(WEXITSTATUS(status), 0);
    }

    EXPECT_EQ(mApi->Init(), 0);
}

// 用例说明：筛选条件组合矩阵覆盖边界与常用值，验证黑盒查询在复杂组合下仍稳定可用。
TEST_F(External_StatusMonitorInterface, FilterCombinationRobustness) {
    if (mApi->Init() != 0) {
        GTEST_SKIP() << "StatusMonitor service unavailable in current environment.";
    }

    std::vector<StatusEvent> seedEvents;
    ASSERT_EQ(mApi->GetAllEvents(seedEvents), 0);

    std::vector<int32_t> moduleCandidates = {0, -1, INT32_MAX};
    std::vector<int32_t> codeCandidates = {ERR_GENERAL_SUCCESS, -1, INT32_MIN + 1};
    if (!seedEvents.empty()) {
        moduleCandidates.push_back(seedEvents[0].sModuleID);
        codeCandidates.push_back(seedEvents[0].sErrorCode);
    }

    std::vector<int32_t> levelCandidates = {
        ERR_EVENT_LEVEL_UNKNOWN,
        ERR_EVENT_LEVEL_CRITICAL,
        ERR_EVENT_LEVEL_ERROR,
        ERR_EVENT_LEVEL_WARNNING,
        ERR_EVENT_LEVEL_INFO,
        ERR_EVENT_LEVEL_BUTT
    };

    const int64_t maxCallMs = 3000;
    for (size_t mi = 0; mi < moduleCandidates.size(); ++mi) {
        for (size_t li = 0; li < levelCandidates.size(); ++li) {
            for (size_t ci = 0; ci < codeCandidates.size(); ++ci) {
                std::vector<StatusEvent> events;
                int64_t startMs = GetMonotonicMs();
                int32_t ret = mApi->GetEvent(events, moduleCandidates[mi], levelCandidates[li], codeCandidates[ci]);
                EXPECT_EQ(ret, 0);
                EXPECT_LT(GetMonotonicMs() - startMs, maxCallMs);

                if (ret == 0 && moduleCandidates[mi] != 0) {
                    for (size_t i = 0; i < events.size(); ++i) {
                        EXPECT_EQ(events[i].sModuleID, moduleCandidates[mi]);
                    }
                }
                if (ret == 0 && codeCandidates[ci] != ERR_GENERAL_SUCCESS) {
                    for (size_t i = 0; i < events.size(); ++i) {
                        EXPECT_EQ(events[i].sErrorCode, codeCandidates[ci]);
                    }
                }
            }
        }
    }
}
