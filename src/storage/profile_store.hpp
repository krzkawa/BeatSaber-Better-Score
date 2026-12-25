#pragma once
// Profiles and global settings on disk. No game dependencies.

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "../engine/config.hpp"

namespace cscore {

struct Settings {
    bool enabled = false;
    std::string activeProfile = "Vanilla";
    bool showOverlay = false;
    bool overlayBreakdown = true;
    bool overlayVanilla = true;
    bool customCutNumbers = true;
    double overlayX = 0, overlayY = 3.1, overlayZ = 7, overlayScale = 1;
    bool debugLog = false;
};

struct Profile {
    std::string name;
    bool builtin = false;
    Config config;
};

/// Result of an operation that can fail with a message for the player. Empty error means success.
struct Outcome {
    std::string error;
    explicit operator bool() const { return error.empty(); }
};

std::string profileToJson(std::string const& name, Config const& config);

struct ParsedProfile {
    std::string name;
    Config config;
    std::vector<std::string> warnings;
};
/// Unknown keys are ignored, missing keys keep their default, out-of-range values are clamped with a warning.
/// Fails on malformed JSON, a wrong format marker, or a newer format version.
std::optional<ParsedProfile> profileFromJson(std::string const& json, std::string& error);

class ProfileStore {
   public:
    /// root is the mod's data directory. Creates profiles/, exports/ and imports/ on load().
    explicit ProfileStore(std::filesystem::path root);

    /// Loads everything. Problems are collected in loadWarnings(); a damaged file is kept, never overwritten.
    void load();
    std::vector<std::string> const& loadWarnings() const { return warnings_; }

    Settings settings;
    Outcome saveSettings() const;

    std::vector<Profile> const& profiles() const { return profiles_; }
    Profile const* find(std::string const& name) const;
    Profile const& active() const;
    Outcome setActive(std::string const& name);

    /// Refuses built-in profiles and configurations whose active formulas do not compile.
    Outcome save(std::string const& name, Config config);
    Outcome create(std::string const& name, Config const& config);
    Outcome rename(std::string const& from, std::string const& to);
    Outcome duplicate(std::string const& name, std::string* newName = nullptr);
    Outcome remove(std::string const& name);
    Outcome exportProfile(std::string const& name, std::string* path = nullptr) const;
    std::vector<std::string> importable() const;
    Outcome importProfile(std::string const& filename, std::string* newName = nullptr, std::vector<std::string>* warnings = nullptr);

    std::filesystem::path exportDir() const { return root_ / "exports"; }
    std::filesystem::path importDir() const { return root_ / "imports"; }

   private:
    std::filesystem::path root_;
    std::vector<Profile> profiles_;
    std::vector<std::string> warnings_;

    std::filesystem::path profileDir() const { return root_ / "profiles"; }
    std::string uniqueName(std::string base) const;
    Outcome write(Profile const& profile) const;
    Profile* findMutable(std::string const& name);
};

/// Trims and checks a name. Returns an error message or an empty string.
std::string checkName(std::string& name);

}  // namespace cscore
