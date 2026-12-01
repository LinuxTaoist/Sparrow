/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : BinderLog.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2026/12/01
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <string>
#include "BinderLog.h"

BinderLog& BinderLog::GetInstance() {
    static BinderLog instance;
    return instance;
}

BinderLog::BinderLog() : mLevel(BLOG_LEVEL_INFO) {
}

void BinderLog::SetLevel(BinderLogLevel level) {
    mLevel = level;
}

BinderLogLevel BinderLog::GetLevel() {
    return mLevel;
}

void BinderLog::RegisterPrintCallback(const BinderLogCallback& callback) {
    mCallback = callback;
}

void BinderLog::Print(BinderLogLevel level, int line, const char* tag, const char* fmt, ...) {
    if (level < mLevel) {
        return;
    }

    std::string levelStr;
    switch (level) {
        case BLOG_LEVEL_DEBUG:
            levelStr = "D";
            break;
        case BLOG_LEVEL_INFO:
            levelStr = "I";
            break;
        case BLOG_LEVEL_WARN:
            levelStr = "W";
            break;
        case BLOG_LEVEL_ERROR:
            levelStr = "E";
            break;
        default:
            levelStr = "U";
            break;
    }

    va_list ap;
    va_start(ap, fmt);

    if (mCallback) {
        mCallback((int)level, line, tag, fmt, ap);
        va_end(ap);
        return;
    }

    printf("%4d %s %s: ", line, tag, levelStr.c_str());
    vprintf(fmt, ap);
    va_end(ap);
}
