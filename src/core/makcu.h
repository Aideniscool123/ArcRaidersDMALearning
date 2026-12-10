#pragma once
#include <cstdint>
#include <string>

// Minimal driver for a MAKCU mouse-passthrough box.
//
// The device exposes an ASCII command interface over USB-serial (CH340/CH343,
// VID 0x1A86 / PID 0x55D3) at 4 Mbaud. Commands are newline terminated and use
// the `km.` prefix, e.g.:
//     km.move(dx,dy)   relative movement
//     km.click(1)      left click
//     km.left(1)       left button down (0 = up)
//
// The framing here matches the published MAKCU libraries; the exact handshake
// can differ per firmware revision, so everything device-specific lives in
// this file.
class MakcuClient {
public:
    MakcuClient() = default;
    ~MakcuClient();

    MakcuClient(const MakcuClient&) = delete;
    MakcuClient& operator=(const MakcuClient&) = delete;

    bool Connect(const std::string& port);
    void Disconnect();

    bool IsConnected() const { return handle_ != nullptr; }
    const std::string& Port() const { return port_; }

    bool Move(int dx, int dy);
    bool Click(int button);
    bool Down(int button);
    bool Up(int button);
    bool Scroll(int amount);

private:
    bool WriteCommand(const std::string& command);

    void*       handle_ = nullptr; // HANDLE
    std::string port_;
};
