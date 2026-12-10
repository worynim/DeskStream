**English** | [한국어](GUIDE.ko.md)

# Stats_Monitor Detailed Guide - v1.7.0

The detailed companion to the [README](README.md).

## 🛠️ Hardware
- **MCU**: ESP32-C3
- **Display**: 4 x SSD1306 OLED (128x64)
- **Interface**: I2C (2 on HW, 2 on SW)

## 📡 Key Features
- Real-time CPU/GPU usage and temperature monitoring
- RAM/SSD usage, network traffic and power display
- **180-degree screen rotation (flip)**: Automatically reverses the screen order to match the physical placement
- **OLED brightness control**: 4 (customizable) brightness levels with a visual guide
- **Saved settings (NVS)**: The last rotation and brightness are saved to flash and restored after a reboot
- **Buzzer feedback**: Audible feedback on button presses and system start
- **Fast rendering optimization**: Smooth UI updates with dirty checking and fast GPIO

## 🕹️ Hardware Controls
| Button | Action (short press) | Description |
| :--- | :--- | :--- |
| **BTN 1** | Rotate screen 180° | Flips the display and reverses the data output order (4-3-2-1). |
| **BTN 2** | Brightness | Cycles OLED brightness through 4 levels (1 > 50 > 100 > 240). |
| **BTN 3** | (unassigned) | Reserved for future features. |
| **BTN 4** | Toggle help | Shows each button's function and the current settings (angle, brightness) on screen. |

## 🐍 Python Client Setup
The following setup is needed to send the PC's system metrics to the ESP32 over BLE.

> **Firmware build**: Display transfer, buttons and buzzer use the shared library [DeskStreamCore](../libraries/DeskStreamCore/) — run `bash scripts/link-arduino-lib.sh` once from the repository root before building (v1.6.0+). BLE uses NimBLE-Arduino 2.x (firmware 1.8.0+, install it from the Arduino Library Manager).

### 1. Install Required Libraries
With Python 3.10 or later, run the following command to install the required packages.
```bash
pip install -r client_py/requirements.txt
```

**Main packages installed:**
- `psutil`: Collects system metrics (CPU, RAM, disk, network)
- `GPUtil`: Collects GPU information (NVIDIA)
- `bleak`: BLE (Bluetooth Low Energy) communication
- `Pillow`: Generates the system tray icon image
- `pystray`: Manages the interactive system tray icon

### 2. Run the Client
```bash
python client_py/main.py
```

### 3. Build a Standalone Executable (PyInstaller)
`client_py/stats_monitor.spec` builds an app that runs with a double-click, without installing Python. Cross-building for another OS is not possible, so build on each OS.
```bash
cd client_py
pip install -r requirements.txt pyinstaller
pyinstaller stats_monitor.spec --noconfirm
```
- **macOS (arm64)**: `dist/StatsMonitor.app` — menu bar only (no Dock icon). Allow the Bluetooth permission on first launch.
- **Windows (x64)**: `dist/StatsMonitor.exe` — a single executable with no console window.
- The app is unsigned, so on macOS it needs **System Settings → Privacy & Security → "Open Anyway"** once the first time.
- If you launch the executable inside the `.app` directly from a terminal, the Terminal becomes the owner of the Bluetooth permission and it may crash. Always launch it with a Finder double-click or `open`.
- **Auto update** (PC client 2.5.0+): at launch and once a day the app checks the latest version on the web flasher; if newer, it downloads it from the GitHub Release, replaces the app and restarts itself. The tray menu item **업데이트 확인** (check for updates) checks right away; progress and result appear as a menu line. The download is checked against the SHA-256 GitHub reports; on failure the current version keeps running. The folder holding the app (e.g. `/Applications`) must be writable, and 2.4.2 or earlier must be updated by hand once. macOS may ask for the Bluetooth permission again after the swap.

### 4. Release (GitHub Release)
Pushing a tag with the same version as `VERSION` in `stats_monitor.spec` makes the [Build PC clients](../.github/workflows/build-clients.yml) workflow build the macOS and Windows executables and upload them to a Release.
```bash
git tag Stats_Monitor-client-v2.5.0
git push origin Stats_Monitor-client-v2.5.0
```
- Outputs: `StatsMonitor-<version>-macos-arm64.zip`, `StatsMonitor-<version>-windows-x64.exe`
- When bumping the version, change both `VERSION` in the spec and `VERSION` in `main.py` (checked by the Agent_Monitor tests).
- After the Release is up, change `version` in [`firmware/clients.json`](../firmware/clients.json) to the same value and push to `main`, and the web flasher's download button points to the new version. (Check that it matches the spec with `node tools/collect-firmware.mjs --check`)

## 📋 Usage
1. Run the client program that sends data on the PC (`python client_py/main.py`)
2. When the ESP32-C3 board is powered, it connects over BLE automatically and shows data on the 4 OLEDs
3. Adjust the screen orientation or brightness with the hardware buttons if needed
