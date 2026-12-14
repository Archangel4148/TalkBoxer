#include "SerialPort.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdlib>
#include <memory>
#include <utility>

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
#include <dirent.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace talkbox {
namespace {

int trailingNumber(const std::string& name) {
    std::size_t index = name.size();
    while (index > 0 && std::isdigit(static_cast<unsigned char>(name[index - 1])) != 0) {
        --index;
    }
    if (index == name.size()) {
        return -1;
    }
    return std::atoi(name.c_str() + index);
}

void sortPortNames(std::vector<std::string>& names) {
    std::sort(names.begin(), names.end(), [](const std::string& left, const std::string& right) {
        const int leftNumber = trailingNumber(left);
        const int rightNumber = trailingNumber(right);
        if (leftNumber != rightNumber) {
            return leftNumber < rightNumber;
        }
        return left < right;
    });
}

}  // namespace

SerialOpenFailure classifySerialOpenError(unsigned long platformCode) {
#ifdef _WIN32
    switch (platformCode) {
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND:
    case ERROR_INVALID_NAME:
        return SerialOpenFailure::NotFound;
    case ERROR_SHARING_VIOLATION:
    case ERROR_BUSY:
        return SerialOpenFailure::Busy;
    case ERROR_ACCESS_DENIED:
        return SerialOpenFailure::AccessDenied;
    default:
        return SerialOpenFailure::Other;
    }
#else
    switch (platformCode) {
    case ENOENT:
    case ENOTDIR:
    case ENODEV:
    case ENXIO:
        return SerialOpenFailure::NotFound;
    case EBUSY:
        return SerialOpenFailure::Busy;
    case EACCES:
    case EPERM:
        return SerialOpenFailure::AccessDenied;
    default:
        return SerialOpenFailure::Other;
    }
#endif
}

std::string describeSerialOpenFailure(const std::string& portName,
                                      SerialOpenFailure failure,
                                      unsigned long platformCode) {
    switch (failure) {
    case SerialOpenFailure::NotFound:
        return "Could not open " + portName + ": no such serial device.";
    case SerialOpenFailure::Busy:
        return "Could not open " + portName + ": the port is already open in another program.";
    case SerialOpenFailure::AccessDenied:
#ifdef _WIN32
        return "Could not open " + portName + ": access denied.";
#else
        return "Could not open " + portName +
               ": permission denied. Check that this user is in the dialout group.";
#endif
    case SerialOpenFailure::Other:
        break;
    }
    return "Could not open " + portName + ": system error " + std::to_string(platformCode) + ".";
}

bool serialReadShouldRetry(unsigned long platformCode) {
#ifdef _WIN32
    return platformCode == ERROR_TIMEOUT || platformCode == WAIT_TIMEOUT;
#else
    return platformCode == static_cast<unsigned long>(EINTR) ||
           platformCode == static_cast<unsigned long>(EAGAIN) ||
           platformCode == static_cast<unsigned long>(EWOULDBLOCK);
#endif
}

#ifdef _WIN32

namespace {

std::wstring widen(const std::string& text) {
    if (text.empty()) {
        return {};
    }
    const int size = MultiByteToWideChar(CP_UTF8,
                                         MB_ERR_INVALID_CHARS,
                                         text.data(),
                                         static_cast<int>(text.size()),
                                         nullptr,
                                         0);
    if (size <= 0) {
        return {};
    }
    std::wstring wide(static_cast<std::size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8,
                        MB_ERR_INVALID_CHARS,
                        text.data(),
                        static_cast<int>(text.size()),
                        wide.data(),
                        size);
    return wide;
}

std::string narrow(const std::wstring& text) {
    if (text.empty()) {
        return {};
    }
    const int size = WideCharToMultiByte(
        CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    if (size <= 0) {
        return {};
    }
    std::string out(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8,
                        0,
                        text.data(),
                        static_cast<int>(text.size()),
                        out.data(),
                        size,
                        nullptr,
                        nullptr);
    return out;
}

std::wstring devicePath(const std::string& portName) {
    const std::wstring wide = widen(portName);
    if (wide.empty()) {
        return {};
    }
    if (portName.rfind("\\\\.\\", 0) == 0 || portName.rfind("//./", 0) == 0) {
        return wide;
    }
    return L"\\\\.\\" + wide;
}

}  // namespace

struct SerialPort::Os {
    HANDLE handle = INVALID_HANDLE_VALUE;
    std::atomic<bool> closed{false};

