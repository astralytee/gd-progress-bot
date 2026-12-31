#pragma once

#include <Geode/Geode.hpp>
#include <Geode/utils/web.hpp>
#include <cstdint>
#include <string>
#include <string_view>

namespace DiscordClient {

    // Compile-time 64-bit FNV-1a hash used to verify optional local channel password without storing plaintext.
    constexpr uint64_t fnv1a64(std::string_view s) {
        uint64_t h = 14695981039346656037ULL;
        for (char c : s) {
            h ^= static_cast<uint64_t>(static_cast<unsigned char>(c));
            h *= 1099511628211ULL;
        }
        return h;
    }

    std::string resolveUsername();

    std::string formatMessage(
        std::string_view formatTemplate,
        std::string_view user,
        int startPercent,
        int endPercent,
        int targetPercent,
        std::string_view levelName,
        bool isCompletion = false,
        bool isNewBest = false
    );

    // Fire-and-forget async Discord Bot / Webhook REST API POST.
    void sendProgressMessage(
        std::string const& levelName,
        int startPercent,
        int endPercent,
        int targetPercent,
        bool isCompletion,
        bool isNewBest,
        std::string const& channelIdOverride = ""
    );

    // Sends a test message asynchronously and displays a Geode Notification with the result.
    void sendTestMessage(
        std::string const& profileName,
        std::string const& channelIdOverride = ""
    );

}
