#include "profile_store.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

#include "json.hpp"

namespace fs = std::filesystem;

namespace cscore {

namespace {
constexpr char const* kFormat = "customscoring-profile";
constexpr int kVersion = 1;
constexpr uintmax_t kMaxFileSize = 256 * 1024;
constexpr size_t kMaxNameLength = 40;

/// Letters and digits stay, everything else becomes %XX, so any name maps to one safe, unique file.
std::string fileName(std::string const& name) {
    static constexpr char hex[] = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : name) {
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || (c >= 'A' && c <= 'Z'))
            out += static_cast<char>(c);
        else {
            out += '%';
            out += hex[c >> 4];
            out += hex[c & 15];
        }
    }
    return out + ".json";
}

std::string lower(std::string s) {
    for (auto& c : s)
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c | 0x20);
    return s;
}

std::optional<std::string> readFile(fs::path const& path, std::string& error) {
    std::error_code ec;
    auto size = fs::file_size(path, ec);
    if (ec) {
        error = "cannot be read";
        return std::nullopt;
    }
    if (size > kMaxFileSize) {
        error = "is too large";
        return std::nullopt;
    }
    std::ifstream file(path, std::ios::binary);
    std::stringstream buffer;
    buffer << file.rdbuf();
    if (!file) {
        error = "cannot be read";
        return std::nullopt;
    }
    return buffer.str();
}

/// Writes next to the target and renames, so a crash never leaves a half-written file.
Outcome writeFile(fs::path const& path, std::string const& content) {
    fs::path temp = path;
    temp += ".tmp";
    {
        std::ofstream file(temp, std::ios::binary | std::ios::trunc);
        file << content;
        file.flush();
        if (!file)
            return {"Could not write " + path.filename().string()};
    }
    std::error_code ec;
    fs::rename(temp, path, ec);
    if (ec) {
        fs::remove(temp, ec);
        return {"Could not save " + path.filename().string()};
    }
    return {};
}

std::vector<fs::path> jsonFiles(fs::path const& dir) {
    std::vector<fs::path> out;
    std::error_code ec;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
        if (it->is_regular_file(ec) && lower(it->path().extension().string()) == ".json")
            out.push_back(it->path());
    std::ranges::sort(out);
    return out;
}
}  // namespace

std::string checkName(std::string& name) {
    auto space = [](unsigned char c) { return c <= ' '; };
    while (!name.empty() && space(name.back()))
        name.pop_back();
    while (!name.empty() && space(name.front()))
        name.erase(name.begin());
    if (name.empty())
        return "Enter a name";
    if (name.size() > kMaxNameLength)
        return "The name is too long (max 40 characters)";
    // < and > would be read as formatting tags by the game's text renderer
    if (std::ranges::any_of(name, [](unsigned char c) { return c < ' ' || c == 127 || c == '<' || c == '>'; }))
        return "The name contains characters that are not allowed";
    return "";
}

std::string profileToJson(std::string const& name, Config const& config) {
    Config copy = config;
    JsonWriter json;
    json.beginObject();
    json.key("format").string(kFormat);
    json.key("version").number(kVersion);
    json.key("name").string(name);
    json.key("values").beginObject();
    for (auto const& field : fields()) {
        json.key(field.key);
        switch (field.type) {
            case FieldType::Bool: json.boolean(field.asBool(copy)); break;
            case FieldType::Int: json.number(field.asInt(copy)); break;
            case FieldType::Float: json.number(field.asFloat(copy)); break;
            case FieldType::Text: json.string(field.asText(copy)); break;
            // names rather than numbers, so files stay readable and survive reordering
            case FieldType::Enum: json.string(field.options[static_cast<size_t>(field.asInt(copy))]); break;
        }
    }
    json.endObject();
    json.endObject();
    return json.str();
}

