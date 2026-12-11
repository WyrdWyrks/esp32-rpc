#pragma once

#include <ArduinoJson.h>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>
#include "RpcChannel.h"

#ifdef ESP_PLATFORM
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#else
// Host builds (native tests) have no ESP logging.
#define ESP_LOGV(tag, ...) ((void)0)
#define ESP_LOGW(tag, ...) ((void)0)
#endif

namespace EspRpc
{
    using RpcFunction = std::function<void(JsonDocument &doc)>;

    // Values are sent on the wire in the RETURN_CODE_FIELD; they match esp32-utilities' RpcModule.
    enum ReturnCode : int
    {
        Success = 0,
        SuccessWithPayload = 1,
        FunctionNotRegistered = 2,
        FunctionError = 3,
    };

    // Wire field names, unchanged from esp32-utilities' RpcModule so existing clients keep working.
    constexpr const char *FUNCTION_NAME_FIELD = "F";
    constexpr const char *RETURN_CODE_FIELD = "R";

    constexpr uint32_t POLL_INTERVAL_MS = 100;

    namespace detail
    {
        constexpr const char *TAG = "EspRpc";

        // One lock for functions and channels so RPCs never run concurrently (RPC task vs web server task).
        // Recursive so an RPC can register functions or add/remove channels.
        inline std::recursive_mutex &Lock()
        {
            static std::recursive_mutex lock;
            return lock;
        }

        inline std::unordered_map<std::string, RpcFunction> &Functions()
        {
            static std::unordered_map<std::string, RpcFunction> functions;
            return functions;
        }

        inline std::map<int, std::unique_ptr<Channel>> &Channels()
        {
            static std::map<int, std::unique_ptr<Channel>> channels;
            return channels;
        }

        inline int &NextChannelID()
        {
            static int id = 0;
            return id;
        }
    }

    inline void Register(const std::string &name, RpcFunction function)
    {
        std::lock_guard<std::recursive_mutex> lock(detail::Lock());
        detail::Functions()[name] = std::move(function);
    }

    inline void Unregister(const std::string &name)
    {
        std::lock_guard<std::recursive_mutex> lock(detail::Lock());
        detail::Functions().erase(name);
    }

    // Runs the named RPC with doc as both its arguments and its result.
    inline ReturnCode Call(const std::string &name, JsonDocument &doc)
    {
        std::lock_guard<std::recursive_mutex> lock(detail::Lock());
        auto it = detail::Functions().find(name);
        if (it == detail::Functions().end())
        {
            ESP_LOGW(detail::TAG, "Function %s not registered", name.c_str());
            return FunctionNotRegistered;
        }

        auto function = it->second; // copy: the RPC may unregister itself
        function(doc);
        return Success;
    }

    // Takes ownership of the channel and returns its ID, or -1 if channel is null.
    inline int AddChannel(std::unique_ptr<Channel> channel, bool enabled = true)
    {
        if (!channel)
        {
            return -1;
        }

        std::lock_guard<std::recursive_mutex> lock(detail::Lock());
        int id = detail::NextChannelID()++;
        channel->ID = id;
        channel->Enabled = enabled;
        detail::Channels().emplace(id, std::move(channel));
        return id;
    }

    // Channel from a poll/reply function pair. reply may be null for channels that can't answer.
    inline int AddChannel(PollFunction poll, ReplyFunction reply, bool enabled = true)
    {
        if (!poll)
        {
            return -1;
        }

        return AddChannel(std::unique_ptr<Channel>(new LambdaChannel(std::move(poll), std::move(reply))), enabled);
    }

    inline void RemoveChannel(int channelID)
    {
        std::lock_guard<std::recursive_mutex> lock(detail::Lock());
        detail::Channels().erase(channelID);
    }

    inline void SetChannelEnabled(int channelID, bool enabled)
    {
        std::lock_guard<std::recursive_mutex> lock(detail::Lock());
        auto it = detail::Channels().find(channelID);
        if (it != detail::Channels().end())
        {
            it->second->Enabled = enabled;
        }
    }

    // Polls every enabled channel once and answers any requests. Start() calls this in a loop;
    // call it yourself instead if you drive RPC from your own task.
    inline void ProcessChannels()
    {
        std::lock_guard<std::recursive_mutex> lock(detail::Lock());

        // Iterate over a snapshot of IDs: an RPC may add or remove channels, including the one it came from.
        std::vector<int> ids;
        for (auto &entry : detail::Channels())
        {
            ids.push_back(entry.first);
        }

        for (int id : ids)
        {
            auto it = detail::Channels().find(id);
            if (it == detail::Channels().end() || !it->second->Enabled)
            {
                continue;
            }

            JsonDocument doc;
            if (!it->second->Poll(doc) || doc[FUNCTION_NAME_FIELD].isNull())
            {
                continue;
            }

            ESP_LOGV(detail::TAG, "Request on channel %d", id);

            auto result = Call(doc[FUNCTION_NAME_FIELD].as<std::string>(), doc);
            if (result != Success)
            {
                doc.clear();
                doc[RETURN_CODE_FIELD] = (int)result;
            }

            it = detail::Channels().find(id);
            if (it != detail::Channels().end())
            {
                it->second->Reply(doc);
            }
        }
    }

#ifdef ESP_PLATFORM
    // Starts a FreeRTOS task that calls ProcessChannels() every POLL_INTERVAL_MS. stackSize is in bytes.
    inline TaskHandle_t Start(UBaseType_t priority, BaseType_t core = 0, uint32_t stackSize = 8192)
    {
        TaskHandle_t handle = nullptr;
        xTaskCreatePinnedToCore(
            [](void *)
            {
                for (;;)
                {
                    ProcessChannels();
                    vTaskDelay(pdMS_TO_TICKS(POLL_INTERVAL_MS));
                }
            },
            "EspRpc", stackSize, nullptr, priority, &handle, core);
        return handle;
    }
#endif
}
