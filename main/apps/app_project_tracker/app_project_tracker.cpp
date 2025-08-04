/**
 * @file app_project_tracker.cpp
 * @author Modified for Project Tracking with HTTPS fixes
 * @brief Simple project time tracker with Toggl integration - Fixed version
 * @version 0.2
 * @date 2024-01-01
 * 
 * @copyright Copyright (c) 2024
 * 
 */
#include "app_project_tracker.h"
#include "config.h"
#include "../common_define.h"
#include <esp_wifi.h>
#include <esp_http_client.h>
#include <nvs_flash.h>
#include <esp_netif.h>
#include <esp_event.h>
#include <esp_tls.h>
#include <esp_crt_bundle.h>
#include <mbedtls/base64.h>
#include <ctime>
#include <string>
#include <cstring>
#include <inttypes.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_heap_caps.h>
#include <esp_sntp.h>

using namespace MOONCAKE::USER_APP;

static const char* TAG = "ProjectTracker";

// Global buffer for collecting response data in event handler
static char* global_response_buffer = NULL;
static int global_response_length = 0;
static int global_response_capacity = 0;

// Forward declarations for helper functions
static bool set_toggl_auth_header(esp_http_client_handle_t client, const char* api_token);
static bool check_heap_before_https(const char* operation);
static char* read_http_response(esp_http_client_handle_t client, size_t max_size);
static int64_t parse_toggl_time_entry_id(const char* response);
static esp_err_t http_event_handler(esp_http_client_event_t *evt);

void ProjectTracker::setProjectInfo(int project_id, const std::string& project_name)
{
    _data.project_id = project_id;
    _data.project_name = project_name;
}

void ProjectTracker::setWiFiStatus(bool connected)
{
    bool was_connected = _data.wifi_connected;
    _data.wifi_connected = connected;

    // If WiFi just connected and we're tracking, start Toggl timer
    if (connected && !was_connected && _data.is_tracking && _data.toggl_time_entry_id == 0)
    {
        _log("WiFi connected - will start Toggl timer after delay");
        // Add a small delay to let WiFi stack settle
        vTaskDelay(pdMS_TO_TICKS(500));
        _start_toggl_timer();
    }
}

void ProjectTracker::onSetup()
{
    setAppName("ProjectTracker");
    setAllowBgRunning(false);
    
    _data.hal = (HAL::HAL*)getUserData();
    
    // Initialize Toggl settings from config
    _data.toggl_api_token = TOGGL_API_TOKEN;
    _data.toggl_project_id = 0; // Will be mapped from project_id
}

void ProjectTracker::onCreate()
{
    _log("onCreate - Project: %s", _data.project_name.c_str());
    
    // Print initial memory stats
    ESP_LOGI(TAG, "Initial free heap: %d, largest block: %d", 
             esp_get_free_heap_size(), 
             heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT));
    
    // Connect to WiFi for Toggl integration
    _connect_wifi();
    
    // Start tracking immediately
    _start_tracking();
}

void ProjectTracker::onRunning()
{
    // Check for button press to stop tracking and return to launcher
    if (!_data.hal->encoder.btn.read())
    {
        // Hold until button release
        while (!_data.hal->encoder.btn.read())
            vTaskDelay(pdMS_TO_TICKS(50));
        
        // Stop tracking and return to launcher
        _stop_tracking();
        destroyApp();
        return;
    }
    
    // Update timer display every second
    if (_data.is_tracking && (millis() - _data.last_update) >= 1000)
    {
        _update_timer();
        _render_timer_display();
        _data.last_update = millis();
    }

    // Small delay to prevent task watchdog and yield CPU
    vTaskDelay(pdMS_TO_TICKS(10));
}

void ProjectTracker::onDestroy()
{
    _log("onDestroy");
    if (_data.is_tracking)
    {
        _stop_tracking();
    }
    
    // Give time for any HTTP tasks to complete
    vTaskDelay(pdMS_TO_TICKS(100));
    
    // Reset all data to prevent memory leaks
    _data.wifi_connected = false;
    _data.toggl_time_entry_id = 0;
    _data.is_tracking = false;
    _data.project_name.clear();
    _data.toggl_api_token.clear();
    
    _log("ProjectTracker destroyed");
}

