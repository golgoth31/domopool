#include <unity.h>
#include <fstream>
#include <string>

static std::string read_source()
{
    std::ifstream file("src/main.cpp");
    return std::string((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

static bool contains(const std::string& text, const std::string& needle)
{
    return text.find(needle) != std::string::npos;
}

void test_one_wire_bus_is_25()
{
    TEST_ASSERT_TRUE(contains(read_source(), "#define ONE_WIRE_BUS 25"));
}

void test_relay_pins_match_firmware()
{
    const std::string source = read_source();
    TEST_ASSERT_TRUE(contains(source, "#define filterPin 13"));
    TEST_ASSERT_TRUE(contains(source, "#define phPin 32"));
    TEST_ASSERT_TRUE(contains(source, "#define chPin 33"));
    TEST_ASSERT_TRUE(contains(source, "#define lightPin 16"));
}

void test_i2c_pins_match_firmware()
{
    const std::string source = read_source();
    TEST_ASSERT_TRUE(contains(source, "#define PIN_SDA 26"));
    TEST_ASSERT_TRUE(contains(source, "#define PIN_SCL 27"));
    TEST_ASSERT_TRUE(contains(source, "#define pressure_adc_pin 3"));
}

void test_ads1115_address_is_0x48()
{
    TEST_ASSERT_TRUE(contains(read_source(), "ADS1115 ads(0x48);"));
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_one_wire_bus_is_25);
    RUN_TEST(test_relay_pins_match_firmware);
    RUN_TEST(test_i2c_pins_match_firmware);
    RUN_TEST(test_ads1115_address_is_0x48);
    return UNITY_END();
}
