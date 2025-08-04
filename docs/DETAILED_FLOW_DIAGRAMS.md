# M5Dial Detailed Flow Diagrams

## Complete System Flow

```mermaid
flowchart TD
    A[ESP32 Boot] --> B[app_main]
    B --> C[HAL::init]
    
    C --> D[Display Init]
    C --> E[Encoder Init]
    C --> F[Touch Init]
    C --> G[NVS Init]
    
    D --> H[Create Canvas Sprite]
    E --> I[Setup GPIO & Callbacks]
    F --> J[I2C Touch Controller]
    G --> K[Load Settings]
    
    H & I & J & K --> L[Launcher Creation]
    
    L --> M[launcher.onSetup]
    M --> N[launcher.onCreate]
    N --> O[_launcher_init]
    
    O --> P[_menu_init]
    O --> Q[_icon_list_init]
    
    P --> R[Create SMOOTH_MENU]
    Q --> S[Load Icon Sprites]
    
    R & S --> T[Main Loop]
    
    T --> U{Input Event?}
    U -->|Yes| V[Process Input]
    U -->|No| W[Update Animations]
    
    V --> X{Input Type?}
    X -->|Encoder| Y[Rotate Menu]
    X -->|Button| Z[Select Item]
    X -->|Touch| AA[Check Touch Area]
    
    Y & AA --> W
    Z --> AB[Launch App]
    
    W --> AC[Render Frame]
    AC --> AD[Push to Display]
    AD --> T
    
    AB --> AE[Create ProjectTracker]
    AE --> AF[Run App Loop]
    AF --> AG[Destroy App]
    AG --> T
```

## Input Processing Flow

```mermaid
flowchart LR
    subgraph "Hardware Layer"
        A1[Rotary Encoder GPIO 40/41]
        A2[Touch Controller I2C]
        A3[Button GPIO]
    end
    
    subgraph "HAL Layer"
        B1[ESP32Encoder Library]
        B2[FT3267 Driver]
        B3[GPIO Interrupt]
        
        A1 --> B1
        A2 --> B2
        A3 --> B3
    end
    
    subgraph "Processing"
        C1[encoder.wasMoved]
        C2[tp.isTouched]
        C3[btn.wasPressed]
        
        B1 --> C1
        B2 --> C2
        B3 --> C3
    end
    
    subgraph "Application"
        D1[Menu Navigation]
        D2[Touch Zones]
        D3[Action Trigger]
        
        C1 --> D1
        C2 --> D2
        C3 --> D3
    end
```

## Rendering Pipeline

```mermaid
flowchart TD
    A[Frame Start] --> B[Menu Update]
    B --> C[Calculate Positions]
    C --> D[Clear Canvas]
    
    D --> E[For Each Icon]
    E --> F{Is Selected?}
    
    F -->|Yes| G[Draw Large Circle]
    F -->|No| H[Draw Normal Circle]
    
    G --> I[Draw Icon 1.1x]
    H --> J[Draw Icon 1.0x]
    
    I & J --> K{More Icons?}
    K -->|Yes| E
    K -->|No| L[Draw Selector]
    
    L --> M[Draw Text Labels]
    M --> N[Push Sprite to Display]
    N --> O[Frame Complete]
```

## Project Tracker State Machine

```mermaid
stateDiagram-v2
    [*] --> Startup
    
    Startup --> CheckWiFi
    
    CheckWiFi --> WiFiScan: No Credentials
    CheckWiFi --> ConnectWiFi: Has Credentials
    
    WiFiScan --> SaveCredentials: User Selects Network
    SaveCredentials --> ConnectWiFi
    
    ConnectWiFi --> CheckToken: Connected
    ConnectWiFi --> WiFiScan: Failed
    
    CheckToken --> Settings: No Token
    CheckToken --> LoadProject: Has Token
    
    Settings --> SaveToken: User Enters Token
    SaveToken --> LoadProject
    
    LoadProject --> TimerScreen
    
    TimerScreen --> Running: Start Timer
    Running --> TimerScreen: Stop Timer
    
    TimerScreen --> Settings: Settings Button
    Settings --> TimerScreen: Back
    
    TimerScreen --> [*]: Exit App
```

## Memory Layout

```
┌─────────────────────────────┐ 0x3FC00000
│      Internal SRAM          │
├─────────────────────────────┤
│    Static Variables         │
│    - HAL instance           │
│    - Global configs         │
├─────────────────────────────┤
│      Heap Memory            │
│    - Canvas sprite (115KB)  │
│    - Icon sprites (28KB)    │
│    - Menu system (5KB)      │
│    - App instances          │
│    - String buffers         │
├─────────────────────────────┤
│       FreeRTOS              │
│    - Task stacks            │
│    - Queue buffers          │
├─────────────────────────────┤
│    Network Buffers          │
│    - WiFi (32KB)            │
│    - HTTPS (16KB)           │
├─────────────────────────────┤
│    Available Heap           │
│    (~100KB)                 │
└─────────────────────────────┘ 0x3FCFFFFF
```

## Network Request Flow

