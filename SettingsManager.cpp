#include "SettingsManager.h"

void SettingsManager::InitSettingsManager()
{
	GetAllConfigFilePaths();
	if (debugMod) uevr::API::get()->log_info("%s", uevrConfigFilePath.c_str());
	if (debugMod) uevr::API::get()->log_info("%s", pluginConfigFilePath.c_str());
	FetchUevrSettings(false);
	FetchPluginSettings();
}

void SettingsManager::FetchUevrSettings(bool writeToPlugin)
{
	if (debugMod) uevr::API::get()->log_info("UpdateUevrSettings()");
	
	xAxisSensitivity = SettingsManager::GetFloatValueFromFile(uevrConfigFilePath, "VR_AimSpeed", 125.0f) * 10; //*10 because the base UEVR setting is too low as is 
	joystickDeadzone = SettingsManager::GetFloatValueFromFile(uevrConfigFilePath, "VR_JoystickDeadzone", 0.1f);
	uevr_DecoupledPitch = SettingsManager::GetBoolValueFromFile(uevrConfigFilePath, "VR_DecoupledPitch", true);
	uevr_LerpPitch = SettingsManager::GetBoolValueFromFile(uevrConfigFilePath, "VR_LerpCameraPitch", true);
	uevr_LerpRoll = SettingsManager::GetBoolValueFromFile(uevrConfigFilePath, "VR_LerpCameraRoll", true);
	uevr_LerpYaw = SettingsManager::GetBoolValueFromFile(uevrConfigFilePath, "VR_LerpCameraYaw", false);

	if (writeToPlugin)
		WriteChangedSettingsToPluginConfigFile();
	if (debugMod) uevr::API::get()->log_info("UEVR Settings Updated");
}

