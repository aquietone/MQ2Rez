#pragma once

// The part of MacroQuest's plugin API that MQ2Rez uses, over Hailstone's plugin SDK, so that MQ2Rez.cpp builds for
// both. Include it where the MacroQuest build includes <mq/Plugin.h>, in that one source file only.
//
// The game is read through TLOs (ParseMacroData) and pressed through /notify, not through the game's memory. The
// structs and windows below hold what those give. Everything here runs on the client's thread.

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <list>
#include <string>
#include <string_view>

#include <windows.h>

#include "imgui.h"

#include "hailstone_plugin.h"

constexpr size_t MAX_STRING = 2048;

#define PLUGIN_API static
#define PLUGIN_VERSION(version) static const float MQ2Version = static_cast<float>(version)
#define PreSetup(name) HAILSTONE_PLUGIN HAILSTONE_PLUGIN_IMGUI static_assert(true)

// Exports.h exports these under their real names.
#define InitializePlugin Rez_InitializePlugin
#define ShutdownPlugin Rez_ShutdownPlugin
#define SetGameState Rez_SetGameState
#define OnPulse Rez_OnPulse

// ---- strings

namespace mqcompat {

// The CRT's strcpy_s and sprintf_s end the process when the text does not fit. These cut it.
inline void CopyString(char* out, size_t size, const char* text) {
    if (!out || size == 0) return;
    size_t length = text ? strnlen(text, size - 1) : 0;
    if (length) memmove(out, text, length);
    out[length] = '\0';
}
template <size_t N> void CopyString(char (&out)[N], const char* text) { CopyString(out, N, text); }

template <size_t N> int FormatString(char (&out)[N], const char* format, ...) {
    va_list args;
    va_start(args, format);
    int length = vsnprintf(out, N, format, args);
    va_end(args);
    return length;
}

// ${expression}, or "" when it has no value.
inline std::string Read(const std::string& expression) {
    char out[MAX_STRING] = {0};
    if (::ParseMacroData(("${" + expression + "}").c_str(), out, sizeof out) < 0) return {};
    return strcmp(out, "NULL") == 0 ? std::string() : std::string(out);
}
inline bool ReadBool(const std::string& expression) { return Read(expression) == "TRUE"; }

} // namespace mqcompat

#define strcpy_s mqcompat::CopyString
#define sprintf_s mqcompat::FormatString

inline int GetIntFromString(const char* text, int otherwise) {
    if (!text) return otherwise;
    char* end = nullptr;
    long value = strtol(text, &end, 10);
    return end == text ? otherwise : static_cast<int>(value);
}

inline bool GetBoolFromString(const char* text, bool otherwise) {
    for (const char* yes : {"true", "on", "yes", "1"})
        if (!_stricmp(text, yes)) return true;
    for (const char* no : {"false", "off", "no", "0"})
        if (!_stricmp(text, no)) return false;
    return otherwise;
}

namespace mqcompat {
inline const char* SkipSpaces(const char* line) {
    while (*line == ' ' || *line == '\t') ++line;
    return line;
}
inline const char* SkipArg(const char* line) {
    for (bool quoted = false; *line && (quoted || (*line != ' ' && *line != '\t')); ++line)
        if (*line == '"') quoted = !quoted;
    return line;
}
} // namespace mqcompat

// The line after its first `count` arguments.
inline const char* GetNextArg(const char* line, int count = 1) {
    line = mqcompat::SkipSpaces(line);
    while (count-- > 0) line = mqcompat::SkipSpaces(mqcompat::SkipArg(line));
    return line;
}

// The n-th argument (from 1). Spaces separate, a "quoted run" is one argument. `out` holds MAX_STRING.
inline void GetArg(char* out, const char* line, int number, bool leave_quotes = false) {
    const char* text = GetNextArg(line, number - 1);
    const char* end = mqcompat::SkipArg(text);
    size_t length = 0;
    for (; text < end && length < MAX_STRING - 1; ++text)
        if (leave_quotes || *text != '"') out[length++] = *text;
    out[length] = '\0';
}

// ---- settings

inline char INIFileName[MAX_PATH] = {0};
inline char gPathConfig[MAX_PATH] = {0}; // the plugin's own folder

#undef GetPrivateProfileString
#undef GetPrivateProfileInt
#undef WritePrivateProfileString

inline void GetPrivateProfileString(const char* section, const char* key, const std::string& otherwise, char* out,
                                    size_t size, const char* file) {
    GetPrivateProfileStringA(section, key, otherwise.c_str(), out, static_cast<DWORD>(size), file);
}
inline int GetPrivateProfileInt(const char* section, const char* key, int otherwise, const char* file) {
    return static_cast<int>(GetPrivateProfileIntA(section, key, otherwise, file));
}
inline bool GetPrivateProfileBool(const char* section, const char* key, bool otherwise, const char* file) {
    char text[32] = {0};
    GetPrivateProfileStringA(section, key, "", text, sizeof text, file);
    return GetBoolFromString(text, otherwise);
}
inline void WritePrivateProfileString(const char* section, const char* key, const std::string& text, const char* file) {
    WritePrivateProfileStringA(section, key, text.c_str(), file);
}
inline void WritePrivateProfileInt(const char* section, const char* key, int value, const char* file) {
    WritePrivateProfileString(section, key, std::to_string(value), file);
}
inline void WritePrivateProfileBool(const char* section, const char* key, bool value, const char* file) {
    WritePrivateProfileString(section, key, value ? "1" : "0", file);
}

