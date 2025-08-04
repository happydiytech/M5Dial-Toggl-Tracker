# M5Dial Project Time Tracker

This modified M5Dial firmware transforms your device into a simple project time tracker with Toggl Track integration.

## Features

- **8 Project Slots**: The circular launcher now shows "PROJECT 1" through "PROJECT 8"
- **Time Tracking**: Click any project to start tracking time from 0
- **Visual Timer**: Shows project name, elapsed time, and tracking status
- **Toggl Integration**: Automatically starts/stops timers in Toggl Track
- **Simple Interface**: Click to start, click again to stop and return to launcher

## Setup Instructions

### 1. Configure WiFi and Toggl Settings

Edit `main/apps/app_project_tracker/config.h`:

```cpp
// WiFi Configuration - REPLACE WITH YOUR ACTUAL CREDENTIALS
#define WIFI_SSID "Your_WiFi_Network_Name"
#define WIFI_PASSWORD "Your_WiFi_Password"

// Toggl Track Configuration - GET FROM https://track.toggl.com/profile
#define TOGGL_API_TOKEN "your_actual_api_token_here"
```

**Important**: You MUST update these values or the WiFi/Toggl features won't work!

### 2. Get Your Toggl API Token

1. Go to [Toggl Track Profile](https://track.toggl.com/profile)
2. Scroll down to "API Token" section
3. Copy your API token
4. Replace `YOUR_TOGGL_API_TOKEN_HERE` in config.h

### 3. Build and Flash

```bash
idf.py build
idf.py flash
```

## How to Use

1. **Select Project**: Rotate the dial to select PROJECT 1-8
2. **Start Tracking**: Click the button to start timing
3. **View Progress**: The screen shows:
   - Project name (top center)
   - Elapsed time (large, center)
   - Tracking status ("TRACKING")
   - WiFi connection status (bottom left: "WiFi: OK" or "WiFi: --")
   - Instructions (bottom center: "Click to stop")
4. **Stop Tracking**: Click the button again to stop and return to launcher

## What Happens When You Start/Stop

### When Starting:
- Timer starts from 00:00:00
- Connects to WiFi (if configured)
- Sends START command to Toggl Track
- Creates a new time entry with project name

### When Stopping:
- Timer stops
- Sends STOP command to Toggl Track
- Returns to main launcher screen
- Time entry is saved in Toggl

## Toggl Integration Details

- **Time Entries**: Each tracking session creates a time entry in Toggl
- **Description**: Uses "PROJECT X" as the description
- **Automatic Sync**: Start/stop commands are sent automatically
- **Offline Mode**: Timer still works without WiFi, but won't sync to Toggl

## Customization

### Project Names
To change project names, edit `main/apps/launcher/launcher_render_callback.hpp`:

```cpp
static std::array<std::string, ICON_NUM * 2> icon_tag_list = {
    "CLIENT", "WORK",    // PROJECT 1 -> CLIENT WORK
    "PERSONAL", "DEV",   // PROJECT 2 -> PERSONAL DEV
    // ... etc
};
```

### Toggl Projects
To map M5Dial projects to specific Toggl projects, edit config.h:

```cpp
#define TOGGL_PROJECT_1_ID 12345  // Your Toggl project ID
#define TOGGL_PROJECT_2_ID 67890  // Another project ID
```

## Troubleshooting

### WiFi Not Connecting
- Check SSID and password in config.h
- Ensure WiFi network is 2.4GHz (ESP32 doesn't support 5GHz)

### Toggl Not Working
- Verify API token is correct
- Check internet connection
- Look at serial output for error messages

### Build Errors
- Ensure ESP-IDF 5.5 is properly installed
- Check that all dependencies are available

## Technical Details

- **Timer Resolution**: 1 second
- **Display Update**: Every 1 second while tracking
- **API Calls**: HTTP POST/PATCH to Toggl Track API v9
- **Memory Usage**: Minimal - only essential components included
- **Power Usage**: Optimized for battery operation

## Files Modified

- `main/apps/launcher/launcher_render_callback.hpp` - Icon names
- `main/apps/launcher/launcher.cpp` - App creation logic
- `main/CMakeLists.txt` - Build configuration
- `main/apps/app_project_tracker/` - New time tracking app

## Original Apps Removed

All original demo apps have been removed to simplify the codebase:
- LCD Test
- RTC Time
- RFID Test  
- Brightness Set
- WiFi Scan
- BLE Server
- Temp Control Demo
- More Menu

The device now focuses solely on time tracking functionality.
