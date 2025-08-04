/**
 * @file config.h
 * @author Project Tracker Configuration
 * @brief Configuration settings for WiFi and Toggl integration
 * @version 0.1
 * @date 2024-01-01
 * 
 * @copyright Copyright (c) 2024
 * 
 */
#pragma once

// WiFi Configuration
// Replace with your WiFi credentials
#define WIFI_SSID "SSID"
#define WIFI_PASSWORD "WIFI_PASSWORD"

// Toggl Track Configuration
// Get your API token from: https://track.toggl.com/profile
#define TOGGL_API_TOKEN "TOGGL_API_TOKEN"

// REQUIRED: Toggl Workspace ID - Get from https://track.toggl.com/timer
// You can find this in the URL when you're in your workspace or from API
#define TOGGL_WORKSPACE_ID 12345678

// Project mapping (optional - maps M5Dial project numbers to Toggl project IDs)
// Set to 0 to create time entries without specific projects
#define TOGGL_PROJECT_1_ID 0
#define TOGGL_PROJECT_2_ID 0
#define TOGGL_PROJECT_3_ID 0
#define TOGGL_PROJECT_4_ID 0
#define TOGGL_PROJECT_5_ID 0
#define TOGGL_PROJECT_6_ID 0
#define TOGGL_PROJECT_7_ID 0
#define TOGGL_PROJECT_8_ID 0
