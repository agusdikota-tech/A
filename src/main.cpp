#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <vector>

using namespace geode::prelude;

struct MacroEntry {
    uint64_t tick;
    bool down;
    int button;
    bool isPlayer1;
};

struct MacroSystem {
    std::vector<MacroEntry> entries;
    uint64_t tick = 0;
    size_t playIdx = 0;
    int bufferFrames = 2;
    int pendingBufferFrames = 0;
    bool recording = false;
    bool playing = false;

    std::filesystem::path getMacroPath() const {
        return Mod::get()->getSaveDir() / "macro_2208.dat";
    }

    void saveToDisk() {
        std::ofstream out(getMacroPath(), std::ios::binary);
        if (!out.is_open()) {
            return;
        }
        size_t count = entries.size();
        out.write(reinterpret_cast<const char*>(&count), sizeof(count));
        for (const auto& entry : entries) {
            out.write(reinterpret_cast<const char*>(&entry), sizeof(MacroEntry));
        }
    }

    void loadFromDisk() {
        entries.clear();
        std::ifstream in(getMacroPath(), std::ios::binary);
        if (!in.is_open()) {
            return;
        }
        size_t count = 0;
        in.read(reinterpret_cast<char*>(&count), sizeof(count));
        if (count > 1000000) {
            return;
        }
        entries.resize(count);
        for (size_t i = 0; i < count; ++i) {
            in.read(reinterpret_cast<char*>(&entries[i]), sizeof(MacroEntry));
        }
    }

    void playClickSound(bool down) {
        auto* engine = FMODAudioEngine::sharedEngine();
        if (!engine) {
            return;
        }
        int variant = (std::rand() % 4) + 1;
        auto resourcePath = Mod::get()->getResourcesDir() / fmt::format("{}_{}.ogg", down ? "click" : "release", variant);
        if (std::filesystem::exists(resourcePath)) {
            engine->playEffect(resourcePath.string());
        }
    }
};

static MacroSystem g_macro;

class $modify(MacroGameLayer, GJBaseGameLayer) {
    bool init() {
        if (!GJBaseGameLayer::init()) {
            return false;
        }
        g_macro.tick = 0;
        g_macro.playIdx = 0;
        g_macro.pendingBufferFrames = 0;
        return true;
    }

    void processCommands(float dt) {
        GJBaseGameLayer::processCommands(dt);
        g_macro.tick++;

        if (g_macro.pendingBufferFrames > 0) {
            g_macro.pendingBufferFrames--;
        }

        if (g_macro.playing) {
            while (g_macro.playIdx < g_macro.entries.size() &&
                   g_macro.entries[g_macro.playIdx].tick <= g_macro.tick) {
                const auto& e = g_macro.entries[g_macro.playIdx];
                this->handleButton(e.down, e.button, e.isPlayer1);
                g_macro.playClickSound(e.down);
                g_macro.playIdx++;
            }
        }
    }

    void handleButton(bool down, int button, bool isPlayer1) {
        if (down) {
            g_macro.pendingBufferFrames = g_macro.bufferFrames;
        }
        if (g_macro.recording && !g_macro.playing) {
            g_macro.entries.push_back({g_macro.tick, down, button, isPlayer1});
        }
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
    }
};

class $modify(MacroPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});

        auto recSprite = CCSprite::createWithSpriteFrameName("GJ_button_01.png");
        auto playSprite = CCSprite::createWithSpriteFrameName("GJ_button_02.png");
        auto saveSprite = CCSprite::createWithSpriteFrameName("GJ_button_04.png");

        if (recSprite) {
            auto recBtn = CCMenuItemSpriteExtra::create(
                recSprite,
                this,
                menu_selector(MacroPauseLayer::onToggleRecord)
            );
            recBtn->setPosition({winSize.width - 60.f, winSize.height - 60.f});
            menu->addChild(recBtn);
        }

        if (playSprite) {
            auto playBtn = CCMenuItemSpriteExtra::create(
                playSprite,
                this,
                menu_selector(MacroPauseLayer::onTogglePlay)
            );
            playBtn->setPosition({winSize.width - 60.f, winSize.height - 110.f});
            menu->addChild(playBtn);
        }

        if (saveSprite) {
            auto saveBtn = CCMenuItemSpriteExtra::create(
                saveSprite,
                this,
                menu_selector(MacroPauseLayer::onSaveMacro)
            );
            saveBtn->setPosition({winSize.width - 60.f, winSize.height - 160.f});
            menu->addChild(saveBtn);
        }

        this->addChild(menu, 10);
    }

    void onToggleRecord(CCObject*) {
        g_macro.recording = !g_macro.recording;
        if (g_macro.recording) {
            g_macro.playing = false;
            g_macro.entries.clear();
            g_macro.tick = 0;
        }
        FLAlertLayer::create(
            "Macro",
            g_macro.recording ? "Grabacion ACTIVADA" : "Grabacion DETENIDA",
            "OK"
        )->show();
    }

    void onTogglePlay(CCObject*) {
        if (g_macro.entries.empty()) {
            g_macro.loadFromDisk();
        }
        g_macro.playing = !g_macro.playing;
        if (g_macro.playing) {
            g_macro.recording = false;
            g_macro.playIdx = 0;
            g_macro.tick = 0;
        }
        FLAlertLayer::create(
            "Macro",
            g_macro.playing ? "Reproduccion ACTIVADA" : "Reproduccion DETENIDA",
            "OK"
        )->show();
    }

    void onSaveMacro(CCObject*) {
        g_macro.saveToDisk();
        FLAlertLayer::create("Macro", "Guardado en carpeta del mod.", "OK")->show();
    }
};