    ~Os() {
        if (handle != INVALID_HANDLE_VALUE) {
            CloseHandle(handle);
            handle = INVALID_HANDLE_VALUE;
        }
    }
};

std::vector<std::string> listSerialPorts() {
    std::vector<wchar_t> buffer(16 * 1024);
    DWORD written = 0;
    for (;;) {
        written = QueryDosDeviceW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (written != 0) {
            break;
        }
        if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || buffer.size() > 1024u * 1024u) {
            return {};
        }
        buffer.resize(buffer.size() * 2);
    }

    std::vector<std::string> names;
    const wchar_t* const end = buffer.data() + written;
    for (const wchar_t* cursor = buffer.data(); cursor < end && *cursor != L'\0';) {
        const std::wstring wide(cursor);
        const std::size_t step = wide.size() + 1;
        if (cursor + step > end) {
            break;
        }
        cursor += step;
        if (wide.size() < 4 || wide.compare(0, 3, L"COM") != 0) {
            continue;
        }
        bool digits = true;
        for (std::size_t i = 3; i < wide.size(); ++i) {
            if (wide[i] < L'0' || wide[i] > L'9') {
                digits = false;
                break;
            }
        }
        if (!digits) {
            continue;
        }
        names.push_back(narrow(wide));
    }
    sortPortNames(names);
    return names;
}

SerialPort::SerialPort(std::unique_ptr<Os> os) : os_(std::move(os)) {}

SerialPort::~SerialPort() { close(); }

std::shared_ptr<SerialPort> SerialPort::open(const std::string& portName, std::string& error) {
    if (portName.empty()) {
        error = "Serial port name is empty.";
        return nullptr;
    }

    const std::wstring path = devicePath(portName);
    if (path.empty()) {
        error = describeSerialOpenFailure(portName, SerialOpenFailure::Other, ERROR_INVALID_NAME);
        return nullptr;
    }

    struct HandleGuard {
        HANDLE handle = INVALID_HANDLE_VALUE;
        ~HandleGuard() {
            if (handle != INVALID_HANDLE_VALUE) {
                CloseHandle(handle);
            }
        }
    } guard;

    guard.handle = CreateFileW(path.c_str(),
                               GENERIC_READ | GENERIC_WRITE,
                               0,
                               nullptr,
                               OPEN_EXISTING,
                               0,
                               nullptr);
    if (guard.handle == INVALID_HANDLE_VALUE) {
        const DWORD code = GetLastError();
        error = describeSerialOpenFailure(portName, classifySerialOpenError(code), code);
        return nullptr;
    }

    DCB dcb{};
    dcb.DCBlength = sizeof(dcb);
    if (!GetCommState(guard.handle, &dcb)) {
        const DWORD code = GetLastError();
        error = describeSerialOpenFailure(portName, SerialOpenFailure::Other, code);
        return nullptr;
    }

    // fNull must stay off. A dropped 0x00 is a lost MIDI data byte and the
    // parser would stay misaligned. fBinary is required for the same reason.
    dcb.BaudRate = CBR_115200;
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fBinary = TRUE;
    dcb.fParity = FALSE;
    dcb.fOutxCtsFlow = FALSE;
    dcb.fOutxDsrFlow = FALSE;
    dcb.fDtrControl = DTR_CONTROL_ENABLE;
    dcb.fDsrSensitivity = FALSE;
    dcb.fTXContinueOnXoff = FALSE;
    dcb.fOutX = FALSE;
    dcb.fInX = FALSE;
    dcb.fErrorChar = FALSE;
    dcb.fNull = FALSE;
    dcb.fRtsControl = RTS_CONTROL_DISABLE;
    dcb.fAbortOnError = FALSE;
    if (!SetCommState(guard.handle, &dcb)) {
        const DWORD code = GetLastError();
        error = describeSerialOpenFailure(portName, SerialOpenFailure::Other, code);
        return nullptr;
    }

    COMMTIMEOUTS timeouts{};
    timeouts.ReadIntervalTimeout = MAXDWORD;
    timeouts.ReadTotalTimeoutMultiplier = MAXDWORD;
    timeouts.ReadTotalTimeoutConstant = 200;
    if (!SetCommTimeouts(guard.handle, &timeouts)) {
        const DWORD code = GetLastError();
        error = describeSerialOpenFailure(portName, SerialOpenFailure::Other, code);
        return nullptr;
    }
    if (!EscapeCommFunction(guard.handle, SETDTR)) {
        const DWORD code = GetLastError();
        error = describeSerialOpenFailure(portName, SerialOpenFailure::Other, code);
        return nullptr;
    }

    auto os = std::make_unique<Os>();
    os->handle = guard.handle;
    guard.handle = INVALID_HANDLE_VALUE;
    error.clear();
    return std::shared_ptr<SerialPort>(new SerialPort(std::move(os)));
}