void ProjectTracker::_start_tracking()
{
    _log("Starting tracking for project: %s", _data.project_name.c_str());
    
    _data.is_tracking = true;
    _data.start_time = millis() / 1000; // Convert to seconds
    _data.elapsed_time = 0;
    _data.last_update = millis();
    
    // Start Toggl timer
    if (_data.wifi_connected)
    {
        _log("WiFi connected - starting Toggl timer");
        _start_toggl_timer();
    }
    else
    {
        _log("WiFi not connected yet - will start Toggl timer when connected");
    }
    
    _render_timer_display();
}

void ProjectTracker::_stop_tracking()
{
    if (!_data.is_tracking) return;
    
    _log("Stopping tracking for project: %s", _data.project_name.c_str());
    
    _data.is_tracking = false;
    
    // Stop Toggl timer
    if (_data.wifi_connected && _data.toggl_time_entry_id > 0)
    {
        _stop_toggl_timer();
    }
    
    _log("Total time tracked: %s", _format_time(_data.elapsed_time).c_str());
}

void ProjectTracker::_update_timer()
{
    if (!_data.is_tracking) return;

    uint32_t current_time = millis() / 1000;
    _data.elapsed_time = current_time - _data.start_time;
}

void ProjectTracker::_render_timer_display()
{
    // Clear screen
    _data.hal->canvas->fillScreen(TFT_BLACK);

    // M5Dial screen is 240x240 circular display
    // Center coordinates
    int center_x = 120;
    int center_y = 120;

    // Project name at top (centered)
    _data.hal->canvas->setTextSize(1);
    _data.hal->canvas->setTextColor(TFT_WHITE, TFT_BLACK);
    _data.hal->canvas->setTextDatum(TC_DATUM); // Top Center
    _data.hal->canvas->drawString(_data.project_name.c_str(), center_x, 40);

    // Timer in center (large, centered)
    std::string time_str = _format_time(_data.elapsed_time);
    _data.hal->canvas->setTextSize(2);
    _data.hal->canvas->setTextColor(TFT_GREEN, TFT_BLACK);
    _data.hal->canvas->setTextDatum(MC_DATUM); // Middle Center
    _data.hal->canvas->drawString(time_str.c_str(), center_x, center_y);

    // Status below timer (centered)
    _data.hal->canvas->setTextSize(1);
    _data.hal->canvas->setTextColor(TFT_YELLOW, TFT_BLACK);
    _data.hal->canvas->setTextDatum(TC_DATUM); // Top Center
    if (_data.is_tracking)
    {
        _data.hal->canvas->drawString("TRACKING", center_x, center_y + 30);
    }
    else
    {
        _data.hal->canvas->drawString("STOPPED", center_x, center_y + 30);
    }

    // WiFi status (centered, above instructions)
    _data.hal->canvas->setTextSize(1);
    _data.hal->canvas->setTextDatum(TC_DATUM); // Top Center
    if (_data.wifi_connected)
    {
        _data.hal->canvas->setTextColor(TFT_GREEN, TFT_BLACK);
        if (_data.toggl_time_entry_id > 0) {
            _data.hal->canvas->drawString("Toggl: Connected", center_x, center_y - 50);
        } else {
            _data.hal->canvas->drawString("WiFi: Connected", center_x, center_y - 50);
        }
    }
    else
    {
        _data.hal->canvas->setTextColor(TFT_RED, TFT_BLACK);
        _data.hal->canvas->drawString("WiFi: Disconnected", center_x, center_y - 50);
    }

    // Instructions at bottom (centered)
    _data.hal->canvas->setTextSize(1);
    _data.hal->canvas->setTextColor(TFT_CYAN, TFT_BLACK);
    _data.hal->canvas->setTextDatum(BC_DATUM); // Bottom Center
    _data.hal->canvas->drawString("Click to stop", center_x, 200);

    // Update display
    _canvas_update();
}

