#include "ProfileManager.hpp"

#include <algorithm>
#include <cctype>
#include <matjson.hpp>

using namespace geode::prelude;

namespace {

    std::string cleanSpec(std::string_view raw) {
        std::string out;
        out.reserve(raw.size());
        for (char c : raw) {
            if (std::isspace(static_cast<unsigned char>(c)) || c == '%') continue;
            out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        }
        return out;
    }

}

ProfileManager& ProfileManager::get() {
    static ProfileManager instance;
    if (!instance.m_loaded) {
        instance.load();
    }
    return instance;
}

asp::fs::Path ProfileManager::getSavePath() const {
    return Mod::get()->getSaveDir() / "profiles.json";
}

std::string ProfileManager::makeLevelKey(GJGameLevel* level) {
    if (!level) return "";
    int id = level->m_levelID.value();
    if (id > 0) {
        return fmt::format("id:{}", id);
    }
    return fmt::format("local:{}", std::string(level->m_levelName));
}

std::string ProfileManager::generateProfileId() {
    while (true) {
        std::string candidate = fmt::format("profile_{}", m_nextId++);
        if (!m_profiles.contains(candidate)) {
            return candidate;
        }
    }
}

void ProfileManager::sortRules(std::vector<ProgressRule>& rules) {
    std::sort(rules.begin(), rules.end(), [](ProgressRule const& a, ProgressRule const& b) {
        if (a.startMin != b.startMin) return a.startMin < b.startMin;
        if (a.startMax != b.startMax) return a.startMax < b.startMax;
        if (a.isRunLength != b.isRunLength) return !a.isRunLength && b.isRunLength;
        return a.target < b.target;
    });
}

void ProfileManager::load() {
    m_loaded = true;
    m_profiles.clear();
    m_bindings.clear();
    m_nextId = 1;

    auto path = getSavePath();
    auto contentRes = file::readString(path);
    if (!contentRes) {
        return;
    }

    auto jsonRes = matjson::parse(*contentRes);
    if (!jsonRes) {
        log::warn("Failed to parse profiles.json: {}", jsonRes.unwrapErr());
        return;
    }

    auto const& root = *jsonRes;
    if (root.contains("nextId") && root["nextId"].isNumber()) {
        m_nextId = std::max(1, static_cast<int>(root["nextId"].asInt().unwrapOr(1)));
    }

    if (root.contains("profiles") && root["profiles"].isArray()) {
        for (auto const& pVal : root["profiles"]) {
            if (!pVal.isObject()) continue;

            LevelProfile profile;
            profile.id = pVal["id"].asString().unwrapOr("");
            profile.name = pVal["name"].asString().unwrapOr("Unnamed Profile");
            profile.channelId = pVal["channelId"].asString().unwrapOr("");
            profile.nextRuleId = std::max(1, static_cast<int>(pVal["nextRuleId"].asInt().unwrapOr(1)));
            if (profile.id.empty()) continue;

            if (pVal.contains("bestByStart") && pVal["bestByStart"].isObject()) {
                for (auto const& [startKey, bestVal] : pVal["bestByStart"]) {
                    auto sRes = numFromString<int>(startKey);
                    int b = static_cast<int>(bestVal.asInt().unwrapOr(0));
                    if (sRes && *sRes >= 0 && *sRes <= 99 && b > 0) {
                        profile.bestByStart[*sRes] = std::clamp(b, 0, 100);
                    }
                }
            }

            if (pVal.contains("rules") && pVal["rules"].isArray()) {
                for (auto const& rVal : pVal["rules"]) {
                    if (!rVal.isObject()) continue;

                    ProgressRule rule;
                    if (rVal.contains("startMin")) {
                        rule.id = static_cast<int>(rVal["id"].asInt().unwrapOr(0));
                        rule.startMin = static_cast<int>(rVal["startMin"].asInt().unwrapOr(-1));
                        rule.startMax = static_cast<int>(rVal["startMax"].asInt().unwrapOr(rule.startMin));
                        rule.target = static_cast<int>(rVal["target"].asInt().unwrapOr(-1));
                        rule.isRunLength = rVal["isRunLength"].asBool().unwrapOr(false);
                    } else {
                        // Migrate v1 rule format {start, target, best}
                        int startPct = static_cast<int>(rVal["start"].asInt().unwrapOr(-1));
                        int targetPct = static_cast<int>(rVal["target"].asInt().unwrapOr(-1));
                        int bestPct = static_cast<int>(rVal["best"].asInt().unwrapOr(0));
                        rule.id = 0;
                        rule.startMin = startPct;
                        rule.startMax = startPct;
                        rule.target = targetPct;
                        rule.isRunLength = false;
                        if (startPct >= 0 && startPct <= 99 && bestPct > 0) {
                            profile.bestByStart[startPct] = std::max(
                                profile.bestByStart[startPct],
                                std::clamp(bestPct, 0, 100)
                            );
                        }
                    }

                    if (rule.startMin < 0 || rule.startMin > 99) continue;
                    if (rule.startMax < rule.startMin || rule.startMax > 99) continue;
                    if (rule.target < 1 || rule.target > 100) continue;

                    if (rule.id <= 0) {
                        rule.id = profile.nextRuleId++;
                    } else {
                        profile.nextRuleId = std::max(profile.nextRuleId, rule.id + 1);
                    }

                    profile.rules.push_back(rule);
                }
            }

            sortRules(profile.rules);
            m_profiles[profile.id] = std::move(profile);
        }
    }

    if (root.contains("bindings") && root["bindings"].isObject()) {
        for (auto const& [key, val] : root["bindings"]) {
            auto pid = val.asString().unwrapOr("");
            if (!pid.empty() && m_profiles.contains(pid)) {
                m_bindings[key] = pid;
            }
        }
    }
}