int SerialPort::read(std::uint8_t* data, std::size_t size) {
    if (data == nullptr || size == 0 || !os_) {
        return -1;
    }
    const DWORD want = size > static_cast<std::size_t>(MAXDWORD) ? MAXDWORD : static_cast<DWORD>(size);
    while (!os_->closed.load()) {
        DWORD got = 0;
        if (!ReadFile(os_->handle, data, want, &got, nullptr)) {
            const DWORD code = GetLastError();
            if (os_->closed.load() || !serialReadShouldRetry(code)) {
                return 0;
            }
            continue;
        }
        if (got > 0) {
            return static_cast<int>(got);
        }
        if (os_->closed.load()) {
            return 0;
        }
        // The 200ms timeout elapsed with an empty buffer. Keep waiting.
        // Calibration holds the board silent for about 14 seconds.
    }
    return 0;
}

void SerialPort::close() {
    if (!os_ || os_->closed.exchange(true)) {
        return;
    }
    if (os_->handle == INVALID_HANDLE_VALUE) {
        return;
    }
    DCB dcb{};
    dcb.DCBlength = sizeof(dcb);
    if (GetCommState(os_->handle, &dcb)) {
        dcb.fDtrControl = DTR_CONTROL_DISABLE;
        SetCommState(os_->handle, &dcb);
    }
    EscapeCommFunction(os_->handle, CLRDTR);
}

#else

namespace {

bool isUsbSerialName(const std::string& name) {
    const bool acm = name.rfind("ttyACM", 0) == 0;
    const bool usb = name.rfind("ttyUSB", 0) == 0;
    if (!acm && !usb) {
        return false;
    }
    if (name.size() <= 6) {
        return false;
    }
    for (std::size_t i = 6; i < name.size(); ++i) {
        if (std::isdigit(static_cast<unsigned char>(name[i])) == 0) {
            return false;
        }
    }
    return true;
}

}  // namespace

struct SerialPort::Os {
    int fd = -1;
    int wake[2] = {-1, -1};
    std::atomic<bool> closed{false};

    ~Os() {
        if (fd >= 0) {
            ::close(fd);
            fd = -1;
        }
        if (wake[0] >= 0) {
            ::close(wake[0]);
            wake[0] = -1;
        }
        if (wake[1] >= 0) {
            ::close(wake[1]);
            wake[1] = -1;
        }
    }
};

std::vector<std::string> listSerialPorts() {
    std::vector<std::string> names;
    DIR* dir = ::opendir("/dev");
    if (dir == nullptr) {
        return names;
    }
    while (dirent* entry = ::readdir(dir)) {
        const std::string name = entry->d_name;
        if (isUsbSerialName(name)) {
            names.push_back("/dev/" + name);
        }
    }
    ::closedir(dir);
    sortPortNames(names);
    return names;
}

SerialPort::SerialPort(std::unique_ptr<Os> os) : os_(std::move(os)) {}

SerialPort::~SerialPort() { close(); }