std::string ProjectTracker::_format_time(uint32_t seconds)
{
    uint32_t hours = seconds / 3600;
    uint32_t minutes = (seconds % 3600) / 60;
    uint32_t secs = seconds % 60;

    char buffer[16];
    snprintf(buffer, sizeof(buffer), "%02lu:%02lu:%02lu", hours, minutes, secs);
    return std::string(buffer);
}

static void wifi_event_handler(void* arg, esp_event_base_t event_base,
                               int32_t event_id, void* event_data)
{
    ProjectTracker* tracker = (ProjectTracker*)arg;

    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        tracker->setWiFiStatus(false);
        esp_wifi_connect();
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(TAG, "Got IP: " IPSTR, IP2STR(&event->ip_info.ip));
        tracker->setWiFiStatus(true);
    }
}

bool ProjectTracker::_connect_wifi()
{
    // Initialize NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Initialize network interface (only if not already initialized)
    static bool netif_initialized = false;
    if (!netif_initialized) {
        ESP_ERROR_CHECK(esp_netif_init());

        // Check if event loop already exists
        esp_err_t err = esp_event_loop_create_default();
        if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
            ESP_ERROR_CHECK(err);
        }

        esp_netif_create_default_wifi_sta();
        netif_initialized = true;
    }

    // Initialize WiFi (only if not already initialized)
    static bool wifi_initialized = false;
    if (!wifi_initialized) {
        wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
        ESP_ERROR_CHECK(esp_wifi_init(&cfg));
        wifi_initialized = true;
    }

    // Register event handlers (check if already registered to avoid warnings)
    static ProjectTracker* registered_instance = nullptr;
    if (registered_instance != this) {
        if (registered_instance != nullptr) {
            // Unregister previous instance handlers
            esp_event_handler_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler);
            esp_event_handler_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler);
        }
        // Register new handlers
        esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, this);
        esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, this);
        registered_instance = this;
    }

    // Configure WiFi
    wifi_config_t wifi_config = {};
    strcpy((char*)wifi_config.sta.ssid, WIFI_SSID);
    strcpy((char*)wifi_config.sta.password, WIFI_PASSWORD);
    wifi_config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    
    // Disable power save for better HTTPS performance
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
    
    // Stop WiFi if already started, then restart (prevents connection issues)
    esp_wifi_stop();
    vTaskDelay(pdMS_TO_TICKS(100)); // Small delay
    ESP_ERROR_CHECK(esp_wifi_start());

    _log("WiFi connection initiated...");

    // Wait for connection with timeout
    int retry_count = 0;
    const int max_retries = 10; // 5 seconds total
    
    while (!_data.wifi_connected && retry_count < max_retries) {
        vTaskDelay(pdMS_TO_TICKS(500));
        retry_count++;
        _log("WiFi connecting... attempt %d/%d", retry_count, max_retries);
    }
    
    // Initialize SNTP for time synchronization (only once)
    static bool sntp_initialized = false;
    if (!sntp_initialized && _data.wifi_connected) {
        _log("Initializing SNTP for time sync...");
        esp_sntp_setoperatingmode(SNTP_OPMODE_POLL);
        esp_sntp_setservername(0, "pool.ntp.org");
        esp_sntp_set_sync_mode(SNTP_SYNC_MODE_IMMED);
        esp_sntp_init();
        sntp_initialized = true;
    }

    _log("WiFi connection: %s", _data.wifi_connected ? "Success" : "Failed");
    return _data.wifi_connected;
}

// Task function for HTTP requests (runs in separate task with larger stack)
static void http_start_task(void* param)
{
    ProjectTracker* tracker = (ProjectTracker*)param;
    tracker->_perform_start_request();
    vTaskDelete(NULL);
}


bool ProjectTracker::_start_toggl_timer()
{
    if (!_data.wifi_connected) {
        _log("Cannot start Toggl timer - WiFi not connected");
        return false;
    }

    _log("Starting Toggl timer for project: %s", _data.project_name.c_str());

    // Create task with larger stack for HTTP request
    xTaskCreate(http_start_task, "http_start", 12288, this, 5, NULL);
    return true;
}

