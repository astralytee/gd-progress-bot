#include "ProfileManager.hpp"

#include <algorithm>
#include <fstream>
#include <matjson.hpp>

using namespace geode::prelude;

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
            if (profile.id.empty()) continue;

            if (pVal.contains("rules") && pVal["rules"].isArray()) {
                for (auto const& rVal : pVal["rules"]) {
                    if (!rVal.isObject()) continue;
                    int startPct = static_cast<int>(rVal["start"].asInt().unwrapOr(-1));
                    int targetPct = static_cast<int>(rVal["target"].asInt().unwrapOr(-1));
                    int bestPct = static_cast<int>(rVal["best"].asInt().unwrapOr(0));
                    if (startPct < 0 || startPct > 99 || targetPct < 1 || targetPct > 100) continue;

                    profile.rules[startPct] = ProgressRule{
                        .startPercent = startPct,
                        .minTargetPercent = targetPct,
                        .bestPercent = std::clamp(bestPct, 0, 100)
                    };
                }
            }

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
        for (auto const& [startPct, rule] : profile.rules) {
            rulesArr.push(matjson::makeObject({
                {"start", rule.startPercent},
                {"target", rule.minTargetPercent},
                {"best", rule.bestPercent}
            }));
        }

        profilesArr.push(matjson::makeObject({
            {"id", profile.id},
            {"name", profile.name},
            {"channelId", profile.channelId},
            {"rules", std::move(rulesArr)}
        }));
    }

    auto bindingsObj = matjson::Value::object();
    for (auto const& [levelKey, profileId] : m_bindings) {
        bindingsObj[levelKey] = profileId;
    }

    auto root = matjson::makeObject({
        {"version", 1},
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
        .rules = {}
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

bool ProfileManager::setRule(std::string const& profileId, int startPercent, int minTargetPercent) {
    auto it = m_profiles.find(profileId);
    if (it == m_profiles.end()) return false;

    startPercent = std::clamp(startPercent, 0, 99);
    minTargetPercent = std::clamp(minTargetPercent, startPercent + 1, 100);

    int prevBest = 0;
    if (auto existing = it->second.rules.find(startPercent); existing != it->second.rules.end()) {
        prevBest = existing->second.bestPercent;
    }

    it->second.rules[startPercent] = ProgressRule{
        .startPercent = startPercent,
        .minTargetPercent = minTargetPercent,
        .bestPercent = prevBest
    };
    save();
    return true;
}

bool ProfileManager::removeRule(std::string const& profileId, int startPercent) {
    auto it = m_profiles.find(profileId);
    if (it == m_profiles.end()) return false;
    if (it->second.rules.erase(startPercent) == 0) return false;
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

ProgressRule* ProfileManager::findMatchingRule(LevelProfile& profile, int startPercent, int tolerance) {
    if (auto it = profile.rules.find(startPercent); it != profile.rules.end()) {
        return &it->second;
    }
    tolerance = std::clamp(tolerance, 0, 2);
    for (int d = 1; d <= tolerance; ++d) {
        if (auto it = profile.rules.find(startPercent - d); it != profile.rules.end()) {
            return &it->second;
        }
        if (auto it = profile.rules.find(startPercent + d); it != profile.rules.end()) {
            return &it->second;
        }
    }
    return nullptr;
}
