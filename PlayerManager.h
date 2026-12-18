#pragma once

#define GLM_FORCE_QUAT_DATA_XYZW
#include "glm/glm.hpp"
#include <glm/gtc/type_ptr.hpp>

#include "uevr/API.hpp"
#include "Utilities.h"
#include "SettingsManager.h"

class PlayerManager {
private:
	SettingsManager* const settingsManager;

public:
	PlayerManager(SettingsManager* sm) : settingsManager(sm) {};
	glm::fvec3 actualPlayerPositionUE = { 0.0f, 0.0f, 0.0f };
	glm::fvec3 actualPlayerHeadPositionUE = { 0.0f, 0.0f, 0.0f };
	const glm::fvec3 defaultPlayerHeadLocalPositionUE = { 0.0f, 0.0f, 69.0f };
	const glm::fvec3 defaultBikeLocalOffsetUE = { 0.0f, -35.0f, 0.0f };
	uevr::API::UObject* playerController = nullptr;
	uevr::API::UObject* playerActor = nullptr;
	uevr::API::UObject* playerHead = nullptr;
	uevr::API::UObject* playerTorso = nullptr;
	bool isInControl = false;
	bool wasInControl = false;
	bool isInVehicle = false;
	bool wasInVehicle = false;
	// Same values as the San Andreas plugin so the Lua scripts and settings logic stay identical
	enum VehicleType {
		OnFoot = 4,
		CarOrBoat = 10,
		Bike = 13,
		Helicopter = 16,
		Plane = 19,
	};
	VehicleType vehicleType = OnFoot;
	VehicleType previousVehicleType = OnFoot;
	int rawVehicleType = -1; // Vice City CVehicle::m_vehType
	static VehicleType FromViceCityVehicleType(int vcType);
	std::string VehicleTypeToString(VehicleType type);
	bool shootFromCarInput = false;
	bool weaponWheelEnabled = false;

	void FetchPlayerUObjects();
	void RepositionUnhookedUobjects();
	bool GetHeadBoneWorldPosition(glm::fvec3& out);
	uevr::API::UObject* cachedActor = nullptr;
	uevr::API::UObject* cachedHead = nullptr;
	uevr::API::UObject* cachedTorso = nullptr;
	uevr::API::UObject* lastDumpedActor = nullptr;
	unsigned long long lastComponentSearch = 0;
	void FindComponentsByName(uevr::API::UObject* actor);
	// Vice City: the player is one skeletal mesh (no separate head/torso parts like CJ)
	bool singleMesh = false;
	std::wstring headBoneName;
	uevr::API::UObject* headBoneMesh = nullptr;
	void FindHeadBone(uevr::API::UObject* mesh);
	void SetHeadHidden(bool hidden);
	// Feet only body (like the SA mod, where only the shoes stay visible): after the game poses the single mesh,
	// Feet only body (like the SA mod, where only the shoes stay visible). The game's player mesh ignores bone
	// changes, so the material sections that are not shoes are hidden instead (ShowMaterialSection).
	void ApplyFeetOnly(bool enable);
	bool feetOnlyActive = false;           // only the shoe sections are shown
	bool FeetOnlyWanted() const;
	glm::fvec3 cachedHeadWorld = { 0.0f, 0.0f, 0.0f };
	bool cachedHeadValid = false;
	unsigned long long lastActorSearch = 0;
private:
	uevr::API::UObject* feetMesh = nullptr;     // mesh the sections were set on
	int feetState = -1;                          // -1 unknown, 0 all shown, 1 shoes only, 2 no shoe section (whole body hidden)
	unsigned long long lastFeetApply = 0;
	std::vector<bool> shoeSlots;
	bool FindShoeSlots(uevr::API::UObject* mesh);
	void ShowSections(uevr::API::UObject* mesh, bool shoesOnly);
public:
	size_t lastLoggedCandidateCount = 99999;
	uevr::API::UObject* lastLoggedActor = reinterpret_cast<uevr::API::UObject*>(1);
	uevr::API::UObject* lastLoggedHead = reinterpret_cast<uevr::API::UObject*>(1);
};