std::shared_ptr<SerialPort> SerialPort::open(const std::string& portName, std::string& error) {
    if (portName.empty()) {
        error = "Serial port name is empty.";
        return nullptr;
    }

    struct FdGuard {
        int fds[3] = {-1, -1, -1};
        ~FdGuard() {
            for (int& fd : fds) {
                if (fd >= 0) {
                    ::close(fd);
                    fd = -1;
                }
            }
        }
    } guard;

    guard.fds[0] = ::open(portName.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
    if (guard.fds[0] < 0) {
        const int code = errno;
        error = describeSerialOpenFailure(
            portName, classifySerialOpenError(static_cast<unsigned long>(code)), static_cast<unsigned long>(code));
        return nullptr;
    }
    if (::pipe(guard.fds + 1) != 0) {
        const int code = errno;
        error = describeSerialOpenFailure(portName, SerialOpenFailure::Other, static_cast<unsigned long>(code));
        return nullptr;
    }
    ::fcntl(guard.fds[1], F_SETFD, FD_CLOEXEC);
    ::fcntl(guard.fds[2], F_SETFD, FD_CLOEXEC);
    const int wakeFlags = ::fcntl(guard.fds[2], F_GETFL, 0);
    if (wakeFlags >= 0) {
        ::fcntl(guard.fds[2], F_SETFL, wakeFlags | O_NONBLOCK);
    }

    termios tty{};
    if (tcgetattr(guard.fds[0], &tty) != 0) {
        const int code = errno;
        error = describeSerialOpenFailure(portName, SerialOpenFailure::Other, static_cast<unsigned long>(code));
        return nullptr;
    }
    cfsetispeed(&tty, B115200);
    cfsetospeed(&tty, B115200);
    tty.c_iflag &= ~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON | IXOFF | IXANY);
    tty.c_oflag &= ~OPOST;
    tty.c_lflag &= ~(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
    tty.c_cflag &= ~(CSIZE | PARENB | CSTOPB | CRTSCTS);
    tty.c_cflag |= CS8 | CLOCAL | CREAD;
    tty.c_cc[VMIN] = 0;
    tty.c_cc[VTIME] = 0;
    if (tcsetattr(guard.fds[0], TCSANOW, &tty) != 0) {
        const int code = errno;
        error = describeSerialOpenFailure(portName, SerialOpenFailure::Other, static_cast<unsigned long>(code));
        return nullptr;
    }
    if (ioctl(guard.fds[0], TIOCEXCL) != 0) {
        const int code = errno;
        error = describeSerialOpenFailure(
            portName, classifySerialOpenError(static_cast<unsigned long>(code)), static_cast<unsigned long>(code));
        return nullptr;
    }
    int dtr = TIOCM_DTR;
    if (ioctl(guard.fds[0], TIOCMBIS, &dtr) != 0) {
        const int code = errno;
        error = describeSerialOpenFailure(portName, SerialOpenFailure::Other, static_cast<unsigned long>(code));
        return nullptr;
    }

    auto os = std::make_unique<Os>();
    os->fd = guard.fds[0];
    os->wake[0] = guard.fds[1];
    os->wake[1] = guard.fds[2];
    guard.fds[0] = -1;
    guard.fds[1] = -1;
    guard.fds[2] = -1;
    error.clear();
    return std::shared_ptr<SerialPort>(new SerialPort(std::move(os)));
}

int SerialPort::read(std::uint8_t* data, std::size_t size) {
    if (data == nullptr || size == 0 || !os_) {
        return -1;
    }
    while (!os_->closed.load()) {
        pollfd pfds[2]{};
        pfds[0].fd = os_->fd;
        pfds[0].events = POLLIN;
        pfds[1].fd = os_->wake[0];
        pfds[1].events = POLLIN;

        const int ready = ::poll(pfds, 2, 200);
        if (os_->closed.load()) {
            return 0;
        }
        if (ready < 0) {
            if (serialReadShouldRetry(static_cast<unsigned long>(errno))) {
                continue;
            }
            return -1;
        }
        if (ready == 0) {
            // Timeout with no bytes. Calibration holds the board silent for
            // about 14 seconds, so this is not a disconnect.
            continue;
        }
        if ((pfds[0].revents & POLLIN) != 0) {
            const ssize_t n = ::read(os_->fd, data, size);
            if (n > 0) {
                return static_cast<int>(n);
            }
            if (n == 0) {
                return 0;
            }
            if (serialReadShouldRetry(static_cast<unsigned long>(errno))) {
                continue;
            }
            return 0;
        }
        if ((pfds[0].revents & (POLLERR | POLLHUP | POLLNVAL)) != 0) {
            return 0;
        }
        if ((pfds[1].revents & POLLIN) != 0) {
            return 0;
        }
    }
    return 0;
}

void SerialPort::close() {
    if (!os_ || os_->closed.exchange(true)) {
        return;
    }
    if (os_->fd >= 0) {
        int dtr = TIOCM_DTR;
        ioctl(os_->fd, TIOCMBIC, &dtr);
    }
    if (os_->wake[1] >= 0) {
        const char byte = 1;
        (void)::write(os_->wake[1], &byte, 1);
    }
}

#endif

}  // namespace talkbox
