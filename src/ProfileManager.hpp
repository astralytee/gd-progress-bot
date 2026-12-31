#pragma once

#include <Geode/Geode.hpp>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

struct ProgressRule {
    int startPercent = 0;
    int minTargetPercent = 100;
    int bestPercent = 0;
};

struct LevelProfile {
    std::string id;
    std::string name;
    std::string channelId; // Optional per-profile override; empty = use global setting
    std::map<int, ProgressRule> rules; // Keyed by startPercent (0..99)
};

class ProfileManager {
public:
    static ProfileManager& get();

    void load();
    void save();

    static std::string makeLevelKey(GJGameLevel* level);

    LevelProfile& createProfile(std::string name, std::string channelId = "");
    bool deleteProfile(std::string const& profileId);
    bool updateProfileMeta(std::string const& profileId, std::string name, std::string channelId);

    bool setRule(std::string const& profileId, int startPercent, int minTargetPercent);
    bool removeRule(std::string const& profileId, int startPercent);

    void bindLevel(std::string const& levelKey, std::string const& profileId);
    void unbindLevel(std::string const& levelKey);

    LevelProfile* getProfile(std::string const& profileId);
    LevelProfile* getBoundProfile(std::string const& levelKey);
    std::string getBoundProfileId(std::string const& levelKey) const;
    std::vector<LevelProfile*> getAllProfilesSorted();

    // Finds a rule matching startPercent within +/- tolerance (exact match first).
    static ProgressRule* findMatchingRule(LevelProfile& profile, int startPercent, int tolerance);

private:
    ProfileManager() = default;

    asp::fs::Path getSavePath() const;
    std::string generateProfileId();

    bool m_loaded = false;
    int m_nextId = 1;
    std::unordered_map<std::string, LevelProfile> m_profiles;
    std::unordered_map<std::string, std::string> m_bindings;
};
