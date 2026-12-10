#include "settings.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace {

std::string ExeDirectory() {
    char buffer[MAX_PATH]{};
    if (!GetModuleFileNameA(nullptr, buffer, MAX_PATH)) return ".";
    std::string path(buffer);
    const auto slash = path.find_last_of("\\/");
    return slash == std::string::npos ? "." : path.substr(0, slash);
}

std::string ProfileDirectory() {
    return ExeDirectory() + "\\profiles";
}

std::string ProfilePath(const std::string& name) {
    return ProfileDirectory() + "\\" + name + ".ini";
}

std::string Trim(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

void WriteColor(std::ostream& out, const char* key, const Rgba& color) {
    out << key << '=' << color.r << ',' << color.g << ',' << color.b << ',' << color.a << '\n';
}

void WriteBool(std::ostream& out, const char* key, bool value) {
    out << key << '=' << (value ? 1 : 0) << '\n';
}

bool ParseBool(const std::string& value) {
    return value == "1" || value == "true";
}

std::string JoinList(const std::vector<std::string>& items) {
    std::string out;
    for (size_t i = 0; i < items.size(); ++i) {
        if (i > 0) out += '|';
        out += items[i];
    }
    return out;
}

std::vector<std::string> SplitList(const std::string& text) {
    std::vector<std::string> items;
    std::string current;
    for (char c : text) {
        if (c == '|') {
            if (!current.empty()) items.push_back(current);
            current.clear();
        } else {
            current.push_back(c);
        }
    }
    if (!current.empty()) items.push_back(current);
    return items;
}

void ReadColor(const std::string& value, Rgba& color) {
    int r = color.r, g = color.g, b = color.b, a = color.a;
    if (std::sscanf(value.c_str(), "%d,%d,%d,%d", &r, &g, &b, &a) == 4) {
        color.r = r; color.g = g; color.b = b; color.a = a;
    }
}

int ParseInt(const std::string& value, int fallback) {
    try {
        return std::stoi(value);
    } catch (...) {
        return fallback;
    }
}

float ParseFloat(const std::string& value, float fallback) {
    try {
        return std::stof(value);
    } catch (...) {
        return fallback;
    }
}

float ClampFloat(float value, float low, float high) {
    if (value < low) return low;
    if (value > high) return high;
    return value;
}

} // namespace

const char* ToString(CrosshairStyle style) {
    switch (style) {
        case CrosshairStyle::Off:      return "Off";
        case CrosshairStyle::Cross:    return "Cross";
        case CrosshairStyle::Dot:      return "Dot";
        case CrosshairStyle::Circle:   return "Circle";
        case CrosshairStyle::CrossDot: return "Cross + Dot";
        default:                       return "Off";
    }
}

const char* ToString(SnaplineOrigin origin) {
    switch (origin) {
        case SnaplineOrigin::Bottom: return "Bottom";
        case SnaplineOrigin::Center: return "Center";
        case SnaplineOrigin::Top:    return "Top";
        default:                     return "Bottom";
    }
}

const char* ToString(AimTargets targets) {
    switch (targets) {
        case AimTargets::Players: return "Players";
        case AimTargets::Bots:    return "Bots";
        case AimTargets::Both:    return "Players + Bots";
        default:                  return "Players";
    }
}

const char* ToString(AimPriority priority) {
    switch (priority) {
        case AimPriority::Fov:      return "FOV";
        case AimPriority::Distance: return "Distance";
        case AimPriority::Health:   return "Health";
        default:                    return "FOV";
    }
}

const char* ToString(AimBone bone) {
    switch (bone) {
        case AimBone::Head:     return "Head";
        case AimBone::Neck:     return "Neck";
        case AimBone::Chest:    return "Chest";
        case AimBone::Pelvis:   return "Pelvis";
        case AimBone::Random:   return "Random";
        case AimBone::Proximal: return "Proximal";
        default:                return "Head";
    }
}

const char* ToString(OutputMode mode) {
    switch (mode) {
        case OutputMode::Simulated: return "Simulated (log only)";
        case OutputMode::Makcu:     return "MAKCU (serial)";
        default:                    return "Simulated (log only)";
    }
}

const char* KeyName(int virtualKey) {
    switch (virtualKey) {
        case 0x00: return "None";
        case 0x01: return "Mouse 1";
        case 0x02: return "Mouse 2";
        case 0x04: return "Mouse 3";
        case 0x05: return "Mouse 4";
        case 0x06: return "Mouse 5";
        case 0x08: return "Backspace";
        case 0x09: return "Tab";
        case 0x0D: return "Enter";
        case 0x10: return "Shift";
        case 0x11: return "Ctrl";
        case 0x12: return "Alt";
        case 0x1B: return "Escape";
        case 0x20: return "Space";
        case 0x21: return "Page Up";
        case 0x22: return "Page Down";
        case 0x23: return "End";
        case 0x24: return "Home";
        case 0x25: return "Left";
        case 0x26: return "Up";
        case 0x27: return "Right";
        case 0x28: return "Down";
        case 0x2D: return "Insert";
        case 0x2E: return "Delete";
        case 0x70: return "F1";
        case 0x71: return "F2";
        case 0x72: return "F3";
        case 0x73: return "F4";
        case 0x74: return "F5";
        case 0x75: return "F6";
        case 0x76: return "F7";
        case 0x77: return "F8";
        case 0x78: return "F9";
        case 0x79: return "F10";
        case 0x7A: return "F11";
        case 0x7B: return "F12";
        default: break;
    }

    if (virtualKey >= '0' && virtualKey <= '9') {
        static char digits[2] = { 0, 0 };
        digits[0] = static_cast<char>(virtualKey);
        return digits;
    }
    if (virtualKey >= 'A' && virtualKey <= 'Z') {
        static char letters[2] = { 0, 0 };
        letters[0] = static_cast<char>(virtualKey);
        return letters;
    }

    thread_local char unknown[16];
    std::snprintf(unknown, sizeof(unknown), "Key 0x%02X", virtualKey);
    return unknown;
}