std::optional<ParsedProfile> profileFromJson(std::string const& text, std::string& error) {
    auto root = parseJson(text, error);
    if (!root)
        return std::nullopt;
    auto format = root->find("format");
    if (!root->isObject() || !format || !format->isString() || format->string != kFormat) {
        error = "This is not a Custom Scoring profile";
        return std::nullopt;
    }
    auto version = root->find("version");
    if (!version || !version->isNumber() || version->number < 1) {
        error = "The profile has no valid version";
        return std::nullopt;
    }
    if (version->number > kVersion) {
        error = "The profile was made by a newer version of the mod";
        return std::nullopt;
    }
    ParsedProfile out;
    if (auto name = root->find("name"); name && name->isString())
        out.name = name->string;
    auto values = root->find("values");
    if (!values || !values->isObject()) {
        error = "The profile contains no settings";
        return std::nullopt;
    }
    for (auto const& field : fields()) {
        auto value = values->find(field.key);
        if (!value)
            continue;
        bool ok = false;
        switch (field.type) {
            case FieldType::Bool:
                if ((ok = value->isBool()))
                    field.asBool(out.config) = value->boolean;
                break;
            case FieldType::Int:
                // range check before the cast: converting an out-of-range double to int is undefined
                if ((ok = value->isNumber()))
                    field.asInt(out.config) = static_cast<int>(std::clamp(value->number, -1e9, 1e9));
                break;
            case FieldType::Float:
                if ((ok = value->isNumber()))
                    field.asFloat(out.config) = value->number;
                break;
            case FieldType::Text:
                if ((ok = value->isString()))
                    field.asText(out.config) = value->string;
                break;
            case FieldType::Enum:
                if (value->isString()) {
                    auto it = std::ranges::find(field.options, value->string);
                    if ((ok = it != field.options.end()))
                        field.asInt(out.config) = static_cast<int>(it - field.options.begin());
                }
                break;
        }
        if (!ok)
            out.warnings.push_back(field.key + " was not understood, using the default");
    }
    for (auto const& key : sanitize(out.config))
        out.warnings.push_back(key + " was out of range and has been adjusted");
    return out;
}

ProfileStore::ProfileStore(fs::path root) : root_(std::move(root)) {
    for (auto const& preset : presets())
        profiles_.push_back({preset.name, true, preset.config});
}

void ProfileStore::load() {
    warnings_.clear();
    profiles_.clear();
    for (auto const& preset : presets())
        profiles_.push_back({preset.name, true, preset.config});

    std::error_code ec;
    bool firstRun = !fs::exists(profileDir(), ec);
    for (auto const& dir : {profileDir(), exportDir(), importDir()}) {
        fs::create_directories(dir, ec);
        if (ec)
            warnings_.push_back("Could not create " + dir.string());
    }

    for (auto const& path : jsonFiles(profileDir())) {
        std::string error;
        auto text = readFile(path, error);
        auto parsed = text ? profileFromJson(*text, error) : std::nullopt;
        if (!parsed) {
            warnings_.push_back(path.filename().string() + ": " + error);
            continue;
        }
        if (auto bad = checkName(parsed->name); !bad.empty())
            parsed->name = uniqueName("Unnamed");
        if (find(parsed->name)) {
            warnings_.push_back(path.filename().string() + ": a profile named " + parsed->name + " already exists");
            continue;
        }
        for (auto const& warning : parsed->warnings)
            warnings_.push_back(parsed->name + ": " + warning);
        profiles_.push_back({parsed->name, false, parsed->config});
    }
    if (firstRun)
        if (auto result = create("Custom", customTemplate()); !result)
            warnings_.push_back(result.error);

    auto settingsPath = root_ / "settings.json";
    if (fs::exists(settingsPath, ec)) {
        std::string error;
        auto text = readFile(settingsPath, error);
        auto json = text ? parseJson(*text, error) : std::nullopt;
        if (!json || !json->isObject()) {
            // keep the damaged file for the player and start from defaults
            fs::rename(settingsPath, root_ / "settings.damaged.json", ec);
            warnings_.push_back("settings.json was damaged. Defaults are in use and custom scoring is off");
        } else {
            auto boolean = [&](char const* key, bool& target) {
                if (auto v = json->find(key); v && v->isBool())
                    target = v->boolean;
            };
            auto number = [&](char const* key, double& target, double lo, double hi) {
                if (auto v = json->find(key); v && v->isNumber() && std::isfinite(v->number))
                    target = std::clamp(v->number, lo, hi);
            };
            boolean("enabled", settings.enabled);
            boolean("showOverlay", settings.showOverlay);
            boolean("overlayBreakdown", settings.overlayBreakdown);
            boolean("overlayVanilla", settings.overlayVanilla);
            boolean("customCutNumbers", settings.customCutNumbers);
            boolean("debugLog", settings.debugLog);
            number("overlayX", settings.overlayX, -5, 5);
            number("overlayY", settings.overlayY, 0, 6);
            number("overlayZ", settings.overlayZ, 1, 20);
            number("overlayScale", settings.overlayScale, 0.2, 3);
            if (auto v = json->find("activeProfile"); v && v->isString())
                settings.activeProfile = v->string;
        }
    }
    if (!find(settings.activeProfile)) {
        warnings_.push_back("Profile " + settings.activeProfile + " is missing. Custom scoring has been turned off");
        settings.activeProfile = "Vanilla";
        settings.enabled = false;
    }
}

