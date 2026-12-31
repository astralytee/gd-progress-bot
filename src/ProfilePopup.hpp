#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/TextInput.hpp>
#include <optional>
#include <string>

class ProfilePopup : public geode::Popup {
public:
    static ProfilePopup* create(GJGameLevel* level, std::optional<int> currentStartPos = std::nullopt);

protected:
    bool init(GJGameLevel* level, std::optional<int> currentStartPos);

    void rebuildUI();
    void rebuildRulesList();
    void updateHeaderAndSelection();
    void updatePreview();

    void onPrevProfile(cocos2d::CCObject*);
    void onNextProfile(cocos2d::CCObject*);
    void onToggleBind(cocos2d::CCObject*);
    void onNewProfile(cocos2d::CCObject*);
    void onEditProfile(cocos2d::CCObject*);
    void onDeleteProfile(cocos2d::CCObject*);
    void onAddRule(cocos2d::CCObject*);
    void onOpenPresets(cocos2d::CCObject*);
    void onTestBot(cocos2d::CCObject*);
    void onOpenSettings(cocos2d::CCObject*);

    std::string m_levelKey;
    std::string m_levelName;
    std::optional<int> m_currentStartPos;

    std::string m_selectedProfileId;

    cocos2d::CCLabelBMFont* m_boundStatusLabel = nullptr;
    cocos2d::CCLabelBMFont* m_profileNameLabel = nullptr;
    cocos2d::CCLabelBMFont* m_profileChannelLabel = nullptr;
    cocos2d::CCLabelBMFont* m_previewLabel = nullptr;
    CCMenuItemSpriteExtra* m_bindBtn = nullptr;
    CCMenuItemSpriteExtra* m_editProfileBtn = nullptr;
    CCMenuItemSpriteExtra* m_deleteBtn = nullptr;

    geode::ScrollLayer* m_rulesScroll = nullptr;
    geode::TextInput* m_startInput = nullptr;
    geode::TextInput* m_targetInput = nullptr;
};
