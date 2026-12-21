/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : PluginManager.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Blog: https://mp.weixin.qq.com/s/eoCPWMGbIcZyxvJ3dMjQXQ
 *  @date       : 2024/10/18
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <iterator>
#include <algorithm>
#include <dlfcn.h>
#include <string.h>
#include <dirent.h>
#include <unistd.h>
#include "SprLog.h"
#include "SprDebugNode.h"
#include "SprProcInfo.h"
#include "CoreTypeDefs.h"
#include "CommonMacros.h"
#include "PluginManager.h"

using namespace InternalDefs;

#define LOG_TAG "PluginMgr"

#define DEFAULT_HOT_PLUG_ENABLE false
#define OWNER_PLUGINMGR         "PluginManager"

#define PLUGIN_BUSINESS_FILE_PREFIX     "libplugin_biz_"
#define PLUGIN_BUSINESS_ENTRY_FUNC      "PluginBusinessEntry"
#define PLUGIN_BUSINESS_EXIT_FUNC       "PluginBusinessExit"

PluginManager::PluginManager() : mHotPlugEnable(DEFAULT_HOT_PLUG_ENABLE) {
}

PluginManager::~PluginManager() {
    UnregisterDebugFuncs();
    UnloadAllPlugins();
}

void PluginManager::Init() {
    mDefaultLibPath = GetDefaultLibraryPath();
    LoadAllPlugins();
    InitWatchDir();
    RegisterDebugFuncs();
}

void PluginManager::InitWatchDir() {
    // Add a watch on the specified directory. The events to monitor include:
    // - IN_CLOSE_WRITE: Triggered when a file is closed after being written.
    // - IN_DELETE: Triggered when a file or directory is deleted.
    // - IN_MOVED_TO: Triggered when a file or directory is moved to the specified directory.
    // - IN_MOVED_FROM: Triggered when a file or directory is moved from the specified directory.
    // Note: IN_CREATE is not used because it triggers immediately when a file is created,
    // which may result in attempting to process the file before it is fully written and closed.
    mDirWatch.AddDirWatch(mDefaultLibPath, IN_CLOSE_WRITE | IN_MOVED_TO | IN_MOVED_FROM | IN_DELETE);
    mpFile = std::make_shared<PFile>(mDirWatch.GetInotifyFd(), [&](int fd, void* arg) {
        const int size = 100;
        char buffer[size] = {0};
        ssize_t numRead = read(fd, buffer, size);
        if (numRead == -1) {
            SPR_LOGE("read %d failed! (%s)\n", fd, strerror(errno));
            return;
        }

        PluginManager* pMySelf = reinterpret_cast<PluginManager*>(arg);
        if (pMySelf && !pMySelf->mHotPlugEnable) {
            SPR_LOGD("Hot plug disabled, ignore event\n");
            return;
        }

        int offset = 0;
        while (offset < numRead) {
            struct inotify_event* pEvent = reinterpret_cast<struct inotify_event*>(&buffer[offset]);
            if (!pEvent) {
                SPR_LOGE("pEvent is nullptr!\n");
                return;
            }

            if (pEvent->len > 0) {
                if (pEvent->mask & IN_CLOSE_WRITE || pEvent->mask & IN_MOVED_TO) {
                    SPR_LOGD("File %s is created\n", pEvent->name);
                    LoadPlugin(pEvent->name);
                }
                if (pEvent->mask & IN_DELETE || pEvent->mask & IN_MOVED_FROM) {
                    SPR_LOGD("File %s is deleted\n", pEvent->name);
                    UnloadPlugin(pEvent->name);
                }
            }
            offset += sizeof(struct inotify_event) + pEvent->len;
        }
    }, this);

    mpFile->AddToPoll();
}

std::string PluginManager::GetDefaultLibraryPath() {
    std::string path = SprProcInfo::GetInstance()->GetRunRootPath() + std::string("/../") + DEFAULT_SPR_LIB_FILE;
    if (access(path.c_str(), F_OK) == -1) {
        SPR_LOGW("%s not exist, changed path %s\n", path.c_str(), path.c_str());
        char curPath[100] = {};
        if (getcwd(curPath, sizeof(curPath)) == nullptr) {
            SPR_LOGE("Get current path fail! (%s)\n", strerror(errno));
            return "";
        }
        path = curPath + std::string("/../") + DEFAULT_SPR_LIB_FILE;
    }

    return path;
}

