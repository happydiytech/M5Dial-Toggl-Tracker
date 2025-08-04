# M5Dial Toggl Time Tracker

A beautiful, intuitive time tracking device built on the M5Stack Dial (ESP32-S3) that integrates with Toggl Track API. Features a circular touchscreen display with smooth animations and rotary encoder control.

## 🎯 Features

- **8 Project Slots** - Quick access to your most-used projects
- **Circular Menu** - Smooth animated navigation with rotary encoder
- **Touch Support** - Tap the center to start/stop timers
- **Toggl Integration** - Full API support for time tracking
- **WiFi Setup** - Built-in network configuration
- **Persistent Storage** - Saves WiFi credentials and API token
- **Beautiful UI** - Custom icons and smooth animations

## 🛠️ Hardware Requirements

- **M5Stack Dial** (ESP32-S3 based circular display device)
  - 1.28" Round Touch Display (240x240)
  - Rotary Encoder with Push Button
  - Built-in RTC
  - WiFi connectivity

## 📦 Software Requirements

- **ESP-IDF** v5.5 or higher
- **Python** 3.8+ (for ESP-IDF)
- **Git** (for cloning dependencies)

### Installing ESP-IDF

```bash
# Clone ESP-IDF
git clone -b v5.5 --recursive https://github.com/espressif/esp-idf.git
cd esp-idf
./install.sh esp32s3
. ./export.sh
```

## 🚀 Quick Start

### 1. Clone the Repository

```bash
git clone https://github.com/happydiytech/M5Dial-Toggl-Tracker.git
cd M5Dial-Toggl-Tracker
```

### 2. Build the Project

```bash
# Set target to ESP32-S3
idf.py set-target esp32s3

# Build the project
idf.py build
```

### 3. Flash to Device

```bash
# Flash firmware (replace PORT with your device port)
idf.py -p PORT flash

# Monitor output
idf.py -p PORT monitor
```

On Windows, PORT might be `COM3`, `COM4`, etc. On Linux/Mac, it's typically `/dev/ttyUSB0` or `/dev/ttyACM0`.

## 📱 First Time Setup

1. **Power on the device** - You'll see the launcher menu
2. **Select any project** - Tap or press the encoder button
3. **Configure WiFi** - The device will show available networks
4. **Enter WiFi password** - Use the rotary encoder to select characters
5. **Get Toggl API Token**:
   - Log in to [Toggl Track](https://track.toggl.com)
   - Go to Profile Settings
   - Copy your API token
6. **Enter API Token** - Input your token in the settings menu
7. **Start tracking!** - Select a project and press to start/stop

## 🎮 Controls

### Rotary Encoder
- **Rotate**: Navigate through menu items
- **Press**: Select item / Start/Stop timer

### Touch Screen
- **Tap center circle**: Same as pressing the encoder button
- **Swipe** (future feature): Quick navigation

## 🎨 Customization

### Changing Project Icons

See [Icon System Documentation](docs/ICON_SYSTEM.md) for detailed instructions.

Quick steps:
1. Create a 42x42 PNG image
2. Convert using lcd-image-converter
3. Replace icon data in `launcher_icons/`
4. Update icon lists in `launcher_render_callback.hpp`

### Modifying Project Names

Edit the `icon_tag_list` array in `launcher_render_callback.hpp`:

```cpp
static std::array<std::string, ICON_NUM * 2> icon_tag_list = {
    "WEB DEV", "Client A",    // Project 1
    "MOBILE", "App v2",       // Project 2
    "MEETING", "Internal",    // Project 3
    // ... more projects
};
```

### Changing Colors

Modify the `icon_color_list` array:

```cpp
static std::array<uint32_t, ICON_NUM> icon_color_list = {
    0xFF5733,  // Orange
    0x3498DB,  // Blue
    0x27AE60,  // Green
    // ... more colors
};
```

## 📁 Project Structure

```
M5Dial-Toggl-Tracker/
├── main/
│   ├── main.cpp                    # Entry point
│   ├── hal/                        # Hardware abstraction
│   ├── apps/
│   │   ├── launcher/               # Main menu
│   │   ├── app_project_tracker/    # Toggl integration
│   │   └── utilities/              # Shared components
│   └── CMakeLists.txt
├── components/
│   └── LovyanGFX/                  # Graphics library
├── docs/                           # Documentation
│   ├── ICON_SYSTEM.md
│   ├── PROJECT_ARCHITECTURE.md
│   └── DETAILED_FLOW_DIAGRAMS.md
└── sdkconfig                       # ESP-IDF configuration
```

## 🔧 Configuration

### WiFi Credentials

WiFi settings are saved automatically after first connection. To reset:

1. Enter Settings menu (last icon)
2. Select "Reset WiFi"
3. Restart device

### Toggl API Token

Your API token is stored securely in NVS (Non-Volatile Storage). To update:

1. Enter Settings menu
2. Select "API Token"
3. Enter new token

### Display Brightness

Adjust in `hal/hal_display.hpp`:

```cpp
_display.setBrightness(60);  // 0-255
```

## 🐛 Troubleshooting

### Device Won't Start
- Ensure battery is charged
- Check if firmware flashed correctly
- Monitor serial output: `idf.py -p PORT monitor`

### WiFi Connection Failed
- Check credentials are correct
- Ensure 2.4GHz network (5GHz not supported)
- Verify network allows IoT devices

### Toggl API Errors
- Verify API token is correct
- Check internet connectivity
- Ensure Toggl service is accessible

### Build Errors
- Run `idf.py fullclean` then rebuild
- Ensure ESP-IDF v5.5 is installed
- Check all submodules: `git submodule update --init --recursive`

## 📊 Memory Usage

- **Flash**: ~1.5MB (includes icons and fonts)
- **RAM**: ~250KB used, ~100KB free
- **Heap**: Monitored for leaks after each app cycle

## 📄 License

This project is licensed under the MIT License - see the [LICENSE](LICENSE) file for details.

## 🙏 Acknowledgments

- **M5Stack** - For the amazing Dial hardware
- **Toggl** - For the time tracking API
- **LovyanGFX** - For the graphics library
- **ESP-IDF** - For the development framework

---

<p align="center">
Made with ❤️ for the M5Stack community
</p>