#pragma once
#include <unordered_map>
#include <unordered_set>
#include <chrono>
#include <array>
#define GLM_FORCE_QUAT_DATA_XYZW
#include "glm/glm.hpp"
#include <glm/gtc/type_ptr.hpp>

#include "uevr/API.hpp"
#include "PlayerManager.h"
#include "CameraController.h"
#include "MemoryManager.h"
#include "Utilities.h"
#include "SettingsManager.h"


class WeaponManager {
private:
	PlayerManager* const playerManager;
	CameraController* const cameraController;
	MemoryManager* const memoryManager;
	SettingsManager* const settingsManager;

	//Shoot detection
	bool firstWeaponIsShooting = false;
	bool secondWeaponIsShooting = false;
	uevr::API::UObject* firstWeaponLastParticleShot = nullptr;
	uevr::API::UObject* secondWeaponLastParticleShot = nullptr;
	std::vector<uevr::API::UObject*> firstWeaponPreviousParticles;
	std::vector<uevr::API::UObject*> secondWeaponPreviousParticles;

	//Weapon infos
	uevr::API::UObject* firstWeaponMesh = nullptr;
	uevr::API::UObject* secondWeaponMesh = nullptr;
	uevr::API::UObject* torso = nullptr;
	uevr::API::UObject* firstWeaponStaticMesh = nullptr;
	uevr::API::UObject* secondWeaponStaticMesh = nullptr;
	const std::unordered_map<std::wstring, int> weaponNameToIndex = {
		{L"SM_unarmed", 0},           // Unarmed
		{L"SM_brassknuckle", 1},    // BrassKnuckles
		{L"SM_golfclub", 2},         // GolfClub
		{L"SM_nitestick", 3},       // NightStick
		{L"SM_knifecur", 4},            // Knife
		{L"SM_bat", 5},      // BaseballBat
		{L"SM_shovel", 6},           // Shovel
		{L"SM_poolcue", 7},          // PoolCue
		{L"SM_katana", 8},           // Katana
		{L"SM_chnsaw", 9},         // Chainsaw
		{L"SM_gun_dildo1", 10},          // Dildo1
		{L"SM_gun_dildo2", 11},          // Dildo2
		{L"SM_gun_vibe1", 12},           // Vibe1
		{L"SM_gun_vibe2", 13},           // Vibe2
		{L"SM_flowera", 14},         // Flowers
		{L"SM_gun_cane", 15},            // Cane
		{L"SM_grenade", 16},         // Grenade
		{L"SM_teargas", 17},         // Teargas
		{L"SM_molotov", 18},         // Molotov
		{L"SM_colt45", 22},          // Pistol Colt 45
		{L"SM_silenced", 23},        // Silenced Pistol
		{L"SM_desert_eagle", 24},     // Desert Eagle
		{L"SM_chromegun", 25},         // Shotgun
		{L"SM_sawnoff", 26},         // Sawnoff Shotgun
		{L"SM_shotgspa", 27},          // Spas12
		{L"SM_micro_uzi", 28},             // MicroUzi
		{L"SM_mp5lng", 29},             // MP5
		{L"SM_ak47", 30},            // AK47
		{L"SM_m4", 31},              // M4
		{L"SM_tec9", 32},            // Tec9
		{L"SM_cuntgun", 33},         // Rifle (Cuntgun)
		{L"SM_sniper", 34},          // Sniper Rifle
		{L"SM_rocketla", 35},  // RocketLauncher
		{L"SM_heatseek", 36},// RocketLauncherHeatSeek
		{L"SM_flame", 37},    // Flamethrower
		{L"SM_minigun2", 38},         // Minigun
		{L"SM_satchel", 39},         // Satchel
		{L"SM_detonator", 40},       // Detonator
		{L"SM_spraycan", 41},        // SprayCan
		{L"SM_fire_ex", 42},    // Extinguisher
		{L"SM_camera", 43},          // Camera
		{L"SM_nvgoggles", 44},     // NightVision
		{L"SM_irgoggles", 45},        // Infrared
		{L"SM_gun_para", 46},        // Parachute
		// Vice City weapons (model names from VC). Melee and thrown weapons reuse SA melee types,
		// guns without a San Andreas twin use GenericRanged (aim along the mesh forward vector).
		{L"SM_screwdriver", 4},
		{L"SM_hammer", 6},
		{L"SM_cleaver", 4},
		{L"SM_machete", 8},
		{L"SM_dildo", 10},
		{L"SM_dildo2", 11},
		{L"SM_vibe1", 12},
		{L"SM_vibe2", 13},
		{L"SM_cane", 15},
		{L"SM_bomb", 16},
		{L"SM_python", 100},
		{L"SM_buddyshot", 100},
		{L"SM_uzi", 100},
		{L"SM_ingramsl", 100},
		{L"SM_ruger", 100},
		{L"SM_laser", 34},           // PSG-1 laser scope rifle: same scope as the sniper (GTAVCDE_Scope.lua)
		{L"SM_m60", 100},
		{L"SM_M60", 100},
		{L"SM_minigun", 38},
		{L"SM_missile", 16}
	};
	std::wstring lastLoggedWeaponName;
	// Vice City barrel line learnt from the muzzle flash of the first shot of each gun (mesh local, cm and unit vector
	// along forward / right / up). The meshes don't all point along their forward axis (python revolver).
	struct MuzzleCal { glm::fvec3 offset; glm::fvec3 dir; };
	std::unordered_map<std::wstring, MuzzleCal> muzzleCalibration;
	std::unordered_set<std::wstring> muzzleLogged;
	void LearnMuzzle(uevr::API::UObject* weaponMesh, uevr::API::UObject* particle);
	bool muzzleFileLoaded = false;
	std::unordered_map<std::wstring, std::pair<bool, MuzzleCal>> socketMuzzle; // from the weapon model's sockets
	bool ReadSocketMuzzle(uevr::API::UObject* weaponMesh, MuzzleCal& out);
	void LoadMuzzleFile();
	void SaveMuzzleFile();
	bool bulletTraceHidden = false;