void PluginManager::LoadPlugin(const std::string& path) {
    if (strncmp(path.c_str(), PLUGIN_BUSINESS_FILE_PREFIX, strlen(PLUGIN_BUSINESS_FILE_PREFIX)) != 0) {
        return;
    }

    if (mPluginHandles.find(path) != mPluginHandles.end()) {
        SPR_LOGW("Plugin %s already loaded!\n", path.c_str());
        return;
    }

    void* pDlHandler = dlopen(path.c_str(), RTLD_NOW);
    if (!pDlHandler) {
        SPR_LOGE("Load plugin %s fail! (%s)\n", path.c_str(), dlerror());
        return;
    }

    auto pEntry = (PluginBusinessEntryFunc)dlsym(pDlHandler, PLUGIN_BUSINESS_ENTRY_FUNC);
    if (!pEntry) {
        SPR_LOGE("Find %s fail in %s! (%s)\n", PLUGIN_BUSINESS_ENTRY_FUNC, path.c_str(), dlerror());
        dlclose(pDlHandler);
        return;
    }

    pEntry(mPluginModules, mContext);
    mPluginHandles[path] = pDlHandler;
    SPR_LOGD("Load plugin %s success!\n", path.c_str());
}

void PluginManager::UnloadPlugin(const std::string& path) {
    if (strncmp(path.c_str(), PLUGIN_BUSINESS_FILE_PREFIX, strlen(PLUGIN_BUSINESS_FILE_PREFIX)) != 0) {
        return;
    }

    if (mPluginHandles.find(path) == mPluginHandles.end()) {
        SPR_LOGW("Plugin %s not loaded!\n", path.c_str());
        return;
    }

    void* pDlHandler = mPluginHandles[path];
    if (!pDlHandler) {
        SPR_LOGE("Load plugin %s fail! (%s)\n", path.c_str(), dlerror());
        return;
    }

    auto pExit = (PluginBusinessExitFunc)dlsym(pDlHandler, PLUGIN_BUSINESS_EXIT_FUNC);
    if (!pExit) {
        SPR_LOGE("Find %s fail in %s! (%s)\n", PLUGIN_BUSINESS_EXIT_FUNC, path.c_str(), dlerror());
        dlclose(pDlHandler);
        return;
    }

    pExit(mPluginModules, mContext);
    std::string pathTmp = path;
    dlclose(pDlHandler);
    int num = mPluginHandles.erase(pathTmp);
    SPR_LOGD("Unload plugin %s %s!\n", pathTmp.c_str(), num > 0 ? "success" : "fail");
}

void PluginManager::LoadAllPlugins() {
    DIR* dir = opendir(mDefaultLibPath.c_str());
    if (dir == nullptr) {
        SPR_LOGE("Open %s fail! (%s)\n", mDefaultLibPath.c_str(), strerror(errno));
        return;
    }

    // loop: find all plugins library files in path
    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        LoadPlugin(entry->d_name);
    }

    closedir(dir);
}

void PluginManager::UnloadAllPlugins() {
    // Collect keys first to avoid iterator invalidation during erase
    std::vector<std::string> paths;
    std::transform(mPluginHandles.begin(), mPluginHandles.end(), std::back_inserter(paths),
                   [](const std::pair<const std::string, void*>& handle) { return handle.first; });

    for (const auto& path : paths) {
        UnloadPlugin(path);
    }
}

void PluginManager::RegisterDebugFuncs() {
    SprDebugNode* p = SprDebugNode::GetInstance();
    if (!p) {
        SPR_LOGE("p is nullptr!\n");
        return;
    }

    p->RegisterCmd(OWNER_PLUGINMGR, "DumpPluginMgr",  "Dump Info",          std::bind(&PluginManager::DebugDumpPlugMInfo,  this, std::placeholders::_1));
    p->RegisterCmd(OWNER_PLUGINMGR, "EnableHotPlug",  "Enable hot plug",    std::bind(&PluginManager::DebugEnableHotPlug,  this, std::placeholders::_1));
    p->RegisterCmd(OWNER_PLUGINMGR, "DisableHotPlug", "Disable hot plug",   std::bind(&PluginManager::DebugDisableHotPlug, this, std::placeholders::_1));
}

void PluginManager::UnregisterDebugFuncs() {
    SprDebugNode* p = SprDebugNode::GetInstance();
    if (!p) {
        SPR_LOGE("p is nullptr!\n");
        return;
    }

    p->UnregisterCmd(OWNER_PLUGINMGR);
}

void PluginManager::DebugDumpPlugMInfo(const std::vector<std::string>& args) {
    SPR_LOGI("-------------- Dump PlugManager Info --------------\n");
    SPR_LOGI("- mHotPlugEnable = %d\n", mHotPlugEnable);
    SPR_LOGI("---------------------------------------------------\n");
}

void PluginManager::DebugEnableHotPlug(const std::vector<std::string>& args) {
    mHotPlugEnable = true;
}

void PluginManager::DebugDisableHotPlug(const std::vector<std::string>& args) {
    mHotPlugEnable = false;
}
