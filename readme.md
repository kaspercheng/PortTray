# PortTray

PortTray is a lightweight Windows tray utility for quick lookup of COM port numbers. It is especially useful for users who frequently work with multiple USB serial devices, modems, or different serial terminal applications.

The application enumerates serial ports and modem devices using the Windows SetupAPI and displays them in a convenient tray popup menu. Devices can optionally be grouped by their parent hardware device, such as USB composite devices, PCIe cards, Bluetooth adapters, and other bus-connected hardware.

---

## Features

- Tray icon application
- Enumerates:
  - COM ports
  - Modem devices
- Optional grouping by parent hardware device
- Displays friendly device names similar to Device Manager
- Displays USB VID/PID in parent group names
- Launch external commands when a port is clicked
- Configurable through INI file
- Optional debug logging
- Portable (no installer or registry required)

---

## Example Menu

Ungrouped mode:

```text
List of com ports
-
Communications Port (COM1)
Intel(R) AMT SOL (COM3)
Quectel USB Modem(COM15)
Quectel USB AT Port (COM16)
Quectel USB NMEA Port (COM17)
```

Grouped mode:

```text
List of com ports
-
Quectel USB Composite Device (VID:2C7C PID:0316)
 ├─ Quectel USB Modem(COM15)
 ├─ Quectel USB AT Port (COM16)
 └─ Quectel USB NMEA Port (COM17)

Intel(R) Active Management Technology
 └─ Intel(R) AMT SOL (COM3)
```

---

## Building

### Requirements

- Visual Studio Community 2022

### Build

Open:

```text
PortTray.sln
```

Then build normally from Visual Studio.

---

## Configuration

PortTray stores configuration in:

```text
PortTray.ini
```

The INI file is located in the same directory as the executable.

Example:

```ini
[General]
Debug=1
GroupByParent=1
CommandLine="C:\Tools\serial_logger.exe" --port %P --log "C:\Logs\%P_%Y%M%D_%H%m%S.txt"
```

---

## Command Line Macros

The configured command line supports the following macros:

| Macro | Description |
|---|---|
| `%P` | COM port name (example: `COM16`) |
| `%Y` | GMT year |
| `%M` | GMT month |
| `%D` | GMT day |
| `%H` | GMT hour |
| `%m` | GMT minute |
| `%S` | GMT second |
| `%%` | Literal `%` |

Example:

```text
"C:\Tools\terminal.exe" --port %P --log "%P_%Y%M%D_%H%m%S.txt"
```

---

## Debug Logging

Debug logging may be enabled from:
- command line
- settings dialog
- INI file

When enabled, logs are written to:

```text
%TEMP%\PortTray.log
```

---

## Project Structure

```text
PortTray.cpp        Main tray UI and message handling
DeviceEnum.cpp      Device enumeration logic
PortCommand.cpp     Command macro expansion and process launch
Settings.cpp        INI configuration and settings dialog
AboutBox.cpp        About dialog and VERSIONINFO handling
Helpers.cpp         Utility/helper functions
PortTray.rc         Resources, dialogs, icons, VERSIONINFO
```

---

## Third Party Libraries

PortTray uses only standard Windows APIs:

- SetupAPI
- CfgMgr32
- Win32 API

No external runtime dependencies are required.

---

## Author

Kasper Cheng  
Email: kaspercheng77@gmail.com

## License

PortTray is licensed under the GNU General Public License v3.0 (GPL-3.0).

Copyright (c) 2026 Kasper Cheng

This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License along with this program. If not, see:

https://www.gnu.org/licenses/gpl-3.0.html