namespace Profiles {

bool IsValidName(const std::string& name) {
    if (name.empty() || name.size() > 32) return false;
    for (char c : name) {
        const bool allowed = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                             (c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '_';
        if (!allowed) return false;
    }
    // No leading/trailing dots or spaces masquerading as extensions.
    return name.front() != '.' && name.back() != ' ' && name.back() != '.';
}

std::vector<std::string> List() {
    std::vector<std::string> names;
    std::error_code ec;

    const std::string directory = ProfileDirectory();
    if (!std::filesystem::exists(directory, ec)) return names;

    for (const auto& entry : std::filesystem::directory_iterator(directory, ec)) {
        if (ec) break;
        if (!entry.is_regular_file()) continue;
        if (entry.path().extension() != ".ini") continue;
        names.push_back(entry.path().stem().string());
    }

    std::sort(names.begin(), names.end());
    return names;
}

bool Save(const Settings& settings) {
    if (!IsValidName(settings.profileName)) return false;

    std::error_code ec;
    std::filesystem::create_directories(ProfileDirectory(), ec);

    std::ofstream file(ProfilePath(settings.profileName), std::ios::trunc);
    if (!file) return false;

    file << "profile.name=" << settings.profileName << '\n';
    file << "battleMode=" << (settings.battleMode ? 1 : 0) << '\n';

    file << "misc.showFps=" << (settings.misc.showFps ? 1 : 0) << '\n';
    file << "misc.showResolution=" << (settings.misc.showResolution ? 1 : 0) << '\n';
    file << "misc.showTime=" << (settings.misc.showTime ? 1 : 0) << '\n';
    file << "misc.crosshair=" << static_cast<int>(settings.misc.crosshair) << '\n';
    file << "misc.crosshairSize=" << settings.misc.crosshairSize << '\n';
    file << "misc.crosshairGap=" << settings.misc.crosshairGap << '\n';
    file << "misc.crosshairThickness=" << settings.misc.crosshairThickness << '\n';
    WriteColor(file, "misc.crosshairColor", settings.misc.crosshairColor);

    file << "hotkeys.menu=" << settings.hotkeys.menu << '\n';
    file << "hotkeys.aimbot=" << settings.hotkeys.aimbot << '\n';
    file << "hotkeys.emergency=" << settings.hotkeys.emergency << '\n';
    file << "hotkeys.battleMode=" << settings.hotkeys.battleMode << '\n';
    file << "hotkeys.keyDoors=" << settings.hotkeys.keyDoors << '\n';
    file << "hotkeys.toggleEsp=" << settings.hotkeys.toggleEsp << '\n';
    file << "hotkeys.toggleRadar=" << settings.hotkeys.toggleRadar << '\n';
    file << "hotkeys.toggleAim=" << settings.hotkeys.toggleAim << '\n';
    file << "hotkeys.toggleWarn=" << settings.hotkeys.toggleWarn << '\n';

    file << "web.ip=" << settings.webRadar.ip << '\n';
    file << "web.port=" << settings.webRadar.port << '\n';
    file << "web.centerPlayer=" << (settings.webRadar.centerPlayer ? 1 : 0) << '\n';

    WriteColor(file, "colors.background", settings.colors.background);
    WriteColor(file, "colors.sidebar", settings.colors.sidebar);
    WriteColor(file, "colors.border", settings.colors.border);
    WriteColor(file, "colors.header", settings.colors.header);
    WriteColor(file, "colors.content", settings.colors.content);
    WriteColor(file, "colors.accent", settings.colors.accent);
    WriteColor(file, "colors.textPrimary", settings.colors.textPrimary);
    WriteColor(file, "colors.textSecondary", settings.colors.textSecondary);
    WriteColor(file, "colors.tabActive", settings.colors.tabActive);
    WriteColor(file, "colors.tabInactive", settings.colors.tabInactive);
    WriteColor(file, "colors.enemy", settings.colors.enemy);
    WriteColor(file, "colors.friendly", settings.colors.friendly);
    WriteColor(file, "colors.npc", settings.colors.npc);
    WriteColor(file, "colors.corpse", settings.colors.corpse);
    WriteColor(file, "colors.loot", settings.colors.loot);
    WriteColor(file, "colors.container", settings.colors.container);
    WriteColor(file, "colors.warningCritical", settings.colors.warningCritical);
    WriteColor(file, "colors.warningMedium", settings.colors.warningMedium);
    WriteColor(file, "colors.warningLow", settings.colors.warningLow);
    WriteColor(file, "colors.ok", settings.colors.ok);

    // --- radar -------------------------------------------------------------
    WriteBool(file, "radar.enabled", settings.radar.enabled);
    WriteBool(file, "radar.draggableHeader", settings.radar.draggableHeader);
    WriteBool(file, "radar.showHeader", settings.radar.showHeader);
    WriteBool(file, "radar.showBorder", settings.radar.showBorder);
    WriteBool(file, "radar.showBackground", settings.radar.showBackground);
    WriteBool(file, "radar.showCardinals", settings.radar.showCardinals);
    WriteBool(file, "radar.smoothRotation", settings.radar.smoothRotation);
    WriteBool(file, "radar.showDistance", settings.radar.showDistance);
    WriteBool(file, "radar.drawEnemies", settings.radar.drawEnemies);
    WriteBool(file, "radar.drawAllies", settings.radar.drawAllies);
    file << "radar.posX=" << settings.radar.posX << '\n';
    file << "radar.posY=" << settings.radar.posY << '\n';
    file << "radar.size=" << settings.radar.size << '\n';
    file << "radar.zoom=" << settings.radar.zoom << '\n';
    file << "radar.rangeMeters=" << settings.radar.rangeMeters << '\n';
    file << "radar.markerSize=" << settings.radar.markerSize << '\n';
    WriteColor(file, "radar.outline", settings.radar.outline);
    WriteColor(file, "radar.background", settings.radar.background);

    // --- esp ---------------------------------------------------------------
    WriteBool(file, "esp.enabled", settings.esp.enabled);
    WriteBool(file, "esp.drawBox", settings.esp.drawBox);
    WriteBool(file, "esp.cornerBox", settings.esp.cornerBox);
    WriteBool(file, "esp.box3d", settings.esp.box3d);
    WriteBool(file, "esp.distanceFade", settings.esp.distanceFade);
    file << "esp.fadeStart=" << settings.esp.fadeStart << '\n';
    WriteBool(file, "esp.fillBox", settings.esp.fillBox);
    WriteBool(file, "esp.gradientFill", settings.esp.gradientFill);
    WriteBool(file, "esp.skeleton", settings.esp.skeleton);
    WriteBool(file, "esp.headCircle", settings.esp.headCircle);
    WriteBool(file, "esp.headDot", settings.esp.headDot);
    WriteBool(file, "esp.names", settings.esp.names);
    WriteBool(file, "esp.distance", settings.esp.distance);
    WriteBool(file, "esp.healthBar", settings.esp.healthBar);
    WriteBool(file, "esp.healthGradient", settings.esp.healthGradient);
    WriteBool(file, "esp.shieldBar", settings.esp.shieldBar);
    WriteBool(file, "esp.snaplines", settings.esp.snaplines);
    WriteBool(file, "esp.directionIndicator", settings.esp.directionIndicator);
    WriteBool(file, "esp.viewLine", settings.esp.viewLine);
    WriteBool(file, "esp.lineToEnemy", settings.esp.lineToEnemy);
    WriteBool(file, "esp.snaplineUseEntityColor", settings.esp.snaplineUseEntityColor);
    file << "esp.snaplineOrigin=" << static_cast<int>(settings.esp.snaplineOrigin) << '\n';
    WriteColor(file, "esp.snaplineColor", settings.esp.snaplineColor);
    WriteBool(file, "esp.visibleOnly", settings.esp.visibleOnly);
    WriteBool(file, "esp.drawTeammates", settings.esp.drawTeammates);
    WriteBool(file, "esp.drawEnemies", settings.esp.drawEnemies);
    WriteBool(file, "esp.showDowned", settings.esp.showDowned);
    WriteBool(file, "esp.showCorpses", settings.esp.showCorpses);
    file << "esp.snaplineThickness=" << settings.esp.snaplineThickness << '\n';
    file << "esp.maxDistance=" << settings.esp.maxDistance << '\n';

    // --- npc esp -----------------------------------------------------------
    WriteBool(file, "npc.enabled", settings.npc.enabled);
    WriteBool(file, "npc.names", settings.npc.names);
    WriteBool(file, "npc.distance", settings.npc.distance);
    WriteBool(file, "npc.diamond", settings.npc.diamond);
    WriteBool(file, "npc.showDestroyed", settings.npc.showDestroyed);
    file << "npc.maxDistance=" << settings.npc.maxDistance << '\n';
    file << "npc.transparency=" << settings.npc.transparency << '\n';

    for (int i = 0; i < static_cast<int>(ArcBotType::Count); ++i) {
        file << "npc.type." << kArcBotNames[i] << '=' << (settings.npc.types[i] ? 1 : 0) << '\n';
    }

    // --- loot --------------------------------------------------------------
    WriteBool(file, "loot.enabled", settings.loot.enabled);
    WriteBool(file, "loot.names", settings.loot.names);
    WriteBool(file, "loot.showDistance", settings.loot.showDistance);
    WriteBool(file, "loot.showCount", settings.loot.showCount);
    WriteBool(file, "loot.containers", settings.loot.containers);
    WriteBool(file, "loot.droppedItems", settings.loot.droppedItems);
    WriteBool(file, "loot.corpses", settings.loot.corpses);
    WriteBool(file, "loot.combatMode", settings.loot.combatMode);
    file << "loot.maxDistance=" << settings.loot.maxDistance << '\n';
    file << "loot.combatRadius=" << settings.loot.combatRadius << '\n';
    file << "loot.nameFilter=" << settings.loot.nameFilter << '\n';
    file << "loot.whitelist=" << JoinList(settings.loot.whitelist) << '\n';
    file << "loot.blacklist=" << JoinList(settings.loot.blacklist) << '\n';

    for (int i = 0; i < static_cast<int>(ContainerType::Count); ++i) {
        file << "loot.type." << kContainerNames[i] << '='
             << (settings.loot.types[i] ? 1 : 0) << '\n';
    }

    // --- aim ---------------------------------------------------------------
    WriteBool(file, "aim.enabled", settings.aim.enabled);
    WriteBool(file, "aim.alwaysOn", settings.aim.alwaysOn);
    WriteBool(file, "aim.lockIndicator", settings.aim.lockIndicator);
    WriteBool(file, "aim.showFov", settings.aim.showFov);
    WriteBool(file, "aim.fovBorder", settings.aim.fovBorder);
    WriteBool(file, "aim.fovBackground", settings.aim.fovBackground);
    WriteBool(file, "aim.randomBone", settings.aim.randomBone);
    WriteBool(file, "aim.movementPrediction", settings.aim.movementPrediction);
    WriteBool(file, "aim.silentAim", settings.aim.silentAim);
    WriteBool(file, "aim.safeMode", settings.aim.safeMode);
    file << "aim.targets=" << static_cast<int>(settings.aim.targets) << '\n';
    file << "aim.priority=" << static_cast<int>(settings.aim.priority) << '\n';
    file << "aim.bone=" << static_cast<int>(settings.aim.bone) << '\n';
    file << "aim.output=" << static_cast<int>(settings.aim.output) << '\n';
    file << "aim.maxDistance=" << settings.aim.maxDistance << '\n';
    file << "aim.maxAimTime=" << settings.aim.maxAimTime << '\n';
    file << "aim.switchDelay=" << settings.aim.switchDelay << '\n';
    file << "aim.fovRadius=" << settings.aim.fovRadius << '\n';
    file << "aim.smoothness=" << settings.aim.smoothness << '\n';
    file << "aim.humanization=" << settings.aim.humanization << '\n';
    file << "aim.realism=" << settings.aim.realism << '\n';
    file << "aim.reactionDelay=" << settings.aim.reactionDelay << '\n';
    file << "aim.overshoot=" << settings.aim.overshoot << '\n';
    file << "aim.predictionTime=" << settings.aim.predictionTime << '\n';
    file << "aim.deadzone=" << settings.aim.deadzone << '\n';
    file << "aim.sensitivity=" << settings.aim.sensitivity << '\n';
    file << "aim.safeModeHz=" << settings.aim.safeModeHz << '\n';
    file << "aim.safeModeJitter=" << settings.aim.safeModeJitter << '\n';
    file << "aim.port=" << settings.aim.port << '\n';

    // --- trigger -----------------------------------------------------------
    WriteBool(file, "trigger.enabled", settings.trigger.enabled);
    WriteBool(file, "trigger.hitHead", settings.trigger.hitHead);
    WriteBool(file, "trigger.hitChest", settings.trigger.hitChest);
    WriteBool(file, "trigger.hitPelvis", settings.trigger.hitPelvis);
    WriteBool(file, "trigger.hitArms", settings.trigger.hitArms);
    WriteBool(file, "trigger.hitLegs", settings.trigger.hitLegs);
    file << "trigger.reactionTime=" << settings.trigger.reactionTime << '\n';
    file << "trigger.holdKeyOne=" << settings.trigger.holdKeyOne << '\n';
    file << "trigger.holdKeyTwo=" << settings.trigger.holdKeyTwo << '\n';
    file << "trigger.maxDistance=" << settings.trigger.maxDistance << '\n';

    // --- warnings ----------------------------------------------------------
    WriteBool(file, "warn.enabled", settings.warnings.enabled);
    WriteBool(file, "warn.enemyAiming", settings.warnings.enemyAimingAtYou);
    WriteBool(file, "warn.nearby", settings.warnings.nearbyEnemy);
    WriteBool(file, "warn.lineOfSight", settings.warnings.enemyLineOfSight);
    WriteBool(file, "warn.behind", settings.warnings.enemyBehindYou);
    WriteBool(file, "warn.multiple", settings.warnings.multipleEnemies);
    WriteBool(file, "warn.lowHealth", settings.warnings.lowHealth);
    WriteBool(file, "warn.audioDirection", settings.warnings.audioDirection);
    WriteBool(file, "warn.progressBar", settings.warnings.progressBar);
    file << "warn.nearbyRadius=" << settings.warnings.nearbyRadius << '\n';
    file << "warn.lowHealthThreshold=" << settings.warnings.lowHealthThreshold << '\n';
    file << "warn.multipleCount=" << settings.warnings.multipleEnemyCount << '\n';
    file << "warn.displayDuration=" << settings.warnings.displayDuration << '\n';
    file << "warn.fadeSpeed=" << settings.warnings.fadeSpeed << '\n';
    file << "warn.interfaceScale=" << settings.warnings.interfaceScale << '\n';

    // --- menu geometry -----------------------------------------------------
    file << "menu.x=" << settings.menuX << '\n';
    file << "menu.y=" << settings.menuY << '\n';
    file << "menu.w=" << settings.menuW << '\n';
    file << "menu.h=" << settings.menuH << '\n';

    // --- overlay extras ----------------------------------------------------
    WriteBool(file, "watermark.enabled", settings.watermark.enabled);
    WriteBool(file, "watermark.showFps", settings.watermark.showFps);
    WriteBool(file, "watermark.showEntities", settings.watermark.showEntities);
    WriteBool(file, "watermark.showProfile", settings.watermark.showProfile);
    WriteBool(file, "compass.enabled", settings.compass.enabled);
    WriteBool(file, "compass.showBearings", settings.compass.showBearings);
    file << "compass.width=" << settings.compass.width << '\n';
    file << "compass.y=" << settings.compass.y << '\n';

    return static_cast<bool>(file);
}

bool Load(Settings& settings) {
    if (!IsValidName(settings.profileName)) return false;

    std::ifstream file(ProfilePath(settings.profileName));
    if (!file) return false;

    Settings loaded;              // start from defaults so missing keys are sane
    loaded.profileName = settings.profileName;

    std::string line;
    while (std::getline(file, line)) {
        line = Trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;

        const auto equals = line.find('=');
        if (equals == std::string::npos) continue;

        const std::string key   = Trim(line.substr(0, equals));
        const std::string value = Trim(line.substr(equals + 1));

        if (key == "battleMode")                 loaded.battleMode = value == "1";
        if (key == "misc.showFps")          loaded.misc.showFps = value == "1";
        if (key == "misc.showResolution")   loaded.misc.showResolution = value == "1";
        if (key == "misc.showTime")         loaded.misc.showTime = value == "1";
        if (key == "misc.crosshair") {
            // Clamp so a hand-edited/corrupted file can't leave the combo blank.
            const int style = ParseInt(value, 0);
            const int last  = static_cast<int>(CrosshairStyle::Count) - 1;
            loaded.misc.crosshair = (style < 0 || style > last)
                                        ? CrosshairStyle::Off
                                        : static_cast<CrosshairStyle>(style);
        }
        if (key == "misc.crosshairSize")    loaded.misc.crosshairSize = ClampFloat(ParseFloat(value, loaded.misc.crosshairSize), 2.0f, 60.0f);
        if (key == "misc.crosshairGap")     loaded.misc.crosshairGap = ClampFloat(ParseFloat(value, loaded.misc.crosshairGap), 0.0f, 30.0f);
        if (key == "misc.crosshairThickness") loaded.misc.crosshairThickness = ClampFloat(ParseFloat(value, loaded.misc.crosshairThickness), 1.0f, 10.0f);
        if (key == "misc.crosshairColor")   ReadColor(value, loaded.misc.crosshairColor);

        if (key == "hotkeys.menu")          loaded.hotkeys.menu = ParseInt(value, loaded.hotkeys.menu);
        if (key == "hotkeys.aimbot")        loaded.hotkeys.aimbot = ParseInt(value, loaded.hotkeys.aimbot);
        if (key == "hotkeys.emergency")     loaded.hotkeys.emergency = ParseInt(value, loaded.hotkeys.emergency);
        if (key == "hotkeys.battleMode")    loaded.hotkeys.battleMode = ParseInt(value, loaded.hotkeys.battleMode);
        if (key == "hotkeys.keyDoors")      loaded.hotkeys.keyDoors = ParseInt(value, loaded.hotkeys.keyDoors);
        if (key == "hotkeys.toggleEsp")     loaded.hotkeys.toggleEsp = ParseInt(value, loaded.hotkeys.toggleEsp);
        if (key == "hotkeys.toggleRadar")   loaded.hotkeys.toggleRadar = ParseInt(value, loaded.hotkeys.toggleRadar);
        if (key == "hotkeys.toggleAim")     loaded.hotkeys.toggleAim = ParseInt(value, loaded.hotkeys.toggleAim);
        if (key == "hotkeys.toggleWarn")    loaded.hotkeys.toggleWarn = ParseInt(value, loaded.hotkeys.toggleWarn);

        if (key == "web.ip")                loaded.webRadar.ip = value;
        if (key == "web.port")              loaded.webRadar.port = ParseInt(value, loaded.webRadar.port);
        if (key == "web.centerPlayer")      loaded.webRadar.centerPlayer = value == "1";

        if (key == "colors.background")     ReadColor(value, loaded.colors.background);
        if (key == "colors.sidebar")        ReadColor(value, loaded.colors.sidebar);
        if (key == "colors.border")         ReadColor(value, loaded.colors.border);
        if (key == "colors.header")         ReadColor(value, loaded.colors.header);
        if (key == "colors.content")        ReadColor(value, loaded.colors.content);
        if (key == "colors.accent")         ReadColor(value, loaded.colors.accent);
        if (key == "colors.textPrimary")    ReadColor(value, loaded.colors.textPrimary);
        if (key == "colors.textSecondary")  ReadColor(value, loaded.colors.textSecondary);
        if (key == "colors.tabActive")      ReadColor(value, loaded.colors.tabActive);
        if (key == "colors.tabInactive")    ReadColor(value, loaded.colors.tabInactive);
        if (key == "colors.enemy")          ReadColor(value, loaded.colors.enemy);
        if (key == "colors.friendly")       ReadColor(value, loaded.colors.friendly);
        if (key == "colors.npc")            ReadColor(value, loaded.colors.npc);
        if (key == "colors.corpse")         ReadColor(value, loaded.colors.corpse);
        if (key == "colors.loot")           ReadColor(value, loaded.colors.loot);
        if (key == "colors.container")      ReadColor(value, loaded.colors.container);
        if (key == "colors.warningCritical")ReadColor(value, loaded.colors.warningCritical);
        if (key == "colors.warningMedium")  ReadColor(value, loaded.colors.warningMedium);
        if (key == "colors.warningLow")     ReadColor(value, loaded.colors.warningLow);
        if (key == "colors.ok")             ReadColor(value, loaded.colors.ok);

        // --- radar ---------------------------------------------------------
        if (key == "radar.enabled")          loaded.radar.enabled = ParseBool(value);
        if (key == "radar.draggableHeader")  loaded.radar.draggableHeader = ParseBool(value);
        if (key == "radar.showHeader")       loaded.radar.showHeader = ParseBool(value);
        if (key == "radar.showBorder")       loaded.radar.showBorder = ParseBool(value);
        if (key == "radar.showBackground")   loaded.radar.showBackground = ParseBool(value);
        if (key == "radar.showCardinals")    loaded.radar.showCardinals = ParseBool(value);
        if (key == "radar.smoothRotation")   loaded.radar.smoothRotation = ParseBool(value);
        if (key == "radar.showDistance")     loaded.radar.showDistance = ParseBool(value);
        if (key == "radar.drawEnemies")      loaded.radar.drawEnemies = ParseBool(value);
        if (key == "radar.drawAllies")       loaded.radar.drawAllies = ParseBool(value);
        if (key == "radar.posX")             loaded.radar.posX = ParseFloat(value, loaded.radar.posX);
        if (key == "radar.posY")             loaded.radar.posY = ParseFloat(value, loaded.radar.posY);
        if (key == "radar.size")             loaded.radar.size = ClampFloat(ParseFloat(value, loaded.radar.size), 120.0f, 700.0f);
        if (key == "radar.zoom")             loaded.radar.zoom = ClampFloat(ParseFloat(value, loaded.radar.zoom), 0.25f, 5.0f);
        if (key == "radar.rangeMeters")      loaded.radar.rangeMeters = ClampFloat(ParseFloat(value, loaded.radar.rangeMeters), 10.0f, 2000.0f);
        if (key == "radar.markerSize")       loaded.radar.markerSize = ClampFloat(ParseFloat(value, loaded.radar.markerSize), 2.0f, 20.0f);
        if (key == "radar.outline")          ReadColor(value, loaded.radar.outline);
        if (key == "radar.background")       ReadColor(value, loaded.radar.background);

        // --- esp -----------------------------------------------------------
        if (key == "esp.enabled")            loaded.esp.enabled = ParseBool(value);
        if (key == "esp.drawBox")            loaded.esp.drawBox = ParseBool(value);
        if (key == "esp.cornerBox")          loaded.esp.cornerBox = ParseBool(value);
        if (key == "esp.box3d")              loaded.esp.box3d = ParseBool(value);
        if (key == "esp.distanceFade")       loaded.esp.distanceFade = ParseBool(value);
        if (key == "esp.fadeStart")          loaded.esp.fadeStart = ClampFloat(ParseFloat(value, loaded.esp.fadeStart), 0.0f, 0.95f);
        if (key == "esp.fillBox")            loaded.esp.fillBox = ParseBool(value);
        if (key == "esp.gradientFill")       loaded.esp.gradientFill = ParseBool(value);
        if (key == "esp.skeleton")           loaded.esp.skeleton = ParseBool(value);
        if (key == "esp.headCircle")         loaded.esp.headCircle = ParseBool(value);
        if (key == "esp.headDot")            loaded.esp.headDot = ParseBool(value);
        if (key == "esp.names")              loaded.esp.names = ParseBool(value);
        if (key == "esp.distance")           loaded.esp.distance = ParseBool(value);
        if (key == "esp.healthBar")          loaded.esp.healthBar = ParseBool(value);
        if (key == "esp.healthGradient")     loaded.esp.healthGradient = ParseBool(value);
        if (key == "esp.shieldBar")          loaded.esp.shieldBar = ParseBool(value);
        if (key == "esp.snaplines")          loaded.esp.snaplines = ParseBool(value);
        if (key == "esp.directionIndicator") loaded.esp.directionIndicator = ParseBool(value);
        if (key == "esp.viewLine")           loaded.esp.viewLine = ParseBool(value);
        if (key == "esp.lineToEnemy")        loaded.esp.lineToEnemy = ParseBool(value);
        if (key == "esp.snaplineUseEntityColor") loaded.esp.snaplineUseEntityColor = ParseBool(value);
        if (key == "esp.snaplineColor")      ReadColor(value, loaded.esp.snaplineColor);
        if (key == "esp.snaplineOrigin") {
            const int origin = ParseInt(value, 0);
            const int last = static_cast<int>(SnaplineOrigin::Count) - 1;
            loaded.esp.snaplineOrigin = (origin < 0 || origin > last)
                                            ? SnaplineOrigin::Bottom
                                            : static_cast<SnaplineOrigin>(origin);
        }
        if (key == "esp.visibleOnly")        loaded.esp.visibleOnly = ParseBool(value);
        if (key == "esp.drawTeammates")      loaded.esp.drawTeammates = ParseBool(value);
        if (key == "esp.drawEnemies")        loaded.esp.drawEnemies = ParseBool(value);
        if (key == "esp.showDowned")         loaded.esp.showDowned = ParseBool(value);
        if (key == "esp.showCorpses")        loaded.esp.showCorpses = ParseBool(value);
        if (key == "esp.snaplineThickness")  loaded.esp.snaplineThickness = ClampFloat(ParseFloat(value, loaded.esp.snaplineThickness), 1.0f, 6.0f);
        if (key == "esp.maxDistance")        loaded.esp.maxDistance = ClampFloat(ParseFloat(value, loaded.esp.maxDistance), 10.0f, 2000.0f);

        // --- npc esp -------------------------------------------------------
        if (key == "npc.enabled")            loaded.npc.enabled = ParseBool(value);
        if (key == "npc.names")              loaded.npc.names = ParseBool(value);
        if (key == "npc.distance")           loaded.npc.distance = ParseBool(value);
        if (key == "npc.diamond")            loaded.npc.diamond = ParseBool(value);
        if (key == "npc.showDestroyed")      loaded.npc.showDestroyed = ParseBool(value);
        if (key == "npc.maxDistance")        loaded.npc.maxDistance = ClampFloat(ParseFloat(value, loaded.npc.maxDistance), 10.0f, 2000.0f);
        if (key == "npc.transparency")       loaded.npc.transparency = ClampFloat(ParseFloat(value, loaded.npc.transparency), 0.0f, 1.0f);
        if (key.rfind("npc.type.", 0) == 0) {
            const std::string botName = key.substr(9);
            for (int i = 0; i < static_cast<int>(ArcBotType::Count); ++i) {
                if (botName == kArcBotNames[i]) {
                    loaded.npc.types[static_cast<size_t>(i)] = ParseBool(value);
                    break;
                }
            }
        }

        // --- loot ----------------------------------------------------------
        if (key == "loot.enabled")           loaded.loot.enabled = ParseBool(value);
        if (key == "loot.names")             loaded.loot.names = ParseBool(value);
        if (key == "loot.showDistance")      loaded.loot.showDistance = ParseBool(value);
        if (key == "loot.showCount")         loaded.loot.showCount = ParseBool(value);
        if (key == "loot.containers")        loaded.loot.containers = ParseBool(value);
        if (key == "loot.droppedItems")      loaded.loot.droppedItems = ParseBool(value);
        if (key == "loot.corpses")           loaded.loot.corpses = ParseBool(value);
        if (key == "loot.combatMode")        loaded.loot.combatMode = ParseBool(value);
        if (key == "loot.maxDistance")       loaded.loot.maxDistance = ClampFloat(ParseFloat(value, loaded.loot.maxDistance), 10.0f, 2000.0f);
        if (key == "loot.combatRadius")      loaded.loot.combatRadius = ClampFloat(ParseFloat(value, loaded.loot.combatRadius), 5.0f, 500.0f);
        if (key == "loot.nameFilter")        loaded.loot.nameFilter = value;
        if (key == "loot.whitelist")         loaded.loot.whitelist = SplitList(value);
        if (key == "loot.blacklist")         loaded.loot.blacklist = SplitList(value);
        if (key.rfind("loot.type.", 0) == 0) {
            const std::string containerName = key.substr(10);
            for (int i = 0; i < static_cast<int>(ContainerType::Count); ++i) {
                if (containerName == kContainerNames[i]) {
                    loaded.loot.types[static_cast<size_t>(i)] = ParseBool(value);
                    break;
                }
            }
        }

        // --- aim -----------------------------------------------------------
        if (key == "aim.enabled")            loaded.aim.enabled = ParseBool(value);
        if (key == "aim.alwaysOn")           loaded.aim.alwaysOn = ParseBool(value);
        if (key == "aim.lockIndicator")      loaded.aim.lockIndicator = ParseBool(value);
        if (key == "aim.showFov")            loaded.aim.showFov = ParseBool(value);
        if (key == "aim.fovBorder")          loaded.aim.fovBorder = ParseBool(value);
        if (key == "aim.fovBackground")      loaded.aim.fovBackground = ParseBool(value);
        if (key == "aim.randomBone")         loaded.aim.randomBone = ParseBool(value);
        if (key == "aim.movementPrediction") loaded.aim.movementPrediction = ParseBool(value);
        if (key == "aim.silentAim")          loaded.aim.silentAim = ParseBool(value);
        if (key == "aim.safeMode")           loaded.aim.safeMode = ParseBool(value);
        if (key == "aim.targets")            loaded.aim.targets = static_cast<AimTargets>(ParseInt(value, 0) % static_cast<int>(AimTargets::Count));
        if (key == "aim.priority")           loaded.aim.priority = static_cast<AimPriority>(ParseInt(value, 0) % static_cast<int>(AimPriority::Count));
        if (key == "aim.bone")               loaded.aim.bone = static_cast<AimBone>(ParseInt(value, 0) % static_cast<int>(AimBone::Count));
        if (key == "aim.output")             loaded.aim.output = static_cast<OutputMode>(ParseInt(value, 0) % static_cast<int>(OutputMode::Count));
        if (key == "aim.maxDistance")        loaded.aim.maxDistance = ClampFloat(ParseFloat(value, loaded.aim.maxDistance), 5.0f, 1000.0f);
        if (key == "aim.maxAimTime")         loaded.aim.maxAimTime = ClampFloat(ParseFloat(value, loaded.aim.maxAimTime), 0.05f, 5.0f);
        if (key == "aim.switchDelay")        loaded.aim.switchDelay = ClampFloat(ParseFloat(value, loaded.aim.switchDelay), 0.0f, 2.0f);
        if (key == "aim.fovRadius")          loaded.aim.fovRadius = ClampFloat(ParseFloat(value, loaded.aim.fovRadius), 10.0f, 800.0f);
        if (key == "aim.smoothness")         loaded.aim.smoothness = ClampFloat(ParseFloat(value, loaded.aim.smoothness), 0.01f, 1.0f);
        if (key == "aim.humanization")       loaded.aim.humanization = ClampFloat(ParseFloat(value, loaded.aim.humanization), 0.0f, 1.0f);
        if (key == "aim.realism")            loaded.aim.realism = ClampFloat(ParseFloat(value, loaded.aim.realism), 0.0f, 1.0f);
        if (key == "aim.reactionDelay")      loaded.aim.reactionDelay = ClampFloat(ParseFloat(value, loaded.aim.reactionDelay), 0.0f, 1.0f);
        if (key == "aim.overshoot")          loaded.aim.overshoot = ClampFloat(ParseFloat(value, loaded.aim.overshoot), 0.0f, 0.5f);
        if (key == "aim.predictionTime")     loaded.aim.predictionTime = ClampFloat(ParseFloat(value, loaded.aim.predictionTime), 0.0f, 0.5f);
        if (key == "aim.deadzone")           loaded.aim.deadzone = ClampFloat(ParseFloat(value, loaded.aim.deadzone), 0.0f, 30.0f);
        if (key == "aim.sensitivity")        loaded.aim.sensitivity = ClampFloat(ParseFloat(value, loaded.aim.sensitivity), 0.01f, 5.0f);
        if (key == "aim.safeModeHz")         loaded.aim.safeModeHz = ClampFloat(ParseFloat(value, loaded.aim.safeModeHz), 1.0f, 60.0f);
        if (key == "aim.safeModeJitter")     loaded.aim.safeModeJitter = ClampFloat(ParseFloat(value, loaded.aim.safeModeJitter), 0.0f, 0.5f);
        if (key == "aim.port")               loaded.aim.port = value;

        // --- trigger -------------------------------------------------------
        if (key == "trigger.enabled")        loaded.trigger.enabled = ParseBool(value);
        if (key == "trigger.hitHead")        loaded.trigger.hitHead = ParseBool(value);
        if (key == "trigger.hitChest")       loaded.trigger.hitChest = ParseBool(value);
        if (key == "trigger.hitPelvis")      loaded.trigger.hitPelvis = ParseBool(value);
        if (key == "trigger.hitArms")        loaded.trigger.hitArms = ParseBool(value);
        if (key == "trigger.hitLegs")        loaded.trigger.hitLegs = ParseBool(value);
        if (key == "trigger.reactionTime")   loaded.trigger.reactionTime = ClampFloat(ParseFloat(value, loaded.trigger.reactionTime), 0.0f, 1.0f);
        if (key == "trigger.holdKeyOne")     loaded.trigger.holdKeyOne = ParseInt(value, loaded.trigger.holdKeyOne);
        if (key == "trigger.holdKeyTwo")     loaded.trigger.holdKeyTwo = ParseInt(value, loaded.trigger.holdKeyTwo);
        if (key == "trigger.maxDistance")    loaded.trigger.maxDistance = ClampFloat(ParseFloat(value, loaded.trigger.maxDistance), 5.0f, 1000.0f);

        // --- warnings ------------------------------------------------------
        if (key == "warn.enabled")           loaded.warnings.enabled = ParseBool(value);
        if (key == "warn.enemyAiming")       loaded.warnings.enemyAimingAtYou = ParseBool(value);
        if (key == "warn.nearby")            loaded.warnings.nearbyEnemy = ParseBool(value);
        if (key == "warn.lineOfSight")       loaded.warnings.enemyLineOfSight = ParseBool(value);
        if (key == "warn.behind")            loaded.warnings.enemyBehindYou = ParseBool(value);
        if (key == "warn.multiple")          loaded.warnings.multipleEnemies = ParseBool(value);
        if (key == "warn.lowHealth")         loaded.warnings.lowHealth = ParseBool(value);
        if (key == "warn.audioDirection")    loaded.warnings.audioDirection = ParseBool(value);
        if (key == "warn.progressBar")       loaded.warnings.progressBar = ParseBool(value);
        if (key == "warn.nearbyRadius")      loaded.warnings.nearbyRadius = ClampFloat(ParseFloat(value, loaded.warnings.nearbyRadius), 5.0f, 300.0f);
        if (key == "warn.lowHealthThreshold") loaded.warnings.lowHealthThreshold = ClampFloat(ParseFloat(value, loaded.warnings.lowHealthThreshold), 1.0f, 100.0f);
        if (key == "warn.multipleCount")     loaded.warnings.multipleEnemyCount = ParseInt(value, loaded.warnings.multipleEnemyCount);
        if (key == "warn.displayDuration")   loaded.warnings.displayDuration = ClampFloat(ParseFloat(value, loaded.warnings.displayDuration), 0.5f, 10.0f);
        if (key == "warn.fadeSpeed")         loaded.warnings.fadeSpeed = ClampFloat(ParseFloat(value, loaded.warnings.fadeSpeed), 0.1f, 10.0f);
        if (key == "warn.interfaceScale")    loaded.warnings.interfaceScale = ClampFloat(ParseFloat(value, loaded.warnings.interfaceScale), 0.5f, 2.0f);

        // --- menu geometry -------------------------------------------------
        if (key == "menu.x")                     loaded.menuX = ParseFloat(value, loaded.menuX);
        if (key == "menu.y")                     loaded.menuY = ParseFloat(value, loaded.menuY);
        if (key == "menu.w")                     loaded.menuW = ClampFloat(ParseFloat(value, loaded.menuW), 640.0f, 3840.0f);
        if (key == "menu.h")                     loaded.menuH = ClampFloat(ParseFloat(value, loaded.menuH), 420.0f, 2160.0f);

        // --- overlay extras ------------------------------------------------
        if (key == "watermark.enabled")          loaded.watermark.enabled = ParseBool(value);
        if (key == "watermark.showFps")          loaded.watermark.showFps = ParseBool(value);
        if (key == "watermark.showEntities")     loaded.watermark.showEntities = ParseBool(value);
        if (key == "watermark.showProfile")      loaded.watermark.showProfile = ParseBool(value);
        if (key == "compass.enabled")            loaded.compass.enabled = ParseBool(value);
        if (key == "compass.showBearings")       loaded.compass.showBearings = ParseBool(value);
        if (key == "compass.width")              loaded.compass.width = ClampFloat(ParseFloat(value, loaded.compass.width), 200.0f, 1600.0f);
        if (key == "compass.y")                  loaded.compass.y = ClampFloat(ParseFloat(value, loaded.compass.y), 0.0f, 400.0f);
    }

    const std::string keepName = settings.profileName;
    settings = loaded;
    settings.profileName = keepName;
    return true;
}

bool Delete(const std::string& name) {
    if (!IsValidName(name)) return false;
    std::error_code ec;
    return std::filesystem::remove(ProfilePath(name), ec);
}

bool Rename(const std::string& from, const std::string& to) {
    if (!IsValidName(from) || !IsValidName(to)) return false;
    if (from == to) return true;

    std::error_code ec;
    std::filesystem::rename(ProfilePath(from), ProfilePath(to), ec);
    return !ec;
}

bool Duplicate(const std::string& from, const std::string& to) {
    if (!IsValidName(from) || !IsValidName(to)) return false;

    std::error_code ec;
    std::filesystem::copy_file(ProfilePath(from), ProfilePath(to),
                               std::filesystem::copy_options::overwrite_existing, ec);
    return !ec;
}

void Reset(Settings& settings) {
    const std::string keepName = settings.profileName;
    settings = Settings{};
    settings.profileName = keepName;
}

} // namespace Profiles
