/**
 *---------------------------------------------------------------------------------------------------------------------
 *  @copyright Copyright (c) 2026  <dx_65535@163.com>.
 *
 *  @file       : 16_DebugSignalBus.cc
 *  @author     : Sparrow Team
 *  @version    : 1.0
 *  @brief      : SignalBus API usage and live signal monitor.
 *  @date       : 2026/12/15
 *---------------------------------------------------------------------------------------------------------------------
 */
#include <set>
#include <string>
#include <vector>
#include <cctype>
#include <sstream>
#include <iomanip>
#include <iostream>
#include <time.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/time.h>
#include "SignalBusInterface.h"

#define SPR_LOG(fmt, args...)  printf(fmt, ##args)

namespace {

int32_t HexDigit(char ch) {
    if (ch >= '0' && ch <= '9') {
        return ch - '0';
    }
    if (ch >= 'a' && ch <= 'f') {
        return ch - 'a' + 10;
    }
    if (ch >= 'A' && ch <= 'F') {
        return ch - 'A' + 10;
    }
    return -1;
}

bool ParseHexBytes(const std::string& text, std::vector<uint8_t>& value) {
    value.clear();
    if (text.empty() || text.size() % 2 != 0) {
        return false;
    }

    value.reserve(text.size() / 2);
    for (size_t i = 0; i < text.size(); i += 2) {
        int32_t high = HexDigit(text[i]);
        int32_t low = HexDigit(text[i + 1]);
        if (high < 0 || low < 0) {
            value.clear();
            return false;
        }
        value.push_back(static_cast<uint8_t>((high << 4) | low));
    }
    return true;
}

std::string ToHexString(const std::vector<uint8_t>& value) {
    std::ostringstream output;
    output << std::hex << std::setfill('0');
    for (size_t i = 0; i < value.size(); ++i) {
        if (i > 0) {
            output << ' ';
        }
        output << std::setw(2) << static_cast<int>(value[i]);
    }
    return output.str();
}

std::string GetTimestamp() {
    struct timeval now = {};
    gettimeofday(&now, nullptr);

    struct tm localTime = {};
    localtime_r(&now.tv_sec, &localTime);

    char timeText[32] = {};
    strftime(timeText, sizeof(timeText), "%Y-%m-%d %H:%M:%S", &localTime);

    std::ostringstream timestamp;
    timestamp << timeText << '.' << std::setfill('0') << std::setw(3) << now.tv_usec / 1000;
    return timestamp.str();
}

void PrintSignal(const char* type,
                 const std::string& channel,
                 const std::string& key,
                 const std::vector<uint8_t>& value) {
    SPR_LOG("[%s] %s <%s> %s[%zu]: %s\n",
             GetTimestamp().c_str(), type, channel.empty() ? "default" : channel.c_str(),
             key.c_str(), value.size(), ToHexString(value).c_str());
}

void OnSignalCallback(const std::string& channel,
                      const std::string& key,
                      const std::vector<uint8_t>& value) {
    PrintSignal("notify", channel, key, value);
}

struct SSetItem {
    std::string key;
    std::vector<uint8_t> value;
};

bool TokenizeLine(const std::string& line, std::vector<std::string>& arguments) {
    arguments.clear();
    std::string argument;
    char quote = '\0';
    bool hasArgument = false;

    for (char ch : line) {
        if (quote != '\0') {
            if (ch == quote) {
                quote = '\0';
            } else {
                argument.push_back(ch);
            }
        } else if (ch == '\'' || ch == '"') {
            quote = ch;
            hasArgument = true;
        } else if (std::isspace(static_cast<unsigned char>(ch))) {
            if (hasArgument) {
                arguments.push_back(argument);
                argument.clear();
                hasArgument = false;
            }
        } else {
            argument.push_back(ch);
            hasArgument = true;
        }
    }

    if (quote != '\0') {
        return false;
    }
    if (hasArgument) {
        arguments.push_back(argument);
    }
    return true;
}

bool ParseChannelKeyOptions(const std::vector<std::string>& arguments,
                            std::vector<std::string>& channels,
                            std::vector<std::string>& keys) {
    std::set<std::string> channelSet;
    std::set<std::string> keySet;
    for (size_t i = 0; i < arguments.size(); ++i) {
        if (arguments[i] != "-c" && arguments[i] != "-k") {
            return false;
        }
        if (++i >= arguments.size() || arguments[i].empty()) {
            return false;
        }
        if (arguments[i - 1] == "-c") {
            if (channelSet.insert(arguments[i]).second) {
                channels.push_back(arguments[i]);
            }
        } else if (keySet.insert(arguments[i]).second) {
            keys.push_back(arguments[i]);
        }
    }
    return true;
}

bool BuildKeyChannels(const std::vector<std::string>& channels,
                      const std::vector<std::string>& keys,
                      std::vector<SignalBusInterface::KCPairType>& keyChannels) {
    if (channels.empty() && keys.empty()) {
        return false;
    }

    std::set<SignalBusInterface::KCPairType> uniquePairs;
    if (channels.empty()) {
        for (const std::string& key : keys) {
            uniquePairs.emplace(key, "");
        }
    } else if (keys.empty()) {
        for (const std::string& channel : channels) {
            uniquePairs.emplace("", channel);
        }
    } else {
        for (const std::string& channel : channels) {
            for (const std::string& key : keys) {
                uniquePairs.emplace(key, channel);
            }
        }
    }

    keyChannels.assign(uniquePairs.begin(), uniquePairs.end());
    return !keyChannels.empty();
}

bool ParseSetOptions(const std::vector<std::string>& arguments,
                     std::vector<std::string>& channels,
                     std::vector<SSetItem>& items) {
    std::set<std::string> channelSet;
    for (size_t i = 0; i < arguments.size(); ++i) {
        if (arguments[i] == "-c") {
            if (++i >= arguments.size() || arguments[i].empty()) {
                return false;
            }
            if (channelSet.insert(arguments[i]).second) {
                channels.push_back(arguments[i]);
            }
            continue;
        }

        if (arguments[i] != "-k" || i + 3 >= arguments.size()) {
            return false;
        }
        SSetItem item;
        item.key = arguments[++i];
        const std::string& mode = arguments[++i];
        const std::string& value = arguments[++i];
        if (item.key.empty() || value.empty()) {
            return false;
        }
        if (mode == "-sv") {
            item.value.assign(value.begin(), value.end());
        } else if (mode != "-hv" || !ParseHexBytes(value, item.value)) {
            return false;
        }
        items.push_back(item);
    }
    return !items.empty();
}

void PrintUsage(const char* program) {
    SPR_LOG("Usage: %s [-c channel ...] [-k key ...] [-a] [-h]\n", program);
    SPR_LOG("Monitor selected keys. All arguments use explicit option labels.\n"
            "\n"
            "Startup options:\n"
            "  -c channel  monitor channel (repeatable)\n"
            "  -k key      monitor key (repeatable)\n"
            "  -a          monitor listed keys across all channels; cannot combine with -c\n"
            "  -h          show this help\n"
            "\n"
            "Interactive commands:\n"
            "  get [-c channel ...] -k key ...\n"
            "  set [-c channel ...] -k key (-sv text|-hv hex) ...\n"
            "  add [-c channel ...] [-k key ...]\n"
            "  del [-c channel ...] [-k key ...]\n"
            "  help, quit\n"
            "\n"
            "Examples:\n"
            "  16_signalbus -c test -k name1 -k name2\n"
            "  16_signalbus -a -k name\n"
            "  set -c test -k name -sv kangkang\n"
            "  set -c test -k data -hv 39f278\n"
            "  set -c test -k name1 -sv kangkang -k name2 -sv kangkang\n"
            "  set -c test1 -c test2 -k name1 -hv 6798 -k name2 -sv xiaohong\n"
            "  get -c test -k name\n"
            "  add -c test -k name1 -k name2\n"
            "  del -c test -k name1\n"
            "\n"
            "Notes:\n"
            "  set/get without -c use the default channel.\n"
            "  For add/del, keys without -c apply across channels; channels without -k apply to all keys.\n"
            "  Multiple channels and keys form all channel-key combinations.\n"
            "  Each set -k must be immediately followed by -sv or -hv and its value.\n"
            "  Quote string values containing spaces, for example -sv \"hello world\".\n"
            "  Overlapping subscription rules notify once per update.\n"
            "  Deleting a key does not split a channel-wide rule.\n"
            "  After removing all rules, restart to subscribe again.\n");
}

} // namespace

