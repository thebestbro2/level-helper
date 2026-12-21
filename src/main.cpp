#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <vector>
#include <cstdlib>
#include <ctime>

using namespace geode::prelude;

// ---------------------------------------------------------------
//  Палитра (тап по квадратику листает цвета)
// ---------------------------------------------------------------
static const std::vector<ccColor3B> PALETTE = {
    {255, 255, 255}, {255, 60, 60},   {255, 150, 40}, {255, 230, 50},
    {150, 255, 60},  {80, 255, 90},   {40, 255, 190}, {40, 255, 230},
    {60, 190, 255},  {60, 140, 255},  {110, 80, 255}, {170, 80, 255},
    {255, 80, 230},  {255, 80, 150},  {120, 120, 120}, {25, 25, 25}
};

// Прозрачность цвета
static const std::vector<float> OPACITIES = {1.0f, 0.75f, 0.5f, 0.25f};

// Силы свечения: масштабы слоёв-ореола и их прозрачность
struct GlowPreset {
    const char* name;
    std::vector<float> scales;
    std::vector<float> opacities;
};

static const std::vector<GlowPreset> GLOW_PRESETS = {
    {"Off",    {},                           {}},
    {"Soft",   {1.12f, 1.25f},               {0.30f, 0.12f}},
    {"Medium", {1.10f, 1.22f, 1.36f},        {0.38f, 0.22f, 0.10f}},
    {"Strong", {1.08f, 1.18f, 1.30f, 1.45f}, {0.50f, 0.33f, 0.18f, 0.08f}},
};

// Свободные пользовательские каналы цвета
static constexpr int CHANNEL_MAIN = 998;    // цвет 1: тело объекта
static constexpr int CHANNEL_SECOND = 999;  // цвет 2: детали
static constexpr int GLOW_FIRST = 993;      // 993..996: слои свечения
static constexpr int GLOW_LAST = 996;

// ---------------------------------------------------------------
//  Вспомогательные функции
// ---------------------------------------------------------------
static bool inGroup(GameObject* obj, int group) {
    if (!obj || !obj->m_groups) return false;
    for (int i = 0; i < obj->m_groupCount; i++) {
        if (obj->m_groups->at(i) == group) return true;
    }
    return false;
}

// Color Trigger (ID 899): цвет, прозрачность и blending (blending = светящийся эффект)
static void addColorTrigger(LevelEditorLayer* lel, int channel, ccColor3B c, float opacity, bool blending, float x, float y) {
    auto str = fmt::format(
        "1,899,2,{},3,{},7,{},8,{},9,{},10,0,23,{},35,{},17,{}",
        x, y, c.r, c.g, c.b, channel, opacity, blending ? 1 : 0
    );
    lel->createObjectsFromString(str, true, true);
}

// ---------------------------------------------------------------
//  Окно мода
// ---------------------------------------------------------------
class HelperPopup : public Popup {
protected:
    TextInput* m_input = nullptr;
    ButtonSprite* m_styleSpr = nullptr;
    ButtonSprite* m_opacitySpr = nullptr;
    ButtonSprite* m_glowSpr = nullptr;
    CCSprite* m_swatch[2] = {nullptr, nullptr};
    int m_col[2] = {0, 7};
    int m_opIdx = 0;
    int m_glowIdx = 2;
    bool m_neon = true;

    std::string opacityText() {
        return fmt::format("Opacity {}%", (int)(OPACITIES[m_opIdx] * 100));
    }
    std::string glowText() {
        return fmt::format("Glow: {}", GLOW_PRESETS[m_glowIdx].name);
    }

