#pragma once
#define GLM_FORCE_QUAT_DATA_XYZW
#include "glm/glm.hpp"
#include <iostream>
#include <windows.h>
#include <string>
#include <map>
#include <set>
#include <algorithm>
#include "uevr/API.hpp"

class SettingsManager {
public:
	bool debugMod = false;

	// Vice City specific options (UEVR_GTAVCDE_config.txt)
	bool probeLog = false;               // logs camera/vehicle state changes to the UEVR log
	bool cameraHeadAim = true;           // camera weapon view handled like the sniper view (head view and head aim)
	bool perfLog = false;                // writes frame times and object counts to GTAVCDE_perf.txt every 10 s
	bool enableMemoryPatches = true;    // master switch for all game code patches
	std::map<std::string, bool> patchGroupEnabled;
	bool IsPatchGroupEnabled(const std::string& name) const;
	bool requireCloseCamera = true;     // only enable 6DOF when the closest game camera view is selected
	int onFootCloseCameraValue = 0;
	int vehicleCloseCameraValue = 1; // car views 0 (first person) up to this value use VR
	std::set<int> extraAimCameraModes;  // extra CCam modes treated as aiming modes
	bool hideHead = true;
	float cameraForwardOffset = 8.0f;   // cm, Vice City camera position in front of the head bone
	bool hidePlayerBody = true;         // hide the player mesh in the main pass (keeps its shadow)
	bool showFeet = true;         // with HidePlayerBody: keep the feet (shoes) visible like the SA mod
	bool scopeBothEyes = false;    // sniper / rocket / camera reticle on the UEVR UI layer (both eyes) instead of the left eye
	bool muzzleAim = true;        // Vice City: aim along the muzzle flash direction learnt from the first shot of each gun
	float cameraSmoothing = 0.25f;      // seconds, filters the head bob of the walk animation (0 = off)
	int helicannonAim = 1;
	bool showCrosshair = false;
	bool fixRadarInVehicle = true;     // keep the radar map camera on the Unreal camera yaw while driving
	float scopeMargin = 60.0f;         // pixels kept between a shrunk scope and the HUD canvas edges
	bool scopeScaleToFit = true;      // shrink a scope that is too big to sit centred in the HUD canvas
	bool scopeHeadAim = true;         // sniper / laser scope / rocket launcher views: game reticle centred, aim with the head
	bool keepGameCrosshair = true;
	float crosshairOffsetX = 0.0f, crosshairOffsetY = 0.0f;
	glm::fvec3 scopeOffset = { 30.6871f, -0.22823f, 15.6848f }; // sniper bullet origin = scope camera (mesh local cm, fwd/right/up)
	int crosshairEye = 0; // eye the HUD canvas is drawn in: 0 left, 1 right, 2 both (average)
	bool crosshairAimCorrection = true; // head aim goes through the game crosshair where it is drawn // extra pixels for the game crosshair on the VR canvas
     // force the game's helicopter gun crosshair widget visible          // red dot on the gaze while head aiming
	float crosshairDistance = 1000.0f;  // cm
	float crosshairSize = 20.0f;         // cm              // helicopter gunner: 0 = aim with the gun, 1 = aim with the head
	void SetUiFollowView(bool follow);
	void SetUevrBoolAndReload(const std::string& key, bool value);
	void SetUevrIntAndReload(const std::string& key, int value);
	bool uiFollowViewOverridden = false;
	int vehicleCameraFromGame = 1;      // 0 = always head position, 1 = game position in first person car view, 2 = always game position
	float headHeightOffset = 60.0f;     // cm above the ped origin, used when the head bone can't be read

	enum LeftHandedMode {
		Disabled = 0,
		TriggerSwap = 1,
		AllInputsSwap = 2
	};
	LeftHandedMode leftHandedMode = Disabled;
	bool leftHandedOnlyWhileOnFoot = true;

	float xAxisSensitivity = 125.0f;
	float joystickDeadzone = 0.1f;

	enum CameraModeSettings {
		Cutscene = 0,
		OnFoot = 1,
		DrivingCar = 2,
		DrivingBike = 3,
		Flying = 4
	};

	void InitSettingsManager();
	std::string GetProfileFilePath(const std::string& fileName);
	void GetAllConfigFilePaths();
	void UpdateSettingsIfModifiedByPlayer();
	void ApplyCameraSettings(CameraModeSettings cameraModeSettings);

private:
	bool CheckSettingsModificationAndUpdate(const std::string& filePath, bool uevr);
	std::string GetConfigFilePath(bool uevr);
	std::string uevrSettingsFileName = "config.txt";
	std::string pluginSettingsFileName = "UEVR_GTAVCDE_config.txt";

	std::string uevrConfigFilePath;
	FILETIME uevrLastWriteTime;
	bool uevrConfigWroteByPlugin = false;
	std::string pluginConfigFilePath;
	FILETIME pluginLastWriteTime;

	//Would need some rework if lots of config values to read. Now it opens the config.txt file each time we call these :
	float GetFloatValueFromFile(const std::string& filePath, const std::string& key, float defaultValue);
	bool GetBoolValueFromFile(const std::string& filePath, const std::string& key, bool defaultValue);
	void SetBoolValueToFile(const std::string& filePath, const std::string& key, bool value);
	int GetIntValueFromFile(const std::string& filePath, const std::string& key, int defaultValue);
	std::string GetStringValueFromFile(const std::string& filePath, const std::string& key, const std::string& defaultValue);
	void SetIntValueToFile(const std::string& filePath, const std::string& key, int value);

	void FetchUevrSettings(bool writeToPlugin);
	void FetchPluginSettings();
	void WriteChangedSettingsToPluginConfigFile();

	bool uevr_DecoupledPitch = false;
	bool uevr_LerpPitch = false;
	bool uevr_LerpRoll = false;
	bool uevr_LerpYaw = false;

	bool onFoot_DecoupledPitch = false;
	bool onFoot_LerpPitch = false;
	bool onFoot_LerpRoll = false;
	bool onFoot_LerpYaw = false;

	bool drivingCar_DecoupledPitch = false;
	bool drivingCar_LerpPitch = false;
	bool drivingCar_LerpRoll = false;
	bool drivingCar_LerpYaw = false;
		 
	bool drivingBike_DecoupledPitch = false;
	bool drivingBike_LerpPitch = false;
	bool drivingBike_LerpRoll = false;
	bool drivingBike_LerpYaw = false;

	bool flying_DecoupledPitch = false;
	bool flying_LerpPitch = false;
	bool flying_LerpRoll = false;
	bool flying_LerpYaw = false;

	CameraModeSettings cameraModeSettings = CameraModeSettings::Cutscene;
};
