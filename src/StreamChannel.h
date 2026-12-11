#pragma once

#include <Arduino.h>
#include <string>
#include "RpcChannel.h"

namespace EspRpc
{
    // Line-based JSON RPC over any Arduino Stream: Serial, Serial1, USB CDC, a WiFiClient...
    // Request:  RPC-->{"F":"Name",...}\n
    // Response: RPC<--{...}\n
    // Lines without the request prefix (log output, typing) are ignored.
    class StreamChannel : public Channel
    {
    public:
        static constexpr const char *REQUEST_PREFIX = "RPC-->";
        static constexpr const char *RESPONSE_PREFIX = "RPC<--";

        explicit StreamChannel(Stream &stream, size_t maxLineLength = 4096) : _stream(stream), _maxLineLength(maxLineLength) {}

        bool Poll(JsonDocument &request) override
        {
            // Read only what's buffered so the RPC task never blocks on a partial line.
            while (_stream.available() > 0)
            {
                char c = (char)_stream.read();
                if (c != '\n')
                {
                    if (_line.size() < _maxLineLength)
                    {
                        _line += c;
                    }
                    else
                    {
                        _overflowed = true;
                    }
                    continue;
                }

                bool isRequest = !_overflowed && _line.rfind(REQUEST_PREFIX, 0) == 0 &&
                                 deserializeJson(request, _line.c_str() + strlen(REQUEST_PREFIX)) == DeserializationError::Ok;
                _line.clear();
                _overflowed = false;
                if (isRequest)
                {
                    return true; // anything still buffered is read on the next poll
                }
            }

            return false;
        }

        void Reply(JsonDocument &response) override
        {
            _stream.print(RESPONSE_PREFIX);
            serializeJson(response, _stream);
            _stream.println();
        }

    private:
        Stream &_stream;
        size_t _maxLineLength;
        std::string _line;
        bool _overflowed = false; // current line was too long; drop it at the newline
    };
}
