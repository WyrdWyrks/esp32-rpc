#pragma once

#include <ESPAsyncWebServer.h>
#include "EspRpc.h"

namespace EspRpc
{
    constexpr size_t MAX_WEB_REQUEST_SIZE = 16384;

    // HTTP is request/response, so this isn't a polled Channel: requests are handled on the web
    // server's task as they arrive (Call() keeps them from running alongside other RPCs).
    //   POST /rpc  MessagePack body {"F":"Name",...} -> MessagePack result
    //   GET  /ping -> "pong"
    //   GET  /     -> JSON filled by deviceInfo, only if deviceInfo is given
    inline void AttachWebServer(AsyncWebServer &server, std::function<void(JsonDocument &info)> deviceInfo = nullptr)
    {
        server.on(
            "/rpc", HTTP_POST, [](AsyncWebServerRequest *) {}, nullptr,
            [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
            {
                if (total > MAX_WEB_REQUEST_SIZE)
                {
                    if (index == 0)
                    {
                        request->send(413, "text/plain", "Request too large");
                    }
                    return;
                }

                // The body can arrive in several chunks; collect it in the request's temp buffer (the server free()s it).
                if (index == 0)
                {
                    request->_tempObject = malloc(total);
                    if (!request->_tempObject)
                    {
                        request->send(500, "text/plain", "Out of memory");
                    }
                }
                if (!request->_tempObject)
                {
                    return;
                }

                memcpy((uint8_t *)request->_tempObject + index, data, len);
                if (index + len < total)
                {
                    return;
                }

                JsonDocument doc;
                if (deserializeMsgPack(doc, (const uint8_t *)request->_tempObject, total))
                {
                    request->send(400, "text/plain", "Invalid MessagePack data");
                    return;
                }

                if (doc[FUNCTION_NAME_FIELD].isNull())
                {
                    request->send(404, "text/plain", "Packet does not contain function name");
                    return;
                }

                switch (Call(doc[FUNCTION_NAME_FIELD].as<std::string>(), doc))
                {
                case Success:
                {
                    AsyncResponseStream *response = request->beginResponseStream("application/msgpack");
                    serializeMsgPack(doc, *response);
                    request->send(response);
                    break;
                }
                case FunctionNotRegistered:
                    request->send(400, "text/plain", "Function not registered");
                    break;
                case FunctionError:
                    request->send(500, "text/plain", "Function error");
                    break;
                default:
                    request->send(500, "text/plain", "Unknown error");
                    break;
                }
            });

        server.on("/ping", HTTP_GET, [](AsyncWebServerRequest *request)
                  { request->send(200, "text/plain", "pong"); });

        if (deviceInfo)
        {
            server.on("/", HTTP_GET, [deviceInfo](AsyncWebServerRequest *request)
                      {
                          JsonDocument doc;
                          deviceInfo(doc);
                          AsyncResponseStream *response = request->beginResponseStream("application/json");
                          serializeJson(doc, *response);
                          request->send(response); });
        }
    }
}
