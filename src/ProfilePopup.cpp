#include "ProfilePopup.hpp"

#include "DiscordClient.hpp"
#include "ProfileManager.hpp"

#include <Geode/ui/GeodeUI.hpp>
#include <Geode/ui/Notification.hpp>
#include <algorithm>
#include <functional>

using namespace geode::prelude;

namespace {

    class CreateProfilePopup : public geode::Popup {
    public:
        using Callback = std::function<void(std::string const& newProfileId)>;

        static CreateProfilePopup* create(std::string defaultName, Callback onCreated) {
            auto ret = new CreateProfilePopup();
            if (ret->init(std::move(defaultName), std::move(onCreated))) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }

    protected:
        bool init(std::string defaultName, Callback onCreated) {
            if (!Popup::init(310.f, 185.f)) return false;

            m_onCreated = std::move(onCreated);
            this->setTitle("New Profile");

            auto nameLabel = CCLabelBMFont::create("Profile Name (e.g. Level Name)", "goldFont.fnt");
            nameLabel->setScale(0.45f);
            nameLabel->setPosition({m_size.width / 2.f, m_size.height - 52.f});
            m_mainLayer->addChild(nameLabel);

            m_nameInput = TextInput::create(240.f, "Profile Name");
            m_nameInput->setString(defaultName);
            m_nameInput->setMaxCharCount(48);
            m_nameInput->setPosition({m_size.width / 2.f, m_size.height - 74.f});
            m_mainLayer->addChild(m_nameInput);

            auto chanLabel = CCLabelBMFont::create("Channel ID Override (optional)", "goldFont.fnt");
            chanLabel->setScale(0.42f);
            chanLabel->setPosition({m_size.width / 2.f, m_size.height - 102.f});
            m_mainLayer->addChild(chanLabel);

            m_channelInput = TextInput::create(240.f, "Leave empty for global channel");
            m_channelInput->setCommonFilter(CommonFilter::Uint);
            m_channelInput->setMaxCharCount(32);
            m_channelInput->setPosition({m_size.width / 2.f, m_size.height - 124.f});
            m_mainLayer->addChild(m_channelInput);

            auto createSpr = ButtonSprite::create("Create", "goldFont.fnt", "GJ_button_01.png", 0.8f);
            createSpr->setScale(0.8f);
            auto createBtn = CCMenuItemSpriteExtra::create(
                createSpr, this, menu_selector(CreateProfilePopup::onConfirm)
            );
            createBtn->setPosition({m_size.width / 2.f, 26.f});
            m_buttonMenu->addChild(createBtn);

            return true;
        }

        void onConfirm(CCObject*) {
            std::string name = m_nameInput->getString();
            std::string channel = m_channelInput->getString();
            auto& profile = ProfileManager::get().createProfile(name, channel);
            std::string id = profile.id;
            if (m_onCreated) {
                m_onCreated(id);
            }
            this->onClose(nullptr);
        }

        TextInput* m_nameInput = nullptr;
        TextInput* m_channelInput = nullptr;
        Callback m_onCreated;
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
    if (!Popup::init(420.f, 275.f)) return false;

    m_levelKey = ProfileManager::makeLevelKey(level);
    m_levelName = level ? std::string(level->m_levelName) : "Unknown Level";
    m_currentStartPos = currentStartPos;

    this->setTitle("Progress Bot");

    // Pick initially viewed profile: bound profile first, else first available profile.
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
    m_boundStatusLabel->setPosition({m_size.width / 2.f, m_size.height - 40.f});
    m_mainLayer->addChild(m_boundStatusLabel);

    // Profile selector bar
    auto selectorBg = NineSlice::create("square02_001.png");
    selectorBg->setContentSize({384.f, 36.f});
    selectorBg->setOpacity(95);
    selectorBg->setPosition({m_size.width / 2.f, m_size.height - 68.f});
    m_mainLayer->addChild(selectorBg);

    auto prevSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
    prevSpr->setScale(0.55f);
    auto prevBtn = CCMenuItemSpriteExtra::create(prevSpr, this, menu_selector(ProfilePopup::onPrevProfile));
    prevBtn->setPosition({34.f, m_size.height - 68.f});
    m_buttonMenu->addChild(prevBtn);

