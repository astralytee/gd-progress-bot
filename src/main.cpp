#include <Geode/Geode.hpp>
#include <Geode/modify/EditLevelLayer.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include "DiscordClient.hpp"
#include "ProfileManager.hpp"
#include "ProfilePopup.hpp"

#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace {

    CCSprite* createBotButtonSprite(float scale = 0.75f) {
        auto icon = CCSprite::createWithSpriteFrameName("gj_discordIcon_001.png");
        if (icon) {
            icon->setScale(0.95f);
        } else {
            icon = CCSprite::createWithSpriteFrameName("GJ_infoIcon_001.png");
        }
        auto circle = CircleButtonSprite::create(icon, CircleBaseColor::Blue, CircleBaseSize::Medium);
        circle->setScale(scale);
        return circle;
    }

    void attachButtonOrFallback(CCLayer* layer, char const* menuId, CCMenuItemSpriteExtra* btn, CCPoint fallbackPos) {
        btn->setID("progress-bot-btn"_spr);
        if (auto* menu = layer->getChildByID(menuId)) {
            menu->addChild(btn);
            menu->updateLayout();
        } else {
            auto* fallbackMenu = CCMenu::create();
            fallbackMenu->setPosition({0.f, 0.f});
            btn->setPosition(fallbackPos);
            fallbackMenu->addChild(btn);
            layer->addChild(fallbackMenu, 10);
        }
    }

}

class $modify(ProgressPlayLayer, PlayLayer) {
    struct Fields {
        std::string levelKey;
        int currentStartPercent = 0;
        bool attemptReported = false;
        bool dirtyBest = false;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) {
            return false;
        }

        auto* fields = m_fields.self();
        fields->levelKey = ProfileManager::makeLevelKey(level);
        fields->attemptReported = false;
        fields->dirtyBest = false;

        return true;
    }

    void resetLevel() {
        PlayLayer::resetLevel();

        auto* fields = m_fields.self();
        fields->attemptReported = false;

        if (m_startPosObject) {
            int pct = static_cast<int>(std::floor(this->getCurrentPercent()));
            fields->currentStartPercent = std::clamp(pct, 0, 99);
        } else {
            fields->currentStartPercent = 0;
        }
    }

    void reportAttemptEnd(int endPercent) {
        auto* fields = m_fields.self();
        if (fields->attemptReported) return;
        fields->attemptReported = true;

        if (!Mod::get()->getSettingValue<bool>("enabled")) return;
        if (m_isPracticeMode && Mod::get()->getSettingValue<bool>("ignore-practice")) return;

        auto* profile = ProfileManager::get().getBoundProfile(fields->levelKey);
        if (!profile) return;

        int startPct = fields->currentStartPercent;
        endPercent = std::clamp(endPercent, 0, 100);
        if (endPercent <= startPct) return;

        bool isCompletion = (startPct == 0 && endPercent == 100);

        int tolerance = static_cast<int>(Mod::get()->getSettingValue<int64_t>("startpos-tolerance"));
        auto const* rule = ProfileManager::findMatchingRule(*profile, startPct, endPercent, tolerance);
        if (!rule && !isCompletion) return;

        int prevBest = 0;
        if (auto it = profile->bestByStart.find(startPct); it != profile->bestByStart.end()) {
            prevBest = it->second;
        }
        bool isNewBest = (endPercent > prevBest);

        bool onlyNewBest = Mod::get()->getSettingValue<bool>("only-new-best");
        if (onlyNewBest && !isNewBest && !isCompletion) return;

        if (isNewBest) {
            profile->bestByStart[startPct] = endPercent;
            fields->dirtyBest = true;
        }

        DiscordClient::sendProgressMessage(
            profile->name,
            startPct,
            endPercent,
            rule ? rule->target : 100,
            isCompletion,
            isNewBest,
            profile->channelId
        );
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        PlayLayer::destroyPlayer(player, object);

        if (object == m_anticheatSpike) return;
        if (m_levelEndAnimationStarted) return;

        int endPct = static_cast<int>(std::floor(this->getCurrentPercent()));
        this->reportAttemptEnd(endPct);
    }

    void levelComplete() {
        PlayLayer::levelComplete();
        this->reportAttemptEnd(100);
    }

    void onQuit() {
        if (m_fields->dirtyBest) {
            m_fields->dirtyBest = false;
            ProfileManager::get().save();
        }
        PlayLayer::onQuit();
    }

    int getTrackedStartPercent() {
        return m_fields->currentStartPercent;
    }
};

class $modify(ProgressEditLevelLayer, EditLevelLayer) {
    bool init(GJGameLevel* level) {
        if (!EditLevelLayer::init(level)) return false;

        auto btn = CCMenuItemSpriteExtra::create(
            createBotButtonSprite(0.8f),
            this,
            menu_selector(ProgressEditLevelLayer::onOpenProgressBot)
        );
        auto winSize = CCDirector::sharedDirector()->getWinSize();
        attachButtonOrFallback(this, "level-actions-menu", btn, {36.f, winSize.height / 2.f - 45.f});

        return true;
    }

    void onOpenProgressBot(CCObject*) {
        ProfilePopup::create(m_level)->show();
    }
};

class $modify(ProgressLevelInfoLayer, LevelInfoLayer) {
    bool init(GJGameLevel* level, bool challenge) {
        if (!LevelInfoLayer::init(level, challenge)) return false;

        auto btn = CCMenuItemSpriteExtra::create(
            createBotButtonSprite(0.8f),
            this,
            menu_selector(ProgressLevelInfoLayer::onOpenProgressBot)
        );
        auto winSize = CCDirector::sharedDirector()->getWinSize();
        attachButtonOrFallback(this, "left-side-menu", btn, {36.f, winSize.height / 2.f - 45.f});

        return true;
    }

    void onOpenProgressBot(CCObject*) {
        ProfilePopup::create(m_level)->show();
    }
};

class $modify(ProgressPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto btn = CCMenuItemSpriteExtra::create(
            createBotButtonSprite(0.7f),
            this,
            menu_selector(ProgressPauseLayer::onOpenProgressBot)
        );
        auto winSize = CCDirector::sharedDirector()->getWinSize();
        attachButtonOrFallback(this, "left-button-menu", btn, {36.f, winSize.height / 2.f - 45.f});
    }

    void onOpenProgressBot(CCObject*) {
        if (auto* pl = PlayLayer::get()) {
            auto* tracked = static_cast<ProgressPlayLayer*>(pl);
            ProfilePopup::create(pl->m_level, tracked->getTrackedStartPercent())->show();
        }
    }
};
