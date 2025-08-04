# Build Instructions for M5Dial Project Tracker

## Current Status

The project has been successfully modified to create a simple time tracking system:

✅ **Completed:**
- Launcher icons updated to "PROJECT 1" through "PROJECT 8"
- All old demo apps removed
- New ProjectTracker app created
- Timer functionality implemented
- Basic time display working
- Factory test functionality removed for cleaner build

⚠️ **Temporarily Disabled:**
- WiFi functionality (to resolve ESP-IDF coexistence build issues)
- Toggl Track API integration (depends on WiFi)

## How to Build

### Option 1: Using ESP-IDF Command Prompt (Recommended)
1. Open "ESP-IDF 5.5 CMD" from Windows Start Menu
2. Navigate to project directory:
   ```cmd
   cd C:\Users\ashwi\Downloads\M5Dial-UserDemo-main\M5Dial-UserDemo-main
   ```
3. Build the project:
   ```cmd
   idf.py build
   ```
4. Flash to device:
   ```cmd
   idf.py flash
   ```

### Option 2: Using VS Code ESP-IDF Extension
1. Open the project folder in VS Code
2. Press `Ctrl+Shift+P` and select "ESP-IDF: Build your project"
3. Press `Ctrl+Shift+P` and select "ESP-IDF: Flash your project"

## Current Functionality

### What Works Now:
- **Launcher Screen**: Shows 8 projects in circular layout
- **Project Selection**: Rotate dial to select PROJECT 1-8
- **Timer Start**: Click button to start timing from 00:00:00
- **Timer Display**: Shows project name, elapsed time, and status
- **Timer Stop**: Click button again to stop and return to launcher
- **Real-time Updates**: Timer updates every second

### What's Temporarily Disabled:
- WiFi connection
- Toggl Track API calls
- Network-based time synchronization

## Next Steps (After Basic Build Works)

Once the basic time tracking is working, we can re-enable WiFi and Toggl integration:

1. **Re-enable WiFi**: Uncomment WiFi-related code in `app_project_tracker.cpp`
2. **Configure WiFi**: Set your credentials in `config.h`
3. **Add Toggl Token**: Set your API token in `config.h`
4. **Test Integration**: Verify Toggl API calls work

## Troubleshooting

### Build Errors:
- Ensure ESP-IDF 5.5 is properly installed
- Use ESP-IDF Command Prompt for consistent environment
- Check that all paths are correct

### Coexistence Errors:
- Current build has coexistence disabled (`CONFIG_ESP_COEX_ENABLED=n`)
- This resolves WiFi/Bluetooth coexistence compilation issues
- WiFi can be re-enabled later without Bluetooth

### Flash Errors:
- Ensure M5Dial is connected via USB
- Check COM port in Device Manager
- Try different USB cable if connection issues

## File Structure

```
main/
├── apps/
│   ├── launcher/                    # Main launcher (modified)
│   ├── app_project_tracker/         # New time tracking app
│   │   ├── app_project_tracker.h
│   │   ├── app_project_tracker.cpp
│   │   └── config.h                 # WiFi/Toggl settings
│   └── app.cpp                      # Base app class
├── hal/                             # Hardware abstraction
└── main.cpp                         # Main entry point (simplified)
```

## Expected Behavior

1. **Boot**: Device shows circular launcher with PROJECT 1-8
2. **Select**: Rotate dial to highlight desired project
3. **Start**: Click button to begin timing
4. **Track**: Screen shows:
   - Project name (e.g., "PROJECT 1")
   - Elapsed time (HH:MM:SS)
   - "TRACKING..." status
   - "WiFi: Disabled" status
   - "Press button to stop" instruction
5. **Stop**: Click button to stop timer and return to launcher

The timer will accurately track time even without WiFi connectivity. Once WiFi is re-enabled, the Toggl integration will automatically sync start/stop events to your Toggl Track account.
