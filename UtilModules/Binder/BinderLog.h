/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : BinderLog.h
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2026/12/01
 *---------------------------------------------------------------------------------------------------------------------
 */
#ifndef __BINDER_LOG_H__
#define __BINDER_LOG_H__

#include <atomic>
#include <functional>
#include <stdarg.h>
#include <stdio.h>

#define BLOGD(fmt, args...) BinderLog::GetInstance().Print(BLOG_LEVEL_DEBUG, __LINE__, BLOG_TAG, fmt, ##args)
#define BLOGI(fmt, args...) BinderLog::GetInstance().Print(BLOG_LEVEL_INFO,  __LINE__, BLOG_TAG, fmt, ##args)
#define BLOGW(fmt, args...) BinderLog::GetInstance().Print(BLOG_LEVEL_WARN,  __LINE__, BLOG_TAG, fmt, ##args)
#define BLOGE(fmt, args...) BinderLog::GetInstance().Print(BLOG_LEVEL_ERROR, __LINE__, BLOG_TAG, fmt, ##args)

enum BinderLogLevel {
    BLOG_LEVEL_DEBUG = 0,
    BLOG_LEVEL_INFO,
    BLOG_LEVEL_WARN,
    BLOG_LEVEL_ERROR,
    BLOG_LEVEL_BUTT
};

using BinderLogCallback = std::function<void(int level, int line, const char* tag, const char* fmt, va_list args)>;

class BinderLog {
public:
    static BinderLog& GetInstance();
    void SetLevel(BinderLogLevel level);
    BinderLogLevel GetLevel();

    void RegisterPrintCallback(const BinderLogCallback& callback);
    void Print(BinderLogLevel level, int line, const char* tag, const char* fmt, ...);

private:
    BinderLog();
    ~BinderLog() = default;

private:
    std::atomic<BinderLogLevel> mLevel;
    BinderLogCallback mCallback;
};

#endif // __BINDER_LOG_H__