Outcome ProfileStore::saveSettings() const {
    JsonWriter json;
    json.beginObject();
    json.key("enabled").boolean(settings.enabled);
    json.key("activeProfile").string(settings.activeProfile);
    json.key("showOverlay").boolean(settings.showOverlay);
    json.key("overlayBreakdown").boolean(settings.overlayBreakdown);
    json.key("overlayVanilla").boolean(settings.overlayVanilla);
    json.key("customCutNumbers").boolean(settings.customCutNumbers);
    json.key("overlayX").number(settings.overlayX);
    json.key("overlayY").number(settings.overlayY);
    json.key("overlayZ").number(settings.overlayZ);
    json.key("overlayScale").number(settings.overlayScale);
    json.key("debugLog").boolean(settings.debugLog);
    json.endObject();
    return writeFile(root_ / "settings.json", json.str());
}

Profile const* ProfileStore::find(std::string const& name) const {
    auto it = std::ranges::find_if(profiles_, [key = lower(name)](auto const& p) { return lower(p.name) == key; });
    return it == profiles_.end() ? nullptr : &*it;
}
Profile* ProfileStore::findMutable(std::string const& name) {
    return const_cast<Profile*>(find(name));
}

Profile const& ProfileStore::active() const {
    auto profile = find(settings.activeProfile);
    return profile ? *profile : profiles_.front();
}

Outcome ProfileStore::setActive(std::string const& name) {
    auto profile = find(name);
    if (!profile)
        return {"There is no profile named " + name};
    settings.activeProfile = profile->name;
    return saveSettings();
}

std::string ProfileStore::uniqueName(std::string base) const {
    if (!find(base))
        return base;
    for (int i = 2;; i++) {
        auto suffix = " " + std::to_string(i);
        auto candidate = base.substr(0, kMaxNameLength - suffix.size()) + suffix;
        if (!find(candidate))
            return candidate;
    }
}

Outcome ProfileStore::write(Profile const& profile) const {
    return writeFile(profileDir() / fileName(profile.name), profileToJson(profile.name, profile.config));
}

Outcome ProfileStore::save(std::string const& name, Config config) {
    auto profile = findMutable(name);
    if (!profile)
        return {"There is no profile named " + name};
    if (profile->builtin)
        return {"Built-in profiles cannot be changed. Duplicate it first"};
    sanitize(config);
    if (auto problems = validate(config); !problems.empty())
        return {problems.front()};
    Profile updated{profile->name, false, std::move(config)};
    if (auto result = write(updated); !result)
        return result;
    *profile = std::move(updated);
    return {};
}

