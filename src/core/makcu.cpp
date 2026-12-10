#include "makcu.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdio>
#include <cstdlib>

namespace {

constexpr DWORD kBaudRate = 4000000;

HANDLE ToHandle(void* handle) { return static_cast<HANDLE>(handle); }

const char* ButtonName(int button) {
    switch (button) {
        case 2:  return "right";
        case 4:  return "middle";
        default: return "left";
    }
}

} // namespace

MakcuClient::~MakcuClient() {
    Disconnect();
}

bool MakcuClient::Connect(const std::string& port) {
    Disconnect();
    if (port.empty()) return false;

    const std::string path = "\\\\.\\" + port;
    HANDLE handle = CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                                OPEN_EXISTING, 0, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        return false;
    }

    DCB dcb{};
    dcb.DCBlength = sizeof(dcb);
    if (!GetCommState(handle, &dcb)) {
        CloseHandle(handle);
        return false;
    }

    dcb.BaudRate = kBaudRate;
    dcb.ByteSize = 8;
    dcb.Parity   = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fBinary  = TRUE;
    dcb.fDtrControl = DTR_CONTROL_ENABLE;
    dcb.fRtsControl = RTS_CONTROL_ENABLE;

    if (!SetCommState(handle, &dcb)) {
        CloseHandle(handle);
        return false;
    }

    COMMTIMEOUTS timeouts{};
    timeouts.WriteTotalTimeoutConstant = 20;
    timeouts.ReadTotalTimeoutConstant  = 20;
    SetCommTimeouts(handle, &timeouts);

    PurgeComm(handle, PURGE_RXCLEAR | PURGE_TXCLEAR);

    handle_ = handle;
    port_ = port;
    return true;
}

void MakcuClient::Disconnect() {
    if (handle_) {
        CloseHandle(ToHandle(handle_));
        handle_ = nullptr;
    }
    port_.clear();
}

bool MakcuClient::WriteCommand(const std::string& command) {
    if (!handle_) return false;

    const std::string line = command + "\r\n";
    DWORD written = 0;

    const BOOL ok = WriteFile(ToHandle(handle_), line.data(),
                              static_cast<DWORD>(line.size()), &written, nullptr);
    return ok && written == line.size();
}

bool MakcuClient::Move(int dx, int dy) {
    if (!handle_) return false;

    // Keep single commands inside the device's 16-bit range.
    while (dx != 0 || dy != 0) {
        const int stepX = dx < 0 ? (dx < -32767 ? -32767 : dx) : (dx > 32767 ? 32767 : dx);
        const int stepY = dy < 0 ? (dy < -32767 ? -32767 : dy) : (dy > 32767 ? 32767 : dy);

        char buffer[64];
        std::snprintf(buffer, sizeof(buffer), "km.move(%d,%d)", stepX, stepY);
        if (!WriteCommand(buffer)) return false;

        dx -= stepX;
        dy -= stepY;
    }
    return true;
}

bool MakcuClient::Click(int button) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "km.click(%d)", button);
    return WriteCommand(buffer);
}

bool MakcuClient::Down(int button) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "km.%s(1)", ButtonName(button));
    return WriteCommand(buffer);
}

bool MakcuClient::Up(int button) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "km.%s(0)", ButtonName(button));
    return WriteCommand(buffer);
}

bool MakcuClient::Scroll(int amount) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "km.wheel(%d)", amount);
    return WriteCommand(buffer);
}
