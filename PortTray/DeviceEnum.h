#pragma once

#include "PortTray.h"

#include <map>
#include <string>

std::map<std::wstring, DeviceGroup> BuildDeviceGroups(bool groupByParent);
