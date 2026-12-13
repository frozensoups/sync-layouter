#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/utils/async.hpp>
#include <fstream>

using namespace geode::prelude;

class $modify(SyncLayouterEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        if (auto menu = this->getChildByID("editor-buttons-menu")) {
            auto spr = ButtonSprite::create("Sync", "goldFont.fnt", "GJ_button_03.png", 0.75f);
            auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(SyncLayouterEditorUI::onGenerateSync));
            btn->setID("sync-layouter-btn");
            menu->addChild(btn);
            menu->updateLayout();
        }
        return true;
    }

    void onGenerateSync(CCObject*) {
        file::FilePickOptions opts;
        opts.filters.push_back({"Audio Files", {"*.mp3", "*.ogg", "*.wav"}});

        async::spawn(file::pick(file::PickMode::OpenFile, opts), [this](Result<std::optional<std::filesystem::path>> res) {
            if (!res.isOk() || !res.unwrap().has_value()) return;

            auto path = res.unwrap().value();
            std::ifstream f(path, std::ios::binary);
            if (!f) {
                Notification::create("Failed to read audio file!", NotificationIcon::Error)->show();
                return;
            }
            std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());

            Notification::create("Analyzing rhythm...", NotificationIcon::Info)->show();

            web::MultipartForm form;
            form.file("file", bytes, path.filename().string(), "audio/mpeg");

            auto req = web::WebRequest();
            req.bodyMultipart(form);

            std::string url = "http://127.0.0.1:";
            url += "8000/api/generate_layout";

            async::spawn(req.post(url), [this](web::WebResponse resp) {
                if (!resp.ok()) {
                    Notification::create("Start layouter_server.py first!", NotificationIcon::Error)->show();
                    return;
                }
                auto j = resp.json();
                if (j.isOk() && j.unwrap().contains("objects_string")) {
                    std::string objStr = j.unwrap()["objects_string"].asString().unwrapOr("");
                    if (!objStr.empty()) {
                        m_editorLayer->createObjectsFromString(objStr, true, true);
                        Notification::create("Synced layout generated!", NotificationIcon::Success)->show();
                    }
                }
            });
        });
    }
};