int main(int argc, char* argv[]) {
    setvbuf(stdout, nullptr, _IOLBF, 0);

    bool allChannels = false;
    std::vector<std::string> keys;
    std::vector<std::string> channels;
    std::set<std::string> startupKeys;
    std::set<std::string> startupChannels;

    int option;
    while ((option = getopt(argc, argv, "c:k:ah")) != -1) {
        switch (option) {
        case 'c':
            if (startupChannels.insert(optarg).second) {
                channels.push_back(optarg);
            }
            break;
        case 'k':
            if (startupKeys.insert(optarg).second) {
                keys.push_back(optarg);
            }
            break;
        case 'a':
            allChannels = true;
            break;
        case 'h':
            PrintUsage(argv[0]);
            return 0;
        default:
            PrintUsage(argv[0]);
            return -1;
        }
    }
    if (optind != argc || (allChannels && (!channels.empty() || keys.empty()))) {
        SPR_LOG("-a requires at least one key and cannot be combined with -c.\n");
        PrintUsage(argv[0]);
        return -1;
    }
    if (!allChannels && channels.empty()) {
        channels.emplace_back();
    }

    SignalBusInterface* api = SignalBusInterface::GetInstance();
    if (api == nullptr || api->Init() != 0) {
        SPR_LOG("SignalBus initialization failed. Is SignalBusSrv running?\n");
        return -1;
    }

    uint64_t subscriptionId = 0;
    if (api->SubscribeSignals(keys, OnSignalCallback, subscriptionId,
                              channels, NOTIFY_TRIGGER_UPDATE, true) != 0) {
        SPR_LOG("SubscribeSignals failed.\n");
        api->Deinit();
        return -1;
    }

    SPR_LOG("Signal monitor started, subscriptionId=%llu. Type help for usage.\n",
             static_cast<unsigned long long>(subscriptionId));

    std::string line;
    while (true) {
        SPR_LOG("> ");
        fflush(stdout);
        if (!std::getline(std::cin, line)) {
            break;
        }
        std::istringstream input(line);
        std::string command;
        input >> command;
        size_t commandOffset = line.find(command);
        std::string commandArguments = line.substr(commandOffset + command.size());

        if (command == "quit" || command == "q") {
            break;
        }
        if (command == "help" || command == "h") {
            PrintUsage(argv[0]);
            continue;
        }
        if (command == "add") {
            std::vector<std::string> arguments;
            std::vector<std::string> commandChannels;
            std::vector<std::string> commandKeys;
            std::vector<SignalBusInterface::KCPairType> keyChannels;
            if (!TokenizeLine(commandArguments, arguments) ||
                !ParseChannelKeyOptions(arguments, commandChannels, commandKeys) ||
                !BuildKeyChannels(commandChannels, commandKeys, keyChannels)) {
                SPR_LOG("Usage: add [-c channel ...] [-k key ...]\n");
                continue;
            }
            int ret = api->AddSubscribeSignal(subscriptionId, keyChannels);
            if (ret != 0) {
                SPR_LOG("Add keys failed: %d\n", ret);
                continue;
            }
            SPR_LOG("Add OK.\n");
            continue;
        }
        if (command == "del") {
            std::vector<std::string> arguments;
            std::vector<std::string> commandChannels;
            std::vector<std::string> commandKeys;
            std::vector<SignalBusInterface::KCPairType> keyChannels;
            if (!TokenizeLine(commandArguments, arguments) ||
                !ParseChannelKeyOptions(arguments, commandChannels, commandKeys) ||
                !BuildKeyChannels(commandChannels, commandKeys, keyChannels)) {
                SPR_LOG("Usage: del [-c channel ...] [-k key ...]\n");
                continue;
            }
            int ret = api->DelSubscribeSignal(subscriptionId, keyChannels);
            if (ret != 0) {
                SPR_LOG("Delete keys failed: %d\n", ret);
                continue;
            }
            SPR_LOG("Delete OK.\n");
            continue;
        }
        if (command == "set") {
            std::vector<std::string> arguments;
            std::vector<std::string> commandChannels;
            std::vector<SSetItem> items;
            if (!TokenizeLine(commandArguments, arguments) ||
                !ParseSetOptions(arguments, commandChannels, items)) {
                SPR_LOG("Usage: set [-c channel ...] -k key (-sv text|-hv hex) ...\n");
                continue;
            }

            if (commandChannels.empty()) {
                commandChannels.emplace_back();
            }
            size_t failedCount = 0;
            for (const std::string& commandChannel : commandChannels) {
                for (const SSetItem& item : items) {
                    if (api->SetSignalValue(item.key, item.value, commandChannel) != 0) {
                        ++failedCount;
                        SPR_LOG("Set failed: channel=%s key=%s\n",
                                commandChannel.empty() ? "<default>" : commandChannel.c_str(),
                                item.key.c_str());
                    }
                }
            }
            if (failedCount == 0) {
                SPR_LOG("Set OK.\n");
            } else {
                SPR_LOG("Set completed with %zu failure(s).\n", failedCount);
            }
            continue;
        }
        if (command == "get") {
            std::vector<std::string> arguments;
            std::vector<std::string> commandChannels;
            std::vector<std::string> commandKeys;
            if (!TokenizeLine(commandArguments, arguments) ||
                !ParseChannelKeyOptions(arguments, commandChannels, commandKeys) ||
                commandKeys.empty()) {
                SPR_LOG("Usage: get [-c channel ...] -k key ...\n");
                continue;
            }

            if (commandChannels.empty()) {
                commandChannels.emplace_back();
            }
            for (const std::string& commandChannel : commandChannels) {
                for (const std::string& key : commandKeys) {
                    std::vector<uint8_t> value;
                    if (api->GetSignalValue(key, value, commandChannel) == 0) {
                        PrintSignal("get", commandChannel, key, value);
                    } else {
                        SPR_LOG("Get failed: channel=%s key=%s\n",
                                commandChannel.empty() ? "<default>" : commandChannel.c_str(),
                                key.c_str());
                    }
                }
            }
            continue;
        }
        if (!command.empty()) {
            SPR_LOG("Unknown command: %s (type help)\n", command.c_str());
        }
    }

    if (api->UnsubscribeSignals(subscriptionId) != 0) {
        SPR_LOG("UnsubscribeSignals failed.\n");
    }
    api->Deinit();
    return 0;
}
