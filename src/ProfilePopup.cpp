#include "ProfilePopup.hpp"

#include "DiscordClient.hpp"
#include "ProfileManager.hpp"

#include <Geode/ui/GeodeUI.hpp>
#include <Geode/ui/Notification.hpp>
#include <algorithm>
#include <functional>

using namespace geode::prelude;

namespace {

    class ProfileMetaPopup : public geode::Popup {
    public:
        using Callback = std::function<void(std::string const& profileId)>;

        static ProfileMetaPopup* createNew(std::string defaultName, Callback onSaved) {
            auto ret = new ProfileMetaPopup();
            if (ret->init("", std::move(defaultName), "", std::move(onSaved))) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }

        static ProfileMetaPopup* createEdit(
            std::string existingProfileId,
            std::string currentName,
            std::string currentChannelId,
            Callback onSaved
        ) {
            auto ret = new ProfileMetaPopup();
            if (ret->init(
                std::move(existingProfileId),
                std::move(currentName),
                std::move(currentChannelId),
                std::move(onSaved)
            )) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }

    protected:
        bool init(
            std::string existingProfileId,
            std::string defaultName,
            std::string defaultChannelId,
            Callback onSaved
        ) {
            if (!Popup::init(320.f, 190.f)) return false;

            m_existingProfileId = std::move(existingProfileId);
            m_onSaved = std::move(onSaved);

            bool isEdit = !m_existingProfileId.empty();
            this->setTitle(isEdit ? "Edit Profile" : "New Profile");

            auto nameLabel = CCLabelBMFont::create("Profile Name (e.g. Level Name)", "goldFont.fnt");
            nameLabel->setScale(0.45f);
            nameLabel->setPosition({m_size.width / 2.f, m_size.height - 52.f});
            m_mainLayer->addChild(nameLabel);

            m_nameInput = TextInput::create(250.f, "Profile Name");
            m_nameInput->setString(defaultName);
            m_nameInput->setMaxCharCount(48);
            m_nameInput->setPosition({m_size.width / 2.f, m_size.height - 75.f});
            m_mainLayer->addChild(m_nameInput);

            auto chanLabel = CCLabelBMFont::create("Channel ID Override (optional)", "goldFont.fnt");
            chanLabel->setScale(0.42f);
            chanLabel->setPosition({m_size.width / 2.f, m_size.height - 104.f});
            m_mainLayer->addChild(chanLabel);

            m_channelInput = TextInput::create(250.f, "Leave empty for global/webhook");
            m_channelInput->setCommonFilter(CommonFilter::Uint);
            m_channelInput->setMaxCharCount(32);
            m_channelInput->setString(defaultChannelId);
            m_channelInput->setPosition({m_size.width / 2.f, m_size.height - 127.f});
            m_mainLayer->addChild(m_channelInput);

            auto saveSpr = ButtonSprite::create(
                isEdit ? "Save" : "Create",
                "goldFont.fnt",
                "GJ_button_01.png",
                0.8f
            );
            saveSpr->setScale(0.8f);
            auto saveBtn = CCMenuItemSpriteExtra::create(
                saveSpr, this, menu_selector(ProfileMetaPopup::onConfirm)
            );
            saveBtn->setPosition({m_size.width / 2.f, 27.f});
            m_buttonMenu->addChild(saveBtn);

            return true;
        }

        void onConfirm(CCObject*) {
            std::string name = m_nameInput->getString();
            std::string channel = m_channelInput->getString();

            std::string id = m_existingProfileId;
            if (id.empty()) {
                auto& profile = ProfileManager::get().createProfile(name, channel);
                id = profile.id;
            } else {
                ProfileManager::get().updateProfileMeta(id, name, channel);
            }

            if (m_onSaved) {
                m_onSaved(id);
            }
            this->onClose(nullptr);
        }

        std::string m_existingProfileId;
        TextInput* m_nameInput = nullptr;
        TextInput* m_channelInput = nullptr;
        Callback m_onSaved;
    };