bool ProjectTracker::_perform_start_request()
{
    // Check heap before HTTPS operation
    if (!check_heap_before_https("Start Toggl Timer")) {
        return false;
    }

    // Toggl API v9 - Start time entry (workspace-specific endpoint)
    char api_url[256];
    snprintf(api_url, sizeof(api_url), 
             "https://api.track.toggl.com/api/v9/workspaces/%d/time_entries", 
             TOGGL_WORKSPACE_ID);
    
    esp_http_client_config_t config = {};
    config.url = api_url;
    config.method = HTTP_METHOD_POST;
    config.timeout_ms = 10000;
    config.buffer_size = 512;      // Reduced buffer size
    config.buffer_size_tx = 512;   // Reduced buffer size
    config.disable_auto_redirect = true;
    config.transport_type = HTTP_TRANSPORT_OVER_SSL;
    config.use_global_ca_store = true;
    config.skip_cert_common_name_check = true;
    config.crt_bundle_attach = esp_crt_bundle_attach;
    config.event_handler = http_event_handler;

    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) {
        _log("Failed to initialize HTTP client");
        return false;
    }

    // Set headers
    esp_http_client_set_header(client, "Content-Type", "application/json");
    esp_http_client_set_header(client, "Accept", "application/json");
    esp_http_client_set_header(client, "User-Agent", "M5Dial-Tracker/1.0");

    // Set proper authorization header
    if (!set_toggl_auth_header(client, TOGGL_API_TOKEN)) {
        _log("Failed to set authorization header");
        esp_http_client_cleanup(client);
        return false;
    }

    // Create JSON payload - Toggl API v9 format
    // Get current time in ISO format (or use reasonable default if time not set)
    time_t now = time(NULL);
    char iso_time[32];
    
    // If system time is not set (still at epoch), use a reasonable default
    if (now < 1000000000) { // Less than Sept 2001 means time not synced
        strcpy(iso_time, "2024-08-01T12:00:00Z"); // Use reasonable default
        _log("System time not synced, using default timestamp");
    } else {
        struct tm* utc_tm = gmtime(&now);
        strftime(iso_time, sizeof(iso_time), "%Y-%m-%dT%H:%M:%SZ", utc_tm);
        _log("Using system time: %s", iso_time);
    }
    
    // Create JSON with required fields for Toggl API v9
    char json_data[256];
    snprintf(json_data, sizeof(json_data),
             "{\"workspace_id\":%d,\"start\":\"%s\",\"created_with\":\"M5Dial\",\"description\":\"%s\",\"duration\":-1}",
             TOGGL_WORKSPACE_ID, iso_time, _data.project_name.c_str());

    esp_http_client_set_post_field(client, json_data, strlen(json_data));

    _log("Sending JSON: %s", json_data);
    _log("Sending HTTPS request...");
    esp_err_t err = esp_http_client_perform(client);

    if (err == ESP_OK) {
        int status_code = esp_http_client_get_status_code(client);
        _log("Toggl API - Status: %d", status_code);
        
        if (status_code == 200 || status_code == 201) {
            // Read response
            char* response = read_http_response(client, 1024);
            if (response) {
                _log("Toggl API Response: %s", response);
                // Parse time entry ID from response
                _data.toggl_time_entry_id = parse_toggl_time_entry_id(response);
                free(response);
                
                if (_data.toggl_time_entry_id > 0) {
                    _log("Toggl timer started! ID: %" PRId64, _data.toggl_time_entry_id);
                } else {
                    _log("ERROR: Could not parse timer ID from response - stop will not work");
                    // Don't set fake ID - this will prevent stop attempts with wrong ID
                    esp_http_client_cleanup(client);
                    return false;
                }
            } else {
                _log("ERROR: No response received from Toggl API");
                esp_http_client_cleanup(client);
                return false;
            }
            esp_http_client_cleanup(client);
            return true;
        } else {
            _log("Toggl API error - Status: %d", status_code);
            // Read error response for debugging
            char* response = read_http_response(client, 512);
            if (response) {
                _log("Error response: %s", response);
                free(response);
            }
        }
    } else {
        _log("HTTPS request failed: %s", esp_err_to_name(err));
    }

    esp_http_client_cleanup(client);
    return false;
}

