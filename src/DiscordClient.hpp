#pragma once

#include <Geode/Geode.hpp>
#include <Geode/utils/web.hpp>
#include <string>

namespace DiscordClient {

    std::string resolveUsername();

    std::string formatMessage(
        std::string_view formatTemplate,
        std::string_view user,
        int startPercent,
        int endPercent,
        int targetPercent,
        std::string_view levelName
    );

    // Fire-and-forget async Discord Bot REST API POST (runs on Geode's curl_multi background worker).
    void sendProgressMessage(
        std::string const& levelName,
        int startPercent,
        int endPercent,
        int targetPercent,
        std::string const& channelIdOverride = ""
    );

    // Sends a test message asynchronously and displays a Geode Notification with the result.
    void sendTestMessage(
        std::string const& profileName,
        std::string const& channelIdOverride = ""
    );

}
