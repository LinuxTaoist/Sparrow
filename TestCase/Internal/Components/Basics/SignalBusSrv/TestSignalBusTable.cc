/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2026  <dx_65535@163.com>.
 *
 *  @file       : TestSignalBusTable.cc
 *  @brief      : Internal tests for SignalBusTable subscriptions.
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <algorithm>
#include <string>
#include <vector>
#include "SignalBusTable.h"
#include "gtest/gtest.h"

class Internal_SignalBusTable : public ::testing::Test {
protected:
    void ExpectUpdate(const std::string& key,
                      const std::string& channel,
                      uint8_t value,
                      std::vector<uint64_t> expected) {
        bool isChanged = false;
        ASSERT_EQ(mTable.SetSignal(key, {value}, isChanged, channel), 0);

        std::vector<uint64_t> subscribers;
        ASSERT_EQ(mTable.MatchNotifySubscribers(key, channel, isChanged, subscribers), 0);
        std::sort(subscribers.begin(), subscribers.end());
        std::sort(expected.begin(), expected.end());
        EXPECT_EQ(subscribers, expected) << "channel=" << channel << " key=" << key;
    }

    SignalBusTable mTable;
};

// 用例说明：按 key 删除时，同时删除该 key 的全局规则和各 channel 的精确规则。
TEST_F(Internal_SignalBusTable, DeleteKeyAcrossChannels) {
    std::vector<SignalBusTable::SSignalValue> snapshots;
    uint64_t id = 0;
    ASSERT_EQ(mTable.SubscribeSignals({"speed", "rpm"}, {}, NOTIFY_TRIGGER_UPDATE, false, id, snapshots), 0);
    size_t count = 0;
    ASSERT_EQ(mTable.AddSubscribeSignals(id, {{"speed", "vehicle"}}, NOTIFY_TRIGGER_UPDATE, false, count, snapshots), 0);
    EXPECT_EQ(count, 1U);

    ExpectUpdate("speed", "vehicle", 1, {id});
    ExpectUpdate("speed", "engine", 1, {id});
    ExpectUpdate("speed", "", 1, {id});
    ExpectUpdate("rpm", "vehicle", 1, {id});

    ASSERT_EQ(mTable.DelSubscribeSignals(id, {{"speed", ""}}, count), 0);
    EXPECT_EQ(count, 2U);
    ExpectUpdate("speed", "vehicle", 2, {});
    ExpectUpdate("speed", "engine", 2, {});
    ExpectUpdate("speed", "", 2, {});
    ExpectUpdate("rpm", "vehicle", 2, {id});
}

// 用例说明：按 channel 删除全部 key，重新添加后可恢复，批量删除不影响其他 channel。
TEST_F(Internal_SignalBusTable, DeleteAndRestoreChannels) {
    std::vector<SignalBusTable::SSignalValue> snapshots;
    uint64_t id = 0;
    ASSERT_EQ(mTable.SubscribeSignals({}, {"vehicle", "engine", "other"}, NOTIFY_TRIGGER_UPDATE, false, id, snapshots), 0);
    ExpectUpdate("speed", "vehicle", 1, {id});
    ExpectUpdate("rpm", "vehicle", 1, {id});
    ExpectUpdate("speed", "engine", 1, {id});
    ExpectUpdate("speed", "", 1, {});

    size_t count = 0;
    ASSERT_EQ(mTable.DelSubscribeSignals(id, {{"", "vehicle"}}, count), 0);
    EXPECT_EQ(count, 1U);
    ExpectUpdate("speed", "vehicle", 2, {});
    ExpectUpdate("rpm", "vehicle", 2, {});
    ExpectUpdate("speed", "engine", 2, {id});

    ASSERT_EQ(mTable.AddSubscribeSignals(id, {{"", "vehicle"}}, NOTIFY_TRIGGER_UPDATE, false, count, snapshots), 0);
    EXPECT_EQ(count, 1U);
    ExpectUpdate("speed", "vehicle", 3, {id});
    ASSERT_EQ(mTable.DelSubscribeSignals(id, {{"", "vehicle"}, {"", "engine"}}, count), 0);
    EXPECT_EQ(count, 2U);
    ExpectUpdate("speed", "vehicle", 4, {});
    ExpectUpdate("speed", "engine", 4, {});
    ExpectUpdate("speed", "other", 1, {id});
}

