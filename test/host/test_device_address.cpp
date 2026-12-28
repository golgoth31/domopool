#include <cassert>
#include <cstdint>
#include <cstring>

#include "DeviceAddress.h"

void testExactOutput()
{
    const uint8_t address[8] = {40, 0, 1, 2, 3, 4, 5, 255};
    char destination[32];

    assert(formatDeviceAddress(address, destination, sizeof(destination)));
    assert(strcmp(destination, "40.0.1.2.3.4.5.255") == 0);
}

void testMaximumLengthOutput()
{
    const uint8_t address[8] = {255, 255, 255, 255, 255, 255, 255, 255};
    char destination[32];

    assert(formatDeviceAddress(address, destination, sizeof(destination)));
    assert(strcmp(destination, "255.255.255.255.255.255.255.255") == 0);
}

void testTruncationIsTerminatedAndBounded()
{
    const uint8_t address[8] = {255, 255, 255, 255, 255, 255, 255, 255};
    struct
    {
        char destination[31];
        char guard;
    } buffer;
    memset(buffer.destination, 'X', sizeof(buffer.destination));
    buffer.guard = 'G';

    assert(!formatDeviceAddress(address, buffer.destination, sizeof(buffer.destination)));
    assert(strcmp(buffer.destination, "255.255.255.255.255.255.255.25") == 0);
    assert(buffer.destination[sizeof(buffer.destination) - 1] == '\0');
    assert(buffer.guard == 'G');
}

void testZeroCapacityDoesNotWrite()
{
    const uint8_t address[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    char destination = 'X';

    assert(!formatDeviceAddress(address, &destination, 0));
    assert(destination == 'X');
}

void testStoreDeviceAddressSuccess()
{
    const uint8_t address[8] = {40, 0, 1, 2, 3, 4, 5, 255};
    const char expected[] = "40.0.1.2.3.4.5.255";
    struct
    {
        char destination[32];
        char guard;
    } buffer;
    memset(buffer.destination, 'X', sizeof(buffer.destination));
    buffer.guard = 'G';

    assert(storeDeviceAddress(address, buffer.destination, sizeof(buffer.destination)));
    assert(strcmp(buffer.destination, expected) == 0);
    assert(buffer.destination[sizeof(expected)] == 'X');
    assert(buffer.guard == 'G');
}

void testStoreDeviceAddressExactCapacitySuccess()
{
    const uint8_t address[8] = {255, 255, 255, 255, 255, 255, 255, 255};
    char destination[32];

    assert(storeDeviceAddress(address, destination, sizeof(destination)));
    assert(strcmp(destination, "255.255.255.255.255.255.255.255") == 0);
}

void testStoreDeviceAddressFailureLeavesDestinationUnchanged()
{
    const uint8_t address[8] = {255, 255, 255, 255, 255, 255, 255, 255};
    char destination[31];
    char original[31];
    memset(destination, 'X', sizeof(destination));
    memcpy(original, destination, sizeof(destination));

    assert(!storeDeviceAddress(address, destination, sizeof(destination)));
    assert(memcmp(destination, original, sizeof(destination)) == 0);
}

void testStoreDeviceAddressZeroCapacityLeavesDestinationUnchanged()
{
    const uint8_t address[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    char destination = 'X';

    assert(!storeDeviceAddress(address, &destination, 0));
    assert(destination == 'X');
}

int main()
{
    testExactOutput();
    testMaximumLengthOutput();
    testTruncationIsTerminatedAndBounded();
    testZeroCapacityDoesNotWrite();
    testStoreDeviceAddressSuccess();
    testStoreDeviceAddressExactCapacitySuccess();
    testStoreDeviceAddressFailureLeavesDestinationUnchanged();
    testStoreDeviceAddressZeroCapacityLeavesDestinationUnchanged();
}
