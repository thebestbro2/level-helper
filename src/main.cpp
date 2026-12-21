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

// Варианты прозрачности цвета
static const std::vector<float> OPACITIES = {1.0f, 0.75f, 0.5f, 0.25f};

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

// Создаёт Color Trigger (ID 899): цвет, прозрачность и режим смешивания (blending = неон-свечение)
static void addColorTrigger(LevelEditorLayer* lel, int channel, ccColor3B c, float opacity, bool blending, float x, float y) {
    auto str = fmt::format(
        "1,899,2,{},3,{},7,{},8,{},9,{},10,0,23,{},35,{},17,{}",
        x, y, c.r, c.g, c.b, channel, opacity, blending ? 1 : 0
    );
    lel->createObjectsFromString(str, true, true);
}

class HelperPopup : public Popup {
protected:
    TextInput* m_input = nullptr;
    ButtonSprite* m_styleSpr = nullptr;
    ButtonSprite* m_opacitySpr = nullptr;
    CCSprite* m_swatch[2] = {nullptr, nullptr};
    int m_col[2] = {5, 7};
    int m_opIdx = 0;
    bool m_neon = true;

    bool init() {
        if (!Popup::init(360.f, 220.f)) return false;

        this->setTitle("Level Helper");

        // Загружаем последние настройки
        auto mod = Mod::get();
        m_col[0] = std::clamp<int>(mod->getSavedValue<int>("col0", 5), 0, PALETTE.size() - 1);
        m_col[1] = std::clamp<int>(mod->getSavedValue<int>("col1", 7), 0, PALETTE.size() - 1);
        m_opIdx = std::clamp<int>(mod->getSavedValue<int>("opacity", 0), 0, OPACITIES.size() - 1);
        m_neon = mod->getSavedValue<bool>("neon", true);

        auto size = m_mainLayer->getContentSize();

        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        m_mainLayer->addChild(menu);

        // Группа объектов (пусто = выделенные объекты)
        auto groupLabel = CCLabelBMFont::create("Group:", "bigFont.fnt");
        groupLabel->setScale(0.6f);
        groupLabel->setPosition({100.f, size.height - 60.f});
        m_mainLayer->addChild(groupLabel);

        m_input = TextInput::create(130.f, "ID or empty", "bigFont.fnt");
        m_input->setFilter("0123456789");
        m_input->setMaxCharCount(5);
        m_input->setPosition({235.f, size.height - 60.f});
        m_mainLayer->addChild(m_input);

        auto hint = CCLabelBMFont::create("Empty = selected objects", "chatFont.fnt");
        hint->setScale(0.6f);
        hint->setOpacity(150);
        hint->setPosition({size.width / 2.f, size.height - 88.f});
        m_mainLayer->addChild(hint);

        float rowY = 105.f;

        // Слева: 2 цвета
        for (int i = 0; i < 2; i++) {
            auto spr = CCSprite::createWithSpriteFrameName("whiteSquare60_001.png");
            spr->setScale(0.5f);
            spr->setColor(PALETTE[m_col[i]]);
            m_swatch[i] = spr;
            auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(HelperPopup::onSwatch));
            btn->setTag(i);
            btn->setPosition({35.f + i * 38.f, rowY});
            menu->addChild(btn);
        }

        // Центр: Basic Decor
        auto modeLabel = CCLabelBMFont::create("Basic Decor", "goldFont.fnt");
        modeLabel->setScale(0.6f);
        modeLabel->setPosition({185.f, rowY});
        m_mainLayer->addChild(modeLabel);

        // Справа: Neon / Layout
        m_styleSpr = ButtonSprite::create(m_neon ? "Neon" : "Layout", 70, true, "goldFont.fnt", "GJ_button_04.png", 30.f, 0.6f);
        auto styleBtn = CCMenuItemSpriteExtra::create(m_styleSpr, this, menu_selector(HelperPopup::onStyle));
        styleBtn->setPosition({310.f, rowY});
        menu->addChild(styleBtn);

