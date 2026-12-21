/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2026  <dx_65535@163.com>.
 *
 *  @file       : TestSprMainInterface.cc
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : External tests for SprMainInterface declaration contract.
 *  @date       : 2026/12/07
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <type_traits>
#include "SprMainInterface.h"
#include "gtest/gtest.h"

#ifndef SPR_MAIN
#error "SPR_MAIN macro must be visible from SprMainInterface.h"
#endif

namespace {
using UserEntryPointerType = decltype(pSprUserEntry);
using RunEventLoopFunctionType = decltype(&SprRunEventLoop);
using NotImplementedFunctionType = decltype(&NOT_IMPLEMENT_SPR_MAIN);
}

// 用例说明：对外声明类型稳定，保证用户业务入口与事件循环签名兼容。
TEST(External_SprMainInterface, PublicDeclarationTypeContract) {
    EXPECT_TRUE((std::is_same<UserEntryPointerType, void (*)()>::value));
    EXPECT_TRUE((std::is_same<RunEventLoopFunctionType, void (*)()>::value));
    EXPECT_TRUE((std::is_same<NotImplementedFunctionType, void (*)()>::value));
}

// 用例说明：公共宏可见，接入方编译单元能正常包含入口定义头文件。
TEST(External_SprMainInterface, EntryMacroIsExposed) {
    EXPECT_TRUE(true);
}
