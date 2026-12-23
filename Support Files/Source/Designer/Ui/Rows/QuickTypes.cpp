// The templates of Quick type.
#include "Ui/Rows/Rows.h"

namespace fz {

// Quick type (1.9): fills an empty Widget or Window from a template; one undo removes it.
void ApplyQuickType(const std::string& nodeId, const std::string& type) {
    FZ_TRACE();
    std::string id = nodeId;
    app().Guard("Quick type", [&] {
        Node* t2 = app().doc.Find(id);
        if (!t2) return;
        t2->frameType = type;
        // A Window gets a Widget of that type to hold the template (Settings windows are the Window).
        if (t2->level == Level::Window && type != "Settings Window") {
            Node* inner = app().doc.Create(Level::Widget, t2, -1, type);
            inner->frameType = type;
            t2 = inner;
        }
        auto part = [&](const char* name, const char* role, const Rect& b, uint32_t fill, bool filled) {
            Node* c = app().doc.Create(Level::Component, t2, -1, name);
            c->PutProp("role", role);
            c->shape = std::make_unique<Shape>();
            shapegen::Make(*c->shape, "rectangle", b, {});
            c->shape->fill = Color::Rgb(fill);
            c->shape->fillOn = filled;
            return c;
        };
        if (type == "Chat Widget") {
            part("Back", "picture", { 40, 600, 460, 800 }, 0x101820, true);
            part("Messages", "chat", { 48, 608, 452, 764 }, 0x101820, false);
            part("Input", "chatinput", { 48, 768, 452, 792 }, 0x1B2A3D, true);
        } else if (type == "Settings Window") {
            Node* keep = t2;
            if (t2->level == Level::Window) t2 = app().doc.Create(Level::Widget, t2, -1, "Settings");
            part("Back", "picture", { 600, 200, 1320, 800 }, 0x101820, true);
            part("Title", "text", { 620, 210, 1000, 240 }, 0x101820, false)->PutProp("text.value", "Settings");
            Node* close = part("Close", "button", { 1284, 208, 1312, 236 }, 0x8A2B2B, true);
            close->PutProp("button.does", "close");
            t2 = keep;
        } else if (type == "Mini Map") {
            // a mini map comes with the addon box and the mail icon (4.12)
            Node* back = part("Back", "picture", { 1660, 20, 1900, 260 }, 0x101820, true);
            shapegen::Make(*back->shape, "oval", { 1660, 20, 1900, 260 }, {});
            Node* map = part("Map", "minimap", { 1672, 32, 1888, 248 }, 0x1B2A3D, false);
            shapegen::Make(*map->shape, "oval", { 1672, 32, 1888, 248 }, {});
            part("Addon Box", "addonbox", { 1660, 266, 1900, 298 }, 0x1B2A3D, true);
            part("Mail", "mail", { 1862, 30, 1890, 52 }, 0xE0C060, true);
        } else if (type == "Custom") {
            Node* c = part("Custom Code", "custom", { 40, 40, 240, 140 }, 0x1B2A3D, true);
            c->PutProp("custom.code", "-- Your code here. See the Custom Element help.\n");
        }
        if (type == "Player Frame") {
            Rect box{ 40, 40, 300, 100 };
            Node* hp = app().doc.Create(Level::Component, t2, -1, "Health Bar");
            hp->action = true; hp->PutProp("role", "bar"); hp->PutProp("bar.source", "uf.player.health");
            hp->shape = std::make_unique<Shape>();
            shapegen::Make(*hp->shape, "rectangle", { box.l, box.t + 22, box.r, box.t + 46 }, {});
            hp->shape->fill = Color::Rgb(0x3FBF5F);
            RebuildBarPath(hp);
            Node* pw = app().doc.Create(Level::Component, t2, -1, "Resource Bar");
            pw->action = true; pw->PutProp("role", "bar"); pw->PutProp("bar.source", "uf.player.power");
            pw->shape = std::make_unique<Shape>();
            shapegen::Make(*pw->shape, "rectangle", { box.l, box.t + 48, box.r, box.t + 60 }, {});
            pw->shape->fill = Color::Rgb(0x3A6EE0);
            RebuildBarPath(pw);
            Node* nm = app().doc.Create(Level::Component, t2, -1, "Name");
            nm->PutProp("role", "text"); nm->PutProp("text.value", "{uf.player.name}"); nm->PutProp("text.size", "14");
            nm->shape = std::make_unique<Shape>();
            shapegen::Make(*nm->shape, "rectangle", { box.l, box.t, box.r, box.t + 20 }, {});
            nm->shape->fillOn = false; nm->shape->strokeOn = false;
        }
        app().Changed("Quick type");
    });
}

} // namespace fz
