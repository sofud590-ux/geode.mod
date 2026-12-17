#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/utils/web.hpp>
#include <string>

using namespace geode::prelude;

namespace {
    std::string escapeJson(const std::string& input) {
        std::string out;
        out.reserve(input.size() + 16);
        for (char c : input) {
            switch (c) {
                case '"':  out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                case '\n': out += "\\n"; break;
                case '\r': out += "\\r"; break;
                case '\t': out += "\\t"; break;
                default:   out += c; break;
            }
        }
        return out;
    }

    std::string extractFirstTextField(const std::string& body) {
        std::string key = "\"text\"";
        size_t pos = 0;
        while ((pos = body.find(key, pos)) != std::string::npos) {
            size_t colon = body.find(':', pos + key.size());
            if (colon == std::string::npos) break;

            size_t quoteStart = body.find('"', colon + 1);
            if (quoteStart == std::string::npos) break;

            std::string result;
            bool escaped = false;
            for (size_t i = quoteStart + 1; i < body.size(); ++i) {
                char ch = body[i];
                if (escaped) {
                    if (ch == 'n') result += '\n';
                    else if (ch == 'r') result += '\r';
                    else if (ch == 't') result += '\t';
                    else result += ch;
                    escaped = false;
                } else {
                    if (ch == '\\') {
                        escaped = true;
                    } else if (ch == '"') {
                        return result;
                    } else {
                        result += ch;
                    }
                }
            }
            pos = quoteStart + 1;
        }
        return "";
    }
}

class $modify(AIDecoEditorUI, EditorUI) {
    struct Fields {
        EventListener<web::WebTask> m_listener;
    };

    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        auto btnSprite = CircleButtonSprite::createWithSpriteFrameName(
            "GJ_starBtn_001.png", 1.f, CircleBaseColor::Green, CircleBaseSize::Small
        );
        auto aiBtn = CCMenuItemSpriteExtra::create(
            btnSprite,
            this,
            menu_selector(AIDecoEditorUI::onAIDecoClick)
        );
        aiBtn->setID("ai-deco-btn"_spr);

        if (auto menu = this->getChildByID("undo-menu")) {
            menu->addChild(aiBtn);
            menu->updateLayout();
        } else {
            auto newMenu = CCMenu::create();
            newMenu->addChild(aiBtn);
            newMenu->setPosition({ 55.f, 160.f });
            this->addChild(newMenu);
        }

        return true;
    }

    void onAIDecoClick(CCObject*) {
        std::string apiKey = Mod::get()->getSettingValue<std::string>("gemini-api-key");
        std::string style = Mod::get()->getSettingValue<std::string>("deco-style");

        if (apiKey.empty() || apiKey == "YOUR_API_KEY") {
            FLAlertLayer::create(
                "AI Auto Deco",
                "Chua nhap Gemini API Key! Vao cai dat mod de dan Key.",
                "OK"
            )->show();
            return;
        }

        auto selected = this->getSelectedObjects();
        if (!selected || selected->count() == 0) {
            FLAlertLayer::create(
                "AI Auto Deco",
                "Hay chon it nhat 1 block layout trong Editor truoc!",
                "OK"
            )->show();
            return;
        }

        std::string layoutData;
        for (auto obj : CCArrayExt<GameObject*>(selected)) {
            int x = static_cast<int>(obj->getPositionX());
            int y = static_cast<int>(obj->getPositionY());
            layoutData += "ID:" + std::to_string(obj->m_objectID) +
                          " X:" + std::to_string(x) +
                          " Y:" + std::to_string(y) + "\n";
        }

        std::string prompt =
            "You are a Geometry Dash 2.2 decorator. Style: " + style + ".\n"
            "Layout blocks:\n" + layoutData +
            "Return ONLY raw GD object string separated by semicolons (;).\n"
            "Format: 1,<id>,2,<x>,3,<y>,24,<zLayer>,25,<zOrder>\n"
            "Use IDs: 211, 503, 504, 505, 1705, 1706. No markdown.";

        std::string url =
            "https://generativelanguage.googleapis.com/v1beta/models/gemini-2.5-flash:generateContent?key=" + apiKey;

        std::string jsonBody =
            "{\"contents\":[{\"parts\":[{\"text\":\"" + escapeJson(prompt) + "\"}]}]}";

        auto req = web::WebRequest();
        req.bodyString(jsonBody);
        req.header("Content-Type", "application/json");

        Notification::create("Dang nho AI trang tri...", NotificationIcon::Loading)->show();

        m_fields->m_listener.bind([this](web::WebTask::Event* e) {
            if (auto res = e->getValue()) {
                if (!res->ok()) {
                    Notification::create("Loi goi AI API!", NotificationIcon::Error)->show();
                    return;
                }

                auto rawText = res->string();
                if (!rawText.isOk()) {
                    Notification::create("Loi doc phan hoi API!", NotificationIcon::Error)->show();
                    return;
                }

                std::string gdString = extractFirstTextField(rawText.unwrap());
                if (gdString.empty()) {
                    Notification::create("Khong lay duoc chuoi deco!", NotificationIcon::Error)->show();
                    return;
                }

                auto objs = m_editorLayer->createObjectsFromString(gdString, true, true);
                if (objs && objs->count() > 0) {
                    this->selectObjects(objs, true);
                    this->updateButtons();
                    Notification::create("AI Deco xong!", NotificationIcon::Success)->show();
                } else {
                    FLAlertLayer::create("AI Deco", "AI tra ve sai dinh dang GD string.", "OK")->show();
                }
            }
        });

        m_fields->m_listener.setFilter(req.post(url));
    }
};