void ProfileManager::save() {
    auto profilesArr = matjson::Value::array();
    for (auto const& [id, profile] : m_profiles) {
        auto rulesArr = matjson::Value::array();
        for (auto const& rule : profile.rules) {
            rulesArr.push(matjson::makeObject({
                {"id", rule.id},
                {"startMin", rule.startMin},
                {"startMax", rule.startMax},
                {"target", rule.target},
                {"isRunLength", rule.isRunLength}
            }));
        }

        auto bestObj = matjson::Value::object();
        for (auto const& [startPct, bestPct] : profile.bestByStart) {
            if (bestPct > 0) {
                bestObj[std::to_string(startPct)] = bestPct;
            }
        }

        profilesArr.push(matjson::makeObject({
            {"id", profile.id},
            {"name", profile.name},
            {"channelId", profile.channelId},
            {"nextRuleId", profile.nextRuleId},
            {"bestByStart", std::move(bestObj)},
            {"rules", std::move(rulesArr)}
        }));
    }

    auto bindingsObj = matjson::Value::object();
    for (auto const& [levelKey, profileId] : m_bindings) {
        bindingsObj[levelKey] = profileId;
    }

    auto root = matjson::makeObject({
        {"version", 2},
        {"nextId", m_nextId},
        {"profiles", std::move(profilesArr)},
        {"bindings", std::move(bindingsObj)}
    });

    auto res = file::writeString(getSavePath(), root.dump(2));
    if (!res) {
        log::error("Failed to save profiles.json: {}", res.unwrapErr());
    }
}

LevelProfile& ProfileManager::createProfile(std::string name, std::string channelId) {
    if (name.empty()) {
        name = fmt::format("Profile {}", m_nextId);
    }
    std::string id = generateProfileId();
    auto [it, _] = m_profiles.emplace(id, LevelProfile{
        .id = id,
        .name = std::move(name),
        .channelId = std::move(channelId),
        .nextRuleId = 1,
        .rules = {},
        .bestByStart = {}
    });
    save();
    return it->second;
}