bool ProjectTracker::_stop_toggl_timer()
{
    if (!_data.wifi_connected || _data.toggl_time_entry_id == 0) {
        _log("Cannot stop Toggl timer - WiFi not connected or no active timer");
        return false;
    }

    _log("Stopping Toggl timer (ID: %" PRId64 ") - background task", _data.toggl_time_entry_id);

    // Create a fire-and-forget HTTP task for stop request
    // Store the ID to stop in a static variable since the object might be destroyed
    // IMPORTANT: Update static variable each time (don't initialize only once)
    static int64_t stop_timer_id;
    static int stop_workspace_id;
    static char stop_api_token[128];
    
    stop_timer_id = _data.toggl_time_entry_id;  // Update each time
    stop_workspace_id = TOGGL_WORKSPACE_ID;     // Update each time
    strncpy(stop_api_token, TOGGL_API_TOKEN, sizeof(stop_api_token) - 1);
    stop_api_token[sizeof(stop_api_token) - 1] = '\0';
    
    // Reset local ID immediately (don't wait for API)
    _data.toggl_time_entry_id = 0;
    
    // Create detached task that doesn't depend on this object
    xTaskCreate([](void* param) {
        ESP_LOGI("project_tracker", "Background stop task started for ID: %" PRId64, stop_timer_id);
        
        // Build URL
        char url[256];
        snprintf(url, sizeof(url), "https://api.track.toggl.com/api/v9/workspaces/%d/time_entries/%" PRId64 "/stop",
                 stop_workspace_id, stop_timer_id);
        
        ESP_LOGI("project_tracker", "Background stop: URL: %s", url);
        
        esp_http_client_config_t config = {};
        config.url = url;
        config.method = HTTP_METHOD_PATCH;
        config.timeout_ms = 10000;
        config.buffer_size = 512;
        config.buffer_size_tx = 512;
        config.transport_type = HTTP_TRANSPORT_OVER_SSL;
        config.skip_cert_common_name_check = true;
        config.crt_bundle_attach = esp_crt_bundle_attach;

        esp_http_client_handle_t client = esp_http_client_init(&config);
        if (!client) {
            ESP_LOGE("project_tracker", "Background stop: Failed to init HTTP client");
            vTaskDelete(NULL);
            return;
        }

        // Set headers
        esp_http_client_set_header(client, "Content-Type", "application/json");
        
        // Use same auth method as working start request
        // This requires copying the set_toggl_auth_header function logic
        char auth_str[256];
        snprintf(auth_str, sizeof(auth_str), "%s:api_token", stop_api_token);
        
        // Calculate Base64 output size
        size_t base64_len = 0;
        mbedtls_base64_encode(NULL, 0, &base64_len, (unsigned char*)auth_str, strlen(auth_str));
        
        // Allocate buffer for Base64 output
        char* base64_auth = (char*)malloc(base64_len + 1);
        if (!base64_auth) {
            ESP_LOGE("project_tracker", "Background stop: Failed to allocate auth memory");
            esp_http_client_cleanup(client);
            vTaskDelete(NULL);
            return;
        }
        
        // Perform Base64 encoding
        size_t output_len = 0;
        int ret = mbedtls_base64_encode((unsigned char*)base64_auth, base64_len + 1,
                                       &output_len, (unsigned char*)auth_str, strlen(auth_str));
        
        if (ret != 0) {
            ESP_LOGE("project_tracker", "Background stop: Base64 encoding failed: %d", ret);
            free(base64_auth);
            esp_http_client_cleanup(client);
            vTaskDelete(NULL);
            return;
        }
        
        // Create Authorization header - same format as start request
        char auth_header[512];
        snprintf(auth_header, sizeof(auth_header), "Basic %s", base64_auth);
        esp_http_client_set_header(client, "Authorization", auth_header);
        
        // Clean up sensitive data
        free(base64_auth);
        memset(auth_str, 0, sizeof(auth_str));
        memset(auth_header, 0, sizeof(auth_header));
        
        ESP_LOGI("project_tracker", "Background stop: Auth header set (same method as start)");

        ESP_LOGI("project_tracker", "Background stop: Sending request...");
        esp_err_t err = esp_http_client_perform(client);

        if (err == ESP_OK) {
            int status_code = esp_http_client_get_status_code(client);
            ESP_LOGI("project_tracker", "Background stop: Status %d", status_code);
            if (status_code == 200 || status_code == 201) {
                ESP_LOGI("project_tracker", "Background stop: Success");
            } else {
                ESP_LOGE("project_tracker", "Background stop: API error %d", status_code);
            }
        } else {
            ESP_LOGE("project_tracker", "Background stop: Request failed: %s", esp_err_to_name(err));
        }

        esp_http_client_cleanup(client);
        ESP_LOGI("project_tracker", "Background stop task completed");
        vTaskDelete(NULL);
    }, "stop_task", 12288, NULL, 5, NULL);
    
    _log("Stop request queued in background task");
    return true;
}