        // Прозрачность
        m_opacitySpr = ButtonSprite::create(
            fmt::format("Opacity {}%", (int)(OPACITIES[m_opIdx] * 100)).c_str(),
            140, true, "goldFont.fnt", "GJ_button_04.png", 30.f, 0.6f
        );
        auto opBtn = CCMenuItemSpriteExtra::create(m_opacitySpr, this, menu_selector(HelperPopup::onOpacity));
        opBtn->setPosition({size.width / 2.f, 65.f});
        menu->addChild(opBtn);

        // Применить
        auto applySpr = ButtonSprite::create("Apply");
        auto applyBtn = CCMenuItemSpriteExtra::create(applySpr, this, menu_selector(HelperPopup::onApply));
        applyBtn->setPosition({size.width / 2.f, 28.f});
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

    void onOpacity(CCObject*) {
        m_opIdx = (m_opIdx + 1) % OPACITIES.size();
        m_opacitySpr->setString(fmt::format("Opacity {}%", (int)(OPACITIES[m_opIdx] * 100)).c_str());
    }

    void onApply(CCObject*) {
        auto lel = LevelEditorLayer::get();
        if (!lel) return;

        // Сохраняем настройки на следующий раз
        auto mod = Mod::get();
        mod->setSavedValue<int>("col0", m_col[0]);
        mod->setSavedValue<int>("col1", m_col[1]);
        mod->setSavedValue<int>("opacity", m_opIdx);
        mod->setSavedValue<bool>("neon", m_neon);

        int group = numFromString<int>(m_input->getString()).unwrapOr(0);

        // Собираем объекты: по группе или выделенные
        std::vector<GameObject*> targets;
        if (group > 0) {
            for (auto obj : CCArrayExt<GameObject*>(lel->m_objects)) {
                if (inGroup(obj, group)) targets.push_back(obj);
            }
        } else if (lel->m_editorUI) {
            if (auto selected = lel->m_editorUI->getSelectedObjects()) {
                for (auto obj : CCArrayExt<GameObject*>(selected)) {
                    if (obj) targets.push_back(obj);
                }
            }
        }

        if (targets.empty()) {
            Notification::create("Enter a group ID or select objects", NotificationIcon::Warning)->show();
            return;
        }

        // Триггеры цвета ставим левее самого левого объекта
        float minX = targets[0]->getPositionX();
        float topY = targets[0]->getPositionY();
        for (auto obj : targets) {
            if (obj->getPositionX() < minX) minX = obj->getPositionX();
            if (obj->getPositionY() > topY) topY = obj->getPositionY();
        }

        float opacity = OPACITIES[m_opIdx];
        // Neon = blending (светящийся эффект), Layout = обычная заливка
        addColorTrigger(lel, CHANNEL_MAIN, PALETTE[m_col[0]], opacity, m_neon, minX - 30.f, topY + 60.f);
        addColorTrigger(lel, CHANNEL_SECOND, PALETTE[m_col[1]], opacity, m_neon, minX - 30.f, topY + 90.f);

        // Привязываем объекты к двум каналам
        for (auto obj : targets) {
            if (obj->m_baseColor) obj->m_baseColor->m_colorID = CHANNEL_MAIN;
            if (obj->m_detailColor) obj->m_detailColor->m_colorID = CHANNEL_SECOND;
        }

        Notification::create(fmt::format("Done: {} objects", targets.size()), NotificationIcon::Success)->show();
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

        // Кнопка вверху по центру-слева, не перекрывает кнопки редактора
        auto menu = CCMenu::create();
        menu->setID("level-helper-menu"_spr);
        menu->setPosition({winSize.width * 0.35f, winSize.height - 22.f});
        menu->addChild(btn);
        this->addChild(menu, 100);

        return true;
    }

    void onHelper(CCObject*) {
        if (auto popup = HelperPopup::create()) popup->show();
    }
};
