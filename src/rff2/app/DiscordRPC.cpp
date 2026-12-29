#include "DiscordRPC.hpp"

#include <cstring>
#include <format>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <cstdlib>
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

namespace merutilm::rff2 {

    std::string DiscordRPC::escapeJson(const std::string &s) {
        std::string out;
        out.reserve(s.size() + 8);
        for (const char c : s) {
            if (c == '"' || c == '\\') out.push_back('\\');
            out.push_back(c);
        }
        return out;
    }

    bool DiscordRPC::connectIPC() {
#ifdef _WIN32
        for (int i = 0; i < 10; ++i) {
            const std::string path = std::format(R"(\\.\pipe\discord-ipc-{})", i);
            HANDLE h = CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
            if (h != INVALID_HANDLE_VALUE) {
                DWORD mode = PIPE_READMODE_BYTE;
                SetNamedPipeHandleState(h, &mode, nullptr, nullptr);
                pipeHandle = h;
                return true;
            }
        }
        return false;
#else
        const char *runtime = std::getenv("XDG_RUNTIME_DIR");
        const std::string base = runtime ? runtime : "/tmp";
        for (int i = 0; i < 10; ++i) {
            const int fd = socket(AF_UNIX, SOCK_STREAM, 0);
            if (fd < 0) continue;
            sockaddr_un addr{};
            addr.sun_family = AF_UNIX;
            const std::string path = std::format("{}/discord-ipc-{}", base, i);
            std::strncpy(addr.sun_path, path.c_str(), sizeof(addr.sun_path) - 1);
            if (connect(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) == 0) {
                fcntl(fd, F_SETFL, O_NONBLOCK);
                sockFd = fd;
                return true;
            }
            close(fd);
        }
        return false;
#endif
    }

    bool DiscordRPC::sendFrame(const uint32_t opcode, const std::string &json) {
        const auto len = static_cast<uint32_t>(json.size());
        uint32_t header[2] = {opcode, len};
#ifdef _WIN32
        if (!pipeHandle) return false;
        DWORD written = 0;
        if (!WriteFile(pipeHandle, header, sizeof(header), &written, nullptr) || written != sizeof(header)) return false;
        if (!WriteFile(pipeHandle, json.data(), len, &written, nullptr) || written != len) return false;
        return true;
#else
        if (sockFd < 0) return false;
        if (write(sockFd, header, sizeof(header)) != static_cast<ssize_t>(sizeof(header))) return false;
        if (write(sockFd, json.data(), len) != static_cast<ssize_t>(len)) return false;
        return true;
#endif
    }

    void DiscordRPC::drainIncoming() {
#ifdef _WIN32
        if (!pipeHandle) return;
        DWORD avail = 0;
        char buf[1024];
        while (PeekNamedPipe(pipeHandle, nullptr, 0, nullptr, &avail, nullptr) && avail > 0) {
            DWORD readBytes = 0;
            if (!ReadFile(pipeHandle, buf, sizeof(buf), &readBytes, nullptr) || readBytes == 0) break;
        }
#else
        if (sockFd < 0) return;
        char buf[1024];
        while (read(sockFd, buf, sizeof(buf)) > 0) {}
#endif
    }

    void DiscordRPC::init() {
        startTimestamp = std::chrono::duration_cast<std::chrono::seconds>(
                std::chrono::system_clock::now().time_since_epoch()).count();
        if (!connectIPC()) return;
        const std::string handshake = std::format(R"({{"v":1,"client_id":"{}"}})", APP_ID);
        if (!sendFrame(0, handshake)) {
            shutdown();
            return;
        }
        connected = true;
    }

    void DiscordRPC::setEnabled(const bool enable) {
        enabled = enable;
        if (!enabled && connected) shutdown();
    }

    void DiscordRPC::update(const std::string &details, const std::string &state) {
        if (!enabled) {
            if (connected) shutdown();
            return;
        }
        const auto now = std::chrono::steady_clock::now();
        if (now - lastUpdate < std::chrono::seconds(2)) return;
        lastUpdate = now;

        if (!connected) {
            init();
            if (!connected) return;
        }
        drainIncoming();
        if (details == lastDetails && state == lastState) return;
        lastDetails = details;
        lastState = state;

#ifdef _WIN32
        const uint32_t pid = GetCurrentProcessId();
#else
        const uint32_t pid = static_cast<uint32_t>(getpid());
#endif
        const std::string payload = std::format(
                R"({{"cmd":"SET_ACTIVITY","args":{{"pid":{},"activity":{{"details":"{}","state":"{}","timestamps":{{"start":{}}},"assets":{{"large_image":"rff2_logo","large_text":"Render Fractal Fast 2"}}}}}},"nonce":"rff2-{}"}})",
                pid, escapeJson(details), escapeJson(state), startTimestamp, startTimestamp);
        if (!sendFrame(1, payload)) {
            shutdown();
        }
    }

    void DiscordRPC::shutdown() {
#ifdef _WIN32
        if (pipeHandle) {
            CloseHandle(pipeHandle);
            pipeHandle = nullptr;
        }
#else
        if (sockFd >= 0) {
            close(sockFd);
            sockFd = -1;
        }
#endif
        connected = false;
        lastDetails.clear();
        lastState.clear();
    }
}
