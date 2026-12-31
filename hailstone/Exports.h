#pragma once

// What the Hailstone build exports: included at the end of MQ2Rez.cpp, after the plugin's own callbacks.

#undef InitializePlugin
#undef ShutdownPlugin
#undef SetGameState
#undef OnPulse

namespace mqcompat {

inline void FindConfigFolder() {
    char folder[MAX_PATH * 3] = {0};
    wchar_t wide[MAX_PATH] = {0};
    host->config_dir(host->host, folder, sizeof folder);
    // The client gives UTF-8, the profile functions take the ANSI code page.
    MultiByteToWideChar(CP_UTF8, 0, folder, -1, wide, MAX_PATH);
    WideCharToMultiByte(CP_ACP, 0, wide, -1, gPathConfig, MAX_PATH, nullptr, nullptr);
    FormatString(INIFileName, "%s\\MQ2Rez.ini", gPathConfig); // until the character is known
}

inline void Pulse() {
    static ULONGLONG next_look = 0;
    if (GetGameState() != GAMESTATE_INGAME) {
        pLocalPC = nullptr;
        next_look = 0;
        return;
    }
    if (const ULONGLONG now = GetTickCount64(); now >= next_look) {
        next_look = now + 500;
        const std::string name = Read("Me.Name");
        server_name = Read("EverQuest.Server");
        for (char& c : server_name)
            if (strchr("\\/:*?\"<>|", c)) c = '_';
        if (name.empty() || server_name.empty()) { // zoning
            pLocalPC = nullptr;
        } else {
            // Another character: its settings are read. This also covers a plugin loaded in a zone.
            if (name != character.Name) Rez_SetGameState(GAMESTATE_CHARSELECT);
            CopyString(character.Name, name.c_str());
            pLocalPC = &character;
        }
    }
    Rez_OnPulse();
}

inline void DrawPanel() {
    if (!panel || !panel_open) return;
    ImGui::SetCurrentContext(static_cast<ImGuiContext*>(host->imgui_context(host->host)));
    if (!ImGui::GetCurrentContext()) return;
    ImGui::SetNextWindowSize(ImVec2(460, 0), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("MQ2Rez", &panel_open)) panel();
    ImGui::End();
}

} // namespace mqcompat

HAILSTONE_API void InitializePlugin(void) {
    mqcompat::Guarded("InitializePlugin", [] {
        mqcompat::FindConfigFolder();
        Rez_InitializePlugin();
    });
}

HAILSTONE_API void ShutdownPlugin(void) {
    mqcompat::Guarded("ShutdownPlugin", [] { Rez_ShutdownPlugin(); });
}

HAILSTONE_API void OnPulse(void) {
    mqcompat::Guarded("OnPulse", [] { mqcompat::Pulse(); });
}

HAILSTONE_API void OnUpdateImGui(void) {
    mqcompat::Guarded("OnUpdateImGui", [] { mqcompat::DrawPanel(); });
}
