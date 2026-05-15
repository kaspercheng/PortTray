#ifndef UNICODE
#define UNICODE
#endif

#ifndef UNICODE
#define _UNICODE
#endif

#include "AboutBox.h"
#include "Helpers.h"
#include "Resource.h"

#include <string>
#include <vector>
#include <sstream>

#pragma comment(lib, "Version.lib")

static std::wstring FormatVersion(DWORD ms, DWORD ls)
{
    std::wstringstream ss;
    ss << HIWORD(ms) << L"."
       << LOWORD(ms) << L"."
       << HIWORD(ls) << L"."
       << LOWORD(ls);
    return ss.str();
}

struct VersionTranslation {
    WORD language;
    WORD codePage;
};

static std::wstring MakeVersionBlock(const VersionTranslation& tr)
{
    wchar_t block[16]{};
    swprintf_s(block, L"%04x%04x", tr.language, tr.codePage);
    return block;
}

static std::wstring QueryVersionString(void* data, const std::wstring& block, const std::wstring& key)
{
    LPWSTR value = nullptr;
    UINT len = 0;

    std::wstring query = L"\\StringFileInfo\\" + block + L"\\" + key;

    if (VerQueryValueW(data, query.c_str(), reinterpret_cast<LPVOID*>(&value), &len) && value)
        return value;

    return L"";
}

static VersionTranslation GetFirstTranslation(void* data)
{
    VersionTranslation* translations = nullptr;
    UINT len = 0;

    if (VerQueryValueW(data, L"\\VarFileInfo\\Translation", reinterpret_cast<LPVOID*>(&translations), &len) &&
        translations && len >= sizeof(VersionTranslation)) {
        return translations[0];
    }

    // Fallback for UK English, Unicode: BLOCK "100904b0"
    return { 0x1009, 1200 };
}

static std::wstring GetFullVersionInfo()
{
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(nullptr, path, MAX_PATH);

    DWORD dummy = 0;
    DWORD size = GetFileVersionInfoSizeW(path, &dummy);
    if (!size)
        return L"(No version info)";

    std::vector<BYTE> buffer(size);
    if (!GetFileVersionInfoW(path, 0, size, buffer.data()))
        return L"(Failed to read version info)";

    std::wstringstream ss;

    VS_FIXEDFILEINFO* fixedInfo = nullptr;
    UINT fixedLen = 0;

    if (VerQueryValueW(buffer.data(), L"\\", reinterpret_cast<LPVOID*>(&fixedInfo), &fixedLen) && fixedInfo) {
        ss << L"Product Version: "
           << FormatVersion(fixedInfo->dwProductVersionMS, fixedInfo->dwProductVersionLS)
           << L"\r\n";

        ss << L"File Version: "
           << FormatVersion(fixedInfo->dwFileVersionMS, fixedInfo->dwFileVersionLS)
           << L"\r\n";
    }

    std::wstring block = MakeVersionBlock(GetFirstTranslation(buffer.data()));

    auto add = [&](const wchar_t* label, const wchar_t* key) {
        std::wstring val = QueryVersionString(buffer.data(), block, key);
        if (!val.empty())
            ss << label << L": " << val << L"\r\n";
    };

    add(L"Product Name", L"ProductName");
    add(L"Company", L"CompanyName");
    add(L"Description", L"FileDescription");
    add(L"Internal Name", L"InternalName");
    add(L"Original Filename", L"OriginalFilename");
    add(L"Copyright", L"LegalCopyright");

    return ss.str();
}

#define WM_ABOUT_CLEAR_SELECTION (WM_APP + 1)

INT_PTR CALLBACK AboutDlgProc(HWND hDlg, UINT message, WPARAM wParam, LPARAM)
{
    switch (message) {
    case WM_INITDIALOG:
    {
        CenterWindowOnCurrentMonitor(hDlg);

        std::wstring info = GetFullVersionInfo();
        SetDlgItemTextW(hDlg, IDC_ABOUT_DETAILS, info.c_str());

        PostMessageW(hDlg, WM_ABOUT_CLEAR_SELECTION, 0, 0);
        return TRUE;
    }

    case WM_ABOUT_CLEAR_SELECTION:
    {
        HWND hEdit = GetDlgItem(hDlg, IDC_ABOUT_DETAILS);

        SendMessageW(hEdit, EM_SETSEL, 0, 0);
        SetFocus(GetDlgItem(hDlg, IDOK));

        return TRUE;
    }

    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL) {
            EndDialog(hDlg, LOWORD(wParam));
            return TRUE;
        }
        break;
    }

    return FALSE;
}
