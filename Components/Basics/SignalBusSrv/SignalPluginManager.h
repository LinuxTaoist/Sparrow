/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : SignalPluginManager.h
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Signal plugin manager skeleton.
 *  @date       : 2026/12/12
 *---------------------------------------------------------------------------------------------------------------------
 */
#ifndef __SIGNAL_PLUGIN_MANAGER_H__
#define __SIGNAL_PLUGIN_MANAGER_H__

#include <map>
#include <memory>
#include <string>
#include <stdint.h>
#include "PFile.h"
#include "SprDirWatch.h"
#include "CoreTypeDefs.h"

class SignalPluginManager {
public:
    SignalPluginManager();
    ~SignalPluginManager();

    int32_t Init(const InternalDefs::SignalWriter& writer);
    int32_t Deinit();
    int32_t ReloadAll();
    void SetHotPlugEnable(bool enable) { mHotPlugEnable = enable; }

private:
    void InitWatchDir();
    void InitPluginLibPath();
    void LoadPlugin(const std::string& fileName);
    void UnloadPlugin(const std::string& fileName);
    void LoadAllPlugins();
    void UnloadAllPlugins();

private:
    bool mHotPlugEnable;
    SprDirWatch mDirWatch;
    std::string mPluginLibPath;
    std::shared_ptr<PFile> mpFile;
    std::map<std::string, void*> mPluginHandles;
    InternalDefs::SignalWriter mSignalWriter;
    std::map<int, SprObserver*> mPluginModules;
};

#endif // __SIGNAL_PLUGIN_MANAGER_H__