bool ProjectTracker::_perform_stop_request()
{
    // Check heap before HTTPS operation
    if (!check_heap_before_https("Stop Toggl Timer")) {
        return false;
    }

    // Toggl API v9 - Stop time entry (workspace-specific endpoint)
    char url[256];
    snprintf(url, sizeof(url), "https://api.track.toggl.com/api/v9/workspaces/%d/time_entries/%" PRId64 "/stop",
             TOGGL_WORKSPACE_ID, _data.toggl_time_entry_id);

    esp_http_client_config_t config = {};
    config.url = url;
    config.method = HTTP_METHOD_PATCH;
    config.timeout_ms = 10000;
    config.buffer_size = 512;
    config.buffer_size_tx = 512;
    config.disable_auto_redirect = true;
    config.transport_type = HTTP_TRANSPORT_OVER_SSL;
    config.use_global_ca_store = true;
    config.skip_cert_common_name_check = true;
    config.crt_bundle_attach = esp_crt_bundle_attach;
    config.event_handler = http_event_handler;

    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) {
        _log("Failed to initialize HTTP client");
        return false;
    }

    // Set headers
    esp_http_client_set_header(client, "Content-Type", "application/json");
    esp_http_client_set_header(client, "Accept", "application/json");

    // Set proper authorization header
    if (!set_toggl_auth_header(client, TOGGL_API_TOKEN)) {
        _log("Failed to set authorization header");
        esp_http_client_cleanup(client);
        return false;
    }

    _log("Sending stop request...");
    esp_err_t err = esp_http_client_perform(client);

    if (err == ESP_OK) {
        int status_code = esp_http_client_get_status_code(client);
        _log("Toggl Stop API - Status: %d", status_code);
        if (status_code == 200) {
            _log("Toggl timer stopped successfully");
            _data.toggl_time_entry_id = 0;
            esp_http_client_cleanup(client);
            return true;
        } else {
            _log("Toggl API error - Status: %d", status_code);
        }
    } else {
        _log("HTTPS request failed: %s", esp_err_to_name(err));
    }

    esp_http_client_cleanup(client);
    return false;
}

// Helper function implementations

static bool set_toggl_auth_header(esp_http_client_handle_t client, const char* api_token)
{
    // Check if API token is valid
    if (!api_token || strlen(api_token) == 0) {
        ESP_LOGE(TAG, "Invalid API token");
        return false;
    }
    
    // Create auth string: "api_token:api_token"
    char auth_str[256];
    int auth_len = snprintf(auth_str, sizeof(auth_str), "%s:api_token", api_token);
    
    if (auth_len < 0 || auth_len >= sizeof(auth_str)) {
        ESP_LOGE(TAG, "Auth string too long");
        return false;
    }
    
    // Calculate Base64 output size
    size_t base64_len = 0;
    mbedtls_base64_encode(NULL, 0, &base64_len, 
                         (unsigned char*)auth_str, auth_len);
    
    // Allocate buffer for Base64 output
    char* base64_auth = (char*)malloc(base64_len + 1);
    if (!base64_auth) {
        ESP_LOGE(TAG, "Failed to allocate memory for auth");
        return false;
    }
    
    // Perform Base64 encoding
    size_t output_len = 0;
    int ret = mbedtls_base64_encode((unsigned char*)base64_auth, base64_len + 1,
                                   &output_len, (unsigned char*)auth_str, auth_len);
    
    if (ret != 0) {
        ESP_LOGE(TAG, "Base64 encoding failed: %d", ret);
        free(base64_auth);
        return false;
    }
    
    // Create final Authorization header
    char auth_header[512];
    snprintf(auth_header, sizeof(auth_header), "Basic %s", base64_auth);
    
    // Set the header
    esp_err_t err = esp_http_client_set_header(client, "Authorization", auth_header);
    
    // Clean up
    free(base64_auth);
    
    // Clear sensitive data from stack
    memset(auth_str, 0, sizeof(auth_str));
    memset(auth_header, 0, sizeof(auth_header));
    
    return err == ESP_OK;
}

