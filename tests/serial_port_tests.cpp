#include "harness.hpp"

#include "SerialPort.hpp"

#include <memory>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <cerrno>
#endif

TEST(empty_serial_name_is_rejected) {
    std::string error;
    const std::shared_ptr<talkbox::SerialPort> port = talkbox::SerialPort::open("", error);
    EXPECT(port == nullptr);
    EXPECT_EQ(error, std::string("Serial port name is empty."));
}

TEST(serial_open_failure_text) {
    EXPECT_EQ(talkbox::describeSerialOpenFailure("COM5", talkbox::SerialOpenFailure::NotFound, 2),
              std::string("Could not open COM5: no such serial device."));
    EXPECT_EQ(talkbox::describeSerialOpenFailure("COM5", talkbox::SerialOpenFailure::Busy, 32),
              std::string("Could not open COM5: the port is already open in another program."));
    EXPECT_EQ(talkbox::describeSerialOpenFailure("COM5", talkbox::SerialOpenFailure::Other, 99),
              std::string("Could not open COM5: system error 99."));
#ifdef _WIN32
    EXPECT_EQ(talkbox::describeSerialOpenFailure("COM5", talkbox::SerialOpenFailure::AccessDenied, 5),
              std::string("Could not open COM5: access denied."));
    EXPECT(talkbox::classifySerialOpenError(ERROR_FILE_NOT_FOUND) == talkbox::SerialOpenFailure::NotFound);
    EXPECT(talkbox::classifySerialOpenError(ERROR_PATH_NOT_FOUND) == talkbox::SerialOpenFailure::NotFound);
    EXPECT(talkbox::classifySerialOpenError(ERROR_SHARING_VIOLATION) == talkbox::SerialOpenFailure::Busy);
    EXPECT(talkbox::classifySerialOpenError(ERROR_BUSY) == talkbox::SerialOpenFailure::Busy);
    EXPECT(talkbox::classifySerialOpenError(ERROR_ACCESS_DENIED) == talkbox::SerialOpenFailure::AccessDenied);
    EXPECT(talkbox::classifySerialOpenError(ERROR_INVALID_NAME) == talkbox::SerialOpenFailure::NotFound);
    EXPECT(talkbox::serialReadShouldRetry(ERROR_TIMEOUT));
    EXPECT(talkbox::serialReadShouldRetry(WAIT_TIMEOUT));
    EXPECT(!talkbox::serialReadShouldRetry(ERROR_DEVICE_NOT_CONNECTED));
    EXPECT(!talkbox::serialReadShouldRetry(ERROR_ACCESS_DENIED));
#else
    EXPECT_EQ(talkbox::describeSerialOpenFailure("/dev/ttyACM0", talkbox::SerialOpenFailure::AccessDenied, EACCES),
              std::string("Could not open /dev/ttyACM0: permission denied. Check that this user is in the dialout group."));
    EXPECT(talkbox::classifySerialOpenError(ENOENT) == talkbox::SerialOpenFailure::NotFound);
    EXPECT(talkbox::classifySerialOpenError(ENOTDIR) == talkbox::SerialOpenFailure::NotFound);
    EXPECT(talkbox::classifySerialOpenError(ENODEV) == talkbox::SerialOpenFailure::NotFound);
    EXPECT(talkbox::classifySerialOpenError(EBUSY) == talkbox::SerialOpenFailure::Busy);
    EXPECT(talkbox::classifySerialOpenError(EACCES) == talkbox::SerialOpenFailure::AccessDenied);
    EXPECT(talkbox::classifySerialOpenError(EPERM) == talkbox::SerialOpenFailure::AccessDenied);
    EXPECT(talkbox::serialReadShouldRetry(static_cast<unsigned long>(EINTR)));
    EXPECT(talkbox::serialReadShouldRetry(static_cast<unsigned long>(EAGAIN)));
    EXPECT(!talkbox::serialReadShouldRetry(static_cast<unsigned long>(EIO)));
    EXPECT(!talkbox::serialReadShouldRetry(static_cast<unsigned long>(ENODEV)));
#endif
}

TEST(missing_serial_port_is_reported_and_not_opened) {
#ifdef _WIN32
    const char* name = "COM255";
#else
    const char* name = "/dev/talkbox-no-such-port";
#endif
    std::string error = "unchanged";
    const std::shared_ptr<talkbox::SerialPort> port = talkbox::SerialPort::open(name, error);
    EXPECT(port == nullptr);
    EXPECT(error.find("no such serial device") != std::string::npos);
}

TEST(listed_serial_port_names_are_device_names) {
    const std::vector<std::string> names = talkbox::listSerialPorts();
    for (const std::string& name : names) {
        EXPECT(!name.empty());
#ifdef _WIN32
        EXPECT(name.rfind("COM", 0) == 0);
#else
        EXPECT(name.rfind("/dev/tty", 0) == 0);
#endif
    }
}