	//aiming
	glm::fvec3 crosshairOffset = { 0.0f, -1.0f, 2.0f };
	glm::fvec3 calculatedAimForward = { 0.0f, 0.0f, 0.0f };
	glm::fvec3 calculatedAimPosition = { 0.0f, 0.0f, 0.0f };
	std::unordered_set<int> camModsRequiringAimHandling = {5, 7, 8, 9, 11, 15, 34, 39, 40, 41, 42, 45, 51, 52, 53, 55, 65}; // 11 = Vice City DE free aim

	//recoil
	glm::fvec3 defaultWeaponRotationEuler = { 0.4f, 0.0f, 0.0f };
	glm::fvec3 defaultWeaponPosition = { 0.0f, 0.0f, 0.0f };
	glm::fvec3 currentFirstWeaponRecoilPosition = { 0.0f, 0.0f, 0.0f };
	glm::fvec3 currentFirstWeaponRecoilRotationEuler = { 0.0f, 0.0f, 0.0f };
	glm::fvec3 currentSecondWeaponRecoilPosition = { 0.0f, 0.0f, 0.0f };
	glm::fvec3 currentSecondWeaponRecoilRotationEuler = { 0.0f, 0.0f, 0.0f };
	struct WeaponRecoilState {
	glm::fvec3* position;
	glm::fvec3* rotation;
	};
	float recoilPositionRecoverySpeed = 10.0f;
	float recoilRotationRecoverySpeed = 8.0f;
	WeaponRecoilState GetRecoilState(uevr::API::UObject* weaponMesh);
	void ApplyRecoil(uevr::API::UObject* weaponMesh, bool isShooting, const glm::fvec3& positionRecoilForce, const glm::fvec3& rotationRecoilForceEuler, float delta);
	void HandleCameraWeaponAiming();
	void ReattachCameraMesh();
	// camera weapon detached from the hand for the camera view, and where to put it back
	uevr::API::UObject* cameraDetachedMesh = nullptr;
	uevr::API::UObject* cameraDetachedParent = nullptr;
	std::wstring cameraDetachedSocket; // plain text: an FName member would call into UEVR when the DLL loads
	glm::fvec3 cameraDetachedRelLoc{ 0.0f };
	Utilities::FRotator cameraDetachedRelRot{};
	glm::fvec3 cameraDetachedRelScale{ 1.0f };

public:
	WeaponManager(PlayerManager* pm, CameraController* cc, MemoryManager* mm, SettingsManager* sm) : playerManager(pm), cameraController(cc), memoryManager(mm), settingsManager(sm) {};
	enum WeaponType {
		Unarmed = 0,
		BrassKnuckles = 1,
		GolfClub = 2,
		NightStick = 3,
		Knife = 4,
		BaseballBat = 5,
		Shovel = 6,
		PoolCue = 7,
		Katana = 8,
		Chainsaw = 9,
		Dildo1 = 10,
		Dildo2 = 11,
		Vibe1 = 12,
		Vibe2 = 13,
		Flowers = 14,
		Cane = 15,
		Grenade = 16,
		Teargas = 17,
		Molotov = 18,
		Pistol = 22,
		PistolSilenced = 23,
		DesertEagle = 24,
		Shotgun = 25,
		Sawnoff = 26,
		Spas12 = 27,
		MicroUzi = 28,
		Mp5 = 29,
		Ak47 = 30,
		M4 = 31,
		Tec9 = 32,
		Rifle = 33,
		Sniper = 34,
		RocketLauncher = 35,
		RocketLauncherHs = 36,
		Flamethrower = 37,
		Minigun = 38,
		Satchel = 39,
		Detonator = 40,
		SprayCan = 41,
		Extinguisher = 42,
		Camera = 43,
		NightVision = 44,
		Infrared = 45,
		Parachute = 46,
		GenericRanged = 100
	};
	WeaponType currentWeaponEquipped = Unarmed;
	WeaponType previousWeaponEquipped = Unarmed;
	bool firstWeaponShotDone = false;
	