void SettingsManager::FetchPluginSettings()
{
	if (debugMod) uevr::API::get()->log_info("UpdatePluginSettings()");

	leftHandedMode = (LeftHandedMode)SettingsManager::GetIntValueFromFile(pluginConfigFilePath, "LeftHandedMode", 0);
	uevr::API::get()->dispatch_lua_event("playerIsLeftHanded", std::to_string(leftHandedMode));
	leftHandedOnlyWhileOnFoot = SettingsManager::GetBoolValueFromFile(pluginConfigFilePath, "LeftHandedOnlyWhileOnFoot", true);
	uevr::API::get()->dispatch_lua_event("leftHandedOnlyWhileOnFoot", leftHandedOnlyWhileOnFoot ? "true" : "false");

	onFoot_DecoupledPitch = SettingsManager::GetBoolValueFromFile(pluginConfigFilePath, "OnFoot_DecoupledPitch", true);
	onFoot_LerpPitch = SettingsManager::GetBoolValueFromFile(pluginConfigFilePath, "OnFoot_LerpPitch", true);
	onFoot_LerpRoll = SettingsManager::GetBoolValueFromFile(pluginConfigFilePath, "OnFoot_LerpRoll", true);
	onFoot_LerpYaw = SettingsManager::GetBoolValueFromFile(pluginConfigFilePath, "OnFoot_LerpYaw", true);
	drivingCar_DecoupledPitch = SettingsManager::GetBoolValueFromFile(pluginConfigFilePath, "DrivingCar_DecoupledPitch", true);
	drivingCar_LerpPitch = SettingsManager::GetBoolValueFromFile(pluginConfigFilePath, "DrivingCar_LerpPitch", true);
	drivingCar_LerpRoll = SettingsManager::GetBoolValueFromFile(pluginConfigFilePath, "DrivingCar_LerpRoll", true);
	drivingCar_LerpYaw = SettingsManager::GetBoolValueFromFile(pluginConfigFilePath, "DrivingCar_LerpYaw", true);
	drivingBike_DecoupledPitch = SettingsManager::GetBoolValueFromFile(pluginConfigFilePath, "DrivingBike_DecoupledPitch", true);
	drivingBike_LerpPitch = SettingsManager::GetBoolValueFromFile(pluginConfigFilePath, "DrivingBike_LerpPitch", true);
	drivingBike_LerpRoll = SettingsManager::GetBoolValueFromFile(pluginConfigFilePath, "DrivingBike_LerpRoll", true);
	drivingBike_LerpYaw = SettingsManager::GetBoolValueFromFile(pluginConfigFilePath, "DrivingBike_LerpYaw", true);
	flying_DecoupledPitch = SettingsManager::GetBoolValueFromFile(pluginConfigFilePath, "Flying_DecoupledPitch", true);
	flying_LerpPitch = SettingsManager::GetBoolValueFromFile(pluginConfigFilePath, "Flying_LerpPitch", true);
	flying_LerpRoll = SettingsManager::GetBoolValueFromFile(pluginConfigFilePath, "Flying_LerpRoll", true);
	flying_LerpYaw = SettingsManager::GetBoolValueFromFile(pluginConfigFilePath, "Flying_LerpYaw", true);

	probeLog = GetBoolValueFromFile(pluginConfigFilePath, "ProbeLog", false);
	perfLog = GetBoolValueFromFile(pluginConfigFilePath, "PerfLog", false);
	cameraHeadAim = GetBoolValueFromFile(pluginConfigFilePath, "CameraHeadAim", true);
	debugMod = GetBoolValueFromFile(pluginConfigFilePath, "DebugLog", false);
	enableMemoryPatches = GetBoolValueFromFile(pluginConfigFilePath, "EnableMemoryPatches", true);
	static const char* groups[] = { "MatrixRotation", "MatrixPosition", "CameraPosition", "CameraPositionSniper", "PitchAxisAiming",
		"AimingForward", "AimingUp", "RocketAiming", "SniperAiming", "CarAiming", "FreeAimFront" };
	for (auto g : groups)
		patchGroupEnabled[g] = GetBoolValueFromFile(pluginConfigFilePath, std::string("Patch_") + g + "=", true);
	requireCloseCamera = GetBoolValueFromFile(pluginConfigFilePath, "RequireCloseCamera", true);
	onFootCloseCameraValue = GetIntValueFromFile(pluginConfigFilePath, "OnFootCloseCameraValue", 0);
	vehicleCloseCameraValue = GetIntValueFromFile(pluginConfigFilePath, "VehicleCloseCameraValue", 1);
	headHeightOffset = GetFloatValueFromFile(pluginConfigFilePath, "HeadHeightOffset", 60.0f);
	hideHead = GetBoolValueFromFile(pluginConfigFilePath, "HideHead", true);
	cameraForwardOffset = GetFloatValueFromFile(pluginConfigFilePath, "CameraForwardOffset", 8.0f);
	hidePlayerBody = GetBoolValueFromFile(pluginConfigFilePath, "HidePlayerBody", true);
	showFeet = GetBoolValueFromFile(pluginConfigFilePath, "ShowFeet", true);
	scopeBothEyes = GetBoolValueFromFile(pluginConfigFilePath, "ScopeBothEyes", false);
	muzzleAim = GetBoolValueFromFile(pluginConfigFilePath, "MuzzleAim", true);
	cameraSmoothing = GetFloatValueFromFile(pluginConfigFilePath, "CameraSmoothing", 0.25f);
	vehicleCameraFromGame = GetIntValueFromFile(pluginConfigFilePath, "VehicleCameraFromGame", 1);
	helicannonAim = GetIntValueFromFile(pluginConfigFilePath, "HelicannonAim", 1);
	scopeHeadAim = GetBoolValueFromFile(pluginConfigFilePath, "ScopeHeadAim", true);
	scopeScaleToFit = GetBoolValueFromFile(pluginConfigFilePath, "ScopeScaleToFit", true);
	scopeMargin = GetFloatValueFromFile(pluginConfigFilePath, "ScopeMargin", 60.0f);
	fixRadarInVehicle = GetBoolValueFromFile(pluginConfigFilePath, "FixRadarInVehicle", true);
	showCrosshair = GetBoolValueFromFile(pluginConfigFilePath, "ShowCrosshair", false);
	keepGameCrosshair = GetBoolValueFromFile(pluginConfigFilePath, "KeepGameCrosshair", true);
	crosshairOffsetX = GetFloatValueFromFile(pluginConfigFilePath, "CrosshairOffsetX", 0.0f);
	crosshairOffsetY = GetFloatValueFromFile(pluginConfigFilePath, "CrosshairOffsetY", 0.0f);
	crosshairAimCorrection = GetBoolValueFromFile(pluginConfigFilePath, "CrosshairAimCorrection", true);
	crosshairEye = GetIntValueFromFile(pluginConfigFilePath, "CrosshairEye", 0);
	scopeOffset = glm::fvec3(GetFloatValueFromFile(pluginConfigFilePath, "SniperScopeOffsetX", 30.6871f), GetFloatValueFromFile(pluginConfigFilePath, "SniperScopeOffsetY", -0.22823f), GetFloatValueFromFile(pluginConfigFilePath, "SniperScopeOffsetZ", 15.6848f));
	crosshairDistance = GetFloatValueFromFile(pluginConfigFilePath, "CrosshairDistance", 1000.0f);
	crosshairSize = GetFloatValueFromFile(pluginConfigFilePath, "CrosshairSize", 20.0f);
	extraAimCameraModes.clear();
	std::string modes = GetStringValueFromFile(pluginConfigFilePath, "ExtraAimCameraModes", "");
	size_t start = 0;
	while (start < modes.size()) {
		size_t end = modes.find(',', start);
		std::string tok = modes.substr(start, end == std::string::npos ? std::string::npos : end - start);
		try { if (!tok.empty()) extraAimCameraModes.insert(std::stoi(tok)); } catch (...) {}
		if (end == std::string::npos) break;
		start = end + 1;
	}
	if (debugMod) uevr::API::get()->log_info("Plugin Settings Updated");
}

