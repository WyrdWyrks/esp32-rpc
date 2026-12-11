#pragma once

// Minimal stand-in for Arduino's Stream so StreamChannel can be tested on the host.
// Bytes to read are queued in `in`; everything written collects in `out`.

#include <cstdint>
#include <cstring>
#include <string>

class Stream
{
public:
    std::string in;
    std::string out;

    int available() { return (int)in.size(); }

    int read()
    {
        if (in.empty())
            return -1;
        unsigned char c = in[0];
        in.erase(0, 1);
        return c;
    }

    // write() overloads also let ArduinoJson serialize straight into the stream.
    size_t write(uint8_t c)
    {
        out += (char)c;
        return 1;
    }

    size_t write(const uint8_t *data, size_t length)
    {
        out.append((const char *)data, length);
        return length;
    }

    size_t print(const char *s)
    {
        out += s;
        return strlen(s);
    }

    size_t println()
    {
        out += "\r\n";
        return 2;
    }
};
