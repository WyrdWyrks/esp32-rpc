#include <Arduino.h>
#include <WiFi.h>
#include <EspRpc.h>
#include <StreamChannel.h>
#include <WebServerRpc.h>

AsyncWebServer server(80);

void setup()
{
    Serial.begin(115200);

    // Send over serial:  RPC-->{"F":"Add","A":2,"B":3}
    // Reply:             RPC<--{"F":"Add","A":2,"B":3,"Result":5}
    EspRpc::Register("Add", [](JsonDocument &doc)
                     { doc["Result"] = doc["A"].as<int>() + doc["B"].as<int>(); });

    EspRpc::AddChannel(std::unique_ptr<EspRpc::Channel>(new EspRpc::StreamChannel(Serial)));

    WiFi.softAP("esp32-rpc");
    EspRpc::AttachWebServer(server, [](JsonDocument &info)
                            { info["DeviceName"] = "esp32-rpc example"; });
    server.begin();

    EspRpc::Start(1);
}

void loop()
{
    vTaskDelete(nullptr);
}