void SettingsManager::WriteChangedSettingsToPluginConfigFile()
{
	switch (cameraModeSettings)
	{
	case OnFoot:
		SetBoolValueToFile(pluginConfigFilePath, "OnFoot_DecoupledPitch", uevr_DecoupledPitch);
		SetBoolValueToFile(pluginConfigFilePath, "OnFoot_LerpPitch", uevr_LerpPitch);
		SetBoolValueToFile(pluginConfigFilePath, "OnFoot_LerpRoll", uevr_LerpRoll);
		SetBoolValueToFile(pluginConfigFilePath, "OnFoot_LerpYaw", uevr_LerpYaw);
		break;
	case DrivingCar:
		SetBoolValueToFile(pluginConfigFilePath, "DrivingCar_DecoupledPitch", uevr_DecoupledPitch);
		SetBoolValueToFile(pluginConfigFilePath, "DrivingCar_LerpPitch", uevr_LerpPitch);
		SetBoolValueToFile(pluginConfigFilePath, "DrivingCar_LerpRoll", uevr_LerpRoll);
		SetBoolValueToFile(pluginConfigFilePath, "DrivingCar_LerpYaw", uevr_LerpYaw);
		break;
	case DrivingBike:
		SetBoolValueToFile(pluginConfigFilePath, "DrivingBike_DecoupledPitch", uevr_DecoupledPitch);
		SetBoolValueToFile(pluginConfigFilePath, "DrivingBike_LerpPitch", uevr_LerpPitch);
		SetBoolValueToFile(pluginConfigFilePath, "DrivingBike_LerpRoll", uevr_LerpRoll);
		SetBoolValueToFile(pluginConfigFilePath, "DrivingBike_LerpYaw", uevr_LerpYaw);
		break;
	case Flying:
		SetBoolValueToFile(pluginConfigFilePath, "Flying_DecoupledPitch", uevr_DecoupledPitch);
		SetBoolValueToFile(pluginConfigFilePath, "Flying_LerpPitch", uevr_LerpPitch);
		SetBoolValueToFile(pluginConfigFilePath, "Flying_LerpRoll", uevr_LerpRoll);
		SetBoolValueToFile(pluginConfigFilePath, "Flying_LerpYaw", uevr_LerpYaw);
		break;
	}
}