static bool check_heap_before_https(const char* operation)
{
    size_t free_heap = esp_get_free_heap_size();
    size_t largest_block = heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT);
    
    ESP_LOGI(TAG, "%s - Free heap: %d, Largest block: %d", 
             operation, free_heap, largest_block);
    
    // Need at least 40KB free heap for HTTPS (reduced from 50KB)
    if (free_heap < 40000) {
        ESP_LOGE(TAG, "Insufficient heap for HTTPS: %d bytes", free_heap);
        return false;
    }
    
    // Need at least 25KB contiguous block (reduced from 40KB)
    if (largest_block < 25000) {
        ESP_LOGE(TAG, "Insufficient contiguous heap: %d bytes", largest_block);
        return false;
    }
    
    return true;
}

static char* read_http_response(esp_http_client_handle_t client, size_t max_size)
{
    int content_length = esp_http_client_get_content_length(client);
    ESP_LOGI(TAG, "Content-Length header: %d", content_length);
    
    // First try to use the global buffer collected by event handler
    if (global_response_buffer && global_response_length > 0) {
        ESP_LOGI(TAG, "Using response data from event handler: %d bytes", global_response_length);
        
        // Create a copy to return (caller expects to free it)
        char* response_copy = (char*)malloc(global_response_length + 1);
        if (response_copy) {
            memcpy(response_copy, global_response_buffer, global_response_length);
            response_copy[global_response_length] = '\0';
            
            // Clean up global buffer
            free(global_response_buffer);
            global_response_buffer = NULL;
            global_response_length = 0;
            global_response_capacity = 0;
            
            return response_copy;
        }
    }
    
    // Fallback: try traditional esp_http_client_read method
    ESP_LOGI(TAG, "Fallback: trying esp_http_client_read method");
    
    if (content_length > (int)max_size) {
        ESP_LOGE(TAG, "Response too large: %d bytes", content_length);
        return NULL;
    }
    
    // Allocate buffer with size limit
    size_t buffer_size = (content_length > 0) ? content_length + 1 : 2048; // Increased default
    buffer_size = (buffer_size < max_size) ? buffer_size : max_size;
    
    char* buffer = (char*)malloc(buffer_size);
    if (!buffer) {
        ESP_LOGE(TAG, "Failed to allocate response buffer");
        return NULL;
    }
    
    int total_read = 0;
    int read_len;
    int retry_count = 0;
    const int max_retries = 50; // Increased retries for slower responses
    
    // Give the response time to arrive after HTTP_EVENT_ON_FINISH
    vTaskDelay(pdMS_TO_TICKS(100));
    
    while (total_read < (int)buffer_size - 1 && retry_count < max_retries) {
        read_len = esp_http_client_read(client, buffer + total_read, 
                                       buffer_size - total_read - 1);
        if (read_len < 0) {
            ESP_LOGE(TAG, "Read error: %d", read_len);
            break;
        }
        if (read_len == 0) {
            // No more data available, but let's retry with longer delays
            retry_count++;
            if (retry_count < 10) {
                vTaskDelay(pdMS_TO_TICKS(50)); // Longer delay for initial attempts
            } else {
                vTaskDelay(pdMS_TO_TICKS(10)); // Shorter delay for later attempts
            }
            continue;
        }
        
        total_read += read_len;
        retry_count = 0; // Reset retry count on successful read
        ESP_LOGI(TAG, "Read %d bytes, total: %d", read_len, total_read);
        
        // If we have some data and content-length is set, check if we're done
        if (content_length > 0 && total_read >= content_length) {
            ESP_LOGI(TAG, "Read complete: got expected %d bytes", content_length);
            break;
        }
    }
    
    buffer[total_read] = '\0';
    ESP_LOGI(TAG, "Total response bytes read: %d", total_read);
    
    if (total_read == 0) {
        ESP_LOGW(TAG, "Warning: No response data received via esp_http_client_read");
        free(buffer);
        return NULL;
    }
    
    return buffer;
}

