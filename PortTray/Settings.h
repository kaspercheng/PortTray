#pragma once

#include <windows.h>
#include <string>

struct AppConfig {
    bool debug = false;
    bool groupByParent = false;
    std::wstring commandLine;
};

extern AppConfig g_config;

void LoadConfig();
void SaveConfig();
INT_PTR CALLBACK SettingsDlgProc(HWND hDlg, UINT msg, WPARAM wParam, LPARAM lParam);