void SettingsManager::ApplyCameraSettings(SettingsManager::CameraModeSettings modeSettings)
{
	cameraModeSettings = modeSettings;
	switch (cameraModeSettings)
	{
	case Cutscene:
		SetBoolValueToFile(uevrConfigFilePath, "VR_DecoupledPitch", true);
		SetBoolValueToFile(uevrConfigFilePath, "VR_LerpCameraPitch", false);
		SetBoolValueToFile(uevrConfigFilePath, "VR_LerpCameraRoll", false);
		SetBoolValueToFile(uevrConfigFilePath, "VR_LerpCameraYaw", false);
		if (leftHandedMode == AllInputsSwap) SetBoolValueToFile(uevrConfigFilePath, "VR_SwapControllerInputs", leftHandedOnlyWhileOnFoot ? false : true );
		break;
	case OnFoot:
		SetBoolValueToFile(uevrConfigFilePath, "VR_DecoupledPitch", onFoot_DecoupledPitch);
		SetIntValueToFile(uevrConfigFilePath, "VR_MovementOrientation", 1);
		SetBoolValueToFile(uevrConfigFilePath, "VR_LerpCameraPitch", onFoot_LerpPitch);
		SetBoolValueToFile(uevrConfigFilePath, "VR_LerpCameraRoll", onFoot_LerpRoll);
		SetBoolValueToFile(uevrConfigFilePath, "VR_LerpCameraYaw", onFoot_LerpYaw);
		if (leftHandedMode == AllInputsSwap) SetBoolValueToFile(uevrConfigFilePath, "VR_SwapControllerInputs", true);
		break;
	case DrivingCar:
		SetBoolValueToFile(uevrConfigFilePath, "VR_DecoupledPitch", drivingCar_DecoupledPitch);
		SetIntValueToFile(uevrConfigFilePath, "VR_MovementOrientation", 0);
		SetBoolValueToFile(uevrConfigFilePath, "VR_LerpCameraPitch", drivingCar_LerpPitch);
		SetBoolValueToFile(uevrConfigFilePath, "VR_LerpCameraRoll", drivingCar_LerpRoll);
		SetBoolValueToFile(uevrConfigFilePath, "VR_LerpCameraYaw", drivingCar_LerpYaw);
		if (leftHandedMode == AllInputsSwap) SetBoolValueToFile(uevrConfigFilePath, "VR_SwapControllerInputs", leftHandedOnlyWhileOnFoot ? false : true );
		break;
	case DrivingBike:
		SetBoolValueToFile(uevrConfigFilePath, "VR_DecoupledPitch", drivingBike_DecoupledPitch);
		SetIntValueToFile(uevrConfigFilePath, "VR_MovementOrientation", 0);
		SetBoolValueToFile(uevrConfigFilePath, "VR_LerpCameraPitch", drivingBike_LerpPitch);
		SetBoolValueToFile(uevrConfigFilePath, "VR_LerpCameraRoll", drivingBike_LerpRoll);
		SetBoolValueToFile(uevrConfigFilePath, "VR_LerpCameraYaw", drivingBike_LerpYaw);
		if (leftHandedMode == AllInputsSwap) SetBoolValueToFile(uevrConfigFilePath, "VR_SwapControllerInputs", leftHandedOnlyWhileOnFoot ? false : true );
		break;
	case Flying:
		SetBoolValueToFile(uevrConfigFilePath, "VR_DecoupledPitch", flying_DecoupledPitch);
		SetIntValueToFile(uevrConfigFilePath, "VR_MovementOrientation", 0);
		SetBoolValueToFile(uevrConfigFilePath, "VR_LerpCameraPitch", flying_LerpPitch);
		SetBoolValueToFile(uevrConfigFilePath, "VR_LerpCameraRoll", flying_LerpRoll);
		SetBoolValueToFile(uevrConfigFilePath, "VR_LerpCameraYaw", flying_LerpYaw);
		if (leftHandedMode == AllInputsSwap) SetBoolValueToFile(uevrConfigFilePath, "VR_SwapControllerInputs", leftHandedOnlyWhileOnFoot ? false : true );
		break;
	}
	uevr::API::VR::reload_config();
	uevrConfigWroteByPlugin = true;
}

void SettingsManager::UpdateSettingsIfModifiedByPlayer()
{
	if (debugMod) uevr::API::get()->log_info("UpdateSettingsIfModified");
	// opening both config files every frame is wasted work: check once a second
	static ULONGLONG lastCheck = 0;
	ULONGLONG now = GetTickCount64();
	if (now - lastCheck < 1000) return;
	lastCheck = now;

	CheckSettingsModificationAndUpdate(pluginConfigFilePath, false);
	if (uevrConfigWroteByPlugin) //Skip uevr config check if plugin write this frame
	{
		uevrConfigWroteByPlugin = false;
		return;
	}
	CheckSettingsModificationAndUpdate(uevrConfigFilePath, true);
}

