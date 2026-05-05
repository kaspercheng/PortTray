#ifndef UNICODE
#define UNICODE
#endif

#ifndef UNICODE
#define _UNICODE
#endif

#include "PortCommand.h"
#include "Helpers.h"
#include "Settings.h"

#include <windows.h>
#include <vector>

std::wstring ExpandCommandMacros(const std::wstring& cmd, const std::wstring& port)
{
    SYSTEMTIME st{};
    GetLocalTime(&st);

    std::wstring out = cmd;

    ReplaceAll(out, L"%%", L"\x01");

    ReplaceAll(out, L"%P", port);
    ReplaceAll(out, L"%Y", std::to_wstring(st.wYear));
    ReplaceAll(out, L"%M", TwoDigit(st.wMonth));
    ReplaceAll(out, L"%D", TwoDigit(st.wDay));
    ReplaceAll(out, L"%H", TwoDigit(st.wHour));
    ReplaceAll(out, L"%m", TwoDigit(st.wMinute));
    ReplaceAll(out, L"%S", TwoDigit(st.wSecond));

    return out;
}

void RunPortCommand(const std::wstring& port)
{
    if (g_config.commandLine.empty()) {
        Log(L"No command configured for port click");
        return;
    }

    std::wstring cmd = ExpandCommandMacros(g_config.commandLine, port);
    Log(L"Launching command: " + cmd);

    STARTUPINFOW si{};
    si.cb = sizeof(si);

    PROCESS_INFORMATION pi{};

    std::vector<wchar_t> mutableCmd(cmd.begin(), cmd.end());
    mutableCmd.push_back(L'\0');

    BOOL ok = CreateProcessW(
        nullptr,
        mutableCmd.data(),
        nullptr,
        nullptr,
        FALSE,
        0,
        nullptr,
        nullptr,
        &si,
        &pi
    );

    if (ok) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    } else {
        Log(L"CreateProcessW failed, error=" + std::to_wstring(GetLastError()));
    }
}
