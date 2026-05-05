#pragma once

#include <string>

std::wstring ExpandCommandMacros(const std::wstring& cmd, const std::wstring& port);
void RunPortCommand(const std::wstring& port);
