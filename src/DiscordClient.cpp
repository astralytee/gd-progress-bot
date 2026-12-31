#include "DiscordClient.hpp"

#include <Geode/ui/Notification.hpp>
#include <Geode/utils/web.hpp>
#include <asp/time/Duration.hpp>
#include <atomic>
#include <matjson.hpp>
#include <thread>

#if __has_include("LocalDefaults.hpp")
#include "LocalDefaults.hpp"
#else
#define LOCAL_DEFAULT_BOT_TOKEN ""
#define LOCAL_DEFAULT_CHANNEL_ID ""
#define LOCAL_DEFAULT_WEBHOOK_URL ""
#endif

using namespace geode::prelude;

namespace {

    constexpr int MAX_IN_FLIGHT_REQUESTS = 4;
    std::atomic<int> g_inFlightRequests{0};

    std::string trim(std::string_view sv) {
        size_t first = 0;
        while (first < sv.size() && std::isspace(static_cast<unsigned char>(sv[first]))) {
            ++first;
        }
        size_t last = sv.size();
        while (last > first && std::isspace(static_cast<unsigned char>(sv[last - 1]))) {
            --last;
        }
        return std::string(sv.substr(first, last - first));
    }

    std::string cleanToken(std::string raw) {
        raw = trim(raw);
        if (raw.size() >= 4 && (raw.starts_with("Bot ") || raw.starts_with("bot "))) {
            raw = trim(raw.substr(4));
        }
        return raw;
    }

    void replaceAll(std::string& str, std::string_view from, std::string_view to) {
        if (from.empty()) return;
        size_t pos = 0;
        while ((pos = str.find(from, pos)) != std::string::npos) {
            str.replace(pos, from.size(), to);
            pos += to.size();
        }
    }

    struct PreparedRequest {
        web::WebRequest req;
        std::string url;
    };

    Result<PreparedRequest> prepareMessageRequest(
        std::string const& content,
        std::string const& channelIdOverride
    ) {
        // Prevent accidental @everyone/@here/user mentions from level names or usernames.
        auto payload = matjson::makeObject({
            {"content", content},
            {"allowed_mentions", matjson::makeObject({
                {"parse", matjson::Value::array()}
            })}
        });

        auto overrideChan = trim(channelIdOverride);

        // 1. Optional Discord Webhook URL (scoped to a single channel like #fun-fun, great for sharing with friends)
        auto webhookUrl = trim(Mod::get()->getSettingValue<std::string>("webhook-url"));
        if (webhookUrl.empty()) {
            webhookUrl = trim(LOCAL_DEFAULT_WEBHOOK_URL);
        }

        if (!webhookUrl.empty() && overrideChan.empty()) {
            auto req = web::WebRequest();
            req.header("Content-Type", "application/json");
            req.userAgent("DiscordBot (https://github.com/astralytee/gd-progress-bot, 1.0.0)");
            req.timeout(asp::Duration::fromSecs(10));
            req.bodyJSON(payload);

            return Ok(PreparedRequest{
                std::move(req),
                std::move(webhookUrl)
            });
        }

        // 2. Discord Bot Token + Channel ID (stateless REST API)
        auto token = cleanToken(Mod::get()->getSettingValue<std::string>("bot-token"));
        if (token.empty()) {
            token = cleanToken(LOCAL_DEFAULT_BOT_TOKEN);
        }
        if (token.empty()) {
            return Err("Set a Discord Bot Token or Webhook URL in Mod Settings.");
        }

        auto channelId = overrideChan;
        if (channelId.empty()) {
            channelId = trim(Mod::get()->getSettingValue<std::string>("channel-id"));
        }
        if (channelId.empty()) {
            channelId = trim(LOCAL_DEFAULT_CHANNEL_ID);
        }
        if (channelId.empty()) {
            return Err("Discord Channel ID is not set in Mod Settings or this profile.");
        }

        auto req = web::WebRequest();
        req.header("Authorization", fmt::format("Bot {}", token));
        req.header("Content-Type", "application/json");
        req.userAgent("DiscordBot (https://github.com/astralytee/gd-progress-bot, 1.0.0)");
        req.timeout(asp::Duration::fromSecs(10));
        req.bodyJSON(payload);

        return Ok(PreparedRequest{
            std::move(req),
            fmt::format("https://discord.com/api/v10/channels/{}/messages", channelId)
        });
    }

}

