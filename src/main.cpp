#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <vector>

using namespace geode::prelude;

// Палитра цветов (тап по квадратику листает цвета)
static const std::vector<ccColor3B> PALETTE = {
    {255, 60, 60},   {255, 150, 40}, {255, 230, 50}, {80, 255, 90},
    {40, 255, 230},  {60, 140, 255}, {170, 80, 255}, {255, 80, 200},
    {255, 255, 255}, {30, 30, 30}
};

// Свободные пользовательские каналы цвета
static constexpr int CHANNEL_MAIN = 998;
static constexpr int CHANNEL_SECOND = 999;

static bool inGroup(GameObject* obj, int group) {
    if (!obj || !obj->m_groups) return false;
    for (int i = 0; i < obj->m_groupCount; i++) {
        if (obj->m_groups->at(i) == group) return true;
    }
    return false;
}

// Создаёт Color Trigger (ID 899), который красит канал в нужный цвет
static void addColorTrigger(LevelEditorLayer* lel, int channel, ccColor3B c, float x, float y) {
    auto str = fmt::format("1,899,2,{},3,{},7,{},8,{},9,{},10,0,23,{}", x, y, c.r, c.g, c.b, channel);
    lel->createObjectsFromString(str, true, true);
}

class HelperPopup : public Popup {
protected:
    TextInput* m_input = nullptr;
    ButtonSprite* m_styleSpr = nullptr;
    CCSprite* m_swatch[2] = {nullptr, nullptr};
    int m_col[2] = {5, 7};
    bool m_neon = true;

    bool init() {
        if (!Popup::init(360.f, 220.f)) return false;

        this->setTitle("Level Helper");

        auto size = m_mainLayer->getContentSize();
        float midY = size.height / 2.f;

        // Своё меню для кнопок
        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        m_mainLayer->addChild(menu);

        // Группа объектов
        auto groupLabel = CCLabelBMFont::create("Group:", "bigFont.fnt");
        groupLabel->setScale(0.6f);
        groupLabel->setPosition({110.f, size.height - 60.f});
        m_mainLayer->addChild(groupLabel);

        m_input = TextInput::create(110.f, "ID", "bigFont.fnt");
        m_input->setFilter("0123456789");
        m_input->setMaxCharCount(5);
        m_input->setPosition({230.f, size.height - 60.f});
        m_mainLayer->addChild(m_input);

        // Слева: 2 цвета
        for (int i = 0; i < 2; i++) {
            auto spr = CCSprite::createWithSpriteFrameName("whiteSquare60_001.png");
            spr->setScale(0.5f);
            spr->setColor(PALETTE[m_col[i]]);
            m_swatch[i] = spr;
            auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(HelperPopup::onSwatch));
            btn->setTag(i);
            btn->setPosition({35.f + i * 38.f, midY - 5.f});
            menu->addChild(btn);
        }

        // Центр: надпись Basic Decor
        auto modeLabel = CCLabelBMFont::create("Basic Decor", "goldFont.fnt");
        modeLabel->setScale(0.6f);
        modeLabel->setPosition({185.f, midY - 5.f});
        m_mainLayer->addChild(modeLabel);

        // Справа: Neon / Layout
        m_styleSpr = ButtonSprite::create("Neon", 70, true, "goldFont.fnt", "GJ_button_04.png", 30.f, 0.6f);
        auto styleBtn = CCMenuItemSpriteExtra::create(m_styleSpr, this, menu_selector(HelperPopup::onStyle));
        styleBtn->setPosition({310.f, midY - 5.f});
        menu->addChild(styleBtn);

        // Кнопка применить
        auto applySpr = ButtonSprite::create("Apply");
        auto applyBtn = CCMenuItemSpriteExtra::create(applySpr, this, menu_selector(HelperPopup::onApply));
        applyBtn->setPosition({size.width / 2.f, 38.f});
        menu->addChild(applyBtn);

        return true;
    }

    void onSwatch(CCObject* sender) {
        int i = static_cast<CCNode*>(sender)->getTag();
        m_col[i] = (m_col[i] + 1) % PALETTE.size();
        m_swatch[i]->setColor(PALETTE[m_col[i]]);
    }

    void onStyle(CCObject*) {
        m_neon = !m_neon;
        m_styleSpr->setString(m_neon ? "Neon" : "Layout");
    }

    void onApply(CCObject*) {
        auto lel = LevelEditorLayer::get();
        if (!lel) return;

        int group = numFromString<int>(m_input->getString()).unwrapOr(0);
        if (group <= 0) {
            Notification::create("Enter a group ID", NotificationIcon::Warning)->show();
            return;
        }

        std::vector<GameObject*> targets;
        for (auto obj : CCArrayExt<GameObject*>(lel->m_objects)) {
            if (inGroup(obj, group)) targets.push_back(obj);
        }

        if (targets.empty()) {
            Notification::create("No objects in this group", NotificationIcon::Warning)->show();
            return;
        }

        // Цветовые триггеры ставим левее самого левого объекта группы
        float minX = targets[0]->getPositionX();
        float topY = targets[0]->getPositionY();
        for (auto obj : targets) {
            if (obj->getPositionX() < minX) minX = obj->getPositionX();
            if (obj->getPositionY() > topY) topY = obj->getPositionY();
        }
        addColorTrigger(lel, CHANNEL_MAIN, PALETTE[m_col[0]], minX - 30.f, topY + 60.f);
        addColorTrigger(lel, CHANNEL_SECOND, PALETTE[m_col[1]], minX - 30.f, topY + 90.f);

        for (auto obj : targets) {
            if (obj->m_baseColor) obj->m_baseColor->m_colorID = CHANNEL_MAIN;
            if (obj->m_detailColor) obj->m_detailColor->m_colorID = CHANNEL_SECOND;

            if (m_neon) {
                auto glow = lel->createObject(obj->m_objectID, obj->getPosition(), false);
                if (glow) {
                    glow->setRotation(obj->getRotation());
                    glow->m_zOrder = obj->m_zOrder - 1;
                    glow->updateCustomScaleX(obj->m_scaleX * 1.25f);
                    glow->updateCustomScaleY(obj->m_scaleY * 1.25f);
                    if (glow->m_baseColor) glow->m_baseColor->m_colorID = CHANNEL_SECOND;
                    if (glow->m_detailColor) glow->m_detailColor->m_colorID = CHANNEL_SECOND;
                }
            }
        }

        Notification::create("Done: " + std::to_string(targets.size()) + " objects", NotificationIcon::Success)->show();
        this->removeFromParentAndCleanup(true);
    }

public:
    static HelperPopup* create() {
        auto ret = new HelperPopup();
        if (ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

class $modify(HelperEditorUI, EditorUI) {
    bool init(LevelEditorLayer* lel) {
        if (!EditorUI::init(lel)) return false;

        auto winSize = CCDirector::get()->getWinSize();

        auto spr = ButtonSprite::create("Helper", 60, true, "goldFont.fnt", "GJ_button_04.png", 30.f, 0.6f);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(HelperEditorUI::onHelper));

        auto menu = CCMenu::create();
        menu->setID("level-helper-menu"_spr);
        menu->setPosition({winSize.width - 45.f, winSize.height - 110.f});
        menu->addChild(btn);
        this->addChild(menu, 100);

        return true;
    }

    void onHelper(CCObject*) {
        if (auto popup = HelperPopup::create()) popup->show();
    }
};
