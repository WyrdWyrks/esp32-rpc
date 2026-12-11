# esp32-rpc

Remote procedure calls for ESP32 (Arduino framework). You register named functions, and requests reach them over one or more **channels**: Serial or any `Stream`, an `AsyncWebServer`, or a transport you write yourself.

```ini
lib_deps = https://github.com/WyrdWyrks/esp32-rpc.git#v0.1.0   ; pin a release tag
```

## Usage

```cpp
#include <EspRpc.h>
#include <StreamChannel.h>
#include <WebServerRpc.h>

EspRpc::Register("Add", [](JsonDocument &doc) {
    doc["Result"] = doc["A"].as<int>() + doc["B"].as<int>();
});

EspRpc::AddChannel(std::unique_ptr<EspRpc::Channel>(new EspRpc::StreamChannel(Serial)));
EspRpc::AttachWebServer(server);   // optional
EspRpc::Start(/* priority */ 1);   // task that polls channels every 100 ms
```

A request is a JSON or MessagePack object. Field `"F"` holds the function name, and the other fields are its arguments. The function edits the same document, and that document is sent back as the reply. If the call fails, the reply is `{"R": <code>}`, where `2` means the function isn't registered.

## Built-in transports

| Transport | Request | Response |
|---|---|---|
| `StreamChannel(stream)` | `RPC-->{"F":"Add","A":2,"B":3}\n` | `RPC<--{...}\n` |
| `AttachWebServer(server, deviceInfo)` | `POST /rpc` with a MessagePack body | MessagePack body, or an HTTP error |

`AttachWebServer` also serves `GET /ping` (returns `pong`). If you pass `deviceInfo`, it also serves `GET /`, returning the JSON that callback fills in.

## Your own channel

Subclass `EspRpc::Channel`. `Poll()` must not block, because every channel is polled from the same task:

```cpp
class MyChannel : public EspRpc::Channel {
public:
    bool Poll(JsonDocument &request) override { /* fill request, return true when one arrived */ }
    void Reply(JsonDocument &response) override { /* send it back */ }
};
int id = EspRpc::AddChannel(std::unique_ptr<EspRpc::Channel>(new MyChannel()));
```

Or pass two functions instead: `EspRpc::AddChannel(pollFn, replyFn)`, where each one receives the channel ID.

Use `SetChannelEnabled(id, bool)` and `RemoveChannel(id)` to manage channels. If you'd rather run polling from your own task, call `ProcessChannels()` there instead of `Start()`.

## Threading

Function calls and channel changes all share one lock. So RPC functions never run at the same time, even when web requests arrive on the web server's task. RPC functions may register functions and add or remove channels, including the channel the current request came in on.

## Development

```
pio test -e native   # core unit tests on the host
pio run -e esp32     # build examples/Basic
```

CI runs both on every push to `main` and on every pull request.

## Releasing

Go to **Actions → Release → Run workflow** on `main` and enter a version such as `0.2.0`. The workflow:

1. Runs CI.
2. Sets the version in `library.json` and commits that to `main`.
3. Tags the commit `v0.2.0`.
4. Creates a GitHub release with notes generated from the commits since the last release.

A version with a suffix, such as `0.2.0-beta.1`, is published as a pre-release.
