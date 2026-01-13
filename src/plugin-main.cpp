/*
 * Scene Cleaner Plugin for OBS Studio
 * Copyright (C) 2026
 *
 * This plugin provides a visual interface to manage sources across scenes.
 */

#include <obs-module.h>
#include <obs-frontend-api.h>
#include <QAction>
#include <QMainWindow>

#include "window-scene-cleaner.hpp"

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("scene-cleaner", "en-US")

static SceneCleanerWindow *sceneCleanerWindow = nullptr;

const char *obs_module_name(void)
{
    return "Scene Cleaner";
}

const char *obs_module_description(void)
{
    return "Visual source-to-scene mapping tool for easy source management.";
}

static void OpenSceneCleaner()
{
    if (!sceneCleanerWindow) {
        QMainWindow *mainWindow = (QMainWindow *)obs_frontend_get_main_window();
        sceneCleanerWindow = new SceneCleanerWindow(mainWindow);
    }
    sceneCleanerWindow->RefreshAndShow();
}

static void OnFrontendEvent(enum obs_frontend_event event, void *private_data)
{
    (void)private_data;
    
    if (event == OBS_FRONTEND_EVENT_EXIT) {
        // Clean up window before OBS exits to prevent crash
        if (sceneCleanerWindow) {
            sceneCleanerWindow->close();
            sceneCleanerWindow->deleteLater();
            sceneCleanerWindow = nullptr;
        }
    }
}

bool obs_module_load(void)
{
    // Create the menu action using the new OBS 32 API
    QAction *action = (QAction *)obs_frontend_add_tools_menu_qaction("Scene Cleaner");
    
    // Connect the action to open our window
    QObject::connect(action, &QAction::triggered, OpenSceneCleaner);
    
    // Register for frontend events to handle cleanup
    obs_frontend_add_event_callback(OnFrontendEvent, nullptr);

    return true;
}

void obs_module_unload(void)
{
    obs_frontend_remove_event_callback(OnFrontendEvent, nullptr);
    
    // Window should already be cleaned up by OnFrontendEvent
    // but just in case, clean up here too
    if (sceneCleanerWindow) {
        sceneCleanerWindow->close();
        delete sceneCleanerWindow;
        sceneCleanerWindow = nullptr;
    }
}