namespace DiscordClient {

    std::string resolveUsername() {
        auto custom = trim(Mod::get()->getSettingValue<std::string>("display-name"));
        if (!custom.empty()) {
            return custom;
        }

        if (auto* am = GJAccountManager::get()) {
            if (!am->m_username.empty()) {
                return am->m_username;
            }
        }

        if (auto* gm = GameManager::get()) {
            if (!gm->m_playerName.empty()) {
                return gm->m_playerName;
            }
        }

        return "Player";
    }

    std::string formatMessage(
        std::string_view formatTemplate,
        std::string_view user,
        int startPercent,
        int endPercent,
        int targetPercent,
        std::string_view levelName
    ) {
        std::string msg(formatTemplate.empty() ? "{user} got {start}-{end}% ({level})" : formatTemplate);
        std::string runStr = (startPercent == 0)
            ? fmt::format("{}%", endPercent)
            : fmt::format("{}-{}%", startPercent, endPercent);

        replaceAll(msg, "{user}", user);
        replaceAll(msg, "{start}", std::to_string(startPercent));
        replaceAll(msg, "{end}", std::to_string(endPercent));
        replaceAll(msg, "{run}", runStr);
        replaceAll(msg, "{target}", std::to_string(targetPercent));
        replaceAll(msg, "{level}", levelName);
        return msg;
    }

    void sendProgressMessage(
        std::string const& levelName,
        int startPercent,
        int endPercent,
        int targetPercent,
        std::string const& channelIdOverride
    ) {
        if (!Mod::get()->getSettingValue<bool>("enabled")) {
            return;
        }

        if (g_inFlightRequests.load(std::memory_order_relaxed) >= MAX_IN_FLIGHT_REQUESTS) {
            log::warn("Skipping Discord notification: too many requests already in flight");
            return;
        }

        auto fmtStr = Mod::get()->getSettingValue<std::string>("message-format");
        auto content = formatMessage(
            fmtStr,
            resolveUsername(),
            startPercent,
            endPercent,
            targetPercent,
            levelName
        );

        auto prepRes = prepareMessageRequest(content, channelIdOverride);
        if (!prepRes) {
            log::debug("Discord notification skipped: {}", prepRes.unwrapErr());
            return;
        }

        g_inFlightRequests.fetch_add(1, std::memory_order_relaxed);
        auto prep = std::move(*prepRes);
        std::thread([req = std::move(prep.req), url = std::move(prep.url), content = std::move(content)]() mutable {
            auto res = req.postSync(url);
            g_inFlightRequests.fetch_sub(1, std::memory_order_relaxed);
            if (!res.ok()) {
                log::warn(
                    "Discord API returned HTTP {}: {} (message: '{}')",
                    res.code(),
                    res.string().unwrapOr(std::string(res.errorMessage())),
                    content
                );
            } else {
                log::debug("Sent Discord progress notification: {}", content);
            }
        }).detach();
    }

    void sendTestMessage(
        std::string const& profileName,
        std::string const& channelIdOverride
    ) {
        std::string msg = fmt::format(
            "[Progress Bot Test] Connected for {} ({})",
            resolveUsername(),
            profileName
        );

        auto prepRes = prepareMessageRequest(msg, channelIdOverride);
        if (!prepRes) {
            Notification::create(prepRes.unwrapErr(), NotificationIcon::Error)->show();
            return;
        }

        Notification::create("Sending test message...", NotificationIcon::Loading)->show();

        auto prep = std::move(*prepRes);
        std::thread([req = std::move(prep.req), url = std::move(prep.url)]() mutable {
            auto res = req.postSync(url);
            bool ok = res.ok();
            int code = res.code();
            std::string errBody = ok ? "" : res.string().unwrapOr(std::string(res.errorMessage()));

            queueInMainThread([ok, code, errBody = std::move(errBody)] {
                if (ok) {
                    Notification::create("Test message sent to Discord!", NotificationIcon::Success)->show();
                } else {
                    Notification::create(
                        fmt::format("Discord error (HTTP {})", code),
                        NotificationIcon::Error
                    )->show();
                    log::warn("Test message failed (HTTP {}): {}", code, errBody);
                }
            });
        }).detach();
    }

}
