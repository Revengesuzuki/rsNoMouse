// SPDX-License-Identifier: GPL-3.0-or-later
#include "json.h"
#include "model.h"

#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <utility>

namespace nomouse {
namespace {

constexpr std::string_view types[] = {
    "Button", "CheckBox", "ComboBox", "Edit", "Hyperlink", "Image", "ListItem", "List", "Menu", "MenuBar", "MenuItem",
    "ProgressBar", "RadioButton", "ScrollBar", "Slider", "Spinner", "StatusBar", "Tab", "TabItem", "Text", "ToolBar",
    "ToolTip", "Tree", "TreeItem", "Custom", "Group", "Thumb", "DataGrid", "DataItem", "Document", "SplitButton",
    "Window", "Pane", "Header", "HeaderItem", "Table", "TitleBar", "Separator", "Unknown"};
static_assert(std::size(types) == size_t(Type::Unknown) + 1);
constexpr std::string_view keys[] = {"", "Tab", "Shift+Tab", "Ctrl+Tab", "Leave"};

// The walk stops reading at 5000 elements and 60 levels, twice that below a child window. The rest is room for late ones.
// Judging takes minutes with ten times as many.
constexpr size_t maxElements = 6000;
constexpr int maxDepth = 150;
// The report repeats names and ids for every finding. One id of a megabyte in a small file filled 4 GB.
constexpr size_t maxLabel = 4000;

// What is missing has its usual value. What is there and of another kind is a damaged file, and guessing would blame a control.
Json* get(Json& j, const char* k, Json::Kind kind) {
    if (j.kind != Json::Object) throw std::runtime_error("recording: an object is missing");
    auto f = j.fields.find(k);
    if (f == j.fields.end()) return nullptr;
    if (f->second.kind != kind) throw std::runtime_error(std::string("recording: ") + k + " has the wrong kind of value");
    return &f->second;
}
// Takes the text out, so that a long one is not in memory twice. Nobody asks for the same one again.
std::string text(Json& j, const char* k) { auto f = get(j, k, Json::String); return f ? std::move(f->text) : ""; }
// Refusing a longer one would not do, the walk saves what a program says.
std::string label(Json& j, const char* k) {
    std::string s = text(j, k);
    if (s.size() <= maxLabel) return s;
    size_t n = maxLabel;
    while ((static_cast<unsigned char>(s[n]) & 0xC0) == 0x80) n--;     // not in the middle of a letter
    return s.substr(0, n);
}
bool flag(Json& j, const char* k, bool otherwise) { auto f = get(j, k, Json::Bool); return f ? f->flag : otherwise; }
int number(Json& j, const char* k, int otherwise) {
    auto f = get(j, k, Json::Number);
    if (!f) return otherwise;
    if (f->number < -1000000 || f->number > 1000000) throw std::runtime_error(std::string("recording: ") + k + " is out of range");
    return int(f->number);
}
Rect rect(Json& j, const char* k) {
    auto f = get(j, k, Json::Array);
    if (!f) return {};
    if (f->items.size() != 4) throw std::runtime_error("recording: a rect needs four numbers");
    int v[4];
    for (int i = 0; i < 4; i++) {
        if (f->items[size_t(i)].kind != Json::Number) throw std::runtime_error("recording: a rect needs four numbers");
        long long n = f->items[size_t(i)].number;
        if (n < -1000000 || n > 1000000) throw std::runtime_error("recording: rect is out of range");
        v[i] = int(n);
    }
    return {v[0], v[1], v[2], v[3]};
}

Step step(Json& j, int count) {
    Step s;
    s.key = keyFromName(text(j, "key"));
    s.uia = number(j, "uia", -1);
    s.win32 = number(j, "win32", -1);
    if (s.uia >= count || s.win32 >= count) throw std::runtime_error("recording: a step points past the element list");
    s.menu = flag(j, "menu", false);
    s.away = flag(j, "away", false);
    s.strange = flag(j, "strange", false);
    if (j.find("typed")) s.typed = number(j, "typed", 0);
    if (j.find("drawn")) s.drawn = flag(j, "drawn", false);
    if (j.find("came")) s.came = number(j, "came", 0);
    if (j.find("went")) s.went = number(j, "went", 0);
    s.ms = number(j, "ms", 0);
    return s;
}

struct Writer {
    std::string out = "{";
    void raw(const char* k, const std::string& v) { if (out.back() != '{') out += ','; out += '"'; out += k; out += "\":"; out += v; }
    void text(const char* k, const std::string& v) { if (!v.empty()) raw(k, quoteJson(v)); }
    void flag(const char* k, bool v, bool usual) { if (v != usual) raw(k, v ? "true" : "false"); }
    void number(const char* k, int v, int usual) { if (v != usual) raw(k, std::to_string(v)); }
    void rect(const char* k, const Rect& r) { raw(k, "[" + std::to_string(r.x) + "," + std::to_string(r.y) + "," + std::to_string(r.w) + "," + std::to_string(r.h) + "]"); }
    std::string end() { return out + "}"; }
};

std::string stepJson(const Step& s) {
    Writer w;
    w.text("key", std::string(keyName(s.key)));
    w.number("uia", s.uia, -1);
    w.number("win32", s.win32, -1);
    w.flag("menu", s.menu, false);
    w.flag("away", s.away, false);
    w.flag("strange", s.strange, false);
    if (s.typed) w.raw("typed", std::to_string(std::clamp(*s.typed, -1000000, 1000000)));     // reading takes no more
    if (s.drawn) w.raw("drawn", *s.drawn ? "true" : "false");
    if (s.came) w.raw("came", std::to_string(std::clamp(*s.came, 0, 1000000)));
    if (s.went) w.raw("went", std::to_string(std::clamp(*s.went, 0, 1000000)));
    w.number("ms", std::min(s.ms, 1000000), 0);
    return w.end();
}

// Four cells per hex digit, rows one after the other.
std::string pictureJson(const Picture& p) {
    Writer w;
    w.rect("at", {p.x, p.y, p.cols, p.rows});
    std::string bits;
    for (size_t i = 0; i < p.busy.size(); i += 4) {
        int v = 0;
        for (size_t k = 0; k < 4; k++) v = v * 2 + (i + k < p.busy.size() && p.busy[i + k]);
        bits += "0123456789abcdef"[v];
    }
    w.text("busy", bits);
    return w.end();
}
Picture picture(Json& j) {
    Rect at = rect(j, "at");
    std::string bits = text(j, "busy");
    if (at.w < 0 || at.h < 0 || at.w > 4000 || at.h > 4000 || bits.size() != (size_t(at.w) * size_t(at.h) + 3) / 4) throw std::runtime_error("recording: the picture has the wrong size");
    Picture p{at.x, at.y, at.w, at.h, std::vector<bool>(size_t(at.w) * size_t(at.h))};
    for (size_t i = 0; i < p.busy.size(); i++) {
        char c = bits[i / 4];
        int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (v < 0) throw std::runtime_error("recording: the picture is not in hex");
        p.busy[i] = (v >> (3 - i % 4)) & 1;
    }
    return p;
}

}

std::string_view typeName(Type t) { return types[size_t(t)]; }
Type typeFromName(std::string_view name) {
    for (size_t i = 0; i < std::size(types); i++) if (types[i] == name) return Type(i);
    return Type::Unknown;
}
std::string_view keyName(Key k) { return keys[size_t(k)]; }
Key keyFromName(std::string_view name) {
    for (size_t i = 0; i < std::size(keys); i++) if (keys[i] == name) return Key(i);
    throw std::runtime_error("recording: the walk never sends " + std::string(name));
}

Recording readRecording(std::string_view json) {
    Json j = parseJson(json);
    if (number(j, "format", 0) != 1) throw std::runtime_error("recording: unknown format");
    Recording r;
    r.program = text(j, "program");
    r.title = label(j, "title");
    r.className = text(j, "class");
    r.problem = text(j, "problem");
    r.cut = text(j, "cut");
    r.leave = text(j, "leave");
    if (auto list = get(j, "notes", Json::Array)) for (Json& n : list->items) {
        if (n.kind != Json::String) throw std::runtime_error("recording: notes has the wrong kind of value");
        r.notes.push_back(std::move(n.text));
    }
    r.sameWindow = flag(j, "sameWindow", false);
    if (auto p = get(j, "picture", Json::Object)) r.picture = picture(*p);
    r.window = rect(j, "window");
    std::vector<int> depth;
    if (auto list = get(j, "elements", Json::Array)) for (Json& e : list->items) {
        Element x;
        x.parent = number(e, "parent", -1);
        if (x.parent >= int(r.elements.size()) || (x.parent < 0 && !r.elements.empty())) throw std::runtime_error("recording: an element comes before its parent");
        depth.push_back(x.parent < 0 ? 0 : depth[size_t(x.parent)] + 1);
        if (depth.size() > maxElements || depth.back() > maxDepth) throw std::runtime_error("recording: more elements than a walk reads");
        const std::string type = text(e, "type");
        x.type = typeFromName(type);
        if (x.type == Type::Unknown && !type.empty() && type != typeName(Type::Unknown)) throw std::runtime_error("recording: there is no control of the type " + type);
        x.name = label(e, "name");
        x.className = label(e, "class");
        x.automationId = label(e, "id");
        x.framework = label(e, "framework");
        x.accessKey = label(e, "accessKey");
        x.shortcut = label(e, "shortcut");
        x.help = text(e, "help");
        x.rect = rect(e, "rect");
        x.enabled = flag(e, "enabled", true);
        x.offscreen = flag(e, "offscreen", false);
        x.focusable = flag(e, "focusable", false);
        x.clickable = flag(e, "clickable", false);
        x.late = flag(e, "late", false);
        x.added = flag(e, "added", false);
        if (e.find("tabStop")) x.tabStop = flag(e, "tabStop", false);
        x.down = number(e, "down", -1);
        x.up = number(e, "up", -1);
        x.readOnly = flag(e, "readOnly", false);
        x.command = number(e, "command", 0);
        x.popup = flag(e, "popup", false);
        r.elements.push_back(std::move(x));
    }
    if (auto list = get(j, "menu", Json::Array)) for (Json& e : list->items) r.menu.push_back({label(e, "path"), label(e, "name"), label(e, "keys"), label(e, "shortcut"), number(e, "id", 0)});
    int count = int(r.elements.size());
    for (const Element& e : r.elements) if (e.down >= count || e.up >= count) throw std::runtime_error("recording: an arrow key leads past the element list");
    if (auto s = get(j, "start", Json::Object)) r.start = step(*s, count);
    if (auto list = get(j, "steps", Json::Array)) for (Json& s : list->items) r.steps.push_back(step(s, count));
    return r;
}

std::string writeRecording(const Recording& r) {
    Writer w;
    w.raw("format", "1");
    w.text("program", r.program);
    w.text("title", r.title);
    w.text("class", r.className);
    w.text("problem", r.problem);
    w.text("cut", r.cut);
    w.text("leave", r.leave);
    if (!r.notes.empty()) {
        std::string notes;
        for (const std::string& n : r.notes) notes += (notes.empty() ? "" : ",") + quoteJson(n);
        w.raw("notes", "[" + notes + "]");
    }
    w.flag("sameWindow", r.sameWindow, false);
    if (!r.picture.busy.empty()) w.raw("picture", pictureJson(r.picture));
    w.rect("window", r.window);
    std::string list = "[";
    for (const Element& e : r.elements) {
        Writer x;
        x.number("parent", e.parent, -1);
        x.text("type", std::string(typeName(e.type)));
        x.text("name", e.name);
        x.text("class", e.className);
        x.text("id", e.automationId);
        x.text("framework", e.framework);
        x.text("accessKey", e.accessKey);
        x.text("shortcut", e.shortcut);
        x.text("help", e.help);
        x.rect("rect", e.rect);
        x.flag("enabled", e.enabled, true);
        x.flag("offscreen", e.offscreen, false);
        x.flag("focusable", e.focusable, false);
        x.flag("clickable", e.clickable, false);
        x.flag("late", e.late, false);
        x.flag("added", e.added, false);
        if (e.tabStop) x.raw("tabStop", *e.tabStop ? "true" : "false");
        x.number("down", e.down, -1);
        x.number("up", e.up, -1);
        x.flag("readOnly", e.readOnly, false);
        x.number("command", e.command, 0);
        x.flag("popup", e.popup, false);
        list += (list.size() > 1 ? ",\n " : "\n ") + x.end();
    }
    w.raw("elements", list + "]");
    if (!r.menu.empty()) {
        list = "[";
        for (const MenuEntry& m : r.menu) {
            Writer x;
            x.text("path", m.path);
            x.text("name", m.name);
            x.text("keys", m.keys);
            x.text("shortcut", m.shortcut);
            x.number("id", m.id, 0);
            list += (list.size() > 1 ? ",\n " : "\n ") + x.end();
        }
        w.raw("menu", list + "]");
    }
    w.raw("start", stepJson(r.start));
    list = "[";
    for (const Step& s : r.steps) list += (list.size() > 1 ? ",\n " : "\n ") + stepJson(s);
    w.raw("steps", list + "]");
    return w.end() + "\n";
}

}