    auto nextSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
    nextSpr->setFlipX(true);
    nextSpr->setScale(0.55f);
    auto nextBtn = CCMenuItemSpriteExtra::create(nextSpr, this, menu_selector(ProfilePopup::onNextProfile));
    nextBtn->setPosition({228.f, m_size.height - 68.f});
    m_buttonMenu->addChild(nextBtn);

    m_profileNameLabel = CCLabelBMFont::create("No Profiles", "bigFont.fnt");
    m_profileNameLabel->setScale(0.45f);
    m_profileNameLabel->setPosition({131.f, m_size.height - 63.f});
    m_mainLayer->addChild(m_profileNameLabel);

    m_profileChannelLabel = CCLabelBMFont::create("", "chatFont.fnt");
    m_profileChannelLabel->setScale(0.52f);
    m_profileChannelLabel->setColor({180, 210, 255});
    m_profileChannelLabel->setPosition({131.f, m_size.height - 77.f});
    m_mainLayer->addChild(m_profileChannelLabel);

    // Bind / New / Delete buttons on the right of the selector bar
    auto bindSpr = ButtonSprite::create("Bind", "goldFont.fnt", "GJ_button_01.png", 0.7f);
    bindSpr->setScale(0.62f);
    m_bindBtn = CCMenuItemSpriteExtra::create(bindSpr, this, menu_selector(ProfilePopup::onToggleBind));
    m_bindBtn->setPosition({276.f, m_size.height - 68.f});
    m_buttonMenu->addChild(m_bindBtn);

    auto newSpr = ButtonSprite::create("+ New", "goldFont.fnt", "GJ_button_04.png", 0.7f);
    newSpr->setScale(0.62f);
    auto newBtn = CCMenuItemSpriteExtra::create(newSpr, this, menu_selector(ProfilePopup::onNewProfile));
    newBtn->setPosition({334.f, m_size.height - 68.f});
    m_buttonMenu->addChild(newBtn);

    auto delSpr = CCSprite::createWithSpriteFrameName("GJ_trashBtn_001.png");
    delSpr->setScale(0.55f);
    m_deleteBtn = CCMenuItemSpriteExtra::create(delSpr, this, menu_selector(ProfilePopup::onDeleteProfile));
    m_deleteBtn->setPosition({384.f, m_size.height - 68.f});
    m_buttonMenu->addChild(m_deleteBtn);

    // Rules list container
    auto listBg = NineSlice::create("square02_001.png");
    listBg->setContentSize({384.f, 108.f});
    listBg->setOpacity(95);
    listBg->setPosition({m_size.width / 2.f, m_size.height - 146.f});
    m_mainLayer->addChild(listBg);

    m_rulesScroll = ScrollLayer::create({374.f, 100.f});
    m_rulesScroll->setPosition({m_size.width / 2.f - 187.f, m_size.height - 196.f});
    m_mainLayer->addChild(m_rulesScroll);

    // Add / Set Rule bar
    float addRowY = 58.f;
    auto startLbl = CCLabelBMFont::create("Start %:", "bigFont.fnt");
    startLbl->setScale(0.38f);
    startLbl->setAnchorPoint({0.f, 0.5f});
    startLbl->setPosition({22.f, addRowY});
    m_mainLayer->addChild(startLbl);

    m_startInput = TextInput::create(56.f, "0");
    m_startInput->setCommonFilter(CommonFilter::Uint);
    m_startInput->setMaxCharCount(2);
    m_startInput->setString(m_currentStartPos ? std::to_string(*m_currentStartPos) : "0");
    m_startInput->setPosition({108.f, addRowY});
    m_mainLayer->addChild(m_startInput);

    auto targetLbl = CCLabelBMFont::create("Notify >= %:", "bigFont.fnt");
    targetLbl->setScale(0.38f);
    targetLbl->setAnchorPoint({0.f, 0.5f});
    targetLbl->setPosition({146.f, addRowY});
    m_mainLayer->addChild(targetLbl);