    struct RulePreset {
        char const* label;
        char const* desc;
        int startMin;
        int startMax;
        int target;
        bool isRunLength;
    };

    class RulePresetsPopup : public geode::Popup {
    public:
        using Callback = std::function<void(int startMin, int startMax, int target, bool isRunLength)>;

        static RulePresetsPopup* create(Callback onPick) {
            auto ret = new RulePresetsPopup();
            if (ret->init(std::move(onPick))) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }

    protected:
        bool init(Callback onPick) {
            if (!Popup::init(340.f, 225.f)) return false;

            m_onPick = std::move(onPick);
            this->setTitle("Quick Rule Presets");

            auto hint = CCLabelBMFont::create("Click any preset to add it to this profile", "chatFont.fnt");
            hint->setScale(0.6f);
            hint->setColor({205, 225, 255});
            hint->setPosition({m_size.width / 2.f, m_size.height - 40.f});
            m_mainLayer->addChild(hint);

            static constexpr RulePreset presets[] = {
                {"<= 50% -> 100%", "From anywhere 0-50% to 100%", 0, 50, 100, false},
                {"<= 30% -> 100%", "From anywhere 0-30% to 100%", 0, 30, 100, false},
                {"Any -> 100%", "Any StartPos run to 100%", 0, 99, 100, false},
                {"Any: +35% run", "Any run gaining 35%+", 0, 99, 35, true},
                {"Any: +50% run", "Any run gaining 50%+", 0, 99, 50, true},
                {"0% -> 50%+", "Normal run from 0% to 50%+", 0, 0, 50, false},
            };

            float startY = m_size.height - 74.f;
            float rowGap = 44.f;
            for (int i = 0; i < 6; ++i) {
                int col = i % 2;
                int row = i / 2;
                float x = (col == 0) ? 90.f : 250.f;
                float y = startY - row * rowGap;

                auto const& p = presets[i];
                auto spr = ButtonSprite::create(p.label, "goldFont.fnt", "GJ_button_01.png", 0.72f);
                spr->setScale(0.62f);
                auto btn = CCMenuItemExt::createSpriteExtra(spr, [this, p](CCMenuItemSpriteExtra*) {
                    if (m_onPick) {
                        m_onPick(p.startMin, p.startMax, p.target, p.isRunLength);
                    }
                    this->onClose(nullptr);
                });
                btn->setPosition({x, y});
                m_buttonMenu->addChild(btn);

                auto descLbl = CCLabelBMFont::create(p.desc, "chatFont.fnt");
                descLbl->setScale(0.46f);
                descLbl->setColor({210, 210, 210});
                descLbl->setPosition({x, y - 16.f});
                m_mainLayer->addChild(descLbl);
            }

            auto footer = CCLabelBMFont::create(
                "Beating a bound level (0% -> 100%) always sends GG!",
                "chatFont.fnt"
            );
            footer->setScale(0.55f);
            footer->setColor({150, 255, 175});
            footer->setPosition({m_size.width / 2.f, 18.f});
            m_mainLayer->addChild(footer);

            return true;
        }

        Callback m_onPick;
    };

}

