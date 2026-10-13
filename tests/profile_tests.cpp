#include "io/profiles.h"
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <random>

void require(bool condition, const char* message) { if (!condition) throw std::runtime_error(message); }
template<class F> void rejects(F operation) { bool rejected = false; try { operation(); } catch (const std::exception&) { rejected = true; } require(rejected, "Invalid settings accepted"); }
int main(int argc, char** argv)
{
    try {
        require(argc == 2, "Need artifact directory");
        namespace p = lean::profiles;
        p::Profile original{"Brush \"Unipen\" \\ \xc3\xa7", lean::example_settings()};
        original.settings.x.offset_min = 0.09375;
        original.settings.override_up = 1.23456789012345;
        original.settings.override_down = -6.123456789012345;
        original.settings.maximum_z = 5; original.settings.assume_mm_absolute = false;
        original.settings.frequency = lean::Frequency::pen_down;
        original.settings.skip_redundant_lifts = true;
        const auto json = p::serialize(original), roundtrip = p::serialize(p::parse(json));
        require(roundtrip == json && p::parse(json).name == original.name, "Profile roundtrip loses values");
        require(p::parse(json).settings.x.offset_min == 0.09375, "Calibration precision lost");
        auto legacy = json; const auto optional_at = legacy.find(",\n  \"skip_redundant_lifts\":");
        legacy.erase(optional_at, legacy.find(",\n", optional_at + 2) - optional_at);
        require(!p::parse(legacy).settings.skip_redundant_lifts, "Old profile must default optimization off");
        legacy.erase(legacy.find(",\n  \"surface\":")); legacy += "\n}\n";
        legacy.replace(legacy.find("\"schema_version\":5"),18,"\"schema_version\":1");
        legacy.replace(legacy.find("gc-lean-profile"),15,"gc-lean-plane-profile");
        require(p::parse(legacy).settings.surface == lean::Surface::plane, "Version 1 migration failed");
        const p::Preferences prefs{1080, 720, false, "C:\\calibration\\\xc3\xa7.json"};
        require(p::serialize(p::parse_preferences(p::serialize(prefs))) == p::serialize(prefs), "Preferences roundtrip failed");
        rejects([&] { p::parse(json + "garbage"); });
        rejects([&] { p::parse(json.substr(0, json.size() / 2)); });
        for (const auto& replacement : {std::string("\"schema_version\":6"), std::string("\"schema_version\":01"), std::string("\"schema_version\":5,\"schema_version\":5")}) {
            auto bad = json; const auto at = bad.find("\"schema_version\":5"); bad.replace(at, 18, replacement); rejects([&] { p::parse(bad); });
        }
        auto bad = original; bad.settings.x.maximum = bad.settings.x.minimum; rejects([&] { p::serialize(bad); });
        bad = original; bad.settings.drawing_z_max = bad.settings.source_up; rejects([&] { p::serialize(bad); });
        rejects([&] { p::parse(std::string(1048577, ' ')); });
        rejects([&] { p::parse_preferences(p::serialize(original)); });
        rejects([&] { p::serialize(p::Preferences{0, 720, true, {}}); });
        auto escaped = json; const auto start = escaped.find("Brush"); const auto end = escaped.find(",\n", start);
        escaped.replace(start - 1, end - start + 1, "\"\\u00e7\\ud83d\\udd8a\"");
        require(p::parse(escaped).name == "\xc3\xa7\xf0\x9f\x96\x8a", "Unicode escape decoding failed");
        const auto dir = std::filesystem::path(argv[1]) / ("profiles-" + std::to_string(std::random_device{}()));
        std::filesystem::create_directories(dir);
        const auto file = dir / std::filesystem::path(u8"calibra\u00e7\u00e3o.json");
        p::save(file, json, false); require(p::read(file) == json, "Saved bytes differ");
        rejects([&] { p::save(file, "invalid", false); }); require(p::read(file) == json, "Failed save damaged prior file");
        p::save(file, p::serialize(prefs), true); require(p::read(file) == p::serialize(prefs), "Atomic replacement failed");
        std::filesystem::remove(file); std::filesystem::remove(dir);
        std::cout << "Profile/preferences precision, validation, Unicode and staged saves passed.\n";
        return 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