// 用例说明：key 和 channel 同时指定时只删除精确组合，不影响其他组合或订阅者。
TEST_F(Internal_SignalBusTable, DeleteExactChannelKey) {
    std::vector<SignalBusTable::SSignalValue> snapshots;
    uint64_t id = 0;
    uint64_t otherId = 0;
    ASSERT_EQ(mTable.SubscribeSignals({"speed", "rpm"}, {"vehicle", "engine"},
                                      NOTIFY_TRIGGER_UPDATE, false, id, snapshots), 0);
    ASSERT_EQ(mTable.SubscribeSignals({"speed"}, {}, NOTIFY_TRIGGER_UPDATE, false, otherId, snapshots), 0);
    ExpectUpdate("speed", "vehicle", 1, {id, otherId});
    ExpectUpdate("speed", "engine", 1, {id, otherId});
    ExpectUpdate("rpm", "vehicle", 1, {id});
    ExpectUpdate("rpm", "engine", 1, {id});

    size_t count = 0;
    ASSERT_EQ(mTable.DelSubscribeSignals(id, {{"speed", "vehicle"}}, count), 0);
    EXPECT_EQ(count, 1U);
    ExpectUpdate("speed", "vehicle", 2, {otherId});
    ExpectUpdate("speed", "engine", 2, {id, otherId});
    ExpectUpdate("rpm", "vehicle", 2, {id});
    ExpectUpdate("rpm", "engine", 2, {id});

    ASSERT_EQ(mTable.DelSubscribeSignals(id, {{"speed", ""}, {"", "engine"}}, count), 0);
    EXPECT_EQ(count, 2U);
    ExpectUpdate("speed", "engine", 3, {otherId});
    ExpectUpdate("rpm", "engine", 3, {});
    ExpectUpdate("rpm", "vehicle", 3, {id});
}

// 用例说明：混合规则可批量删除，重叠规则及其他订阅者仍按各自范围生效。
TEST_F(Internal_SignalBusTable, DeleteMixedScopesAndAll) {
    std::vector<SignalBusTable::SSignalValue> snapshots;
    uint64_t id = 0;
    uint64_t otherId = 0;
    ASSERT_EQ(mTable.SubscribeSignals({"rpm"}, {}, NOTIFY_TRIGGER_UPDATE, false, id, snapshots), 0);
    ASSERT_EQ(mTable.SubscribeSignals({"rpm"}, {}, NOTIFY_TRIGGER_UPDATE, false, otherId, snapshots), 0);
    size_t count = 0;
    ASSERT_EQ(mTable.AddSubscribeSignals(id, {{"speed", ""}, {"", "vehicle"},
                                              {"temp", "engine"}, {"rpm", "engine"}},
                                     NOTIFY_TRIGGER_UPDATE, false, count, snapshots), 0);
    EXPECT_EQ(count, 4U);
    ExpectUpdate("speed", "vehicle", 1, {id});
    ExpectUpdate("temp", "engine", 1, {id});
    ExpectUpdate("rpm", "engine", 1, {id, otherId});

    ASSERT_EQ(mTable.DelSubscribeSignals(id, {{"speed", ""}, {"", "vehicle"}, {"temp", "engine"}}, count), 0);
    EXPECT_EQ(count, 3U);
    ExpectUpdate("speed", "vehicle", 2, {});
    ExpectUpdate("temp", "engine", 2, {});
    ExpectUpdate("rpm", "engine", 2, {id, otherId});

    ASSERT_EQ(mTable.DelSubscribeSignals(id, {{"rpm", "engine"}}, count), 0);
    EXPECT_EQ(count, 1U);
    ExpectUpdate("rpm", "engine", 3, {id, otherId});
    ASSERT_EQ(mTable.DelSubscribeSignals(id, {{"", ""}}, count), 0);
    EXPECT_EQ(count, 1U);
    ExpectUpdate("rpm", "engine", 4, {otherId});
    EXPECT_NE(mTable.AddSubscribeSignals(id, {{"speed", ""}}, NOTIFY_TRIGGER_UPDATE, false, count, snapshots), 0);
}

// 用例说明：无效批量参数不影响已有规则，CHANGE 规则只在值变化时通知。
TEST_F(Internal_SignalBusTable, InvalidBatchAndChangeTrigger) {
    std::vector<SignalBusTable::SSignalValue> snapshots;
    uint64_t id = 0;
    ASSERT_EQ(mTable.SubscribeSignals({"base"}, {}, NOTIFY_TRIGGER_UPDATE, false, id, snapshots), 0);
    size_t count = 0;
    EXPECT_NE(mTable.AddSubscribeSignals(id, {{"speed", ""}, {"", ""}},
                                        NOTIFY_TRIGGER_UPDATE, false, count, snapshots), 0);
    ExpectUpdate("speed", "vehicle", 1, {});
    ExpectUpdate("base", "vehicle", 1, {id});

    ASSERT_EQ(mTable.AddSubscribeSignals(id, {{"temp", "engine"}}, NOTIFY_TRIGGER_CHANGE, false, count, snapshots), 0);
    EXPECT_EQ(count, 1U);
    ExpectUpdate("temp", "engine", 1, {id});
    ExpectUpdate("temp", "engine", 1, {});
    ExpectUpdate("temp", "engine", 2, {id});
    ASSERT_EQ(mTable.DelSubscribeSignals(id, {{"temp", "engine"}}, count), 0);
    EXPECT_EQ(count, 1U);
    ExpectUpdate("temp", "engine", 3, {});
    ExpectUpdate("base", "vehicle", 2, {id});
}