ProfilePopup* ProfilePopup::create(GJGameLevel* level, std::optional<int> currentStartPos) {
    auto ret = new ProfilePopup();
    if (ret->init(level, currentStartPos)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool ProfilePopup::init(GJGameLevel* level, std::optional<int> currentStartPos) {
    if (!Popup::init(440.f, 290.f)) return false;

    m_levelKey = ProfileManager::makeLevelKey(level);
    m_levelName = level ? std::string(level->m_levelName) : "Unknown Level";
    m_currentStartPos = currentStartPos;

    this->setTitle("Progress Bot");

    auto& pm = ProfileManager::get();
    m_selectedProfileId = pm.getBoundProfileId(m_levelKey);
    if (m_selectedProfileId.empty()) {
        auto all = pm.getAllProfilesSorted();
        if (!all.empty()) {
            m_selectedProfileId = all.front()->id;
        }
    }

    // Bound status subtitle
    m_boundStatusLabel = CCLabelBMFont::create("", "chatFont.fnt");
    m_boundStatusLabel->setScale(0.65f);
    m_boundStatusLabel->setPosition({m_size.width / 2.f, 247.f});
    m_mainLayer->addChild(m_boundStatusLabel);

    // Top Profile Bar (centered at {220, 218}, size 408 x 40)
    auto selectorBg = NineSlice::create("square02_001.png");
    selectorBg->setContentSize({408.f, 40.f});
    selectorBg->setOpacity(95);
    selectorBg->setPosition({m_size.width / 2.f, 218.f});
    m_mainLayer->addChild(selectorBg);

    auto prevSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
    prevSpr->setScale(0.5f);
    auto prevBtn = CCMenuItemSpriteExtra::create(prevSpr, this, menu_selector(ProfilePopup::onPrevProfile));
    prevBtn->setPosition({32.f, 218.f});
    m_buttonMenu->addChild(prevBtn);

    m_profileNameLabel = CCLabelBMFont::create("No Profiles", "bigFont.fnt");
    m_profileNameLabel->setScale(0.46f);
    m_profileNameLabel->setPosition({118.f, 225.f});
    m_mainLayer->addChild(m_profileNameLabel);

    m_profileChannelLabel = CCLabelBMFont::create("", "chatFont.fnt");
    m_profileChannelLabel->setScale(0.52f);
    m_profileChannelLabel->setColor({180, 215, 255});
    m_profileChannelLabel->setPosition({118.f, 209.f});
    m_mainLayer->addChild(m_profileChannelLabel);

    auto nextSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
    nextSpr->setFlipX(true);
    nextSpr->setScale(0.5f);
    auto nextBtn = CCMenuItemSpriteExtra::create(nextSpr, this, menu_selector(ProfilePopup::onNextProfile));
    nextBtn->setPosition({202.f, 218.f});
    m_buttonMenu->addChild(nextBtn);

    auto bindSpr = ButtonSprite::create("Bind", "goldFont.fnt", "GJ_button_01.png", 0.7f);
    bindSpr->setScale(0.58f);
    m_bindBtn = CCMenuItemSpriteExtra::create(bindSpr, this, menu_selector(ProfilePopup::onToggleBind));
    m_bindBtn->setPosition({256.f, 218.f});
    m_buttonMenu->addChild(m_bindBtn);

    auto newSpr = ButtonSprite::create("+ New", "goldFont.fnt", "GJ_button_04.png", 0.7f);
    newSpr->setScale(0.58f);
    auto newBtn = CCMenuItemSpriteExtra::create(newSpr, this, menu_selector(ProfilePopup::onNewProfile));
    newBtn->setPosition({318.f, 218.f});
    m_buttonMenu->addChild(newBtn);

    auto editSpr = ButtonSprite::create("Edit", "goldFont.fnt", "GJ_button_05.png", 0.7f);
    editSpr->setScale(0.54f);
    m_editProfileBtn = CCMenuItemSpriteExtra::create(editSpr, this, menu_selector(ProfilePopup::onEditProfile));
    m_editProfileBtn->setPosition({366.f, 218.f});
    m_buttonMenu->addChild(m_editProfileBtn);

    auto delSpr = CCSprite::createWithSpriteFrameName("GJ_trashBtn_001.png");
    delSpr->setScale(0.52f);
    m_deleteBtn = CCMenuItemSpriteExtra::create(delSpr, this, menu_selector(ProfilePopup::onDeleteProfile));
    m_deleteBtn->setPosition({406.f, 218.f});
    m_buttonMenu->addChild(m_deleteBtn);

    // Rules section header
    auto rulesTitle = CCLabelBMFont::create("StartPos & Range Rules", "goldFont.fnt");
    rulesTitle->setScale(0.42f);
    rulesTitle->setAnchorPoint({0.f, 0.5f});
    rulesTitle->setPosition({20.f, 190.f});
    m_mainLayer->addChild(rulesTitle);

    auto rulesHint = CCLabelBMFont::create("0% -> 100% always sends GG!", "chatFont.fnt");
    rulesHint->setScale(0.52f);
    rulesHint->setColor({150, 255, 175});
    rulesHint->setAnchorPoint({1.f, 0.5f});
    rulesHint->setPosition({420.f, 190.f});
    m_mainLayer->addChild(rulesHint);

    // Rules List Box (centered at {220, 134}, size 408 x 96)
    auto listBg = NineSlice::create("square02_001.png");
    listBg->setContentSize({408.f, 96.f});
    listBg->setOpacity(95);
    listBg->setPosition({m_size.width / 2.f, 134.f});
    m_mainLayer->addChild(listBg);

    // ScrollLayer has anchor (0.5, 0.5) in Geode 6.1, so center it identically to listBg.
    m_rulesScroll = ScrollLayer::create({398.f, 88.f});
    m_rulesScroll->setPosition({m_size.width / 2.f, 134.f});
    m_mainLayer->addChild(m_rulesScroll);

    // Add / Update Rule bar (y = 66)
    auto startLbl = CCLabelBMFont::create("Start:", "bigFont.fnt");
    startLbl->setScale(0.35f);
    startLbl->setAnchorPoint({0.f, 0.5f});
    startLbl->setPosition({18.f, 66.f});
    m_mainLayer->addChild(startLbl);

    m_startInput = TextInput::create(68.f, "15 / <=50");
    m_startInput->setCommonFilter(CommonFilter::Any);
    m_startInput->setMaxCharCount(8);
    m_startInput->setString(m_currentStartPos ? std::to_string(*m_currentStartPos) : "0");
    m_startInput->setPosition({98.f, 66.f});
    m_startInput->setCallback([this](std::string const&) {
        this->updatePreview();
    });
    m_mainLayer->addChild(m_startInput);

    auto targetLbl = CCLabelBMFont::create("Goal:", "bigFont.fnt");
    targetLbl->setScale(0.35f);
    targetLbl->setAnchorPoint({0.f, 0.5f});
    targetLbl->setPosition({140.f, 66.f});
    m_mainLayer->addChild(targetLbl);

    m_targetInput = TextInput::create(64.f, "56 / +30");
    m_targetInput->setCommonFilter(CommonFilter::Any);
    m_targetInput->setMaxCharCount(5);
    m_targetInput->setPosition({214.f, 66.f});
    m_targetInput->setCallback([this](std::string const&) {
        this->updatePreview();
    });
    m_targetInput->setEnterCallback([this](std::string const&) {
        this->onAddRule(nullptr);
    });
    m_mainLayer->addChild(m_targetInput);

    auto addSpr = ButtonSprite::create("Set Rule", "goldFont.fnt", "GJ_button_01.png", 0.72f);
    addSpr->setScale(0.58f);
    auto addBtn = CCMenuItemSpriteExtra::create(addSpr, this, menu_selector(ProfilePopup::onAddRule));
    addBtn->setPosition({296.f, 66.f});
    m_buttonMenu->addChild(addBtn);

    auto presetSpr = ButtonSprite::create("Presets", "goldFont.fnt", "GJ_button_04.png", 0.72f);
    presetSpr->setScale(0.58f);
    auto presetBtn = CCMenuItemSpriteExtra::create(presetSpr, this, menu_selector(ProfilePopup::onOpenPresets));
    presetBtn->setPosition({384.f, 66.f});
    m_buttonMenu->addChild(presetBtn);

    // Live Discord message preview (y = 43)
    m_previewLabel = CCLabelBMFont::create("", "chatFont.fnt");
    m_previewLabel->setScale(0.54f);
    m_previewLabel->setColor({185, 225, 255});
    m_previewLabel->setPosition({m_size.width / 2.f, 43.f});
    m_mainLayer->addChild(m_previewLabel);

    // Bottom utility bar (y = 20)
    auto settingsSpr = ButtonSprite::create("Mod Settings", "goldFont.fnt", "GJ_button_05.png", 0.7f);
    settingsSpr->setScale(0.58f);
    auto settingsBtn = CCMenuItemSpriteExtra::create(settingsSpr, this, menu_selector(ProfilePopup::onOpenSettings));
    settingsBtn->setPosition({76.f, 20.f});
    m_buttonMenu->addChild(settingsBtn);

    auto testSpr = ButtonSprite::create("Test Bot", "goldFont.fnt", "GJ_button_02.png", 0.7f);
    testSpr->setScale(0.58f);
    auto testBtn = CCMenuItemSpriteExtra::create(testSpr, this, menu_selector(ProfilePopup::onTestBot));
    testBtn->setPosition({178.f, 20.f});
    m_buttonMenu->addChild(testBtn);

    if (m_currentStartPos) {
        auto spHint = CCLabelBMFont::create(
            fmt::format("Current StartPos: {}%", *m_currentStartPos).c_str(),
            "chatFont.fnt"
        );
        spHint->setScale(0.6f);
        spHint->setColor({140, 255, 165});
        spHint->setAnchorPoint({1.f, 0.5f});
        spHint->setPosition({420.f, 20.f});
        m_mainLayer->addChild(spHint);
    } else {
        auto spHint = CCLabelBMFont::create("Pause mid-run to auto-detect StartPos %", "chatFont.fnt");
        spHint->setScale(0.5f);
        spHint->setColor({195, 195, 195});
        spHint->setAnchorPoint({1.f, 0.5f});
        spHint->setPosition({420.f, 20.f});
        m_mainLayer->addChild(spHint);
    }

    rebuildUI();
    return true;
}

void ProfilePopup::rebuildUI() {
    updateHeaderAndSelection();
    rebuildRulesList();
    updatePreview();
}

void ProfilePopup::updateHeaderAndSelection() {
    auto& pm = ProfileManager::get();
    auto* bound = pm.getBoundProfile(m_levelKey);
    if (bound) {
        m_boundStatusLabel->setString(
            fmt::format("Active Profile for this level: {}", bound->name).c_str()
        );
        m_boundStatusLabel->setColor({130, 255, 150});
    } else {
        m_boundStatusLabel->setString("Not bound - select or create a profile, then click Bind");
        m_boundStatusLabel->setColor({255, 210, 120});
    }

    auto* selected = pm.getProfile(m_selectedProfileId);
    if (!selected) {
        auto all = pm.getAllProfilesSorted();
        if (!all.empty()) {
            selected = all.front();
            m_selectedProfileId = selected->id;
        }
    }

    if (selected) {
        m_profileNameLabel->setString(selected->name.c_str());
        m_profileNameLabel->limitLabelWidth(134.f, 0.46f, 0.25f);
        if (selected->channelId.empty()) {
            m_profileChannelLabel->setString("Channel: Default");
        } else {
            m_profileChannelLabel->setString(fmt::format("Channel: {}", selected->channelId).c_str());
        }
        m_profileChannelLabel->limitLabelWidth(142.f, 0.52f, 0.3f);

        bool isBoundToThis = (bound && bound->id == selected->id);
        auto newSpr = ButtonSprite::create(
            isBoundToThis ? "Unbind" : "Bind",
            "goldFont.fnt",
            isBoundToThis ? "GJ_button_06.png" : "GJ_button_01.png",
            0.7f
        );
        newSpr->setScale(0.58f);
        m_bindBtn->setNormalImage(newSpr);
        m_bindBtn->setEnabled(true);
        m_editProfileBtn->setEnabled(true);
        m_deleteBtn->setEnabled(true);
    } else {
        m_profileNameLabel->setString("No Profiles");
        m_profileNameLabel->setScale(0.46f);
        m_profileChannelLabel->setString("Click '+ New' to create one");
        m_profileChannelLabel->limitLabelWidth(142.f, 0.52f, 0.3f);

        auto newSpr = ButtonSprite::create("Bind", "goldFont.fnt", "GJ_button_04.png", 0.7f);
        newSpr->setScale(0.58f);
        m_bindBtn->setNormalImage(newSpr);
        m_bindBtn->setEnabled(false);
        m_editProfileBtn->setEnabled(false);
        m_deleteBtn->setEnabled(false);
    }
}

void ProfilePopup::rebuildRulesList() {
    auto* content = m_rulesScroll->m_contentLayer;
    content->removeAllChildren();

    auto* selected = ProfileManager::get().getProfile(m_selectedProfileId);
    if (!selected || selected->rules.empty()) {
        content->setLayout(nullptr);
        content->setContentSize({398.f, 88.f});
        auto emptyLbl = CCLabelBMFont::create(
            selected
                ? "No rules yet. Add one below or click Presets!"
                : "Create a profile above to add StartPos rules.",
            "chatFont.fnt"
        );
        emptyLbl->setScale(0.66f);
        emptyLbl->setColor({205, 205, 205});
        emptyLbl->setPosition({199.f, 44.f});
        content->addChild(emptyLbl);
        m_rulesScroll->scrollToTop();
        return;
    }

    content->setLayout(ScrollLayer::createDefaultListLayout(3.f));

    int idx = 0;
    for (auto const& rule : selected->rules) {
        auto row = CCNode::create();
        row->setContentSize({398.f, 26.f});
        row->setAnchorPoint({0.5f, 0.5f});

        auto rowBg = NineSlice::create("square02_001.png");
        rowBg->setContentSize({396.f, 25.f});
        rowBg->setOpacity((idx % 2 == 0) ? 75 : 45);
        rowBg->setPosition({199.f, 13.f});
        row->addChild(rowBg);

        auto rangeLbl = CCLabelBMFont::create(
            ProfileManager::describeRule(rule).c_str(),
            "bigFont.fnt"
        );
        rangeLbl->setScale(0.35f);
        rangeLbl->limitLabelWidth(155.f, 0.35f, 0.22f);
        rangeLbl->setAnchorPoint({0.f, 0.5f});
        rangeLbl->setPosition({10.f, 13.f});
        row->addChild(rangeLbl);

        std::string metaText;
        ccColor3B metaColor{180, 180, 180};
        if (rule.startMin == rule.startMax) {
            int best = 0;
            if (auto it = selected->bestByStart.find(rule.startMin); it != selected->bestByStart.end()) {
                best = it->second;
            }
            if (best > 0) {
                metaText = fmt::format("Best: {}%", best);
                metaColor = {140, 255, 160};
            } else {
                metaText = "No runs yet";
            }
        } else {
            metaText = rule.isRunLength ? "Run-length rule" : "Range rule";
            metaColor = {180, 215, 255};
        }

        auto bestLbl = CCLabelBMFont::create(metaText.c_str(), "chatFont.fnt");
        bestLbl->setScale(0.6f);
        bestLbl->setColor(metaColor);
        bestLbl->setAnchorPoint({0.f, 0.5f});
        bestLbl->setPosition({175.f, 13.f});
        row->addChild(bestLbl);

        auto rowMenu = CCMenu::create();
        rowMenu->setPosition({0.f, 0.f});
        rowMenu->setContentSize({398.f, 26.f});
        row->addChild(rowMenu);

        std::string startSpec = ProfileManager::formatStartSpec(rule.startMin, rule.startMax);
        std::string goalSpec = ProfileManager::formatGoalSpec(rule.target, rule.isRunLength);
        int capturedRuleId = rule.id;
        std::string capturedProfileId = selected->id;

        auto editSpr = ButtonSprite::create("Edit", "goldFont.fnt", "GJ_button_05.png", 0.7f);
        editSpr->setScale(0.48f);
        auto editBtn = CCMenuItemExt::createSpriteExtra(editSpr, [this, startSpec, goalSpec](CCMenuItemSpriteExtra*) {
            m_startInput->setString(startSpec);
            m_targetInput->setString(goalSpec);
            this->updatePreview();
        });
        editBtn->setPosition({334.f, 13.f});
        rowMenu->addChild(editBtn);

        auto delSpr = CCSprite::createWithSpriteFrameName("GJ_deleteIcon_001.png");
        delSpr->setScale(0.58f);
        auto delBtn = CCMenuItemExt::createSpriteExtra(delSpr, [this, capturedProfileId, capturedRuleId](CCMenuItemSpriteExtra*) {
            ProfileManager::get().removeRuleById(capturedProfileId, capturedRuleId);
            this->rebuildRulesList();
        });
        delBtn->setPosition({380.f, 13.f});
        rowMenu->addChild(delBtn);

        content->addChild(row);
        ++idx;
    }

    content->updateLayout();
    m_rulesScroll->scrollToTop();
}

void ProfilePopup::updatePreview() {
    if (!m_previewLabel) return;

    auto startRes = ProfileManager::parseStartSpec(m_startInput->getString());
    auto goalRes = ProfileManager::parseGoalSpec(m_targetInput->getString());

    if (!startRes) {
        m_previewLabel->setString("Tip: Start = 15, <=50, 0-50, or any  |  Goal = 56, 100, or +30");
        m_previewLabel->setColor({220, 210, 160});
        m_previewLabel->limitLabelWidth(404.f, 0.52f, 0.32f);
        return;
    }

    auto [startMin, startMax] = *startRes;
    int sampleStart = (startMin == startMax) ? startMin : ((startMin + startMax) / 2);

    int targetVal = std::min(sampleStart + 25, 100);
    bool isRunLen = false;
    if (goalRes) {
        targetVal = goalRes.unwrap().first;
        isRunLen = goalRes.unwrap().second;
    }

    int sampleEnd = isRunLen
        ? std::min(sampleStart + targetVal, 100)
        : std::clamp(targetVal, sampleStart + 1, 100);
    bool isCompletion = (sampleStart == 0 && sampleEnd == 100);

    std::string levelDisplay = m_levelName;
    if (auto* selected = ProfileManager::get().getProfile(m_selectedProfileId)) {
        levelDisplay = selected->name;
    }

    auto fmtStr = Mod::get()->getSettingValue<std::string>("message-format");
    auto formatted = DiscordClient::formatMessage(
        fmtStr,
        DiscordClient::resolveUsername(),
        sampleStart,
        sampleEnd,
        targetVal,
        levelDisplay,
        isCompletion,
        true
    );

    m_previewLabel->setString(fmt::format("Preview: {}", formatted).c_str());
    m_previewLabel->setColor({185, 225, 255});
    m_previewLabel->limitLabelWidth(404.f, 0.54f, 0.34f);
}

void ProfilePopup::onPrevProfile(CCObject*) {
    auto all = ProfileManager::get().getAllProfilesSorted();
    if (all.size() <= 1) return;

    auto it = std::find_if(all.begin(), all.end(), [&](LevelProfile* p) { return p->id == m_selectedProfileId; });
    if (it == all.end() || it == all.begin()) {
        m_selectedProfileId = all.back()->id;
    } else {
        m_selectedProfileId = (*(it - 1))->id;
    }
    rebuildUI();
}

void ProfilePopup::onNextProfile(CCObject*) {
    auto all = ProfileManager::get().getAllProfilesSorted();
    if (all.size() <= 1) return;

    auto it = std::find_if(all.begin(), all.end(), [&](LevelProfile* p) { return p->id == m_selectedProfileId; });
    if (it == all.end() || (it + 1) == all.end()) {
        m_selectedProfileId = all.front()->id;
    } else {
        m_selectedProfileId = (*(it + 1))->id;
    }
    rebuildUI();
}

void ProfilePopup::onToggleBind(CCObject*) {
    auto& pm = ProfileManager::get();
    if (m_selectedProfileId.empty()) return;

    if (pm.getBoundProfileId(m_levelKey) == m_selectedProfileId) {
        pm.unbindLevel(m_levelKey);
        Notification::create("Unbound profile from this level", NotificationIcon::Info)->show();
    } else {
        pm.bindLevel(m_levelKey, m_selectedProfileId);
        if (auto* p = pm.getProfile(m_selectedProfileId)) {
            Notification::create(fmt::format("Bound to '{}'", p->name), NotificationIcon::Success)->show();
        }
    }
    updateHeaderAndSelection();
}

void ProfilePopup::onNewProfile(CCObject*) {
    ProfileMetaPopup::createNew(m_levelName, [this](std::string const& newId) {
        m_selectedProfileId = newId;
        ProfileManager::get().bindLevel(m_levelKey, newId);
        Notification::create("Created & bound new profile!", NotificationIcon::Success)->show();
        this->rebuildUI();
    })->show();
}

void ProfilePopup::onEditProfile(CCObject*) {
    auto* selected = ProfileManager::get().getProfile(m_selectedProfileId);
    if (!selected) return;

    ProfileMetaPopup::createEdit(selected->id, selected->name, selected->channelId, [this](std::string const&) {
        Notification::create("Profile updated!", NotificationIcon::Success)->show();
        this->rebuildUI();
    })->show();
}

void ProfilePopup::onDeleteProfile(CCObject*) {
    auto* selected = ProfileManager::get().getProfile(m_selectedProfileId);
    if (!selected) return;

    std::string pid = selected->id;
    std::string pname = selected->name;

    createQuickPopup(
        "Delete Profile",
        fmt::format("Delete profile <cy>{}</c> and unbind all levels using it?", pname),
        "Cancel", "Delete",
        [this, pid](FLAlertLayer*, bool btn2) {
            if (!btn2) return;
            ProfileManager::get().deleteProfile(pid);
            m_selectedProfileId.clear();
            this->rebuildUI();
        }
    );
}

void ProfilePopup::onAddRule(CCObject*) {
    if (m_selectedProfileId.empty()) {
        Notification::create("Create or select a profile first!", NotificationIcon::Warning)->show();
        return;
    }

    auto startRes = ProfileManager::parseStartSpec(m_startInput->getString());
    if (!startRes) {
        Notification::create(startRes.unwrapErr(), NotificationIcon::Error)->show();
        return;
    }

    auto goalRes = ProfileManager::parseGoalSpec(m_targetInput->getString());
    if (!goalRes) {
        Notification::create(goalRes.unwrapErr(), NotificationIcon::Error)->show();
        return;
    }

    auto [startMin, startMax] = *startRes;
    auto [targetVal, isRunLen] = *goalRes;

    if (!isRunLen && startMin == startMax && targetVal <= startMin) {
        Notification::create("Goal % must be greater than Start %", NotificationIcon::Error)->show();
        return;
    }

    ProfileManager::get().addOrUpdateRule(m_selectedProfileId, startMin, startMax, targetVal, isRunLen);
    m_targetInput->setString("");
    rebuildRulesList();
    updatePreview();

    ProgressRule previewRule{0, startMin, startMax, targetVal, isRunLen};
    Notification::create(
        fmt::format("Rule saved: {}", ProfileManager::describeRule(previewRule)),
        NotificationIcon::Success
    )->show();
}

void ProfilePopup::onOpenPresets(CCObject*) {
    if (m_selectedProfileId.empty()) {
        Notification::create("Create or select a profile first!", NotificationIcon::Warning)->show();
        return;
    }

    RulePresetsPopup::create([this](int startMin, int startMax, int target, bool isRunLength) {
        ProfileManager::get().addOrUpdateRule(m_selectedProfileId, startMin, startMax, target, isRunLength);
        this->rebuildRulesList();
        this->updatePreview();
        ProgressRule r{0, startMin, startMax, target, isRunLength};
        Notification::create(
            fmt::format("Added preset: {}", ProfileManager::describeRule(r)),
            NotificationIcon::Success
        )->show();
    })->show();
}

void ProfilePopup::onTestBot(CCObject*) {
    std::string channelOverride;
    std::string profName = m_levelName;
    if (auto* p = ProfileManager::get().getProfile(m_selectedProfileId)) {
        channelOverride = p->channelId;
        profName = p->name;
    }

    DiscordClient::sendTestMessage(profName, channelOverride);
}

void ProfilePopup::onOpenSettings(CCObject*) {
    openSettingsPopup(Mod::get(), false);
}
