/**
 * @file app_project_tracker.h
 * @author Modified for Project Tracking
 * @brief Simple project time tracker with Toggl integration
 * @version 0.1
 * @date 2024-01-01
 * 
 * @copyright Copyright (c) 2024
 * 
 */
#pragma once
#include "../app.h"
#include "../../hal/hal.h"
#include "../utilities/gui_base/gui_base.h"
#include <ctime>

namespace MOONCAKE
{
    namespace USER_APP
    {
        namespace PROJECT_TRACKER
        {
            struct Data_t
            {
                HAL::HAL* hal = nullptr;
                
                // Project info
                int project_id = 0;
                std::string project_name = "";
                
                // Timer state
                bool is_tracking = false;
                uint32_t start_time = 0;
                uint32_t elapsed_time = 0;
                uint32_t last_update = 0;
                
                // Toggl integration
                std::string toggl_api_token = "";
                int toggl_project_id = 0;
                int64_t toggl_time_entry_id = 0;
                bool wifi_connected = false;
            };
        }

        class ProjectTracker : public APP_BASE
        {
            private:
                const char* _tag = "project_tracker";
                PROJECT_TRACKER::Data_t _data;
                
                void _init_project(int project_id, const std::string& project_name);
                void _start_tracking();
                void _stop_tracking();
                void _update_timer();
                void _render_timer_display();
                
                // Toggl API functions
                bool _connect_wifi();
                bool _start_toggl_timer();
                bool _stop_toggl_timer();
                std::string _format_time(uint32_t seconds);

            public:
                ProjectTracker() = default;
                ~ProjectTracker() = default;

                void setProjectInfo(int project_id, const std::string& project_name);
                void setWiFiStatus(bool connected); // Public method to update WiFi status
                bool _perform_start_request();  // Public for task access
                bool _perform_stop_request();   // Public for task access

                /**
                 * @brief Lifecycle callbacks
                 */
                void onSetup() override;
                void onCreate() override;
                void onRunning() override;
                void onDestroy() override;
        };
    }
}
