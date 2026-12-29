#pragma once

#include <chrono>
#include <cstdint>
#include <string>

namespace merutilm::rff2 {
    class DiscordRPC {
        static constexpr const char *APP_ID = "1587067485625131101";

#ifdef _WIN32
        void *pipeHandle = nullptr;
#else
        int sockFd = -1;
#endif
        bool enabled = true;
        bool connected = false;
        int64_t startTimestamp = 0;
        std::chrono::steady_clock::time_point lastUpdate{};
        std::string lastDetails;
        std::string lastState;

        bool connectIPC();
        bool sendFrame(uint32_t opcode, const std::string &json);
        void drainIncoming();
        static std::string escapeJson(const std::string &s);

    public:
        DiscordRPC() = default;
        ~DiscordRPC() { shutdown(); }

        void init();
        void setEnabled(bool enable);
        bool *enabledPtr() { return &enabled; }
        void update(const std::string &details, const std::string &state);
        void shutdown();
    };
}