Outcome ProfileStore::create(std::string const& requested, Config const& config) {
    std::string name = requested;
    if (auto error = checkName(name); !error.empty())
        return {error};
    if (find(name))
        return {"A profile named " + name + " already exists"};
    Profile profile{name, false, config};
    sanitize(profile.config);
    if (auto result = write(profile); !result)
        return result;
    profiles_.push_back(std::move(profile));
    return {};
}

Outcome ProfileStore::rename(std::string const& from, std::string const& requested) {
    auto profile = findMutable(from);
    if (!profile)
        return {"There is no profile named " + from};
    if (profile->builtin)
        return {"Built-in profiles cannot be renamed"};
    std::string to = requested;
    if (auto error = checkName(to); !error.empty())
        return {error};
    if (to == profile->name)
        return {};
    if (auto other = find(to); other && other != profile)
        return {"A profile named " + to + " already exists"};
    Profile renamed{to, false, profile->config};
    auto oldPath = profileDir() / fileName(profile->name);
    auto newPath = profileDir() / fileName(to);
    // Shared storage on Android ignores case. When only the case changes, the old file is the new
    // file there, so it must be moved out of the way rather than deleted afterwards.
    std::error_code ec;
    if (lower(oldPath.string()) == lower(newPath.string()))
        fs::rename(oldPath, newPath, ec);
    if (auto result = write(renamed); !result)
        return result;
    if (lower(oldPath.string()) != lower(newPath.string()))
        fs::remove(oldPath, ec);
    bool wasActive = lower(settings.activeProfile) == lower(profile->name);
    *profile = std::move(renamed);
    if (wasActive) {
        settings.activeProfile = to;
        return saveSettings();
    }
    return {};
}

Outcome ProfileStore::duplicate(std::string const& name, std::string* newName) {
    auto profile = find(name);
    if (!profile)
        return {"There is no profile named " + name};
    Config config = profile->config;
    auto copy = uniqueName(profile->name.substr(0, kMaxNameLength - 5) + " copy");
    auto result = create(copy, config);
    if (result && newName)
        *newName = copy;
    return result;
}

Outcome ProfileStore::remove(std::string const& name) {
    auto profile = find(name);
    if (!profile)
        return {"There is no profile named " + name};
    if (profile->builtin)
        return {"Built-in profiles cannot be deleted"};
    std::error_code ec;
    fs::remove(profileDir() / fileName(profile->name), ec);
    if (ec)
        return {"Could not delete the file of " + profile->name};
    bool wasActive = lower(settings.activeProfile) == lower(profile->name);
    profiles_.erase(profiles_.begin() + (profile - profiles_.data()));
    if (wasActive) {
        settings.activeProfile = "Vanilla";
        return saveSettings();
    }
    return {};
}

Outcome ProfileStore::exportProfile(std::string const& name, std::string* path) const {
    auto profile = find(name);
    if (!profile)
        return {"There is no profile named " + name};
    auto target = exportDir() / fileName(profile->name);
    if (path)
        *path = target.string();
    return writeFile(target, profileToJson(profile->name, profile->config));
}

std::vector<std::string> ProfileStore::importable() const {
    std::vector<std::string> out;
    for (auto const& path : jsonFiles(importDir()))
        out.push_back(path.filename().string());
    return out;
}

Outcome ProfileStore::importProfile(std::string const& filename, std::string* newName, std::vector<std::string>* warnings) {
    // only a plain file name inside imports/ is accepted
    if (fs::path(filename).filename() != filename || filename.empty())
        return {"Invalid file name"};
    std::string error;
    auto text = readFile(importDir() / filename, error);
    if (!text)
        return {filename + " " + error};
    auto parsed = profileFromJson(*text, error);
    if (!parsed)
        return {error};
    if (auto problems = validate(parsed->config); !problems.empty())
        return {problems.front()};
    if (!checkName(parsed->name).empty())
        parsed->name = "Imported";
    auto name = uniqueName(parsed->name);
    if (auto result = create(name, parsed->config); !result)
        return result;
    if (newName)
        *newName = name;
    if (warnings)
        *warnings = parsed->warnings;
    return {};
}

}  // namespace cscore