bool ProfileManager::deleteProfile(std::string const& profileId) {
    if (m_profiles.erase(profileId) == 0) {
        return false;
    }
    std::erase_if(m_bindings, [&](auto const& kv) {
        return kv.second == profileId;
    });
    save();
    return true;
}

bool ProfileManager::updateProfileMeta(std::string const& profileId, std::string name, std::string channelId) {
    auto it = m_profiles.find(profileId);
    if (it == m_profiles.end()) return false;
    if (!name.empty()) {
        it->second.name = std::move(name);
    }
    it->second.channelId = std::move(channelId);
    save();
    return true;
}

int ProfileManager::addOrUpdateRule(
    std::string const& profileId,
    int startMin,
    int startMax,
    int target,
    bool isRunLength
) {
    auto it = m_profiles.find(profileId);
    if (it == m_profiles.end()) return 0;

    startMin = std::clamp(startMin, 0, 99);
    startMax = std::clamp(startMax, startMin, 99);
    target = std::clamp(target, 1, 100);
    if (!isRunLength && startMin == startMax) {
        target = std::clamp(target, startMin + 1, 100);
    }

    auto& profile = it->second;
    for (auto& existing : profile.rules) {
        if (existing.startMin == startMin && existing.startMax == startMax && existing.isRunLength == isRunLength) {
            existing.target = target;
            sortRules(profile.rules);
            save();
            return existing.id;
        }
    }

    ProgressRule rule{
        .id = profile.nextRuleId++,
        .startMin = startMin,
        .startMax = startMax,
        .target = target,
        .isRunLength = isRunLength
    };
    profile.rules.push_back(rule);
    sortRules(profile.rules);
    save();
    return rule.id;
}

bool ProfileManager::removeRuleById(std::string const& profileId, int ruleId) {
    auto it = m_profiles.find(profileId);
    if (it == m_profiles.end()) return false;

    auto& rules = it->second.rules;
    auto removed = std::erase_if(rules, [&](ProgressRule const& r) { return r.id == ruleId; });
    if (removed == 0) return false;

    save();
    return true;
}

void ProfileManager::bindLevel(std::string const& levelKey, std::string const& profileId) {
    if (levelKey.empty() || !m_profiles.contains(profileId)) return;
    m_bindings[levelKey] = profileId;
    save();
}

void ProfileManager::unbindLevel(std::string const& levelKey) {
    if (m_bindings.erase(levelKey) > 0) {
        save();
    }
}

LevelProfile* ProfileManager::getProfile(std::string const& profileId) {
    auto it = m_profiles.find(profileId);
    return it != m_profiles.end() ? &it->second : nullptr;
}

LevelProfile* ProfileManager::getBoundProfile(std::string const& levelKey) {
    auto bIt = m_bindings.find(levelKey);
    if (bIt == m_bindings.end()) return nullptr;
    return getProfile(bIt->second);
}

std::string ProfileManager::getBoundProfileId(std::string const& levelKey) const {
    auto bIt = m_bindings.find(levelKey);
    return bIt != m_bindings.end() ? bIt->second : "";
}

std::vector<LevelProfile*> ProfileManager::getAllProfilesSorted() {
    std::vector<LevelProfile*> list;
    list.reserve(m_profiles.size());
    for (auto& [id, profile] : m_profiles) {
        list.push_back(&profile);
    }
    std::sort(list.begin(), list.end(), [](LevelProfile const* a, LevelProfile const* b) {
        return a->name < b->name;
    });
    return list;
}

