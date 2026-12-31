#pragma once

#include <Geode/Geode.hpp>
#include <map>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

struct ProgressRule {
    int id = 0;
    int startMin = 0;        // 0..99
    int startMax = 0;        // startMin..99
    int target = 100;        // 1..100 (absolute end % if !isRunLength, or min gain % if isRunLength)
    bool isRunLength = false; // false: end >= target; true: (end - start) >= target
};

struct LevelProfile {
    std::string id;
    std::string name;
    std::string channelId; // Optional per-profile override; empty = use global setting
    int nextRuleId = 1;
    std::vector<ProgressRule> rules;
    std::map<int, int> bestByStart; // actual startPercent -> best endPercent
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

    int addOrUpdateRule(
        std::string const& profileId,
        int startMin,
        int startMax,
        int target,
        bool isRunLength
    );
    bool removeRuleById(std::string const& profileId, int ruleId);

    void bindLevel(std::string const& levelKey, std::string const& profileId);
    void unbindLevel(std::string const& levelKey);

    LevelProfile* getProfile(std::string const& profileId);
    LevelProfile* getBoundProfile(std::string const& levelKey);
    std::string getBoundProfileId(std::string const& levelKey) const;
    std::vector<LevelProfile*> getAllProfilesSorted();

    static ProgressRule const* findMatchingRule(
        LevelProfile const& profile,
        int startPercent,
        int endPercent,
        int tolerance
    );

    static std::string describeRule(ProgressRule const& rule);
    static std::string formatStartSpec(int startMin, int startMax);
    static std::string formatGoalSpec(int target, bool isRunLength);

    // Parses "15", "0-50", "<=50", "<50", "any", or "*" -> {startMin, startMax}.
    static geode::Result<std::pair<int, int>> parseStartSpec(std::string_view raw);

    // Parses "56", "100", or "+30" -> {target, isRunLength}.
    static geode::Result<std::pair<int, bool>> parseGoalSpec(std::string_view raw);

private:
    ProfileManager() = default;

    asp::fs::Path getSavePath() const;
    std::string generateProfileId();
    static void sortRules(std::vector<ProgressRule>& rules);

    bool m_loaded = false;
    int m_nextId = 1;
    std::unordered_map<std::string, LevelProfile> m_profiles;
    std::unordered_map<std::string, std::string> m_bindings;
};
