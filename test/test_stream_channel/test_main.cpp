#include <unity.h>
#include <Arduino.h> // test/fakes stand-in
#include <StreamChannel.h>

static Stream stream;

void setUp()
{
    stream = Stream();
}

void tearDown() {}

void test_parses_request_line()
{
    EspRpc::StreamChannel channel(stream);
    stream.in = "RPC-->{\"F\":\"Add\",\"A\":2}\n";
    JsonDocument doc;

    TEST_ASSERT_TRUE(channel.Poll(doc));
    TEST_ASSERT_EQUAL_STRING("Add", doc["F"].as<const char *>());
    TEST_ASSERT_EQUAL(2, doc["A"].as<int>());
}

void test_ignores_lines_without_prefix()
{
    EspRpc::StreamChannel channel(stream);
    stream.in = "I (123) boot: some log line\n{\"F\":\"Add\"}\n";
    JsonDocument doc;

    TEST_ASSERT_FALSE(channel.Poll(doc));
}

void test_ignores_invalid_json()
{
    EspRpc::StreamChannel channel(stream);
    stream.in = "RPC-->{not json\n";
    JsonDocument doc;

    TEST_ASSERT_FALSE(channel.Poll(doc));
}

void test_line_split_across_polls()
{
    EspRpc::StreamChannel channel(stream);
    JsonDocument doc;

    stream.in = "RPC-->{\"F\":";
    TEST_ASSERT_FALSE(channel.Poll(doc));

    stream.in = "\"Add\"}\n";
    TEST_ASSERT_TRUE(channel.Poll(doc));
    TEST_ASSERT_EQUAL_STRING("Add", doc["F"].as<const char *>());
}

void test_one_request_per_poll()
{
    EspRpc::StreamChannel channel(stream);
    stream.in = "RPC-->{\"F\":\"One\"}\nRPC-->{\"F\":\"Two\"}\n";
    JsonDocument doc;

    TEST_ASSERT_TRUE(channel.Poll(doc));
    TEST_ASSERT_EQUAL_STRING("One", doc["F"].as<const char *>());
    TEST_ASSERT_TRUE(channel.Poll(doc));
    TEST_ASSERT_EQUAL_STRING("Two", doc["F"].as<const char *>());
    TEST_ASSERT_FALSE(channel.Poll(doc));
}

void test_drops_overlong_line_and_recovers()
{
    EspRpc::StreamChannel channel(stream, 16);
    stream.in = "RPC-->{\"F\":\"ThisNameIsTooLong\"}\nRPC-->{\"F\":\"Ok\"}\n";
    JsonDocument doc;

    TEST_ASSERT_TRUE(channel.Poll(doc));
    TEST_ASSERT_EQUAL_STRING("Ok", doc["F"].as<const char *>());
}

void test_reply_format()
{
    EspRpc::StreamChannel channel(stream);
    JsonDocument doc;
    doc["R"] = 2;

    channel.Reply(doc);

    TEST_ASSERT_EQUAL_STRING("RPC<--{\"R\":2}\r\n", stream.out.c_str());
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_parses_request_line);
    RUN_TEST(test_ignores_lines_without_prefix);
    RUN_TEST(test_ignores_invalid_json);
    RUN_TEST(test_line_split_across_polls);
    RUN_TEST(test_one_request_per_poll);
    RUN_TEST(test_drops_overlong_line_and_recovers);
    RUN_TEST(test_reply_format);
    return UNITY_END();
}
