#ifndef UNICODE
#define UNICODE
#endif

#ifndef UNICODE
#define _UNICODE
#endif

#include "Settings.h"
#include "Helpers.h"
#include "Resource.h"

AppConfig g_config;

void LoadConfig()
{
    std::wstring ini = GetIniPath();

    g_config.debug = GetPrivateProfileIntW(L"General", L"Debug", 0, ini.c_str()) != 0;
    g_config.groupByParent = GetPrivateProfileIntW(L"General", L"GroupByParent", 0, ini.c_str()) != 0;

    wchar_t buf[2048]{};
    GetPrivateProfileStringW(
        L"General",
        L"CommandLine",
        L"",
        buf,
        _countof(buf),
        ini.c_str()
    );
    g_config.commandLine = buf;
}

void SaveConfig()
{
    std::wstring ini = GetIniPath();

    WritePrivateProfileStringW(L"General", L"Debug", g_config.debug ? L"1" : L"0", ini.c_str());
    WritePrivateProfileStringW(L"General", L"GroupByParent", g_config.groupByParent ? L"1" : L"0", ini.c_str());
    WritePrivateProfileStringW(L"General", L"CommandLine", g_config.commandLine.c_str(), ini.c_str());
}

INT_PTR CALLBACK SettingsDlgProc(HWND hDlg, UINT msg, WPARAM wParam, LPARAM)
{
    switch (msg) {
    case WM_INITDIALOG:
        CenterWindowOnCurrentMonitor(hDlg);

        CheckDlgButton(hDlg, IDC_ENABLE_DEBUG, g_config.debug ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_GROUP_BY_PARENT, g_config.groupByParent ? BST_CHECKED : BST_UNCHECKED);
        SetDlgItemTextW(hDlg, IDC_COMMAND_LINE, g_config.commandLine.c_str());
        return TRUE;

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDOK:
        {
            g_config.debug = IsDlgButtonChecked(hDlg, IDC_ENABLE_DEBUG) == BST_CHECKED;
            g_config.groupByParent = IsDlgButtonChecked(hDlg, IDC_GROUP_BY_PARENT) == BST_CHECKED;

            wchar_t cmd[2048]{};
            GetDlgItemTextW(hDlg, IDC_COMMAND_LINE, cmd, _countof(cmd));
            g_config.commandLine = cmd;

            SaveConfig();
            SetDebugEnabled(g_config.debug);

            EndDialog(hDlg, IDOK);
            return TRUE;
        }

        case IDCANCEL:
            EndDialog(hDlg, IDCANCEL);
            return TRUE;
        }
        break;
    }

    return FALSE;
}
