#pragma once

#include <ArduinoJson.h>
#include <functional>

namespace EspRpc
{
    // A transport that RPC requests arrive on. Channels are polled from the RPC task,
    // so Poll() must return quickly and never block waiting for data.
    class Channel
    {
    public:
        virtual ~Channel() = default;

        // Fill request and return true once a complete request has arrived.
        virtual bool Poll(JsonDocument &request) = 0;

        // Send the response to the request just returned by Poll(). Default: the channel cannot reply.
        virtual void Reply(JsonDocument &response) {}

        int ID = -1; // assigned by AddChannel
        bool Enabled = true;
    };

    using PollFunction = std::function<bool(int channelID, JsonDocument &request)>;
    using ReplyFunction = std::function<void(int channelID, JsonDocument &response)>;

    // Channel built from a pair of functions, for transports that don't need their own class.
    class LambdaChannel : public Channel
    {
    public:
        LambdaChannel(PollFunction poll, ReplyFunction reply) : _poll(std::move(poll)), _reply(std::move(reply)) {}

        bool Poll(JsonDocument &request) override { return _poll(ID, request); }

        void Reply(JsonDocument &response) override
        {
            if (_reply)
            {
                _reply(ID, response);
            }
        }

    private:
        PollFunction _poll;
        ReplyFunction _reply;
    };
}