ProgressRule const* ProfileManager::findMatchingRule(
    LevelProfile const& profile,
    int startPercent,
    int endPercent,
    int tolerance
) {
    tolerance = std::clamp(tolerance, 0, 2);
    for (auto const& rule : profile.rules) {
        bool startMatches = (startPercent >= rule.startMin - tolerance) && (startPercent <= rule.startMax + tolerance);
        if (!startMatches) continue;

        bool goalMatches = rule.isRunLength
            ? ((endPercent - startPercent) >= rule.target)
            : (endPercent >= rule.target);
        if (goalMatches) {
            return &rule;
        }
    }
    return nullptr;
}

std::string ProfileManager::describeRule(ProgressRule const& rule) {
    std::string startPart;
    if (rule.startMin == rule.startMax) {
        startPart = fmt::format("{}%", rule.startMin);
    } else if (rule.startMin == 0 && rule.startMax == 99) {
        startPart = "Any";
    } else if (rule.startMin == 0) {
        startPart = fmt::format("<= {}%", rule.startMax);
    } else {
        startPart = fmt::format("{}%-{}%", rule.startMin, rule.startMax);
    }

    if (rule.isRunLength) {
        return fmt::format("{}: +{}% run", startPart, rule.target);
    }
    if (rule.target == 100) {
        return fmt::format("{} -> 100%", startPart);
    }
    return fmt::format("{} -> {}%+", startPart, rule.target);
}

std::string ProfileManager::formatStartSpec(int startMin, int startMax) {
    if (startMin == startMax) {
        return std::to_string(startMin);
    }
    if (startMin == 0 && startMax == 99) {
        return "any";
    }
    if (startMin == 0) {
        return fmt::format("<={}", startMax);
    }
    return fmt::format("{}-{}", startMin, startMax);
}

std::string ProfileManager::formatGoalSpec(int target, bool isRunLength) {
    if (isRunLength) {
        return fmt::format("+{}", target);
    }
    return std::to_string(target);
}

Result<std::pair<int, int>> ProfileManager::parseStartSpec(std::string_view raw) {
    std::string s = cleanSpec(raw);
    if (s.empty()) {
        return Err("Enter a Start % (e.g. 15, <=50, 0-50, or any)");
    }

    if (s == "any" || s == "*") {
        return Ok(std::make_pair(0, 99));
    }

    if (s.starts_with("<=")) {
        auto val = numFromString<int>(s.substr(2));
        if (!val || *val < 0 || *val > 99) {
            return Err("Start range <=N must have N between 0 and 99");
        }
        return Ok(std::make_pair(0, *val));
    }

    if (s.starts_with("<")) {
        auto val = numFromString<int>(s.substr(1));
        if (!val || *val <= 0 || *val > 100) {
            return Err("Start range <N must have N between 1 and 100");
        }
        return Ok(std::make_pair(0, std::min(*val - 1, 99)));
    }

    if (auto dash = s.find('-'); dash != std::string::npos) {
        auto left = numFromString<int>(s.substr(0, dash));
        auto right = numFromString<int>(s.substr(dash + 1));
        if (!left || !right || *left < 0 || *right > 99 || *left > *right) {
            return Err("Start range A-B must satisfy 0 <= A <= B <= 99");
        }
        return Ok(std::make_pair(*left, *right));
    }

    auto single = numFromString<int>(s);
    if (!single || *single < 0 || *single > 99) {
        return Err("Start % must be 0-99, <=N, A-B, or any");
    }
    return Ok(std::make_pair(*single, *single));
}

Result<std::pair<int, bool>> ProfileManager::parseGoalSpec(std::string_view raw) {
    std::string s = cleanSpec(raw);
    if (s.empty()) {
        return Err("Enter a Goal % (e.g. 56, 100, or +30)");
    }

    bool isRunLength = false;
    if (s.starts_with("+")) {
        isRunLength = true;
        s = s.substr(1);
    }

    auto val = numFromString<int>(s);
    if (!val || *val < 1 || *val > 100) {
        return Err("Goal must be 1-100 (or +1 to +100 for run length)");
    }
    return Ok(std::make_pair(*val, isRunLength));
}