    bool init() {
        if (!Popup::init(360.f, 260.f)) return false;

        this->setTitle("Level Helper");
        std::srand((unsigned)std::time(nullptr));

        // Загружаем последние настройки
        auto mod = Mod::get();
        m_col[0] = std::clamp<int>(mod->getSavedValue<int>("col0", 0), 0, PALETTE.size() - 1);
        m_col[1] = std::clamp<int>(mod->getSavedValue<int>("col1", 7), 0, PALETTE.size() - 1);
        m_opIdx = std::clamp<int>(mod->getSavedValue<int>("opacity", 0), 0, OPACITIES.size() - 1);
        m_glowIdx = std::clamp<int>(mod->getSavedValue<int>("glow", 2), 0, GLOW_PRESETS.size() - 1);
        m_neon = mod->getSavedValue<bool>("neon", true);

        auto size = m_mainLayer->getContentSize();

        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        m_mainLayer->addChild(menu);

        // --- Строка 1: группа (пусто = выделенные объекты) ---
        auto groupLabel = CCLabelBMFont::create("Group:", "bigFont.fnt");
        groupLabel->setScale(0.6f);
        groupLabel->setPosition({100.f, size.height - 55.f});
        m_mainLayer->addChild(groupLabel);

        m_input = TextInput::create(130.f, "ID or empty", "bigFont.fnt");
        m_input->setFilter("0123456789");
        m_input->setMaxCharCount(5);
        m_input->setPosition({235.f, size.height - 55.f});
        m_mainLayer->addChild(m_input);

        auto hint = CCLabelBMFont::create("Empty = selected objects", "chatFont.fnt");
        hint->setScale(0.6f);
        hint->setOpacity(150);
        hint->setPosition({size.width / 2.f, size.height - 82.f});
        m_mainLayer->addChild(hint);

        // --- Строка 2: цвета | Basic Decor | Neon/Layout ---
        float rowY = 140.f;

        for (int i = 0; i < 2; i++) {
            auto spr = CCSprite::createWithSpriteFrameName("whiteSquare60_001.png");
            spr->setScale(0.5f);
            spr->setColor(PALETTE[m_col[i]]);
            m_swatch[i] = spr;
            auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(HelperPopup::onSwatch));
            btn->setTag(i);
            btn->setPosition({35.f + i * 38.f, rowY});
            menu->addChild(btn);

            auto cap = CCLabelBMFont::create(i == 0 ? "Body" : "Glow", "chatFont.fnt");
            cap->setScale(0.5f);
            cap->setOpacity(170);
            cap->setPosition({35.f + i * 38.f, rowY - 22.f});
            m_mainLayer->addChild(cap);
        }

        auto modeLabel = CCLabelBMFont::create("Basic Decor", "goldFont.fnt");
        modeLabel->setScale(0.6f);
        modeLabel->setPosition({185.f, rowY});
        m_mainLayer->addChild(modeLabel);

        m_styleSpr = ButtonSprite::create(m_neon ? "Neon" : "Layout", 70, true, "goldFont.fnt", "GJ_button_04.png", 30.f, 0.6f);
        auto styleBtn = CCMenuItemSpriteExtra::create(m_styleSpr, this, menu_selector(HelperPopup::onStyle));
        styleBtn->setPosition({310.f, rowY});
        menu->addChild(styleBtn);

        // --- Строка 3: сила свечения и прозрачность ---
        m_glowSpr = ButtonSprite::create(glowText().c_str(), 140, true, "goldFont.fnt", "GJ_button_04.png", 30.f, 0.55f);
        auto glowBtn = CCMenuItemSpriteExtra::create(m_glowSpr, this, menu_selector(HelperPopup::onGlow));
        glowBtn->setPosition({100.f, 98.f});
        menu->addChild(glowBtn);

        m_opacitySpr = ButtonSprite::create(opacityText().c_str(), 140, true, "goldFont.fnt", "GJ_button_04.png", 30.f, 0.55f);
        auto opBtn = CCMenuItemSpriteExtra::create(m_opacitySpr, this, menu_selector(HelperPopup::onOpacity));
        opBtn->setPosition({260.f, 98.f});
        menu->addChild(opBtn);

        // --- Строка 4: случайные цвета и очистка свечения ---
        auto randSpr = ButtonSprite::create("Random", 140, true, "goldFont.fnt", "GJ_button_04.png", 30.f, 0.55f);
        auto randBtn = CCMenuItemSpriteExtra::create(randSpr, this, menu_selector(HelperPopup::onRandom));
        randBtn->setPosition({100.f, 60.f});
        menu->addChild(randBtn);

        auto clearSpr = ButtonSprite::create("Clear Glow", 140, true, "goldFont.fnt", "GJ_button_06.png", 30.f, 0.55f);
        auto clearBtn = CCMenuItemSpriteExtra::create(clearSpr, this, menu_selector(HelperPopup::onClearGlow));
        clearBtn->setPosition({260.f, 60.f});
        menu->addChild(clearBtn);

        // --- Применить ---
        auto applySpr = ButtonSprite::create("Apply");
        auto applyBtn = CCMenuItemSpriteExtra::create(applySpr, this, menu_selector(HelperPopup::onApply));
        applyBtn->setPosition({size.width / 2.f, 24.f});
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

    void onGlow(CCObject*) {
        m_glowIdx = (m_glowIdx + 1) % GLOW_PRESETS.size();
        m_glowSpr->setString(glowText().c_str());
    }

    void onOpacity(CCObject*) {
        m_opIdx = (m_opIdx + 1) % OPACITIES.size();
        m_opacitySpr->setString(opacityText().c_str());
    }

    void onRandom(CCObject*) {
        for (int i = 0; i < 2; i++) {
            m_col[i] = std::rand() % PALETTE.size();
        }
        if (m_col[0] == m_col[1]) m_col[1] = (m_col[1] + 5) % PALETTE.size();
        for (int i = 0; i < 2; i++) m_swatch[i]->setColor(PALETTE[m_col[i]]);
    }

