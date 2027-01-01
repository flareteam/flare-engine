/*
Copyright © 2016 Justin Jacobs

This file is part of FLARE.

FLARE is free software: you can redistribute it and/or modify it under the terms
of the GNU General Public License as published by the Free Software Foundation,
either version 3 of the License, or (at your option) any later version.

FLARE is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
PARTICULAR PURPOSE.  See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License along with
FLARE.  If not, see http://www.gnu.org/licenses/
*/

#ifdef PLATFORM_CPP_INCLUDE
#ifndef PLATFORM_CPP
#define PLATFORM_CPP

#include "Platform.h"
#include "Settings.h"
#include "Utils.h"
#include "UtilsFileSystem.h"

#include <stdlib.h>

#include <direct.h>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

Platform platform;

Platform::Platform()
	: has_exit_button(true)
	, is_mobile_device(false)
	, force_hardware_cursor(false)
	, has_lock_file(true)
	, needs_alt_escape_key(false)
	, fullscreen_bypass(false)
	, config_menu_type(CONFIG_MENU_TYPE_DESKTOP)
	, default_renderer("")
	, config_video(Platform::Video::COUNT, true)
	, config_audio(Platform::Audio::COUNT, true)
	, config_game(Platform::Game::COUNT, true)
	, config_interface(Platform::Interface::COUNT, true)
	, config_input(Platform::Input::COUNT, true)
	, config_misc(Platform::Misc::COUNT, true) {
}

Platform::~Platform() {
}

void Platform::setPaths() {
	// handle Windows-specific path options
	if (getenv("APPDATA") != NULL) {
		settings->path_conf = settings->path_user = std::string(getenv("APPDATA")) + "\\flare";
		Filesystem::createDir(settings->path_conf);
		Filesystem::createDir(settings->path_user);

		settings->path_conf += "\\config";
		settings->path_user += "\\userdata";
		Filesystem::createDir(settings->path_conf);
		Filesystem::createDir(settings->path_user);
	}
	else {
		settings->path_conf = "config";
		settings->path_user = "userdata";
		Filesystem::createDir(settings->path_conf);
		Filesystem::createDir(settings->path_user);
	}

	Filesystem::createDir(settings->path_user + "\\mods");
	Filesystem::createDir(settings->path_user + "\\saves");

	settings->path_data = "";
	if (Filesystem::pathExists(settings->custom_path_data)) settings->path_data = settings->custom_path_data;
	else if (!settings->custom_path_data.empty()) {
		Utils::logError("Platform: Could not find specified game data directory.");
		settings->custom_path_data = "";
	}

	settings->path_conf = settings->path_conf + "/";
	settings->path_user = settings->path_user + "/";
}

bool Platform::dirCreate(const std::string& path) {
	if (_mkdir(path.c_str()) != 0) {
		std::string error_msg = "Platform::dirCreate (" + path + ")";
		perror(error_msg.c_str());
		return false;
	}
	return true;
}

int Platform::getProcessID() {
	return static_cast<int>(GetCurrentProcessId());
}

bool Platform::isProcessRunning(int pid) {
	HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, static_cast<DWORD>(pid));
	if (process == NULL) {
		// access denied means the process exists, but we can't open it
		return (GetLastError() == ERROR_ACCESS_DENIED);
	}

	bool is_running = (WaitForSingleObject(process, 0) == WAIT_TIMEOUT);
	CloseHandle(process);
	return is_running;
}

bool Platform::dirRemove(const std::string& path) {
	if (_rmdir(path.c_str()) != 0) {
		std::string error_msg = "Platform::dirRemove (" + path + ")";
		perror(error_msg.c_str());
		return false;
	}
	return true;
}

// unused
void Platform::FSInit() {}
bool Platform::FSCheckReady() { return true; }
void Platform::FSCommit() {}
void Platform::setScreenSize() {}
void Platform::setFullscreen(bool) {}
void Platform::setExitEventFilter() {}


#endif // PLATFORM_CPP
#endif // PLATFORM_CPP_INCLUDE