bool SettingsManager::CheckSettingsModificationAndUpdate(const std::string& filePath, bool uevr)
{
	if (debugMod) uevr::API::get()->log_info("CheckSettingsModificationAndUpdate");

	HANDLE hFile = CreateFileA(filePath.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (hFile == INVALID_HANDLE_VALUE)
	{
		if (uevr)
		{
			if (debugMod) uevr::API::get()->log_info("File not found: %s", filePath.c_str());
			return false;
		}
			
		// File does not exist, create it with default values
		if (debugMod) uevr::API::get()->log_info("File not found: %s. Creating default config.", filePath.c_str());

		std::string defaultContent =
			"[Left Handed Mode :] -- Must be configured here. 0 = disabled, 1 = Triggers Swap, 2 = Full inputs Swap\n"
			"LeftHandedMode=0\n"
			"LeftHandedOnlyWhileOnFoot=true\n"
			"\n"
			"[Camera Settings :] -- Can be set directly ingame from uevr menu. The plugin will auto save each camera configuration for each vehicle type here\n"
			"OnFoot_DecoupledPitch=true\n"
			"OnFoot_LerpPitch=false\n"
			"OnFoot_LerpRoll=false\n"
			"OnFoot_LerpYaw=false\n"
			"DrivingCar_DecoupledPitch=false\n"
			"DrivingCar_LerpPitch=true\n"
			"DrivingCar_LerpRoll=true\n"
			"DrivingCar_LerpYaw=false\n"
			"DrivingBike_DecoupledPitch=true\n"
			"DrivingBike_LerpPitch=false\n"
			"DrivingBike_LerpRoll=false\n"
			"DrivingBike_LerpYaw=false\n"
			"Flying_DecoupledPitch=false\n"
			"Flying_LerpPitch=true\n"
			"Flying_LerpRoll=true\n"
			"Flying_LerpYaw=true\n"
			"\n"
			"[Vice City port :] -- Diagnostics and safety switches\n"
			"ProbeLog=false\n"
			"DebugLog=false\n"
			"PerfLog=false\n"
			"CameraHeadAim=true\n"
			"EnableMemoryPatches=true\n"
			"Patch_MatrixRotation=true\n"
			"Patch_MatrixPosition=true\n"
			"Patch_CameraPosition=true\n"
			"Patch_CameraPositionSniper=true\n"
			"Patch_PitchAxisAiming=true\n"
			"Patch_AimingForward=true\n"
			"Patch_AimingUp=true\n"
			"Patch_RocketAiming=true\n"
			"Patch_SniperAiming=true\n"
			"Patch_CarAiming=true\n"
			"RequireCloseCamera=true\n"
			"OnFootCloseCameraValue=0\n"
			"VehicleCloseCameraValue=1\n"
			"ExtraAimCameraModes=\n"
			"HeadHeightOffset=60.0\n"
			"HideHead=true\n"
			"CameraForwardOffset=8.0\n"
			"HidePlayerBody=true\n"
			"ShowFeet=true\n"
			"ScopeBothEyes=false\n"
			"MuzzleAim=true\n"
			"CameraSmoothing=0.25\n"
			"VehicleCameraFromGame=1\n"
			"HelicannonAim=1\n"
			"ScopeHeadAim=true\n"
			"ScopeScaleToFit=true\n"
			"ScopeMargin=60\n"
			"FixRadarInVehicle=true\n"
			"ShowCrosshair=false\n"
			"KeepGameCrosshair=true\n"
			"CrosshairOffsetX=0\n"
			"CrosshairOffsetY=0\n"
			"CrosshairAimCorrection=true\n"
			"CrosshairEye=0\n"
			"SniperScopeOffsetX=30.6871\n"
			"SniperScopeOffsetY=-0.22823\n"
			"SniperScopeOffsetZ=15.6848\n"
			"CrosshairDistance=1000\n"
			"CrosshairSize=20\n"
			"Patch_FreeAimFront=true\n";

		HANDLE hCreateFile = CreateFileA(filePath.c_str(), GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
		if (hCreateFile != INVALID_HANDLE_VALUE)
		{
			DWORD bytesWritten;
			WriteFile(hCreateFile, defaultContent.c_str(), static_cast<DWORD>(defaultContent.size()), &bytesWritten, NULL);
			CloseHandle(hCreateFile);
			if (debugMod) uevr::API::get()->log_info("Default config created at: %s", filePath.c_str());
		}
		else
		{
			if (debugMod) uevr::API::get()->log_info("Failed to create default config at: %s", filePath.c_str());
		}
		return false;
	}

	FILETIME currentWriteTime;
	if (GetFileTime(hFile, NULL, NULL, &currentWriteTime))
	{
		if (CompareFileTime(uevr ? &uevrLastWriteTime : &pluginLastWriteTime, &currentWriteTime) != 0)
		{
			if (uevr)
			{
				uevrLastWriteTime = currentWriteTime;  // Update last write time
				FetchUevrSettings(true);
			}
			else
			{
				pluginLastWriteTime = currentWriteTime; 
				FetchPluginSettings();
			}
			CloseHandle(hFile);
			if (debugMod) uevr::API::get()->log_error("setting file has been modified");
			return true;  // File has been modified
		}
	}

	CloseHandle(hFile);
	return false;  // No change
}

void SettingsManager::SetBoolValueToFile(const std::string& filePath, const std::string& key, bool value)
{
	if (debugMod) uevr::API::get()->log_info("SetBoolValueToFile()");

	HANDLE hFile = CreateFileA(filePath.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (hFile == INVALID_HANDLE_VALUE)
	{
		if (debugMod) uevr::API::get()->log_info("Failed to open %s for reading", filePath.c_str());
		return;
	}

	DWORD bytesRead;
	char buffer[1024];
	std::string fileContents;

	while (ReadFile(hFile, buffer, sizeof(buffer) - 1, &bytesRead, NULL) && bytesRead > 0)
	{
		buffer[bytesRead] = '\0';
		fileContents.append(buffer);
	}
	CloseHandle(hFile);

	size_t pos = fileContents.find(key);
	if (pos != std::string::npos)
	{
		size_t equalPos = fileContents.find('=', pos);
		if (equalPos != std::string::npos)
		{
			size_t endOfLine = fileContents.find_first_of("\r\n", equalPos);
			std::string before = fileContents.substr(0, equalPos + 1);
			std::string after = (endOfLine != std::string::npos) ? fileContents.substr(endOfLine) : "";

			// Replace value
			std::string newContents = before + (value ? "true" : "false") + after;
			
			// Write it back
			HANDLE hWriteFile = CreateFileA(filePath.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
			if (hWriteFile != INVALID_HANDLE_VALUE)
			{
				DWORD bytesWritten;
				WriteFile(hWriteFile, newContents.c_str(), static_cast<DWORD>(newContents.size()), &bytesWritten, NULL);
				CloseHandle(hWriteFile);
				if (debugMod) uevr::API::get()->log_info("Updated %s to %s", key.c_str(), value ? "true" : "false");
			}
			else
			{
				if (debugMod) uevr::API::get()->log_info("Failed to open %s for writing", filePath.c_str());
			}
			return;
		}
	}
}

bool SettingsManager::GetBoolValueFromFile(const std::string& filePath, const std::string& key, bool defaultValue)
{
	if (debugMod) uevr::API::get()->log_info("GetBoolValueFromFile()");

	HANDLE hFile = CreateFileA(filePath.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (hFile == INVALID_HANDLE_VALUE)
	{
		if (debugMod) uevr::API::get()->log_info("Failed to open %s", filePath.c_str());
		return defaultValue;
	}

	DWORD bytesRead;
	char buffer[1024];  // Buffer to read the file content
	std::string fileContents;

	// Read the file into memory
	while (ReadFile(hFile, buffer, sizeof(buffer) - 1, &bytesRead, NULL) && bytesRead > 0)
	{
		buffer[bytesRead] = '\0'; // Null terminate the string
		fileContents.append(buffer);
	}
	CloseHandle(hFile);

	// Look for the key in the file contents
	size_t pos = fileContents.find(key);
	if (pos != std::string::npos)
	{
		size_t equalPos = fileContents.find('=', pos);
		if (equalPos != std::string::npos)
		{
			// Find the end of the line after the '='
			size_t endOfLine = fileContents.find_first_of("\r\n", equalPos);
			std::string valueStr = fileContents.substr(equalPos + 1, endOfLine - (equalPos + 1));

			// Trim whitespace
			valueStr.erase(0, valueStr.find_first_not_of(" \t\n\r"));
			valueStr.erase(valueStr.find_last_not_of(" \t\n\r") + 1);

			// Convert to lowercase
			std::transform(valueStr.begin(), valueStr.end(), valueStr.begin(), ::tolower);

			if (debugMod) uevr::API::get()->log_info("Extracted value: %s", valueStr.c_str());

			if (valueStr == "true") return true;
			if (valueStr == "false") return false;

			if (debugMod) uevr::API::get()->log_info("Error: Invalid bool value for key: %s", key.c_str());
		}
	}

	return defaultValue;  // Return default if the key is not found or invalid
}

float SettingsManager::GetFloatValueFromFile(const std::string& filePath, const std::string& key, float defaultValue)
{
	if (debugMod) uevr::API::get()->log_info("GetFloatValueFromFile()");

	HANDLE hFile = CreateFileA(filePath.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (hFile == INVALID_HANDLE_VALUE)
	{
		if (debugMod) uevr::API::get()->log_info("Failed to open %s", filePath.c_str());
		return defaultValue;
	}

	DWORD bytesRead;
	char buffer[1024];  // Buffer to read the file content
	std::string fileContents;

	// Read the file into memory
	while (ReadFile(hFile, buffer, sizeof(buffer) - 1, &bytesRead, NULL) && bytesRead > 0)
	{
		buffer[bytesRead] = '\0'; // Null terminate the string
		fileContents.append(buffer);
	}
	CloseHandle(hFile);

	// Look for the key in the file contents
	size_t pos = fileContents.find(key);
	if (pos != std::string::npos)
	{
		size_t equalPos = fileContents.find('=', pos);
		if (equalPos != std::string::npos)
		{
			std::string valueStr = fileContents.substr(equalPos + 1);
			try
			{
				return std::stof(valueStr); // Convert the string to float
			}
			catch (const std::invalid_argument&)
			{
				if (debugMod) uevr::API::get()->log_info("Error: Invalid float value for key: %s", key.c_str());
				return defaultValue;
			}
		}
	}

	return defaultValue;  // Return default if the key is not found
}

void SettingsManager::SetIntValueToFile(const std::string& filePath, const std::string& key, int value)
{
	if (debugMod) uevr::API::get()->log_info("SetIntValueToFile()");

	HANDLE hFile = CreateFileA(filePath.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (hFile == INVALID_HANDLE_VALUE)
	{
		if (debugMod) uevr::API::get()->log_info("Failed to open %s for reading", filePath.c_str());
		return;
	}

	DWORD bytesRead;
	char buffer[1024];
	std::string fileContents;

	while (ReadFile(hFile, buffer, sizeof(buffer) - 1, &bytesRead, NULL) && bytesRead > 0)
	{
		buffer[bytesRead] = '\0';
		fileContents.append(buffer);
	}
	CloseHandle(hFile);

	size_t pos = fileContents.find(key);
	if (pos != std::string::npos)
	{
		size_t equalPos = fileContents.find('=', pos);
		if (equalPos != std::string::npos)
		{
			size_t endOfLine = fileContents.find_first_of("\r\n", equalPos);
			std::string before = fileContents.substr(0, equalPos + 1);
			std::string after = (endOfLine != std::string::npos) ? fileContents.substr(endOfLine) : "";

			// Replace value
			std::string newContents = before + std::to_string(value) + after;
			
			// Write it back
			HANDLE hWriteFile = CreateFileA(filePath.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
			if (hWriteFile != INVALID_HANDLE_VALUE)
			{
				DWORD bytesWritten;
				WriteFile(hWriteFile, newContents.c_str(), static_cast<DWORD>(newContents.size()), &bytesWritten, NULL);
				CloseHandle(hWriteFile);
				if (debugMod) uevr::API::get()->log_info("Updated %s to %s", key.c_str(), std::to_string(value).c_str());
			}
			else
			{
				if (debugMod) uevr::API::get()->log_info("Failed to open %s for writing", filePath.c_str());
			}
			return;
		}
	}
}

int SettingsManager::GetIntValueFromFile(const std::string& filePath, const std::string& key, int defaultValue)
{
	if (debugMod) uevr::API::get()->log_info("GetFloatValueFromFile()");

	HANDLE hFile = CreateFileA(filePath.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (hFile == INVALID_HANDLE_VALUE)
	{
		if (debugMod) uevr::API::get()->log_info("Failed to open %s", filePath.c_str());
		return defaultValue;
	}

	DWORD bytesRead;
	char buffer[1024];  // Buffer to read the file content
	std::string fileContents;

	// Read the file into memory
	while (ReadFile(hFile, buffer, sizeof(buffer) - 1, &bytesRead, NULL) && bytesRead > 0)
	{
		buffer[bytesRead] = '\0'; // Null terminate the string
		fileContents.append(buffer);
	}
	CloseHandle(hFile);

	// Look for the key in the file contents
	size_t pos = fileContents.find(key);
	if (pos != std::string::npos)
	{
		size_t equalPos = fileContents.find('=', pos);
		if (equalPos != std::string::npos)
		{
			std::string valueStr = fileContents.substr(equalPos + 1);
			try
			{
				return std::stoi(valueStr); // Convert the string to float
			}
			catch (const std::invalid_argument&)
			{
				if (debugMod) uevr::API::get()->log_info("Error: Invalid int value for key: %s", key.c_str());
				return defaultValue;
			}
		}
	}

	return defaultValue;  // Return default if the key is not found
}

// Makes the UEVR UI follow the head (used while head aiming so the game crosshair stays on the gaze)
void SettingsManager::SetUiFollowView(bool follow)
{
	static bool originalValue = false;
	if (follow == uiFollowViewOverridden) return;
	if (follow) originalValue = GetBoolValueFromFile(uevrConfigFilePath, "UI_FollowView", false);
	SetBoolValueToFile(uevrConfigFilePath, "UI_FollowView", follow ? true : originalValue);
	uevr::API::VR::reload_config();
	uevrConfigWroteByPlugin = true;
	uiFollowViewOverridden = follow;
}

void SettingsManager::SetUevrBoolAndReload(const std::string& key, bool value)
{
	SetBoolValueToFile(uevrConfigFilePath, key, value);
	uevr::API::VR::reload_config();
	uevrConfigWroteByPlugin = true;
}

bool SettingsManager::IsPatchGroupEnabled(const std::string& name) const
{
	auto it = patchGroupEnabled.find(name);
	return it == patchGroupEnabled.end() ? true : it->second;
}

std::string SettingsManager::GetStringValueFromFile(const std::string& filePath, const std::string& key, const std::string& defaultValue)
{
	HANDLE hFile = CreateFileA(filePath.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (hFile == INVALID_HANDLE_VALUE)
		return defaultValue;

	DWORD bytesRead;
	char buffer[1024];
	std::string fileContents;
	while (ReadFile(hFile, buffer, sizeof(buffer) - 1, &bytesRead, NULL) && bytesRead > 0)
	{
		buffer[bytesRead] = '\0';
		fileContents.append(buffer);
	}
	CloseHandle(hFile);

	size_t pos = fileContents.find(key + "=");
	if (pos == std::string::npos)
		return defaultValue;
	size_t valueStart = pos + key.size() + 1;
	size_t endOfLine = fileContents.find_first_of("\r\n", valueStart);
	std::string valueStr = fileContents.substr(valueStart, endOfLine == std::string::npos ? std::string::npos : endOfLine - valueStart);
	valueStr.erase(0, valueStr.find_first_not_of(" \t"));
	valueStr.erase(valueStr.find_last_not_of(" \t") + 1);
	return valueStr;
}

std::string GetDLLDirectory()
{
	char path[MAX_PATH];
	HMODULE hModule = nullptr; // Handle of this plugin DLL, whatever its file name
	GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
		reinterpret_cast<LPCSTR>(&GetDLLDirectory), &hModule);

	if (hModule)
	{
		GetModuleFileNameA(hModule, path, MAX_PATH); // Get full DLL path
		std::string fullPath = path;

		// Remove the DLL filename to get the directory
		size_t pos = fullPath.find_last_of("\\/");
		if (pos != std::string::npos)
		{
			return fullPath.substr(0, pos + 1); // Keep the trailing slash
		}
	}
	else
		uevr::API::get()->log_error("Failed to get module handle for the plugin DLL");

	return "Unknown";
}

std::string SettingsManager::GetProfileFilePath(const std::string& fileName)
{
	std::string path = GetConfigFilePath(true);
	size_t pos = path.find_last_of("\\/");
	return (pos == std::string::npos ? std::string() : path.substr(0, pos + 1)) + fileName;
}

void SettingsManager::GetAllConfigFilePaths()
{
	if (debugMod) uevr::API::get()->log_info("GetAllConfigFilePaths");
	uevrConfigFilePath = GetConfigFilePath(true);
	pluginConfigFilePath = GetConfigFilePath(false);
}

std::string SettingsManager::GetConfigFilePath(bool uevr)
{
	if (debugMod) uevr::API::get()->log_info("GetConfigFilePath()");

	std::string fullPath = GetDLLDirectory();

	// Remove "SanAndreas\plugins\UEVR_GTASADE.dll" part, leaving "SanAndreas"
	size_t pos = fullPath.find_last_of("\\/");
	if (pos != std::string::npos)
	{
		fullPath = fullPath.substr(0, pos); // Remove "\plugins"
		pos = fullPath.find_last_of("\\/");
		if (pos != std::string::npos)
		{
			fullPath = fullPath.substr(0, pos + 1); // Keep "SanAndreas\"
		}
	}

	return fullPath + (uevr ? uevrSettingsFileName : pluginSettingsFileName); // Append "config.txt" or "UEVR_GTASADE_config.txt"
}

void SettingsManager::SetUevrIntAndReload(const std::string& key, int value)
{
	SetIntValueToFile(uevrConfigFilePath, key, value);
	uevr::API::VR::reload_config();
	uevrConfigWroteByPlugin = true;
}