    m_targetInput = TextInput::create(56.f, "50");
    m_targetInput->setCommonFilter(CommonFilter::Uint);
    m_targetInput->setMaxCharCount(3);
    m_targetInput->setPosition({266.f, addRowY});
    m_mainLayer->addChild(m_targetInput);

    auto addSpr = ButtonSprite::create("Set Rule", "goldFont.fnt", "GJ_button_01.png", 0.75f);
    addSpr->setScale(0.68f);
    auto addBtn = CCMenuItemSpriteExtra::create(addSpr, this, menu_selector(ProfilePopup::onAddRule));
    addBtn->setPosition({352.f, addRowY});
    m_buttonMenu->addChild(addBtn);

    // Bottom utility bar: Settings + Test Bot + Current StartPos hint
    auto settingsSpr = ButtonSprite::create("Mod Settings", "goldFont.fnt", "GJ_button_05.png", 0.7f);
    settingsSpr->setScale(0.62f);
    auto settingsBtn = CCMenuItemSpriteExtra::create(settingsSpr, this, menu_selector(ProfilePopup::onOpenSettings));
    settingsBtn->setPosition({82.f, 22.f});
    m_buttonMenu->addChild(settingsBtn);

    auto testSpr = ButtonSprite::create("Test Bot", "goldFont.fnt", "GJ_button_02.png", 0.7f);
    testSpr->setScale(0.62f);
    auto testBtn = CCMenuItemSpriteExtra::create(testSpr, this, menu_selector(ProfilePopup::onTestBot));
    testBtn->setPosition({192.f, 22.f});
    m_buttonMenu->addChild(testBtn);

    if (m_currentStartPos) {
        auto spHint = CCLabelBMFont::create(
            fmt::format("Current StartPos: {}%", *m_currentStartPos).c_str(),
            "chatFont.fnt"
        );
        spHint->setScale(0.6f);
        spHint->setColor({150, 255, 170});
        spHint->setAnchorPoint({1.f, 0.5f});
        spHint->setPosition({m_size.width - 20.f, 22.f});
        m_mainLayer->addChild(spHint);
    }

