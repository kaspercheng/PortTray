#pragma once

#include <windows.h>
#include <string>

std::wstring GetExeDirectory();
std::wstring GetIniPath();

void CenterWindowOnCurrentMonitor(HWND hWnd);

void SetDebugEnabled(bool enabled);
bool IsDebugEnabled();
void Log(const std::wstring& msg);
void CloseDebugLog();

std::wstring TwoDigit(int value);
void ReplaceAll(std::wstring& s, const std::wstring& from, const std::wstring& to);