    // Удаляет все слои свечения (объекты на каналах 993-996)
    void onClearGlow(CCObject*) {
        auto lel = LevelEditorLayer::get();
        if (!lel) return;

        std::vector<GameObject*> toRemove;
        for (auto obj : CCArrayExt<GameObject*>(lel->m_objects)) {
            if (!obj || !obj->m_baseColor) continue;
            int id = obj->m_baseColor->m_colorID;
            if (id >= GLOW_FIRST && id <= GLOW_LAST) toRemove.push_back(obj);
        }

        for (auto obj : toRemove) lel->removeObject(obj, true);

        Notification::create(fmt::format("Removed {} glow objects", toRemove.size()), NotificationIcon::Success)->show();
    }

    void onApply(CCObject*) {
        auto lel = LevelEditorLayer::get();
        if (!lel) return;

        // Сохраняем настройки на следующий раз
        auto mod = Mod::get();
        mod->setSavedValue<int>("col0", m_col[0]);
        mod->setSavedValue<int>("col1", m_col[1]);
        mod->setSavedValue<int>("opacity", m_opIdx);
        mod->setSavedValue<int>("glow", m_glowIdx);
        mod->setSavedValue<bool>("neon", m_neon);

        int group = numFromString<int>(m_input->getString()).unwrapOr(0);

        // Собираем объекты: по группе или выделенные (триггеры пропускаем)
        std::vector<GameObject*> targets;
        if (group > 0) {
            for (auto obj : CCArrayExt<GameObject*>(lel->m_objects)) {
                if (obj && inGroup(obj, group) && !typeinfo_cast<EffectGameObject*>(obj)) targets.push_back(obj);
            }
        } else if (lel->m_editorUI) {
            if (auto selected = lel->m_editorUI->getSelectedObjects()) {
                for (auto obj : CCArrayExt<GameObject*>(selected)) {
                    if (obj && !typeinfo_cast<EffectGameObject*>(obj)) targets.push_back(obj);
                }
            }
        }

        if (targets.empty()) {
            Notification::create("Enter a group ID or select objects", NotificationIcon::Warning)->show();
            return;
        }

        auto const& preset = GLOW_PRESETS[m_glowIdx];
        size_t layers = m_neon ? preset.scales.size() : 0;

        if (targets.size() * layers > 3000) {
            Notification::create("Too many objects for this glow, pick fewer", NotificationIcon::Warning)->show();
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
        float tx = minX - 30.f;
        float ty = topY + 60.f;

        // Neon без слоёв: само тело светится через blending
        bool bodyBlend = m_neon && layers == 0;
        addColorTrigger(lel, CHANNEL_MAIN, PALETTE[m_col[0]], opacity, bodyBlend, tx, ty);
        ty += 30.f;
        addColorTrigger(lel, CHANNEL_SECOND, PALETTE[m_col[1]], opacity, bodyBlend, tx, ty);
        ty += 30.f;

        // Каждый слой ореола: цвет свечения, своя прозрачность, blending
        for (size_t i = 0; i < layers; i++) {
            addColorTrigger(lel, GLOW_FIRST + (int)i, PALETTE[m_col[1]], preset.opacities[i] * opacity, true, tx, ty);
            ty += 30.f;
        }

        // Красим исходные объекты и создаём слои свечения
        int glowCount = 0;
        for (auto obj : targets) {
            if (obj->m_baseColor) obj->m_baseColor->m_colorID = CHANNEL_MAIN;
            if (obj->m_detailColor) obj->m_detailColor->m_colorID = CHANNEL_SECOND;

            for (size_t i = 0; i < layers; i++) {
                auto glow = lel->createObject(obj->m_objectID, obj->getPosition(), false);
                if (!glow) continue;

                glow->setRotation(obj->getRotation());
                glow->updateCustomScaleX(obj->m_scaleX * preset.scales[i]);
                glow->updateCustomScaleY(obj->m_scaleY * preset.scales[i]);
                glow->m_zOrder = obj->m_zOrder - 1 - (int)i;

                int ch = GLOW_FIRST + (int)i;
                if (glow->m_baseColor) glow->m_baseColor->m_colorID = ch;
                if (glow->m_detailColor) glow->m_detailColor->m_colorID = ch;
                glowCount++;
            }
        }

        Notification::create(
            fmt::format("Done: {} objects, {} glow layers", targets.size(), glowCount),
            NotificationIcon::Success
        )->show();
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

// ---------------------------------------------------------------
//  Кнопка в редакторе
// ---------------------------------------------------------------
class $modify(HelperEditorUI, EditorUI) {
    bool init(LevelEditorLayer* lel) {
        if (!EditorUI::init(lel)) return false;

        auto winSize = CCDirector::get()->getWinSize();

        auto spr = ButtonSprite::create("Helper", 60, true, "goldFont.fnt", "GJ_button_04.png", 30.f, 0.6f);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(HelperEditorUI::onHelper));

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