```mermaid
sequenceDiagram
    participant App as ProjectTracker
    participant API as TogglAPI
    participant WiFi as WiFi Stack
    participant HTTPS as HTTPS Client
    participant Server as Toggl Server
    
    App->>API: startTimer(project_id)
    API->>API: Build JSON payload
    API->>WiFi: Check connection
    
    alt WiFi Connected
        API->>HTTPS: Create client
        HTTPS->>HTTPS: Set headers
        HTTPS->>Server: POST /time_entries/start
        Server-->>HTTPS: 200 OK + JSON
        HTTPS-->>API: Response string
        API->>API: Parse JSON
        API-->>App: Success
    else WiFi Disconnected
        API-->>App: Error
    end
```

## Touch Input Processing

```mermaid
flowchart TD
    A[Touch Detected] --> B[Get Coordinates]
    B --> C{In Center Circle?}
    
    C -->|No| D[Ignore Touch]
    C -->|Yes| E[Calculate Distance]
    
    E --> F{Distance < 50px?}
    F -->|No| D
    F -->|Yes| G[Trigger Button Press]
    
    G --> H[Visual Feedback]
    H --> I[Wait for Release]
    I --> J[Execute Action]
```

## App Lifecycle Sequence

```mermaid
sequenceDiagram
    participant Launcher
    participant AppManager as _simple_app_manager
    participant App as ProjectTracker
    participant GUI as GUI System
    participant HAL
    
    Launcher->>App: new ProjectTracker()
    Launcher->>App: setProjectInfo(id, name)
    Launcher->>App: setUserData(hal)
    
    Launcher->>AppManager: _simple_app_manager(app)
    
    AppManager->>App: onSetup()
    App->>App: Initialize members
    
    AppManager->>App: onCreate()
    App->>GUI: Create GUI pages
    App->>HAL: Request resources
    
    loop Main Loop
        AppManager->>App: onRunning()
        App->>GUI: Update current page
        App->>HAL: Check inputs
        App->>App: Process logic
        
        App-->>AppManager: isGoingDestroy()?
    end
    
    AppManager->>App: onDestroy()
    App->>GUI: Cleanup resources
    App->>HAL: Release resources
    
    AppManager-->>Launcher: Return
    Launcher->>App: delete
```

## Build Dependencies

```mermaid
graph TD
    A[main.cpp] --> B[HAL]
    A --> C[Launcher]
    
    B --> D[LovyanGFX]
    B --> E[ESP32Encoder]
    B --> F[ESP-IDF Components]
    
    C --> G[SMOOTH_MENU]
    C --> H[GUI_Base]
    C --> I[ProjectTracker]
    
    I --> J[TogglAPI]
    I --> H
    
    J --> K[ArduinoJson]
    J --> L[esp_http_client]
    
    G --> D
    H --> D
    
    F --> M[nvs_flash]
    F --> N[esp_wifi]
    F --> O[freertos]
```

## Event Flow Example: Starting a Timer

```mermaid
sequenceDiagram
    participant User
    participant Encoder as Rotary Encoder
    participant Launcher
    participant Menu as SMOOTH_MENU
    participant App as ProjectTracker
    participant API as TogglAPI
    participant Display
    
    User->>Encoder: Rotate to Project 3
    Encoder->>Launcher: wasMoved() = true
    Launcher->>Menu: goNext()
    Menu->>Menu: Animate selector
    Menu->>Display: Update position
    
    User->>Encoder: Press button
    Encoder->>Launcher: wasPressed() = true
    Launcher->>Launcher: _app_open_callback(3)
    
    Launcher->>App: new ProjectTracker()
    Launcher->>App: setProjectInfo(3, "PROJECT 3")
    
    note over Launcher,App: App lifecycle starts
    
    App->>Display: Show timer screen
    User->>Encoder: Press to start
    App->>API: startTimer(3, "PROJECT 3")
    API->>API: HTTP POST to Toggl
    API-->>App: Timer ID
    App->>Display: Show "Running"
```

## NVS Storage Structure

```
NVS Namespace: "settings"
│
├── "wifi_ssid"     (blob) → WiFi network name
├── "wifi_pass"     (blob) → WiFi password  
├── "toggl_token"   (blob) → API token
├── "brightness"    (u8)   → Display brightness
└── "project_names" (blob) → Custom project names (future)

NVS Namespace: "system"
│
├── "boot_count"    (u32)  → Number of boots
└── "last_project"  (u8)   → Last selected project
```

## Error Recovery Flows

```mermaid
flowchart TD
    A[WiFi Connection Error] --> B{Retry < 3?}
    B -->|Yes| C[Wait 1s]
    C --> D[Try Connect]
    D --> E{Success?}
    E -->|No| B
    E -->|Yes| F[Continue]
    B -->|No| G[Show WiFi Scan]
    
    H[API Request Error] --> I{HTTP Code}
    I -->|401| J[Clear Token]
    J --> K[Show Settings]
    I -->|Network Error| L[Check WiFi]
    L --> A
    I -->|Server Error| M[Show Error]
    M --> N[Retry Button]
```