static int64_t parse_toggl_time_entry_id(const char* response)
{
    if (!response) return 0;
    
    ESP_LOGI(TAG, "Parsing response for timer ID: %s", response);
    
    // Toggl API returns JSON like: {"id":123456789,"workspace_id":20182125,...}
    // Try multiple patterns to be robust
    const char* patterns[] = {
        "\"id\":",           // Standard JSON
        "\"id\" :",          // With space
        "'id':",             // Single quotes
        "id:",               // Without quotes (edge case)
    };
    
    for (int i = 0; i < 4; i++) {
        const char* id_start = strstr(response, patterns[i]);
        if (id_start) {
            id_start += strlen(patterns[i]);
            
            // Skip whitespace
            while (*id_start == ' ' || *id_start == '\t') id_start++;
            
            // Parse the number
            char* end_ptr;
            int64_t id = strtoll(id_start, &end_ptr, 10);
            
            if (id > 0) {
                ESP_LOGI(TAG, "Successfully parsed timer ID: %" PRId64, id);
                return id;
            }
        }
    }
    
    ESP_LOGW(TAG, "Could not parse timer ID from response");
    return 0;
}

static esp_err_t http_event_handler(esp_http_client_event_t *evt)
{
    switch(evt->event_id) {
        case HTTP_EVENT_ERROR:
            ESP_LOGE(TAG, "HTTP_EVENT_ERROR");
            break;
        case HTTP_EVENT_ON_CONNECTED:
            ESP_LOGI(TAG, "HTTP_EVENT_ON_CONNECTED");
            // Reset response buffer for new request
            if (global_response_buffer) {
                free(global_response_buffer);
                global_response_buffer = NULL;
            }
            global_response_length = 0;
            global_response_capacity = 0;
            break;
        case HTTP_EVENT_HEADERS_SENT:
            ESP_LOGD(TAG, "HTTP_EVENT_HEADERS_SENT");
            break;
        case HTTP_EVENT_ON_HEADER:
            ESP_LOGD(TAG, "HTTP_EVENT_ON_HEADER: %s = %s", 
                     evt->header_key, evt->header_value);
            break;
        case HTTP_EVENT_ON_DATA:
            ESP_LOGI(TAG, "HTTP_EVENT_ON_DATA, len=%d", evt->data_len);
            // Collect response data in global buffer
            if (evt->data_len > 0) {
                // Ensure buffer has enough capacity
                int needed_capacity = global_response_length + evt->data_len + 1;
                if (needed_capacity > global_response_capacity) {
                    global_response_capacity = needed_capacity + 512; // Extra space
                    global_response_buffer = (char*)realloc(global_response_buffer, global_response_capacity);
                    if (!global_response_buffer) {
                        ESP_LOGE(TAG, "Failed to allocate response buffer in event handler");
                        return ESP_FAIL;
                    }
                }
                // Copy data to buffer
                memcpy(global_response_buffer + global_response_length, evt->data, evt->data_len);
                global_response_length += evt->data_len;
                global_response_buffer[global_response_length] = '\0';
                ESP_LOGI(TAG, "Collected %d bytes, total: %d", evt->data_len, global_response_length);
            }
            break;
        case HTTP_EVENT_ON_FINISH:
            ESP_LOGI(TAG, "HTTP_EVENT_ON_FINISH, total collected: %d bytes", global_response_length);
            break;
        case HTTP_EVENT_DISCONNECTED:
            ESP_LOGI(TAG, "HTTP_EVENT_DISCONNECTED");
            break;
        case HTTP_EVENT_REDIRECT:
            ESP_LOGI(TAG, "HTTP_EVENT_REDIRECT");
            break;
    }
    return ESP_OK;
}