	void UpdateActualWeaponMesh();
	void HideBulletTrace();
	void UpdateShootingState(bool firstWeapon);
	void ResetShootingState();
	void ProcessAiming(bool firstWeapon);
	void ProcessWeaponVisibility();
	void ProcessWeaponHandling(float delta);
	void UnhookAndRepositionWeapon();
	bool IsMeleeOrUnarmed() const;
	// Vice City head aim (helicopter gunner)
	uevr::API::UObject* hmdAnchor = nullptr;
	uevr::API::UObject* hmdAnchorOwner = nullptr;
	bool loggedHeadAim = false;
	uevr::API::UObject* GetHmdAnchor();
	bool ProcessHeadAim();
	uevr::API::UObject* crosshairDot = nullptr;
	uevr::API::UObject* crosshairDotParent = nullptr;
	bool crosshairDotVisible = false;
	bool loggedCrosshairError = false;
	int crosshairLogCount = 0;
	int crosshairReattachCount = 0;
	// game crosshair widget keeper
	std::vector<uevr::API::UObject*> gameCrosshairWidgets;
	std::unordered_map<uevr::API::UObject*, uint8_t> forcedWidgetVisibility;
	std::chrono::steady_clock::time_point lastWidgetScan{};
	int widgetScanCount = 0;
	int widgetForceLogCount = 0;
	bool gameCrosshairActive = false;
	void ScanCrosshairWidgets();
	void KeepHudCrosshairFlags();
	std::unordered_set<uevr::API::UObject*> absoluteScaleMeshes;
	void KeepAbsoluteScale(uevr::API::UObject* mesh);
	std::unordered_set<uevr::API::UObject*> shownAtEntry;
	std::unordered_map<uevr::API::UObject*, float> forcedWidgetOpacity;
	std::chrono::steady_clock::time_point crosshairEntryTime{};
	bool loggedShownAtEntry = false;
	std::unordered_set<uevr::API::UObject*> visibleOutside;
	std::chrono::steady_clock::time_point lastOutsideWidgetScan{};
	bool widgetDiffDone = false;
	std::unordered_map<int, std::array<float, 5>> crosshairMappingByMode; // centre x/y, target x/y, scale
	int widgetDiffCount = 0;
	std::string savedAhudCompat;
	bool loggedCrosshairSizes = false;
	std::string lastAhudValue;
	int ahudLogCount = 0;
	bool crosshairAimValid = false;
	float crosshairAimTanX = 0.0f, crosshairAimTanY = 0.0f;
	int crosshairDetailLogCount = 0;
	float crosshairScale = 1.0f;
	float crosshairActualX = 0.0f, crosshairActualY = 0.0f, crosshairTargetX = 0.0f, crosshairTargetY = 0.0f;
	int lastCrosshairMode = -1;
	int hudGateLogCount = 0;
	int lastHudWants = -1, lastHudWide = -1, lastHudWeapon = -2;
	std::chrono::steady_clock::time_point lastHudGateLog{};
	void ForceWidgetVisible(uevr::API::UObject* widget);
	uevr::API::UObject* crosshairHost = nullptr;
	bool crosshairHostFailed = false;
	uevr::API::UObject* GetCrosshairHost();
	void AttachCrosshairDot(uevr::API::UObject* dot, uevr::API::UObject* anchor);
	void KeepCrosshairAttached(uevr::API::UObject* anchor);
	std::chrono::steady_clock::time_point lastCrosshairLog{};
	uevr::API::UObject* GetCrosshairDot(uevr::API::UObject* anchor);
public:
	bool headAimActiveThisFrame = false;
	void SetCrosshairVisible(bool visible);
	void ProcessGameCrosshair(bool active);
	bool UsesScreenCrosshairAim() const;
private:

};
