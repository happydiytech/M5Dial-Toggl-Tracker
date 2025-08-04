# M5Dial Project Architecture & Flow Documentation

## Table of Contents
1. [Project Overview](#project-overview)
2. [Boot Sequence](#boot-sequence)
3. [File Structure](#file-structure)
4. [Core Components](#core-components)
5. [Application Flow](#application-flow)
6. [Hardware Abstraction Layer](#hardware-abstraction-layer)
7. [Launcher System](#launcher-system)
8. [Project Tracker App](#project-tracker-app)
9. [Memory Management](#memory-management)
10. [Build System](#build-system)

## Project Overview

The M5Dial Project Tracker is an ESP32-S3 based time tracking device that integrates with Toggl API. It features a circular touchscreen display, rotary encoder input, and WiFi connectivity.

### Key Features
- Circular menu navigation with smooth animations
- 8 project slots for time tracking
- Toggl API integration (start/stop timers)
- Persistent settings storage (WiFi credentials, API token)
- Touch and rotary encoder input support

## Boot Sequence

### 1. ESP32 Startup (`main.cpp`)
```
┌─────────────────┐
│   ESP32 Boot    │
└────────┬────────┘
         ▼
┌─────────────────┐
│ app_main() runs │
└────────┬────────┘
         ▼
┌─────────────────┐
│  HAL::init()    │
└────────┬────────┘
         ▼
┌─────────────────┐
│ Launcher::init()│
└─────────────────┘
```

### 2. Detailed Boot Flow

#### Stage 1: Entry Point (`main/main.cpp`)
```cpp
extern "C" void app_main(void) {
    // 1. Create HAL instance
    HAL::HAL* hal = new HAL::HAL;
    hal->init();
    
    // 2. Create and setup Launcher
    MOONCAKE::USER_APP::Launcher launcher;
    launcher.setUserData(hal);
    launcher.onSetup();
    
    // 3. Run Launcher lifecycle
    launcher.onCreate();
    while (1) {
        launcher.onRunning();
    }
}
```

#### Stage 2: Hardware Initialization (`main/hal/hal.cpp`)
```cpp
void HAL::init() {
    // 1. Display initialization
    _display_init();     // M5GFX setup, rotation, brightness
    _canvas_init();      // Create 240x240 sprite buffer
    
    // 2. Encoder initialization
    _encoder_init();     // Configure GPIO pins, button callbacks
    
    // 3. Touch panel initialization  
    _tp_init();          // I2C touch controller setup
    
    // 4. System components
    _nvs_init();         // Non-volatile storage for settings
    _rtc_init();         // Real-time clock
}
```

## File Structure

```
M5Dial-UserDemo-main/
├── main/
│   ├── main.cpp                    # Entry point
│   ├── hal/                        # Hardware Abstraction Layer
│   │   ├── hal.h/cpp              # HAL core class
│   │   ├── hal_display.hpp        # Display management
│   │   ├── hal_encoder.hpp        # Rotary encoder handling
│   │   ├── hal_tp.hpp             # Touch panel interface
│   │   ├── hal_nvs.hpp            # Settings storage
│   │   └── hal_rtc.hpp            # RTC functions
│   │
│   ├── apps/                       # Applications
│   │   ├── app.h/cpp              # Base app class
│   │   ├── launcher/              # Main menu launcher
│   │   │   ├── launcher.h/cpp     # Launcher logic
│   │   │   ├── launcher_render_callback.hpp  # Rendering
│   │   │   └── launcher_icons/    # Icon assets
│   │   │
│   │   ├── app_project_tracker/   # Time tracking app
│   │   │   ├── app_project_tracker.h/cpp
│   │   │   ├── toggl_api.h/cpp   # Toggl API client
│   │   │   └── gui/               # UI screens
│   │   │
│   │   └── utilities/             # Shared utilities
│   │       ├── gui_base/          # Base GUI classes
│   │       └── smooth_menu/       # Menu animation system
│   │
│   └── CMakeLists.txt             # Build configuration
│
├── components/
│   └── LovyanGFX/                 # Graphics library
│
└── sdkconfig                      # ESP-IDF configuration
```

## Core Components

### 1. Application Base Class (`apps/app.h`)

All apps inherit from `APP_BASE`:

```cpp
class APP_BASE {
protected:
    std::string _app_name;
    void* _user_data;        // Pointer to HAL
    bool _allow_bg_running;
    bool _going_destroy;

public:
    // Lifecycle methods
    virtual void onSetup() {}
    virtual void onCreate() {}
    virtual void onRunning() {}
    virtual void onDestroy() {}
    
    // GUI access
    virtual GUI_Base* getGui() { return nullptr; }
};
```

### 2. HAL (Hardware Abstraction Layer)

Central hardware interface providing:
- Display driver and canvas management
- Input handling (encoder + touch)
- System services (RTC, NVS storage)

Key HAL components:
- `display`: M5GFX display driver
- `canvas`: LGFX_Sprite drawing buffer  
- `encoder`: Rotary encoder with button
- `tp`: Touch panel controller
- `nvs`: Settings storage
- `rtc`: Time keeping

### 3. GUI Base System (`apps/utilities/gui_base/`)

Provides common UI elements:
- `GUI_Base`: Base GUI class with lifecycle
- `AppEventButton_t`: Touch/encoder button handling
- `smooth_menu`: Circular menu animations

## Application Flow

### 1. Launcher Application Flow

```
┌─────────────────┐
│ Launcher::onCreate │
└────────┬────────┘
         ▼
┌─────────────────┐
│  _menu_init()   │ → Create SMOOTH_MENU instance
├─────────────────┤   Configure animations
│ _icon_list_init()│ → Load icon sprites
└────────┬────────┘   Set positions & colors
         ▼
┌─────────────────┐
│ onRunning Loop  │
└────────┬────────┘
         ▼
    ┌────┴────┐
    │ Input?  │──No──┐
    └────┬────┘      │
         │Yes        │
         ▼           │
┌─────────────────┐  │
│ Handle Input    │  │
├─────────────────┤  │
│ • Encoder rotation │
│ • Button press   │  │
│ • Touch input    │  │
└────────┬────────┘  │
         ▼           │
┌─────────────────┐  │
│ Update Menu     │  │
├─────────────────┤  │
│ • Animate selector │
│ • Update positions │
└────────┬────────┘  │
         ▼           │
┌─────────────────┐  │
│ Render Frame    │◄─┘
├─────────────────┤
│ • Clear canvas   │
│ • Draw icons     │
│ • Draw selector  │
│ • Draw labels    │
│ • Push to display│
└─────────────────┘
```

### 2. Project Selection & App Launch

When user selects an icon:

```cpp
void Launcher::_app_open_callback(uint8_t selectedNum) {
    // 1. Create ProjectTracker instance
    MOONCAKE::APP_BASE* app_ptr = new MOONCAKE::USER_APP::ProjectTracker;
    
    // 2. Set project info based on selection
    ((ProjectTracker*)app_ptr)->setProjectInfo(selectedNum + 1, "PROJECT " + std::to_string(selectedNum + 1));
    
    // 3. Initialize GUI if present
    if (app_ptr->getGui() != nullptr) {
        app_ptr->getGui()->setThemeColor(icon_color);
        app_ptr->getGui()->init(hal->canvas, &icon_sprite);
    }
    
    // 4. Run app lifecycle
    _simple_app_manager(app_ptr);
    
    // 5. Cleanup
    delete app_ptr;
}
```

## Hardware Abstraction Layer

### Display System (`hal_display.hpp`)

```cpp
void _display_init() {
    // Configure M5GFX for GC9A01 circular display
    _display.begin();
    _display.setBrightness(60);
    _display.setRotation(0);
    _display.setColorDepth(16);  // RGB565
}

void _canvas_update() {
    // Double buffering - draw to sprite, push to display
    _canvas->pushSprite(&_display, 0, 0);
}
```

### Input Handling

#### Encoder (`hal_encoder.hpp`)
```cpp
void _encoder_init() {
    // Setup ESP32Encoder library
    _encoder.attachSingleEdge(GPIO_NUM_40, GPIO_NUM_41);
    _encoder.btn.setPressedHandler(_encoder_button_pressed_callback);
}

// Rotation handling
if (_encoder.wasMoved()) {
    int16_t delta = _encoder.getDirection();
    // Update menu position
}
```

#### Touch Panel (`hal_tp.hpp`)
```cpp
void _tp_init() {
    // Configure FT3267 touch controller
    _tp.init(&Wire, 21, 22, 400000U);
}

// Touch detection
if (_tp.isTouched()) {
    _tp.update();
    auto touch = _tp.getTouchPointBuffer();
    // Process touch at (touch.x, touch.y)
}
```

### Non-Volatile Storage (`hal_nvs.hpp`)

Settings persistence:
```cpp
// Save settings
nvs_open("settings", NVS_READWRITE, &handle);
nvs_set_blob(handle, "wifi_ssid", ssid, strlen(ssid));
nvs_set_blob(handle, "toggl_token", token, strlen(token));
nvs_commit(handle);

// Load settings
size_t length = sizeof(buffer);
nvs_get_blob(handle, "wifi_ssid", buffer, &length);
```

## Launcher System

### Menu Rendering (`launcher_render_callback.hpp`)

The launcher uses a callback-based rendering system:

```cpp
struct LauncherRender_CB_t : public SMOOTH_MENU::SimpleMenuCallback_t {
    void renderCallback(menuItemList, selector, camera) override {
        // 1. Clear screen
        _canvas->fillScreen(THEME_COLOR_BG);
        
        // 2. Draw selector circle
        _canvas->fillSmoothCircle(selector.x, selector.y, SELECTOR_RADIUS, SELECTOR_COLOR);
        
        // 3. Draw icons
        for (int i = 0; i < icon_list.size(); i++) {
            // Calculate icon position
            x = (menuItemList[i]->x - 120) * icon_r / 120 + 120;
            y = (menuItemList[i]->y - 120) * icon_r / 120 + 120;
            
            // Draw colored background circle
            _canvas->fillSmoothCircle(x, y, radius, icon_color);
            
            // Draw icon sprite
            icon_sprite_list[i].pushRotateZoom(_canvas, x, y, 0, scale, scale);
        }
        
        // 4. Draw text labels
        _canvas->drawCenterString(icon_tag_up, text_x, text_y + OFFSET_UP);
        _canvas->drawCenterString(icon_tag_down, text_x, text_y + OFFSET_DOWN);
    }
};
```

### Animation System

SMOOTH_MENU provides animated transitions:
- Selector movement with overshoot easing
- Configurable animation times (300ms default)
- Circular wrapping for continuous scrolling

## Project Tracker App

### Application Structure

```
app_project_tracker/
├── app_project_tracker.h/cpp    # Main app logic
├── toggl_api.h/cpp             # API integration
└── gui/
    ├── gui_project_tracker.h/cpp     # GUI controller
    ├── _page_startup.hpp            # Startup screen
    ├── _page_time_tracker.hpp       # Main timer screen
    ├── _page_wifi_scan.hpp          # WiFi setup
    └── _page_settings.hpp           # Settings menu
```

### State Machine

```
          ┌─────────────┐
          │   Startup   │
          └──────┬──────┘
                 │
         Has     ▼    No
      ┌──────────────────┐
      │ WiFi Configured? │
      └────┬────────┬────┘
           │        │
      Yes  │        │ No
           ▼        ▼
    ┌──────────┐ ┌──────────┐
    │ Connect  │ │WiFi Scan │
    │  WiFi    │ │  Page    │
    └────┬─────┘ └────┬─────┘
         │            │
         ▼            │
    ┌──────────┐      │
    │  Check   │      │
    │  Toggl   │      │
    │  Token   │      │
    └────┬─────┘      │
         │            │
    Has  ▼   No       │
    ┌──────────┐      │
    │Token OK? │──────┘
    └────┬─────┘
         │Yes
         ▼
    ┌──────────┐
    │  Timer   │
    │  Screen  │
    └──────────┘
```

### Toggl API Integration (`toggl_api.cpp`)

```cpp
class TogglAPI {
    // Core API methods
    bool startTimer(int project_id, const String& description);
    bool stopTimer();
    String getCurrentTimer();
    
    // HTTP request handling
    String sendRequest(const String& endpoint, const String& method, const String& payload);
    
    // Authentication
    void setApiToken(const String& token);
};

// Example API call
bool TogglAPI::startTimer(int project_id, const String& description) {
    // 1. Build JSON payload
    StaticJsonDocument<256> doc;
    doc["description"] = description;
    doc["pid"] = project_id;
    doc["created_with"] = "m5dial";
    
    // 2. Send POST request
    String response = sendRequest("/time_entries/start", "POST", payload);
    
    // 3. Parse response
    return parseResponse(response);
}
```

### GUI Pages

#### Timer Screen (`_page_time_tracker.hpp`)
Main interface showing:
- Current project name
- Timer status (running/stopped)
- Elapsed time display
- Start/Stop button

```cpp
void _page_time_tracker() {
    // 1. Check current timer status
    if (_toggl_has_running_timer()) {
        _render_stop_button();
        _update_elapsed_time();
    } else {
        _render_start_button();
    }
    
    // 2. Handle button press
    if (_key_home.wasPressed()) {
        if (timer_running) {
            _toggl_stop_timer();
        } else {
            _toggl_start_timer(_data.project_id);
        }
    }
}
```

## Memory Management

### Heap Usage Monitoring
```cpp
// Before app launch
size_t mem_before = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);

// Run app...

// After app cleanup
if (heap_caps_get_free_size(MALLOC_CAP_INTERNAL) < mem_before) {
    ESP_LOGE(TAG, "Memory leak: %d bytes", 
             mem_before - heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
}
```

### Resource Lifecycle
1. **Sprites**: Created once during init, reused
2. **Apps**: Created on selection, deleted after use
3. **Strings**: Careful with std::string in callbacks
4. **Network**: HTTPClient opened/closed per request

## Build System

### CMake Configuration (`CMakeLists.txt`)
```cmake
# HAL sources
file(GLOB_RECURSE HAL_SRCS hal/*.cpp)

# App sources  
file(GLOB_RECURSE APP_SRCS
    apps/launcher/*.cpp
    apps/app_project_tracker/*.cpp
    apps/utilities/gui_base/*.cpp
    apps/utilities/smooth_menu/src/*.cpp
)

# Register component
idf_component_register(
    SRCS "main.cpp" ${HAL_SRCS} ${APP_SRCS}
    INCLUDE_DIRS "." ${HAL_INCS} ${APP_INCS}
    REQUIRES esp_wifi nvs_flash esp_http_client LovyanGFX ...
)
```

### Build Process
```bash
# Configure
idf.py set-target esp32s3

# Build
idf.py build

# Flash
idf.py -p /dev/ttyUSB0 flash

# Monitor
idf.py -p /dev/ttyUSB0 monitor
```

## Performance Considerations

### Frame Rate
- Target: 60 FPS (16.6ms per frame)
- Canvas update: ~5-10ms
- Menu animation: 300ms transitions

### Memory Usage
- Free heap: ~100KB after init
- Each app instance: ~10-20KB
- Sprite buffers: ~115KB (240x240x2)

### Power Management
- Display brightness: 60/255 default
- WiFi: Connected only when needed
- Deep sleep: Not implemented (always on)

## Error Handling

### Network Errors
```cpp
// WiFi connection timeout
if (WiFi.status() != WL_CONNECTED && millis() > timeout) {
    _show_error("WiFi connection failed");
    _go_to_wifi_scan_page();
}

// API request failures
if (http_code != 200) {
    _show_error("API Error: " + String(http_code));
    return false;
}
```

### Storage Errors
```cpp
// NVS initialization
esp_err_t err = nvs_flash_init();
if (err == ESP_ERR_NVS_NO_FREE_PAGES) {
    nvs_flash_erase();
    nvs_flash_init();
}
```

## Debug Output

Enable debug logs:
```cpp
// In app headers
#define DEBUG 1

// Log macros
#if DEBUG
    #define _log(fmt, ...) ESP_LOGI(_tag, fmt, ##__VA_ARGS__)
#else
    #define _log(...)
#endif

// Usage
_log("Timer started: Project %d", project_id);
```

Monitor output:
```
I (1234) launcher: onCreate
I (2345) launcher: selected 3
I (3456) ProjectTracker: Starting timer for project 4
I (4567) TogglAPI: Response: {"data":{"id":123456}}
```