// ---- the settings window: MacroQuest shows a plugin's panel in its own settings, here it has a window

namespace mqcompat {
using PanelFn = void (*)();
inline PanelFn panel = nullptr;
inline bool panel_open = false;
} // namespace mqcompat

inline void AddSettingsPanel(const char*, mqcompat::PanelFn draw) { mqcompat::panel = draw; }
inline void RemoveSettingsPanel(const char*) { mqcompat::panel = nullptr; }

namespace mq::imgui {
inline void HelpMarker(const char* text) {
    ImGui::TextDisabled("(?)");
    if (ImGui::BeginItemTooltip()) {
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
        ImGui::TextUnformatted(text);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}
} // namespace mq::imgui

// ---- commands

inline void EzCommand(const char* line) {
    // Two commands of MacroQuest's and the game's that Hailstone does not have.
    if (!_stricmp(line, "/mqsettings plugins/rez")) mqcompat::panel_open = !mqcompat::panel_open;
    else if (!_stricmp(line, "/vt 3 007")) DoCommand("/beep"); // the voice macro "Help"
    else DoCommand(line);
}

class PlayerClient;
using MQCommandFn = void (*)(PlayerClient*, const char*);

namespace mqcompat {

// Nothing may be thrown into the client.
template <typename Fn> void Guarded(const char* what, Fn fn) noexcept {
    try {
        fn();
    } catch (const std::exception& e) {
        if (host) host->log(host->host, 2, (std::string("MQ2Rez: ") + what + " failed: " + e.what()).c_str());
    }
}

inline void CommandTrampoline(void* user, const char* args) noexcept {
    Guarded("a command", [&] { reinterpret_cast<MQCommandFn>(user)(nullptr, args ? args : ""); });
}

} // namespace mqcompat

inline void AddCommand(const char* name, MQCommandFn fn) {
    if (!::AddCommand(name, &mqcompat::CommandTrampoline, reinterpret_cast<void*>(fn)))
        WriteChatf("\aw[\agMQ2Rez\aw]\ao:: \arCould not add the command %s", name);
}

// ---- the character

struct SPAWNINFO {
    uint32_t RespawnTimer = 0; // not 0 while dead and hovering
};
using PSPAWNINFO = SPAWNINFO*;

struct PcClient {
    char Name[64] = {0};
    SPAWNINFO* pSpawn = nullptr;
};

inline PcClient* pLocalPC = nullptr; // set by the pulse

namespace mqcompat {
inline PcClient character;
inline SPAWNINFO self;
inline std::string server_name; // as a file name takes it
} // namespace mqcompat

inline PcClient* GetCharInfo() {
    mqcompat::self.RespawnTimer = mqcompat::ReadBool("Me.Dead") ? 1 : 0;
    mqcompat::character.pSpawn = &mqcompat::self;
    return &mqcompat::character;
}
inline const char* GetServerShortName() { return mqcompat::server_name.c_str(); }

inline int GetGameState() {
    HailstonePlayer player{};
    player.size = sizeof player;
    return host && host->get_player(host->host, &player) ? player.game_state : 0;
}

// ---- who offers the rez (Safe Mode)

namespace mqcompat {
// The name goes into a ${...}, and the dialog's text comes from the server.
inline bool IsPlayerName(std::string_view name) {
    return !name.empty() && name.size() < 64 &&
           std::all_of(name.begin(), name.end(), [](unsigned char c) { return isalpha(c) || c == '`' || c == '\''; });
}
} // namespace mqcompat

inline bool IsGroupMember(const char* name) {
    return mqcompat::IsPlayerName(name) && !mqcompat::Read(std::string("Group.Member[") + name + "].Name").empty();
}
inline bool IsRaidMember(const char* name) {
    return mqcompat::IsPlayerName(name) && !mqcompat::Read(std::string("Raid.Member[") + name + "].Name").empty();
}
// Hailstone gives plugins no guild or fellowship list by name: these two know only a caster in the same zone.
inline bool IsGuildMember(const char* name) {
    if (!mqcompat::IsPlayerName(name)) return false;
    const std::string mine = mqcompat::Read("Me.Guild");
    return !mine.empty() && mine == mqcompat::Read(std::string("Spawn[pc =") + name + "].Guild");
}
inline bool IsFellowshipMember(const char* name) {
    return mqcompat::IsPlayerName(name) && !mqcompat::Read(std::string("Spawn[pc fellowship =") + name + "].Name").empty();
}

// ---- windows, by name: a child has its text and rows as of GetChildItem

struct CXStr : std::string {
    using std::string::string;
    CXStr(std::string text) : std::string(std::move(text)) {}
    int CompareN(const char* text, int length) const { return _strnicmp(c_str(), text, static_cast<size_t>(length)); }
};

class CXWnd {
public:
    explicit CXWnd(std::string window, std::string child = {}) : window_(std::move(window)), child_(std::move(child)) {}

