#include <unity.h>
#include <EspRpc.h>

static std::vector<std::string> pending; // JSON requests the test channel hands out
static std::vector<std::string> replies; // JSON replies it received
static int channelID = -1;

void setUp()
{
    pending.clear();
    replies.clear();
    channelID = EspRpc::AddChannel(
        [](int, JsonDocument &request)
        {
            if (pending.empty())
                return false;
            deserializeJson(request, pending.front());
            pending.erase(pending.begin());
            return true;
        },
        [](int, JsonDocument &response)
        {
            std::string out;
            serializeJson(response, out);
            replies.push_back(out);
        });
}

void tearDown()
{
    EspRpc::RemoveChannel(channelID);
}

void test_calls_registered_function_and_replies()
{
    EspRpc::Register("Add", [](JsonDocument &doc)
                     { doc["Result"] = doc["A"].as<int>() + doc["B"].as<int>(); });
    pending.push_back(R"({"F":"Add","A":2,"B":3})");

    EspRpc::ProcessChannels();

    TEST_ASSERT_EQUAL(1, replies.size());
    TEST_ASSERT_EQUAL_STRING(R"({"F":"Add","A":2,"B":3,"Result":5})", replies[0].c_str());
}

void test_unregistered_function_replies_with_code()
{
    pending.push_back(R"({"F":"Missing"})");

    EspRpc::ProcessChannels();

    TEST_ASSERT_EQUAL(1, replies.size());
    TEST_ASSERT_EQUAL_STRING(R"({"R":2})", replies[0].c_str());
}

void test_request_without_function_name_is_ignored()
{
    pending.push_back(R"({"A":1})");

    EspRpc::ProcessChannels();

    TEST_ASSERT_EQUAL(0, replies.size());
}

void test_disabled_channel_is_not_polled()
{
    EspRpc::SetChannelEnabled(channelID, false);
    pending.push_back(R"({"F":"Missing"})");

    EspRpc::ProcessChannels();

    TEST_ASSERT_EQUAL(1, pending.size());
    TEST_ASSERT_EQUAL(0, replies.size());
}

void test_rpc_can_remove_its_own_channel()
{
    EspRpc::Register("Close", [](JsonDocument &)
                     { EspRpc::RemoveChannel(channelID); });
    pending.push_back(R"({"F":"Close"})");

    EspRpc::ProcessChannels(); // must not touch the removed channel

    TEST_ASSERT_EQUAL(0, replies.size());
    TEST_ASSERT_EQUAL(0, EspRpc::detail::Channels().count(channelID));
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_calls_registered_function_and_replies);
    RUN_TEST(test_unregistered_function_replies_with_code);
    RUN_TEST(test_request_without_function_name_is_ignored);
    RUN_TEST(test_disabled_channel_is_not_polled);
    RUN_TEST(test_rpc_can_remove_its_own_channel);
    return UNITY_END();
}
