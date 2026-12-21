/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2022  <dx_65535@163.com>.
 *
 *  @file       : SignalPluginManager.cpp
 *  @author     : Xiang.D (dx_65535@163.com)
 *  @version    : 1.0
 *  @brief      : Signal plugin manager skeleton.
 *  @date       : 2026/12/12
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <dlfcn.h>
#include <dirent.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include "SprLog.h"
#include "SprProcInfo.h"
#include "CommonMacros.h"
#include "SignalPluginManager.h"

using namespace InternalDefs;

#define LOG_TAG "SigPluginM"

#define DEFAULT_SIGPLUGIN_LIBRARY_FILE_PREFIX "libplugin_vcl_sig"
#define PLUGIN_VCL_SIGNAL_ENTRY_FUNC "PluginVclSignalEntry"
#define PLUGIN_VCL_SIGNAL_EXIT_FUNC  "PluginVclSignalExit"

SignalPluginManager::SignalPluginManager()
    : mHotPlugEnable(true) {
}

SignalPluginManager::~SignalPluginManager() {
    Deinit();
}

int32_t SignalPluginManager::Init(const SignalWriter& writer) {
    if (!writer) {
        SPR_LOGE("writer is nullptr\n");
        return -1;
    }

    mSignalWriter = writer;
    InitPluginLibPath();
    LoadAllPlugins();
    InitWatchDir();
    return 0;
}

int32_t SignalPluginManager::Deinit() {
    mpFile.reset();
    UnloadAllPlugins();
    return 0;
}

int32_t SignalPluginManager::ReloadAll() {
    UnloadAllPlugins();
    LoadAllPlugins();
    return 0;
}

void SignalPluginManager::InitWatchDir() {
    mDirWatch.AddDirWatch(mPluginLibPath, IN_CLOSE_WRITE | IN_MOVED_TO | IN_MOVED_FROM | IN_DELETE);
    mpFile = std::make_shared<PFile>(mDirWatch.GetInotifyFd(), [&](int fd, void* arg) {
        const int size = 100;
        char buffer[size] = {0};
        ssize_t numRead = read(fd, buffer, size);
        if (numRead == -1) {
            SPR_LOGE("read %d failed! (%s)\n", fd, strerror(errno));
            return;
        }

        SignalPluginManager* pMySelf = reinterpret_cast<SignalPluginManager*>(arg);
        if (!pMySelf || !pMySelf->mHotPlugEnable) {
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
                    LoadPlugin(pEvent->name);
                }
                if (pEvent->mask & IN_DELETE || pEvent->mask & IN_MOVED_FROM) {
                    UnloadPlugin(pEvent->name);
                }
            }

            offset += sizeof(struct inotify_event) + pEvent->len;
        }
    }, this);

    mpFile->AddToPoll();
}

void SignalPluginManager::InitPluginLibPath() {
    std::string root = SprProcInfo::GetInstance()->GetRunRootPath();
    std::string path = root + "/../" + DEFAULT_SPR_LIB_FILE;
    if (access(path.c_str(), F_OK) == -1) {
        SPR_LOGW("%s not exist, changed path %s\n", path.c_str(), path.c_str());
        char curPath[100] = {};
        if (getcwd(curPath, sizeof(curPath)) == nullptr) {
            SPR_LOGE("Get current path fail! (%s)\n", strerror(errno));
            return;
        }
        path = curPath + std::string("/../") + DEFAULT_SPR_LIB_FILE;
    }

    mPluginLibPath = path;
}

void SignalPluginManager::LoadPlugin(const std::string& fileName) {
    if (strncmp(fileName.c_str(), DEFAULT_SIGPLUGIN_LIBRARY_FILE_PREFIX, strlen(DEFAULT_SIGPLUGIN_LIBRARY_FILE_PREFIX)) != 0) {
        return;
    }

    if (mPluginHandles.find(fileName) != mPluginHandles.end()) {
        SPR_LOGW("Plugin %s already loaded!\n", fileName.c_str());
        return;
    }

    std::string path = mPluginLibPath + std::string("/") + fileName;
    void* pDlHandler = dlopen(path.c_str(), RTLD_NOW);
    if (!pDlHandler) {
        SPR_LOGE("Load plugin %s fail! (%s)\n", path.c_str(), dlerror());
        return;
    }

    auto pEntry = (PluginVclSignalEntryFunc)dlsym(pDlHandler, PLUGIN_VCL_SIGNAL_ENTRY_FUNC);
    if (!pEntry) {
        SPR_LOGE("Find %s fail in %s! (%s)\n", PLUGIN_VCL_SIGNAL_ENTRY_FUNC, path.c_str(), dlerror());
        dlclose(pDlHandler);
        return;
    }

    if (!mSignalWriter) {
        SPR_LOGE("mSignalWriter is nullptr\n");
        dlclose(pDlHandler);
        return;
    }

    pEntry(mSignalWriter, mPluginModules);

    mPluginHandles[fileName] = pDlHandler;
    SPR_LOGD("Load plugin %s success!\n", path.c_str());
}

void SignalPluginManager::UnloadPlugin(const std::string& fileName) {
    if (strncmp(fileName.c_str(), DEFAULT_SIGPLUGIN_LIBRARY_FILE_PREFIX, strlen(DEFAULT_SIGPLUGIN_LIBRARY_FILE_PREFIX)) != 0) {
        return;
    }

    auto it = mPluginHandles.find(fileName);
    if (it == mPluginHandles.end()) {
        return;
    }

    void* pDlHandler = it->second;
    if (!pDlHandler) {
        SPR_LOGE("plugin handle %s is nullptr\n", fileName.c_str());
        mPluginHandles.erase(it);
        return;
    }

    auto pExit = (PluginVclSignalExitFunc)dlsym(pDlHandler, PLUGIN_VCL_SIGNAL_EXIT_FUNC);
    if (!pExit) {
        SPR_LOGE("Find %s fail in %s! (%s)\n", PLUGIN_VCL_SIGNAL_EXIT_FUNC, fileName.c_str(), dlerror());
        dlclose(pDlHandler);
        mPluginHandles.erase(it);
        return;
    }

    pExit(mPluginModules);
    dlclose(pDlHandler);
    mPluginHandles.erase(it);
}

void SignalPluginManager::LoadAllPlugins() {
    DIR* dir = opendir(mPluginLibPath.c_str());
    if (!dir) {
        SPR_LOGE("Open %s fail! (%s)\n", mPluginLibPath.c_str(), strerror(errno));
        return;
    }

    struct dirent* entry = nullptr;
    while ((entry = readdir(dir)) != nullptr) {
        LoadPlugin(entry->d_name);
    }

    closedir(dir);
}

void SignalPluginManager::UnloadAllPlugins() {
    std::vector<std::string> files;
    files.reserve(mPluginHandles.size());
    for (const auto& item : mPluginHandles) {
        files.push_back(item.first);
    }

    for (const auto& file : files) {
        UnloadPlugin(file);
    }
}