    rebuildUI();
    return true;
}

void ProfilePopup::rebuildUI() {
    updateHeaderAndSelection();
    rebuildRulesList();
}

void ProfilePopup::updateHeaderAndSelection() {
    auto& pm = ProfileManager::get();
    auto* bound = pm.getBoundProfile(m_levelKey);
    if (bound) {
        m_boundStatusLabel->setString(
            fmt::format("This level is bound to: {}", bound->name).c_str()
        );
        m_boundStatusLabel->setColor({130, 255, 150});
    } else {
        m_boundStatusLabel->setString("Not bound to any profile (notifications inactive for this copy)");
        m_boundStatusLabel->setColor({255, 200, 120});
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
        m_profileNameLabel->limitLabelWidth(160.f, 0.48f, 0.25f);
        if (selected->channelId.empty()) {
            m_profileChannelLabel->setString("Channel: Global Default");
        } else {
            m_profileChannelLabel->setString(fmt::format("Channel: {}", selected->channelId).c_str());
        }

        bool isBoundToThis = (bound && bound->id == selected->id);
        auto newSpr = ButtonSprite::create(
            isBoundToThis ? "Unbind" : "Bind",
            "goldFont.fnt",
            isBoundToThis ? "GJ_button_06.png" : "GJ_button_01.png",
            0.7f
        );
        newSpr->setScale(0.62f);
        m_bindBtn->setNormalImage(newSpr);
        m_bindBtn->setEnabled(true);
        m_deleteBtn->setEnabled(true);
    } else {
        m_profileNameLabel->setString("No Profiles");
        m_profileNameLabel->setScale(0.45f);
        m_profileChannelLabel->setString("Click '+ New' to create one");

        auto newSpr = ButtonSprite::create("Bind", "goldFont.fnt", "GJ_button_04.png", 0.7f);
        newSpr->setScale(0.62f);
        m_bindBtn->setNormalImage(newSpr);
        m_bindBtn->setEnabled(false);
        m_deleteBtn->setEnabled(false);
    }
}

void ProfilePopup::rebuildRulesList() {
    auto* content = m_rulesScroll->m_contentLayer;
    content->removeAllChildren();

    auto* selected = ProfileManager::get().getProfile(m_selectedProfileId);
    if (!selected || selected->rules.empty()) {
        content->setContentSize({374.f, 100.f});
        auto emptyLbl = CCLabelBMFont::create(
            selected ? "No StartPos rules yet. Add one below!" : "Create a profile to add StartPos rules.",
            "chatFont.fnt"
        );
        emptyLbl->setScale(0.68f);
        emptyLbl->setColor({200, 200, 200});
        emptyLbl->setPosition({187.f, 50.f});
        content->addChild(emptyLbl);
        m_rulesScroll->scrollToTop();
        return;
    }

    constexpr float rowHeight = 26.f;
    float totalHeight = std::max(100.f, static_cast<float>(selected->rules.size()) * rowHeight + 6.f);
    content->setContentSize({374.f, totalHeight});

    float y = totalHeight - rowHeight / 2.f - 3.f;
    int idx = 0;
    for (auto const& [startPct, rule] : selected->rules) {
        auto rowBg = CCLayerColor::create(
            (idx % 2 == 0) ? ccColor4B{0, 0, 0, 65} : ccColor4B{0, 0, 0, 35},
            370.f,
            rowHeight - 2.f
        );
        rowBg->setPosition({2.f, y - (rowHeight - 2.f) / 2.f});
        content->addChild(rowBg);

        std::string text = rule.bestPercent > 0
            ? fmt::format("Start {}%  ->  Notify at {}%+   (Best: {}%)", rule.startPercent, rule.minTargetPercent, rule.bestPercent)
            : fmt::format("Start {}%  ->  Notify at {}%+", rule.startPercent, rule.minTargetPercent);

        auto lbl = CCLabelBMFont::create(text.c_str(), "chatFont.fnt");
        lbl->setScale(0.68f);
        lbl->setAnchorPoint({0.f, 0.5f});
        lbl->setPosition({12.f, y});
        content->addChild(lbl);

        auto rowMenu = CCMenu::create();
        rowMenu->setPosition({0.f, 0.f});
        content->addChild(rowMenu);

        auto delSpr = CCSprite::createWithSpriteFrameName("GJ_deleteIcon_001.png");
        delSpr->setScale(0.6f);
        int capturedStart = startPct;
        std::string capturedProfileId = selected->id;
        auto delBtn = CCMenuItemExt::createSpriteExtra(delSpr, [this, capturedProfileId, capturedStart](CCMenuItemSpriteExtra*) {
            ProfileManager::get().removeRule(capturedProfileId, capturedStart);
            this->rebuildRulesList();
        });
        delBtn->setPosition({354.f, y});
        rowMenu->addChild(delBtn);

        y -= rowHeight;
        ++idx;
    }

    m_rulesScroll->scrollToTop();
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
    CreateProfilePopup::create(m_levelName, [this](std::string const& newId) {
        m_selectedProfileId = newId;
        ProfileManager::get().bindLevel(m_levelKey, newId);
        Notification::create("Created & bound new profile!", NotificationIcon::Success)->show();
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

    auto startRes = numFromString<int>(m_startInput->getString());
    auto targetRes = numFromString<int>(m_targetInput->getString());
    if (!startRes || !targetRes) {
        Notification::create("Enter valid numbers for Start % and Target %", NotificationIcon::Error)->show();
        return;
    }

    int startPct = *startRes;
    int targetPct = *targetRes;
    if (startPct < 0 || startPct > 99) {
        Notification::create("Start % must be between 0 and 99", NotificationIcon::Error)->show();
        return;
    }
    if (targetPct <= startPct || targetPct > 100) {
        Notification::create("Notify % must be greater than Start % (up to 100)", NotificationIcon::Error)->show();
        return;
    }

    ProfileManager::get().setRule(m_selectedProfileId, startPct, targetPct);
    m_targetInput->setString("");
    rebuildRulesList();
    Notification::create(fmt::format("Rule saved: {}% -> {}%+", startPct, targetPct), NotificationIcon::Success)->show();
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