    bool IsVisible() const { return mqcompat::ReadBool(Path() + ".Open"); }
    bool IsEnabled() const { return child_.empty() || mqcompat::ReadBool(Path() + ".Enabled"); }

    CXWnd* GetChildItem(const char* child) {
        children_.emplace_back(window_, child);
        CXWnd& item = children_.back();
        item.STMLText = mqcompat::Read(item.Path() + ".Text");
        while (item.ItemsArray.Count < 100 && !item.GetItemText(item.ItemsArray.Count, 1).empty()) ++item.ItemsArray.Count;
        return &item;
    }

    std::string STMLText;
    struct {
        int Count = 0;
    } ItemsArray;

    CXStr GetItemText(int row, int column) const { // from 0
        return mqcompat::Read(Path() + ".List[" + std::to_string(row + 1) + "," + std::to_string(column + 1) + "]");
    }
    int GetCurSel() const { return -1; } // not known: the row is selected again, which changes nothing
    void SetCurSel(int row) { Notify("listselect " + std::to_string(row + 1)); }

    void Notify(const std::string& what) const { DoCommand(("/notify " + window_ + " " + child_ + " " + what).c_str()); }

private:
    std::string Path() const {
        return "Window[" + window_ + "]" + (child_.empty() ? std::string() : ".Child[" + child_ + "]");
    }

    std::string window_, child_;
    std::list<CXWnd> children_; // valid until the window is looked up again
};
using CStmlWnd = CXWnd;
using CListWnd = CXWnd;
using CButtonWnd = CXWnd;
using CSidlScreenWnd = CXWnd;

inline CXWnd* FindMQ2Window(const char* name) {
    static CXWnd window{""};
    window = CXWnd(name);
    return &window;
}
#define pRespawnWnd FindMQ2Window("RespawnWnd")

inline void SendWndClick2(CXWnd* child, const char* what) { child->Notify(what); }

// ---- the TLO

struct MQVarPtr {
    uint64_t UInt64 = 0;
};

class MQ2Type;
struct MQTypeVar {
    MQ2Type* Type = nullptr;
    union {
        uint32_t DWord;
        int32_t Int;
        float Float;
        uint64_t UInt64 = 0;
    };
};

struct MQTypeMember {
    int ID;
    std::string Name;
};

class MQ2Type {
public:
    explicit MQ2Type(const char*) {}
    virtual ~MQ2Type() = default;
    virtual bool GetMember(MQVarPtr, const char*, char*, MQTypeVar&) { return false; }
    MQTypeMember* FindMember(const char* name) {
        for (MQTypeMember& member : members_)
            if (!_stricmp(member.Name.c_str(), name)) return &member;
        return nullptr;
    }

protected:
    void AddMember(int id, const char* name) { members_.push_back({id, name}); }

private:
    std::list<MQTypeMember> members_;
};
#define ScopedTypeMember(scope, name) AddMember(static_cast<int>(scope::name), #name)

namespace mqcompat {
inline MQ2Type int_type{"int"}, float_type{"float"}, bool_type{"bool"};
}
namespace mq::datatypes {
inline MQ2Type* const pIntType = &mqcompat::int_type;
inline MQ2Type* const pFloatType = &mqcompat::float_type;
inline MQ2Type* const pBoolType = &mqcompat::bool_type;
} // namespace mq::datatypes

using MQDataFn = bool (*)(const char* index, MQTypeVar& out);

namespace mqcompat {
inline int DataTrampoline(void* user, const char* index, const char* member, const char*, HailstoneValue* out) noexcept {
    int answered = 0;
    Guarded("a TLO", [&] {
        MQTypeVar rez, value;
        if (!member || !reinterpret_cast<MQDataFn>(user)(index ? index : "", rez) || !rez.Type) return;
        char no_index[1] = {0};
        if (!rez.Type->GetMember({rez.UInt64}, member, no_index, value)) return;
        if (value.Type == &bool_type) *out = {HAILSTONE_BOOL, value.Int ? 1 : 0, 0.0, nullptr};
        else if (value.Type == &int_type) *out = {HAILSTONE_INT, value.Int, 0.0, nullptr};
        else if (value.Type == &float_type) *out = {HAILSTONE_FLOAT, 0, value.Float, nullptr};
        else return;
        answered = 1;
    });
    return answered;
}
} // namespace mqcompat

inline void AddMQ2Data(const char* name, MQDataFn fn) {
    if (!::AddTopLevelObject(name, &mqcompat::DataTrampoline, reinterpret_cast<void*>(fn)))
        WriteChatf("\aw[\agMQ2Rez\aw]\ao:: \arCould not add the TLO %s", name);
}
inline void RemoveMQ2Data(const char* name) { ::RemoveTopLevelObject(name); }
