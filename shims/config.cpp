// The game reads its display and input settings from Config/*.cfg in its own folder,
// written by the Launcher, which the port does not run. Copies with the port's
// settings live in the data folder (edit them there) and stand in for the originals;
// the player's Steam folder is not changed.
#include <cstdio>
#include <string>

#include "recomp/host.h"
#include "vfs.h"

namespace shim {
namespace {
std::string read_file(const std::string& path) {
    std::string s;
    if (FILE* f = std::fopen(path.c_str(), "rb")) {
        char buf[4096];
        for (size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;) s.append(buf, n);
        std::fclose(f);
    }
    return s;
}
void set_attribute(std::string& xml, const std::string& name, const std::string& value) {
    size_t at = xml.find(" " + name + "=\"");
    if (at == std::string::npos) return;
    at += name.size() + 3;
    const size_t end = xml.find('"', at);
    if (end != std::string::npos) xml.replace(at, end - at, value);
}
// The game ignores a settings file whose root has no Version="1" (the files the
// Steam install ships with have none) and runs on its defaults: 800x600, keyboard.
void add_version(std::string& xml, const std::string& root) {
    const size_t at = xml.find("<" + root);
    if (at != std::string::npos && xml.find(" Version=") == std::string::npos) xml.insert(at + root.size() + 1, " Version=\"1\"");
}
// `edit` prepares the copy the first time; `always` is applied on every start.
template <typename Edit, typename Always>
void stand_in(const char* name, Edit&& edit, Always&& always) {
    const std::string copy = vfs::data_dir() + "/" + name;
    std::string xml = read_file(copy);
    const std::string before = xml;
    if (xml.empty()) {
        xml = read_file(rt::game_dir() + "/Config/" + name);
        if (xml.empty()) return;
        edit(xml);
    }
    always(xml);
    if (xml != before) {
        FILE* f = std::fopen(copy.c_str(), "wb");
        if (!f) return;
        std::fwrite(xml.data(), 1, xml.size(), f);
        std::fclose(f);
    }
    vfs::set_override(std::string("config/") + name, copy);
    rt::log("config: %s from %s", name, copy.c_str());
}
}  // namespace

void setup_config(int width, int height) {
    stand_in(
        "UserConfig.cfg",
        [](std::string& xml) {
            add_version(xml, "Configs");
            set_attribute(xml, "FullScreen", "1");
        },
        [&](std::string& xml) {
            set_attribute(xml, "Width", std::to_string(width));
            set_attribute(xml, "Height", std::to_string(height));
        });
    stand_in("Keyboard.cfg", [](std::string& xml) {
        add_version(xml, "Players");
        set_attribute(xml, "InputWay", "1");
    }, [](std::string&) {});
}
}  // namespace shim
