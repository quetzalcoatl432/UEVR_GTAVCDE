#include <algorithm>
#include <functional>
#include "WeaponManager.h"

void WeaponManager::UpdateActualWeaponMesh()
{
	if (settingsManager->debugMod) uevr::API::get()->log_info("UpdateActualWeaponMesh()");

	if (cameraController->IsGameCameraView() && cameraController->WasGameCameraView())
		return;
	// Camera view ended: put the camera back in the hand before looking for the weapon among the player attachments
	if (cameraDetachedMesh != nullptr && cameraController->currentCameraMode != CameraController::Camera)
		ReattachCameraMesh();

	// Vice City: the player blueprint lives under /Game/ViceCity, so it's found through its native
	// base class (GTAPlayerActor) by PlayerManager instead of a hardcoded San Andreas path.
	static auto gta_StaticMeshComponent_c = uevr::API::get()->find_uobject<uevr::API::UClass>(L"Class /Script/Engine.StaticMeshComponent");

	torso = playerManager->playerTorso;
	if (torso == nullptr || playerManager->playerController == nullptr || gta_StaticMeshComponent_c == nullptr)
	{
		static bool logged = false;
		if (!logged) { Utilities::Probe("player torso not found yet."); logged = true; }
		torso = nullptr;
		currentWeaponEquipped = Unarmed;
		firstWeaponMesh = nullptr;
		firstWeaponStaticMesh = nullptr;
		secondWeaponMesh = nullptr;
		secondWeaponStaticMesh = nullptr;
		return;
	}
	const auto& torsoChildren = torso->get_property<uevr::API::TArray<uevr::API::UObject*>>(L"AttachChildren");
	// Diagnostics (ProbeLog=true): the component tree under the player mesh, three levels, logged when it changes,
	// to see where the game attaches the weapon (GTA III may not use the Vice City layout below).
	if (Utilities::probeEnabled) {
		static std::wstring lastTree;
		static int treeLogs = 0;
		std::wstring tree;
		std::function<void(uevr::API::UObject*, int)> walk = [&](uevr::API::UObject* c, int depth) {
			if (c == nullptr || depth > 3 || tree.size() > 6000) return;
			tree += std::wstring(depth * 2, L' ') + c->get_fname()->to_string() + L" [" + c->get_class()->get_fname()->to_string() + L"]";
			if (c->is_a(gta_StaticMeshComponent_c)) {
				auto sm = c->get_property<uevr::API::UObject*>(L"StaticMesh");
				tree += L" mesh=" + (sm ? sm->get_fname()->to_string() : std::wstring(L"none"));
			}
			auto socket = c->get_property_data<uevr::API::FName>(L"AttachSocketName");
			if (socket) tree += L" socket=" + socket->to_string();
			tree += L"\n";
			const auto& kids = c->get_property<uevr::API::TArray<uevr::API::UObject*>>(L"AttachChildren");
			for (auto k : kids) walk(k, depth + 1);
		};
		walk(torso, 0);
		if (tree != lastTree && treeLogs < 15) {
			lastTree = tree;
			treeLogs++;
			Utilities::Probe("player mesh component tree:\n%ls", tree.c_str());
		}
	}
	uevr::API::UObject* firstWeaponMeshFetch = nullptr;
	uevr::API::UObject* secondWeaponMeshFetch = nullptr;

	for (auto child : torsoChildren) {
		if (child == nullptr || child->is_a(gta_StaticMeshComponent_c))
			continue;
		const auto& grandChildren = child->get_property<uevr::API::TArray<uevr::API::UObject*>>(L"AttachChildren");
		if (grandChildren.count <= 0 || grandChildren.data == nullptr)
			continue;
		// If dual wield, fetch second weapon
		if (firstWeaponMeshFetch != nullptr && secondWeaponMeshFetch == nullptr) {
			secondWeaponMeshFetch = grandChildren.data[0];
		}
		if (firstWeaponMeshFetch == nullptr) {
			firstWeaponMeshFetch = grandChildren.data[0];
		}
	}

	if (firstWeaponMeshFetch != nullptr && firstWeaponMeshFetch->is_a(gta_StaticMeshComponent_c) &&
		firstWeaponMeshFetch->get_property<uevr::API::UObject*>(L"StaticMesh") != nullptr)
	{
		firstWeaponMesh = firstWeaponMeshFetch;
		firstWeaponStaticMesh = firstWeaponMesh->get_property<uevr::API::UObject*>(L"StaticMesh");
	}
	else
	{
		currentWeaponEquipped = Unarmed;
		firstWeaponMesh = nullptr;
		firstWeaponStaticMesh = nullptr;
		return;
	}

	if (secondWeaponMeshFetch != nullptr && secondWeaponMeshFetch->is_a(gta_StaticMeshComponent_c) &&
		secondWeaponMeshFetch->get_property<uevr::API::UObject*>(L"StaticMesh") != nullptr)
	{
		secondWeaponMesh = secondWeaponMeshFetch;
		secondWeaponStaticMesh = secondWeaponMesh->get_property<uevr::API::UObject*>(L"StaticMesh");
	}
	else
	{
		secondWeaponMesh = nullptr;
		secondWeaponStaticMesh = nullptr;
	}

	if (!cameraController->IsGameCameraView() && (!playerManager->isInVehicle || 
		cameraController->currentCameraMode == CameraController::AimWeaponFromCar ))
	{
		auto motionState = uevr::API::UObjectHook::get_or_add_motion_controller_state(firstWeaponMesh);
		glm::fquat defaultWeaponRotationQuat = glm::fquat(defaultWeaponRotationEuler);
		UEVR_Quaternionf defaultWeaponRotationQuat_UEVR = { defaultWeaponRotationQuat.w , defaultWeaponRotationQuat.x, defaultWeaponRotationQuat.y, defaultWeaponRotationQuat.z };
		motionState->set_rotation_offset(&defaultWeaponRotationQuat_UEVR);
		motionState->set_hand(settingsManager->leftHandedMode != SettingsManager::Disabled ? 0 : 1);
		motionState->set_permanent(true);
		// Feet only body: the hand bones are collapsed, keep the weapon at its own scale
		if (playerManager->FeetOnlyWanted()) {
			KeepAbsoluteScale(firstWeaponMesh);
			KeepAbsoluteScale(secondWeaponMesh);
		}
		if (secondWeaponMesh != nullptr)
		{
			auto motionState = uevr::API::UObjectHook::get_or_add_motion_controller_state(secondWeaponMesh);
			glm::fquat defaultWeaponRotationQuat = glm::fquat(defaultWeaponRotationEuler);
			UEVR_Quaternionf defaultWeaponRotationQuat_UEVR = { defaultWeaponRotationQuat.w , defaultWeaponRotationQuat.x, defaultWeaponRotationQuat.y, defaultWeaponRotationQuat.z };
			motionState->set_rotation_offset(&defaultWeaponRotationQuat_UEVR);
			motionState->set_hand(settingsManager->leftHandedMode != SettingsManager::Disabled ? 1 : 0);
			motionState->set_permanent(true);
		}
	}
	if ((!cameraController->IsGameCameraView() && playerManager->isInVehicle && !playerManager->wasInVehicle) && 
		cameraController->currentCameraMode != CameraController::AimWeaponFromCar)
	{
		uevr::API::UObjectHook::remove_motion_controller_state(firstWeaponMesh);
		if (secondWeaponMesh != nullptr)
			uevr::API::UObjectHook::remove_motion_controller_state(secondWeaponMesh);
	}

	std::wstring weaponName = firstWeaponStaticMesh->get_fname()->to_string();
	
	// Look up the weapon in the map
	auto it = weaponNameToIndex.find(weaponName);
	if (it != weaponNameToIndex.end()) {
		currentWeaponEquipped = static_cast<WeaponType>(it->second);
	}
	else {
		// Unknown Vice City weapon: aim along the mesh forward vector
		currentWeaponEquipped = GenericRanged;
	}
	if (weaponName != lastLoggedWeaponName) {
		lastLoggedWeaponName = weaponName;
		if (settingsManager->probeLog)
			Utilities::Probe("weapon mesh: %ls -> type %d", weaponName.c_str(), (int)currentWeaponEquipped);
	}

	if (previousWeaponEquipped != currentWeaponEquipped)
	{
		ResetShootingState();
	}
}

void WeaponManager::ResetShootingState()
{
	firstWeaponIsShooting = false;
	secondWeaponIsShooting = false;
	firstWeaponShotDone = false;
	firstWeaponLastParticleShot = nullptr;
	secondWeaponLastParticleShot = nullptr;
}

// The SA plugin hides the "BulletTrace" mesh of the water actor at a hardcoded San Andreas path.
// Vice City: look for any component named BulletTrace instead, retried until found.
void WeaponManager::HideBulletTrace()
{
	if (bulletTraceHidden)
		return;
	// Vice City may not have it at all: give up after a minute of retries instead of scanning forever
	static int tries = 0;
	if (++tries > 12) return;
	static auto procMesh_c = uevr::API::get()->find_uobject<uevr::API::UClass>(L"Class /Script/ProceduralMeshComponent.ProceduralMeshComponent");
	if (procMesh_c == nullptr)
		return;
	for (auto obj : uevr::API::UObjectHook::get_objects_by_class(procMesh_c, false)) {
		if (obj != nullptr && obj->get_fname()->to_string() == L"BulletTrace") {
			obj->set_bool_property(L"bVisible", false);
			bulletTraceHidden = true;
			Utilities::Probe("BulletTrace hidden: %ls", obj->get_full_name().c_str());
		}
	}
}

// The muzzle flash is attached to the weapon mesh at the muzzle, pointing along the barrel. Its transform in the mesh
// frame gives the real barrel line of meshes that don't point along their forward axis.
// Learnt barrel lines are kept in the profile (GTAVCDE_muzzle.txt), so only the very first shot of each gun is off.
void WeaponManager::LoadMuzzleFile()
{
	muzzleFileLoaded = true;
	FILE* f = fopen(settingsManager->GetProfileFilePath("GTAVCDE_muzzle.txt").c_str(), "r");
	if (!f) return;
	char name[128]; MuzzleCal c{};
	while (fscanf(f, "%127s %f %f %f %f %f %f", name, &c.offset.x, &c.offset.y, &c.offset.z, &c.dir.x, &c.dir.y, &c.dir.z) == 7) {
		std::string n(name);
		muzzleCalibration[std::wstring(n.begin(), n.end())] = c;
	}
	fclose(f);
	Utilities::Probe("muzzle: %d guns loaded from GTAVCDE_muzzle.txt", (int)muzzleCalibration.size());
}

void WeaponManager::SaveMuzzleFile()
{
	FILE* f = fopen(settingsManager->GetProfileFilePath("GTAVCDE_muzzle.txt").c_str(), "w");
	if (!f) return;
	for (auto& [w, c] : muzzleCalibration) {
		std::string n(w.begin(), w.end());
		fprintf(f, "%s %.4f %.4f %.4f %.5f %.5f %.5f\n", n.c_str(), c.offset.x, c.offset.y, c.offset.z, c.dir.x, c.dir.y, c.dir.z);
	}
	fclose(f);
}

// Muzzle socket of the weapon's static mesh (UStaticMeshSocket: name, location and rotation in the mesh frame).
// Every socket is logged once; one named like a flash / muzzle gives the barrel end, and its rotation the barrel
// direction when that is roughly forward.
bool WeaponManager::ReadSocketMuzzle(uevr::API::UObject* weaponMesh, MuzzleCal& out)
{
	auto sm = weaponMesh ? weaponMesh->get_property<uevr::API::UObject*>(L"StaticMesh") : nullptr;
	if (sm == nullptr) return false;
	auto sockets = sm->get_property_data<uevr::API::TArray<uevr::API::UObject*>>(L"Sockets");
	Utilities::ParameterSingleVector3 scale;
	weaponMesh->call_function(L"K2_GetComponentScale", &scale);
	float s = scale.vec3Value.x > 0.0001f ? scale.vec3Value.x : 1.0f;
	bool found = false;
	std::wstring list;
	if (sockets != nullptr) {
		for (auto sock : *sockets) {
			if (sock == nullptr) continue;
			auto name = sock->get_property_data<uevr::API::FName>(L"SocketName");
			auto loc = sock->get_property_data<glm::fvec3>(L"RelativeLocation");
			auto rot = sock->get_property_data<Utilities::FRotator>(L"RelativeRotation");
			std::wstring n = name ? name->to_string() : L"?";
			wchar_t b[160];
			swprintf(b, 160, L" %ls(%.1f %.1f %.1f | p%.1f y%.1f r%.1f)", n.c_str(), loc ? loc->x : 0.0f, loc ? loc->y : 0.0f, loc ? loc->z : 0.0f,
				rot ? rot->pitch : 0.0f, rot ? rot->yaw : 0.0f, rot ? rot->roll : 0.0f);
			list += b;
			std::wstring lower = n;
			for (auto& c : lower) c = (wchar_t)towlower(c);
			if (found || loc == nullptr || (lower.find(L"flash") == std::wstring::npos && lower.find(L"muzzle") == std::wstring::npos)) continue;
			out.offset = *loc * s;
			out.dir = glm::fvec3(1.0f, 0.0f, 0.0f);
			if (rot != nullptr) {
				const float d = 3.14159265f / 180.0f;
				glm::fvec3 v(cosf(rot->pitch * d) * cosf(rot->yaw * d), cosf(rot->pitch * d) * sinf(rot->yaw * d), sinf(rot->pitch * d));
				if (v.x > cosf(25.0f * d)) out.dir = v; // else the socket is not oriented along the barrel: keep forward
			}
			found = true;
		}
	}
	Utilities::Probe("muzzle %ls: model sockets%ls -> %s", lastLoggedWeaponName.c_str(), list.empty() ? L" none" : list.c_str(),
		found ? "muzzle socket used for aim" : "no muzzle socket, aiming from the mesh origin");
	return found;
}

void WeaponManager::LearnMuzzle(uevr::API::UObject* weaponMesh, uevr::API::UObject* particle)
{
	if (IsMeleeOrUnarmed()) return; // thrown weapons (molotov fire) are not guns
	if (!muzzleFileLoaded) LoadMuzzleFile();
	if (weaponMesh == nullptr || lastLoggedWeaponName.empty() || muzzleCalibration.count(lastLoggedWeaponName)) return;
	if (!uevr::API::UObjectHook::exists(particle)) return;
	Utilities::ParameterSingleVector3 wLoc, wF, wR, wU, pLoc, pF, pR, pU;
	weaponMesh->call_function(L"K2_GetComponentLocation", &wLoc);
	weaponMesh->call_function(L"GetForwardVector", &wF);
	weaponMesh->call_function(L"GetRightVector", &wR);
	weaponMesh->call_function(L"GetUpVector", &wU);
	particle->call_function(L"K2_GetComponentLocation", &pLoc);
	particle->call_function(L"GetForwardVector", &pF);
	particle->call_function(L"GetRightVector", &pR);
	particle->call_function(L"GetUpVector", &pU);
	auto local = [&](const glm::fvec3& v) { return glm::fvec3(glm::dot(v, wF.vec3Value), glm::dot(v, wR.vec3Value), glm::dot(v, wU.vec3Value)); };
	glm::fvec3 offset = local(pLoc.vec3Value - wLoc.vec3Value);
	glm::fvec3 dir = local(pF.vec3Value);
	glm::fvec3 dirR = local(pR.vec3Value), dirU = local(pU.vec3Value);
	float len = glm::length(dir);
	if (len < 0.5f) return;
	dir /= len;
	float angle = acosf(std::clamp(dir.x, -1.0f, 1.0f)) * 57.2958f;
	// only a flash pointing roughly forward can be the barrel (a sprite flash may have another orientation)
	bool used = angle < 25.0f && glm::length(offset) < 200.0f;
	if (used) { muzzleCalibration[lastLoggedWeaponName] = { offset, dir }; SaveMuzzleFile(); }
	if (muzzleLogged.insert(lastLoggedWeaponName).second) {
		auto socket = particle->get_property_data<uevr::API::FName>(L"AttachSocketName");
		Utilities::Probe("muzzle %ls: %ls [%ls] socket %ls offset (%.1f %.1f %.1f) dir (%.3f %.3f %.3f) %.1f deg off forward, right (%.2f %.2f %.2f) up (%.2f %.2f %.2f) -> %s",
			lastLoggedWeaponName.c_str(), particle->get_fname()->to_string().c_str(), particle->get_class()->get_fname()->to_string().c_str(),
			socket ? socket->to_string().c_str() : L"?", offset.x, offset.y, offset.z, dir.x, dir.y, dir.z, angle,
			dirR.x, dirR.y, dirR.z, dirU.x, dirU.y, dirU.z, used ? "used for aim" : "ignored");
	}
}

void WeaponManager::UpdateShootingState(bool firstWeapon)
{
	uevr::API::UObject* weaponMesh = firstWeapon ? firstWeaponMesh : secondWeaponMesh;
	std::vector<uevr::API::UObject*>& previousParticles = firstWeapon ? firstWeaponPreviousParticles : secondWeaponPreviousParticles;

	if (!weaponMesh)
		return;

	const auto& childrenParticle = weaponMesh->get_property<uevr::API::TArray<uevr::API::UObject*>>(L"AttachChildren");
	int particleCount = childrenParticle.count;
	//uevr::API::get()->log_info("particle count %s = %i", firstWeapon ? "first weapon : " : "second weapon : ", particleCount);
	//uevr::API::get()->log_info("previousParticleCount %s = %i", firstWeapon ? "first weapon : " : "second weapon : ", previousParticleCount);

	bool newParticleDetected = false;

    for (size_t i = 0; i < childrenParticle.count; ++i)
    {
        auto particle = childrenParticle.data[i];
        // check if this particle is in the previousParticles
        if (std::find(previousParticles.begin(), previousParticles.end(), particle) == previousParticles.end())
        {
            newParticleDetected = true;
			if (firstWeapon && particle != nullptr && memoryManager->IsViceCity() && settingsManager->muzzleAim)
				LearnMuzzle(weaponMesh, particle);
			/*uevr::API::get()->log_info("childrenParticle.data[i] = %ls", childrenParticle.data[i]->get_fname()->to_string().c_str());*/
            break;
        }
    }

    // Cache the current particles for next frame
    previousParticles.clear();
    for (size_t i = 0; i < childrenParticle.count; ++i)
        previousParticles.push_back(childrenParticle.data[i]);

	// A false positive detection sometimes happens the frame after a detection. Resetting and returning here
	// allows to discard it. No weapon can shoot on two consecutive frames anyway.
	if (firstWeaponIsShooting || secondWeaponIsShooting)
	{
		firstWeaponIsShooting = false;
		secondWeaponIsShooting = false;
		return;
	}

	if (newParticleDetected)
	{
		if (!secondWeaponMesh)
		{
			firstWeaponIsShooting = true;
			return;
		}

		//dual wield
		if (firstWeapon)
		{
			firstWeaponIsShooting = true;
			firstWeaponShotDone = true;
		}
		else
		{
			secondWeaponIsShooting = true;
			firstWeaponShotDone = false;
		}
	}
}

void WeaponManager::ProcessAiming(bool firstWeapon)
{
	if (settingsManager->debugMod) uevr::API::get()->log_info("UpdateAimingVectors()");

	if (!firstWeapon && !secondWeaponMesh)
		return;

	if (cameraController->IsGameCameraView())
	{
		cameraController->forwardVectorUE = glm::fvec3(
			*(reinterpret_cast<float*>(memoryManager->aimForwardVectorAddresses[0])),
			-*(reinterpret_cast<float*>(memoryManager->aimForwardVectorAddresses[1])),
			*(reinterpret_cast<float*>(memoryManager->aimForwardVectorAddresses[2]))
		);
		return;
	}

	// Vice City: helicopter gunner missions (HelicannonFirstPerson, M60). The game draws the crosshair at the
	// centre of its camera, so aiming with the head (crosshair on the gaze, UI following the view) is usable.
	// Same for the sniper / laser scope / rocket launcher first person views: the game draws its 2D scope reticle
	// with the same HUD code, centred on the view, so the shot goes through the reticle where the head looks.
	if (UsesScreenCrosshairAim())
	{
		if (ProcessHeadAim())
			return;
	}
	
	// If not aiming, synchronise the aiming vector with the camera matrix (prevents the radar from following the gun orientation)
	if (!playerManager->isInVehicle && camModsRequiringAimHandling.find((int)cameraController->currentCameraMode) == camModsRequiringAimHandling.end() &&
		settingsManager->extraAimCameraModes.find((int)cameraController->currentCameraMode) == settingsManager->extraAimCameraModes.end()) //check if the current camera mode is in the aiming cam, if not, return
	{
		*(reinterpret_cast<float*>(memoryManager->cameraPositionAddresses[0])) = cameraController->cameraMatrixValues[12];
		*(reinterpret_cast<float*>(memoryManager->cameraPositionAddresses[1])) = cameraController->cameraMatrixValues[13];
		*(reinterpret_cast<float*>(memoryManager->cameraPositionAddresses[2])) = cameraController->cameraMatrixValues[14];

		*(reinterpret_cast<float*>(memoryManager->aimForwardVectorAddresses[0])) = cameraController->cameraMatrixValues[4];
		*(reinterpret_cast<float*>(memoryManager->aimForwardVectorAddresses[1])) = cameraController->cameraMatrixValues[5];
		*(reinterpret_cast<float*>(memoryManager->aimForwardVectorAddresses[2])) = cameraController->cameraMatrixValues[6];
		return;
	}
	
	uevr::API::UObject* weaponMesh = firstWeapon ? firstWeaponMesh : secondWeaponMesh;

	if (weaponMesh != nullptr) {
		Utilities::ParameterSingleVector3 forwardVector_params;
		Utilities::ParameterSingleVector3 upVector_params;
		Utilities::ParameterSingleVector3 rightVector_params;
		weaponMesh->call_function(L"GetForwardVector", &forwardVector_params);
		weaponMesh->call_function(L"GetUpVector", &upVector_params);
		weaponMesh->call_function(L"GetRightVector", &rightVector_params);

		glm::fvec3 point1Offsets = { 0.0f, 0.0f, 0.0f };
		glm::fvec3 point2Offsets = { 0.0f, 0.0f, 0.0f };
		bool socketAvailable = true;
		bool sprayWeapon = false;
		bool meleeWeapon = false;
		float offset = 0.0f;
		bool firstPersonView = cameraController->currentCameraMode == CameraController::HelicannonFirstPerson;

		//mesh alignement weapon offsets
		switch (currentWeaponEquipped)
		{
			// Offsets taken from the game's 3D models in Blender by taking 2 points aligned with the barrel. Units is centimeters. 
			// Y axis is inversed in Blender.
			// We then add some slight offsets manually depending on the aiming tests done ingame.
		case Pistol :
			point1Offsets = { 2.82819, -2.52103, 9.92684 };
			point2Offsets = { 21.7272, -3.89487, 12.9088 + 0.2 };
			break;
		case PistolSilenced :
			point1Offsets = { 2.80735, -2.52308, 9.9193 };
			point2Offsets = { 17.3316, -3.5591 + 0.1, 12.2129 + 0.6 };
			break;
		case DesertEagle :
			point1Offsets = { 7.06492 , -2.25853 , 11.9386 + 0.5 };
			point2Offsets = { 33.5914, -1.46079 - 0.5, 11.9439 - 0.5 };
			break;
		case Shotgun :
			point1Offsets = { 31.3429, -0.670153, 15.2663 };
			point2Offsets = { 73.6795 , 4.2357 - 1 , 22.2237 - 2 };
			break;
		case Sawnoff :
			point1Offsets = { 21.2896, -2.13098 , 13.0224 };
			point2Offsets = { 55.8867 , -2.10406 - 1, 16.3934 - 2 };
			break;
		case Spas12 :
			point1Offsets = { 51.9659 , 1.30133, 19.5475 };
			point2Offsets = { 70.459 , 3.20646 , 22.5404 };
			break;
		case MicroUzi:
			point1Offsets = { -0.267532, -2.19868 , 10.2951 };
			point2Offsets = { 12.9468 , -0.996034 + 0.4, 11.293 + 0.9 };
			break;
		case Mp5:
			point1Offsets = { 6.8924, -1.74509 , 19.3761 };
			point2Offsets = { 21.3778 , 0.000536 + 0.2, 21.2535 + 1 };
			break;
		case Ak47:
			offset = firstPersonView ? 0.0f : -0.2f;
			point1Offsets = { 3.8416 , -2.83908, 14.3539 };
			point2Offsets = { 36.3719, 0.193737 + offset, 16.1544 + offset };
			break;
		case M4:
			point1Offsets = { 5.85945 , -1.78476 , 15.1271 };
			point2Offsets = { 60.0434  , 2.99539 - 1 , 16.4006 - 1.5 };
			break;
		case Tec9:
			point1Offsets = { 1.1631 , -3.60654, 11.7162 };
			point2Offsets = { 24.9241 , -3.60654, 13.9038 - 1 };
			break;
		case Rifle : //"cuntgun"
			point1Offsets = { 7.92837 , -3.48911 , 11.4936 };
			point2Offsets = { 71.2598, 4.09339 - 0.75, 20.9391 - 1.5 };
			break;
		case Sniper :
			// The San Andreas barrel points (5.9,-2.8,13.2)->(30.7,-0.2,15.7) are ~8 deg off the Vice City sniper's
			// forward axis. Vice City weapon meshes point along their forward vector (the generic aim works for
			// the M60, Ingram, Ruger...), so aim along it. GTAVCDE_Scope.lua looks along the same axis.
			socketAvailable = false;
			break;
		case RocketLauncher :
			//point1Offsets = { 2.41748 , -3.88386 , 14.4056 };
			//point2Offsets = { 29.0589, -3.88386, 14.4056 };
			point1Offsets = { 0.0f , 0.0f, 0.0f };
			point2Offsets = { 0.0f , 0.0f, 0.0f };
			socketAvailable = false;
			break;
		case RocketLauncherHs : // RocketLauncherHeatSeek
			//point1Offsets = { -57.665 , -3.74195 , 20.2618 };
			//point2Offsets = { 34.8035, -3.52085 , 20.1928 };
			point1Offsets = { 0.0f , 0.0f, 0.0f };
			point2Offsets = { 0.0f , 0.0f, 0.0f };
			socketAvailable = false;
			break;
		case Flamethrower :
			point1Offsets = { 48.0165 , -1.65182 , 16.1683 };
			point2Offsets = { 76.7885, 0.537026 , 31.6837 };
			sprayWeapon = true;
			break;
		case Minigun :
			point1Offsets = { 48.1025 , -2.9978 , 14.3878 };
			point2Offsets = { 86.6453 , 0.429413 /*- 0.5*/ , 35.9644 /*- 0.5 */};
			break;
		case SprayCan:
			/*point1Offsets = { 2.82819, -2.52103, 9.92684 };
			point2Offsets = { 21.7272, -3.89487, 12.9088 };*/
			point1Offsets = { 0.0f , 0.0f, 0.0f };
			point2Offsets = { 0.0f , 0.0f, 0.0f };
			sprayWeapon = true;
			socketAvailable = false;
			break;
		case Extinguisher:
			/*point1Offsets = { 2.82819, -2.52103, 9.92684 };
			point2Offsets = { 21.7272, -3.89487, 12.9088 };*/
			point1Offsets = { 0.0f , 0.0f, 0.0f };
			point2Offsets = { 0.0f , 0.0f, 0.0f };
			sprayWeapon = true;
			socketAvailable = false;
			break;
		case Camera:
			point1Offsets = { 13.8476, -11.6162, 1.72577 };
			point2Offsets = { 27.6432, -11.6162, 2.84382 };
			socketAvailable = false;
			break;
		case GenericRanged:
			// No measured barrel offsets: use the mesh position and forward vector
			socketAvailable = false;
			break;

		default:
			point1Offsets = { 0.0f , 0.0f, 0.0f };
			point2Offsets = { 0.0f , 0.0f, 0.0f };
			socketAvailable = false;
			meleeWeapon = true;
			break;
		}

		// GTA III: the barrel points above were measured on the San Andreas meshes and tilt the aim ~9 degrees up and
		// ~4 degrees sideways on the GTA III models, which point along their forward axis. Aim along that axis from the
		// mesh position (like the Vice City generic aim) for every firearm.
		if (!memoryManager->IsViceCity() && !meleeWeapon) {
			socketAvailable = false;
			point1Offsets = { 0.0f, 0.0f, 0.0f };
			point2Offsets = { 0.0f, 0.0f, 0.0f };
		}

		glm::fvec3 point1Position = { 0.0f , 0.0f, 0.0f };
		glm::fvec3 point2Position = { 0.0f , 0.0f, 0.0f };
		glm::fvec3 aimingDirection = { 0.0f , 0.0f, 0.0f };

		if (socketAvailable && !meleeWeapon)
		{
			Utilities::ParameterGetSocketLocation socketLocation_params;
			socketLocation_params.inSocketName = uevr::API::FName(L"gunflash");
			weaponMesh->call_function(L"GetSocketLocation", &socketLocation_params);

			point1Position = Utilities::OffsetLocalPositionFromWorld(socketLocation_params.outLocation, forwardVector_params.vec3Value, upVector_params.vec3Value, rightVector_params.vec3Value, point1Offsets);
			point2Position = Utilities::OffsetLocalPositionFromWorld(socketLocation_params.outLocation, forwardVector_params.vec3Value, upVector_params.vec3Value, rightVector_params.vec3Value, point2Offsets);

			aimingDirection = glm::normalize(point2Position - point1Position);

			//The code below compensate for the over the shoulder camera offset. When in 3rd person, this game's crosshair is not centered.
			//The game calculate it's aiming vector with the camera direction. We move and align this camera with the gun mesh
			//so the game can still use the camera values to calculate the shoot traces.
			//Hacky but functional, if someday this game gets proper reverse engineered we should be able to do better.
			if (!firstPersonView)
			{
				glm::fvec3 projectedToFloorVector = glm::fvec3(aimingDirection.x, aimingDirection.y, 0.0);

				// Safeguard: Normalize projectedToFloorVector only if valid
				if (glm::length(projectedToFloorVector) > 0.0f) {
					projectedToFloorVector = glm::normalize(projectedToFloorVector);
				}
				else {
					projectedToFloorVector = glm::fvec3(1.0f, 0.0f, 0.0f); // Fallback vector
				}

				glm::fvec3 yawRight = glm::cross(glm::fvec3(0.0f, 0.0f, 1.0f), projectedToFloorVector);
				if (glm::length(yawRight) > 0.0f) {
					yawRight = glm::normalize(yawRight);
				}
				else {
					yawRight = glm::fvec3(0.0f, -1.0f, 0.0f); // Fallback vector if collinear
				}


				glm::fvec3 yawUp = glm::cross(yawRight, projectedToFloorVector);
				if (glm::length(yawUp) > 0.0f) {
					yawUp = glm::normalize(yawUp);
				}
				else {
					yawUp = glm::fvec3(0.0f, 0.0f, 1.0f); // Fallback vector
				}

				point2Position = Utilities::OffsetLocalPositionFromWorld(point2Position, projectedToFloorVector, yawUp, yawRight, crosshairOffset);
			}

			// Safeguard: Recalculate aiming direction and normalize
			aimingDirection = point2Position - point1Position;
			if (glm::length(aimingDirection) > 0.0f) {
				aimingDirection = glm::normalize(aimingDirection);
			}
			else {
				aimingDirection = glm::fvec3(1.0f, 0.0f, 0.0f); // Fallback vector
			}
		}
		else
		{
			Utilities::ParameterSingleVector3 componentToWorld_params;
			weaponMesh->call_function(L"K2_GetComponentLocation", &componentToWorld_params);
			
			if (glm::length(point1Offsets) > 0.0f && glm::length(point2Offsets) > 0.0f)
			{
				point1Position = Utilities::OffsetLocalPositionFromWorld(componentToWorld_params.vec3Value, forwardVector_params.vec3Value, upVector_params.vec3Value, rightVector_params.vec3Value, point1Offsets);
				point2Position = Utilities::OffsetLocalPositionFromWorld(componentToWorld_params.vec3Value, forwardVector_params.vec3Value, upVector_params.vec3Value, rightVector_params.vec3Value, point2Offsets);
				aimingDirection = glm::normalize(point2Position - point1Position);
			}
			else
			{
				point1Position = componentToWorld_params.vec3Value;
				aimingDirection = forwardVector_params.vec3Value;
				// Sniper: shoot from the scope camera of GTAVCDE_Scope.lua (relative location 30.7, -0.2, 15.7 cm, looking
				// along the mesh forward axis). The scope only shows ~1-2.6 degrees, so the 16 cm between the mesh origin
				// and the scope camera moved the impact far from the scope centre.
				if (currentWeaponEquipped == Sniper)
					point1Position += forwardVector_params.vec3Value * settingsManager->scopeOffset.x +
						rightVector_params.vec3Value * settingsManager->scopeOffset.y + upVector_params.vec3Value * settingsManager->scopeOffset.z;
			}
		}

		// Vice City: barrel line learnt from the muzzle flash (first shot of the gun), for every gun but the scoped /
		// rocket / camera / spray ones (aimed with the head or the scope camera)
		if (memoryManager->IsViceCity() && settingsManager->muzzleAim && !meleeWeapon && !sprayWeapon &&
			currentWeaponEquipped != Sniper && currentWeaponEquipped != RocketLauncher && currentWeaponEquipped != RocketLauncherHs &&
			currentWeaponEquipped != Camera) {
			if (!muzzleFileLoaded) LoadMuzzleFile();
			const MuzzleCal* cal = nullptr;
			auto learnt = muzzleCalibration.find(lastLoggedWeaponName);
			if (learnt != muzzleCalibration.end()) cal = &learnt->second;
			else {
				// no flash seen on this gun: the muzzle socket of the weapon model, if it has one
				auto sc = socketMuzzle.find(lastLoggedWeaponName);
				if (sc == socketMuzzle.end()) {
					MuzzleCal c{};
					bool ok = ReadSocketMuzzle(weaponMesh, c);
					sc = socketMuzzle.emplace(lastLoggedWeaponName, std::make_pair(ok, c)).first;
				}
				if (sc->second.first) cal = &sc->second.second;
			}
			if (cal != nullptr) {
				Utilities::ParameterSingleVector3 meshLoc;
				weaponMesh->call_function(L"K2_GetComponentLocation", &meshLoc);
				const glm::fvec3& f = forwardVector_params.vec3Value, & r = rightVector_params.vec3Value, & u = upVector_params.vec3Value;
				point1Position = meshLoc.vec3Value + f * cal->offset.x + r * cal->offset.y + u * cal->offset.z;
				glm::fvec3 d = f * cal->dir.x + r * cal->dir.y + u * cal->dir.z;
				if (glm::length(d) > 0.0f) aimingDirection = glm::normalize(d);
			}
		}

		calculatedAimForward = {aimingDirection.x, -aimingDirection.y, aimingDirection.z};
		calculatedAimPosition = { point1Position.x * 0.01f, -point1Position.y * 0.01f, point1Position.z * 0.01f};

		// If in vehicle, just use the forwardVector of the camera matrix
		if (playerManager->isInVehicle && cameraController->currentCameraMode != CameraController::AimWeaponFromCar || meleeWeapon)
		{
			//uevr::API::get()->log_info("UpdateAimingVectors isInVehicle");
			//forward vector
			*(reinterpret_cast<float*>(memoryManager->aimForwardVectorAddresses[0])) = cameraController->cameraMatrixValues[4];
			*(reinterpret_cast<float*>(memoryManager->aimForwardVectorAddresses[1])) = cameraController->cameraMatrixValues[5];
			*(reinterpret_cast<float*>(memoryManager->aimForwardVectorAddresses[2])) = cameraController->cameraMatrixValues[6];
		}
		else
		{
			//Apply new values to memory
			*(reinterpret_cast<float*>(memoryManager->cameraPositionAddresses[0])) = calculatedAimPosition.x;
			*(reinterpret_cast<float*>(memoryManager->cameraPositionAddresses[1])) = calculatedAimPosition.y;
			*(reinterpret_cast<float*>(memoryManager->cameraPositionAddresses[2])) = calculatedAimPosition.z;

			*(reinterpret_cast<float*>(memoryManager->aimForwardVectorAddresses[0])) = calculatedAimForward.x;
			*(reinterpret_cast<float*>(memoryManager->aimForwardVectorAddresses[1])) = calculatedAimForward.y;
			*(reinterpret_cast<float*>(memoryManager->aimForwardVectorAddresses[2])) = calculatedAimForward.z;
		}
		// SA wrote the spray weapons up/down aim to a dedicated address. Not mapped for Vice City.
		(void)sprayWeapon;
	}
	else //if player unarmed
	{
		*(reinterpret_cast<float*>(memoryManager->cameraPositionAddresses[0])) = playerManager->actualPlayerPositionUE.x * 0.01f;
		*(reinterpret_cast<float*>(memoryManager->cameraPositionAddresses[1])) = -playerManager->actualPlayerPositionUE.y * 0.01f;
		*(reinterpret_cast<float*>(memoryManager->cameraPositionAddresses[2])) = playerManager->actualPlayerPositionUE.z * 0.01f;

		*(reinterpret_cast<float*>(memoryManager->aimForwardVectorAddresses[0])) = cameraController->cameraMatrixValues[4];
		*(reinterpret_cast<float*>(memoryManager->aimForwardVectorAddresses[1])) = cameraController->cameraMatrixValues[5];
		*(reinterpret_cast<float*>(memoryManager->aimForwardVectorAddresses[2])) = cameraController->cameraMatrixValues[6];
	}

	cameraController->forwardVectorUE = glm::fvec3(
			*(reinterpret_cast<float*>(memoryManager->aimForwardVectorAddresses[0])),
			-*(reinterpret_cast<float*>(memoryManager->aimForwardVectorAddresses[1])),
			*(reinterpret_cast<float*>(memoryManager->aimForwardVectorAddresses[2]))
		);
}

// A scene component on the player actor, attached by UEVR to the HMD (motion controller "hand" 2).
uevr::API::UObject* WeaponManager::GetHmdAnchor()
{
	if (hmdAnchor != nullptr && uevr::API::UObjectHook::exists(hmdAnchor) && hmdAnchorOwner == playerManager->playerActor)
		return hmdAnchor;
	hmdAnchor = nullptr;
	if (playerManager->playerActor == nullptr)
		return nullptr;
	static auto sceneComponent_c = uevr::API::get()->find_uobject<uevr::API::UClass>(L"Class /Script/Engine.SceneComponent");
	if (sceneComponent_c == nullptr)
		return nullptr;
	struct alignas(16) {
		uevr::API::UClass* componentClass;
		bool manualAttachment;
		uint8_t pad[7];
		float rotation[4];
		float translation[4];
		float scale[4];
		bool deferredFinish;
		uint8_t pad2[7];
		uevr::API::UObject* result;
	} params{};
	static_assert(sizeof(params) == 0x50, "AddComponentByClass params");
	params.componentClass = sceneComponent_c;
	params.manualAttachment = false;
	params.rotation[3] = 1.0f;
	params.scale[0] = params.scale[1] = params.scale[2] = 1.0f;
	params.deferredFinish = false;
	playerManager->playerActor->call_function(L"AddComponentByClass", &params);
	if (params.result == nullptr) {
		Utilities::Probe("ERROR could not create the HMD aim anchor");
		return nullptr;
	}
	auto state = uevr::API::UObjectHook::get_or_add_motion_controller_state(params.result);
	state->set_hand(2);
	state->set_permanent(true);
	hmdAnchor = params.result;
	hmdAnchorOwner = playerManager->playerActor;
	Utilities::Probe("HMD aim anchor created: %ls", hmdAnchor->get_full_name().c_str());
	return hmdAnchor;
}

// Spawns an empty actor (GameplayStatics BeginDeferredActorSpawnFromClass + FinishSpawningActor).
// Parameters are filled through reflection so the FTransform layout (float/double) doesn't matter.
uevr::API::UObject* WeaponManager::GetCrosshairHost()
{
	if (crosshairHost != nullptr && uevr::API::UObjectHook::exists(crosshairHost) && !crosshairHost->get_bool_property(L"bActorIsBeingDestroyed"))
		return crosshairHost;
	crosshairHost = nullptr;
	if (crosshairHostFailed || playerManager->playerActor == nullptr) return nullptr;
	auto& api = uevr::API::get();
	auto statics_c = api->find_uobject<uevr::API::UClass>(L"Class /Script/Engine.GameplayStatics");
	auto actor_c = api->find_uobject<uevr::API::UClass>(L"Class /Script/Engine.Actor");
	if (statics_c == nullptr || actor_c == nullptr) { crosshairHostFailed = true; Utilities::Probe("ERROR crosshair host: classes not found"); return nullptr; }
	auto statics = statics_c->get_class_default_object();
	auto beginFn = statics_c->find_function(L"BeginDeferredActorSpawnFromClass");
	auto finishFn = statics_c->find_function(L"FinishSpawningActor");
	if (statics == nullptr || beginFn == nullptr || finishFn == nullptr) { crosshairHostFailed = true; Utilities::Probe("ERROR crosshair host: spawn functions not found"); return nullptr; }

	auto offsetOf = [](uevr::API::UFunction* fn, const wchar_t* name) -> int {
		auto p = fn->find_property(name);
		return p ? p->get_offset() : -1;
	};
	// Identity transform written at 'base', element type float or double depending on the transform size
	auto writeIdentity = [](uint8_t* base, bool dbl) {
		if (dbl) { auto d = reinterpret_cast<double*>(base); d[3] = 1.0; d[8] = d[9] = d[10] = 1.0; }
		else { auto f = reinterpret_cast<float*>(base); f[3] = 1.0f; f[8] = f[9] = f[10] = 1.0f; }
	};

	std::vector<uint8_t> buf(beginFn->get_properties_size() + 16, 0);
	int oWorld = offsetOf(beginFn, L"WorldContextObject"), oClass = offsetOf(beginFn, L"ActorClass"), oXf = offsetOf(beginFn, L"SpawnTransform"),
		oColl = offsetOf(beginFn, L"CollisionHandlingOverride"), oRet = offsetOf(beginFn, L"ReturnValue");
	if (oWorld < 0 || oClass < 0 || oXf < 0 || oRet < 0) { crosshairHostFailed = true; Utilities::Probe("ERROR crosshair host: unexpected spawn parameters"); return nullptr; }
	int xfSize = (oColl > oXf ? oColl : oRet) - oXf;
	bool dbl = xfSize >= 96;
	*reinterpret_cast<uevr::API::UObject**>(&buf[oWorld]) = playerManager->playerActor;
	*reinterpret_cast<uevr::API::UObject**>(&buf[oClass]) = actor_c;
	writeIdentity(&buf[oXf], dbl);
	if (oColl >= 0) buf[oColl] = 1; // AlwaysSpawn
	beginFn->call(statics, buf.data());
	auto actor = *reinterpret_cast<uevr::API::UObject**>(&buf[oRet]);
	if (actor == nullptr) { crosshairHostFailed = true; Utilities::Probe("ERROR crosshair host: spawn failed (transform %d bytes)", xfSize); return nullptr; }

	std::vector<uint8_t> buf2(finishFn->get_properties_size() + 16, 0);
	int fActor = offsetOf(finishFn, L"Actor"), fXf = offsetOf(finishFn, L"SpawnTransform");
	if (fActor >= 0) *reinterpret_cast<uevr::API::UObject**>(&buf2[fActor]) = actor;
	if (fXf >= 0) writeIdentity(&buf2[fXf], dbl);
	finishFn->call(statics, buf2.data());

	struct { bool v; } hidden{ false };
	actor->call_function(L"SetActorHiddenInGame", &hidden);
	crosshairHost = actor;
	Utilities::Probe("crosshair host spawned: %ls (transform %d bytes)", actor->get_full_name().c_str(), xfSize);
	return actor;
}

// The game's helicopter gunner crosshair is not captured by UEVR, so a red dot is drawn on the gaze.
uevr::API::UObject* WeaponManager::GetCrosshairDot(uevr::API::UObject* anchor)
{
	if (crosshairDot != nullptr && uevr::API::UObjectHook::exists(crosshairDot) && crosshairDotParent == anchor)
		return crosshairDot;
	crosshairDot = nullptr;
	static auto smc_c = uevr::API::get()->find_uobject<uevr::API::UClass>(L"Class /Script/Engine.StaticMeshComponent");
	auto mesh = uevr::API::get()->find_uobject(L"StaticMesh /Engine/BasicShapes/Sphere.Sphere");
	if (mesh == nullptr) mesh = uevr::API::get()->find_uobject(L"StaticMesh /Engine/BasicShapes/Cylinder.Cylinder");
	if (mesh == nullptr) mesh = uevr::API::get()->find_uobject(L"StaticMesh /Engine/BasicShapes/Cube.Cube");
	if (smc_c == nullptr || mesh == nullptr || playerManager->playerActor == nullptr) {
		if (!loggedCrosshairError) { loggedCrosshairError = true; Utilities::Probe("ERROR crosshair dot: mesh class or shape not found"); }
		return nullptr;
	}
	// The game hides the player actor (and the weapon actor) while manning the helicopter gun, and a hidden actor
	// hides all its components: host the dot on an actor of our own.
	uevr::API::UObject* host = GetCrosshairHost();
	if (host == nullptr) {
		host = playerManager->playerActor;
		Utilities::Probe("crosshair dot: using the player actor as host (hidden=%d)", host->get_bool_property(L"bHidden"));
	}
	struct alignas(16) {
		uevr::API::UClass* componentClass; bool manualAttachment; uint8_t pad[7];
		float rotation[4]; float translation[4]; float scale[4];
		bool deferredFinish; uint8_t pad2[7]; uevr::API::UObject* result;
	} add{};
	add.componentClass = smc_c; add.manualAttachment = true; add.rotation[3] = 1.0f;
	add.scale[0] = add.scale[1] = add.scale[2] = 1.0f;
	host->call_function(L"AddComponentByClass", &add);
	auto dot = add.result;
	if (dot == nullptr) return nullptr;

	struct { uint8_t v; } mobility{ 2 }; // Movable
	dot->call_function(L"SetMobility", &mobility);
	struct { uevr::API::UObject* m; bool ret; } setMesh{ mesh, false };
	dot->call_function(L"SetStaticMesh", &setMesh);
	struct { uint8_t v; } collision{ 0 };
	dot->call_function(L"SetCollisionEnabled", &collision);
	struct { bool v; } shadow{ false };
	dot->call_function(L"SetCastShadow", &shadow);

	auto material = uevr::API::get()->find_uobject(L"Material /Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial");
	if (material != nullptr) {
		material->set_bool_property(L"bDisableDepthTest", true);
		struct { int32_t index; uint8_t pad[4]; uevr::API::UObject* parent; uevr::API::UObject* ret; } mid{ 0, {}, material, nullptr };
		dot->call_function(L"CreateAndSetMaterialInstanceDynamicFromMaterial", &mid);
		if (mid.ret != nullptr) {
			struct { uevr::API::FName name; float color[4]; } col{ uevr::API::FName(L"Color"), { 8.0f, 0.0f, 0.0f, 1.0f } };
			mid.ret->call_function(L"SetVectorParameterValue", &col);
		}
	}

	AttachCrosshairDot(dot, anchor);

	// Never culled, never owner-hidden, explicitly visible.
	dot->set_bool_property(L"bNeverDistanceCull", true);
	dot->set_bool_property(L"bOwnerNoSee", false);
	dot->set_bool_property(L"bOnlyOwnerSee", false);
	struct { float v; } bounds{ 50.0f };
	dot->call_function(L"SetBoundsScale", &bounds);
	struct { float v; } cull{ 0.0f };
	dot->call_function(L"SetCullDistance", &cull);
	struct { bool v; } mainPass{ true };
	dot->call_function(L"SetRenderInMainPass", &mainPass);
	struct { bool hidden; bool propagate; } hid{ false, false };
	dot->call_function(L"SetHiddenInGame", &hid);
	struct { bool v; bool propagate; } vis{ true, false };
	dot->call_function(L"SetVisibility", &vis);

	crosshairDot = dot;
	crosshairDotParent = anchor;
	crosshairDotVisible = true;
	crosshairLogCount = 0;
	Utilities::Probe("crosshair dot created: %ls (material %s, size %.0f cm at %.0f cm)", dot->get_full_name().c_str(), material ? "emissive" : "default",
		settingsManager->crosshairSize, settingsManager->crosshairDistance);
	return dot;
}

void WeaponManager::AttachCrosshairDot(uevr::API::UObject* dot, uevr::API::UObject* anchor)
{
	struct { uevr::API::UObject* parent; uevr::API::FName socket; uint8_t loc, rot, scale; bool weld; bool ret; uint8_t pad[3]; } attach{
		anchor, uevr::API::FName(L"None"), 2, 2, 2, false, false };
	dot->call_function(L"K2_AttachToComponent", &attach);
	Utilities::Parameter_K2_SetWorldOrRelativeLocation rel{};
	rel.newLocation = glm::fvec3(settingsManager->crosshairDistance, 0.0f, 0.0f);
	rel.bSweep = false; rel.bTeleport = true;
	dot->call_function(L"K2_SetRelativeLocation", &rel);
	float s = settingsManager->crosshairSize * 0.01f; // BasicShapes are 100 cm
	struct { glm::fvec3 v; } scale{ glm::fvec3(s, s, s) };
	dot->call_function(L"SetRelativeScale3D", &scale);
}

// The dot was seen falling off the HMD anchor after a second: re-attach it whenever it is not on the anchor.
void WeaponManager::KeepCrosshairAttached(uevr::API::UObject* anchor)
{
	if (crosshairDot == nullptr || !uevr::API::UObjectHook::exists(crosshairDot)) return;
	struct { uevr::API::UObject* ret; } parent{ nullptr };
	crosshairDot->call_function(L"GetAttachParent", &parent);
	if (parent.ret == anchor) return;
	if (crosshairReattachCount < 5)
		Utilities::Probe("crosshair dot re-attached (parent was %ls)", parent.ret ? parent.ret->get_full_name().c_str() : L"none");
	crosshairReattachCount++;
	AttachCrosshairDot(crosshairDot, anchor);
}

// Weapon meshes are attached under the player mesh's hand: with the body collapsed (feet only) they would inherit
// its tiny scale. An absolute scale keeps them at their relative scale.
void WeaponManager::KeepAbsoluteScale(uevr::API::UObject* mesh)
{
	if (mesh == nullptr || absoluteScaleMeshes.count(mesh)) return;
	if (!uevr::API::UObjectHook::exists(mesh)) return;
	absoluteScaleMeshes.insert(mesh);
	struct { bool loc, rot, scale; } p{ mesh->get_bool_property(L"bAbsoluteLocation"), mesh->get_bool_property(L"bAbsoluteRotation"), true };
	mesh->call_function(L"SetAbsolute", &p);
	auto rel = mesh->get_property_data<glm::fvec3>(L"RelativeScale3D");
	Utilities::Probe("feet only: absolute scale on weapon %ls (relative scale %.2f %.2f %.2f)", mesh->get_full_name().c_str(),
		rel ? rel->x : -1.0f, rel ? rel->y : -1.0f, rel ? rel->z : -1.0f);
}

// First person views where the game draws a 2D crosshair at the view centre (CHud::Draw, modes 7/8/34/45/46):
// the plugin centres it in the eye and aims with the head through it.
bool WeaponManager::UsesScreenCrosshairAim() const
{
	int mode = (int)cameraController->currentCameraMode;
	if (mode == CameraController::HelicannonFirstPerson) return settingsManager->helicannonAim == 1;
	// only with the reticle centred in the eye (crosshair hook, Vice City only for now), else keep aiming with the gun
	if (mode == CameraController::Sniper || mode == CameraController::RocketLauncher || (mode == CameraController::Camera && !cameraController->cameraViewByGame))
		return settingsManager->scopeHeadAim && memoryManager->crosshairHookInstalled;
	return false;
}

// ---- Game crosshair keeper (helicopter gunner) ----
// The game's own crosshair widget shows for a moment in VR, then gets hidden. While manning the gun, every widget
// named like a crosshair/reticle (and its collapsed parents) is forced visible, and restored afterwards.
static std::wstring ToLower(std::wstring s) { for (auto& c : s) c = (wchar_t)towlower(c); return s; }

void WeaponManager::ScanCrosshairWidgets()
{
	static auto widget_c = uevr::API::get()->find_uobject<uevr::API::UClass>(L"Class /Script/UMG.Widget");
	if (widget_c == nullptr) { Utilities::Probe("ERROR game crosshair: UMG Widget class not found"); return; }
	bool logAll = widgetScanCount == 0;
	widgetScanCount++;
	auto widgets = widget_c->get_objects_matching(false);
	int logged = 0;
	gameCrosshairWidgets.clear();
	for (auto w : widgets) {
		if (w == nullptr) continue;
		auto name = ToLower(w->get_fname()->to_string());
		bool force = name.find(L"cross") != std::wstring::npos || name.find(L"retic") != std::wstring::npos;
		bool interesting = force || name.find(L"aim") != std::wstring::npos || name.find(L"sight") != std::wstring::npos ||
			name.find(L"target") != std::wstring::npos || name.find(L"heli") != std::wstring::npos || name.find(L"gun") != std::wstring::npos;
		if (force) gameCrosshairWidgets.push_back(w);
		if (interesting && logAll && logged < 80) {
			logged++;
			struct { uint8_t ret; } vis{ 0xFF };
			w->call_function(L"GetVisibility", &vis);
			struct { float ret; } op{ -1.0f };
			w->call_function(L"GetRenderOpacity", &op);
			Utilities::Probe("  widget %ls vis=%d opacity=%.2f%s", w->get_full_name().c_str(), vis.ret, op.ret, force ? " [kept visible]" : "");
		}
	}
	Utilities::Probe("game crosshair scan %d: %d widgets, %d crosshair widgets", widgetScanCount, (int)widgets.size(), (int)gameCrosshairWidgets.size());
}

void WeaponManager::ForceWidgetVisible(uevr::API::UObject* widget)
{
	for (int depth = 0; widget != nullptr && depth < 8; depth++) {
		if (!uevr::API::UObjectHook::exists(widget)) return;
		struct { uint8_t ret; } vis{ 0 };
		widget->call_function(L"GetVisibility", &vis);
		if (vis.ret == 1 || vis.ret == 2) { // Collapsed / Hidden
			if (forcedWidgetVisibility.find(widget) == forcedWidgetVisibility.end()) forcedWidgetVisibility[widget] = vis.ret;
			struct { uint8_t v; } nv{ 3 }; // HitTestInvisible
			widget->call_function(L"SetVisibility", &nv);
			if (widgetForceLogCount < 20) { widgetForceLogCount++; Utilities::Probe("game crosshair: made visible %ls (was %d)", widget->get_full_name().c_str(), vis.ret); }
		}
		struct { float ret; } op{ 1.0f };
		widget->call_function(L"GetRenderOpacity", &op);
		if (op.ret < 0.5f) {
			if (forcedWidgetOpacity.find(widget) == forcedWidgetOpacity.end()) forcedWidgetOpacity[widget] = op.ret;
			struct { float v; } no{ 1.0f };
			widget->call_function(L"SetRenderOpacity", &no);
			if (widgetForceLogCount < 20) { widgetForceLogCount++; Utilities::Probe("game crosshair: opacity %.2f -> 1 on %ls", op.ret, widget->get_full_name().c_str()); }
		}
		struct { uevr::API::UObject* ret; } parent{ nullptr };
		widget->call_function(L"GetParent", &parent);
		widget = parent.ret;
	}
}

// Vice City CHud::Draw (0x116CC00) draws the helicopter gun crosshair (camera modes 34/42/45) at the screen centre when:
// m_Wants_To_Draw_Hud (0x51154F6) != 0, TheCamera.m_WideScreenOn (0x4E2A26D) == 0, bytes 0x545894C == 0 and 0x545DB98 != 1,
// and the current weapon is not melee (fire type in CWeaponInfo 0x53B9380, stride 0x68). Logs them and re-enables the HUD flags.
void WeaponManager::KeepHudCrosshairFlags()
{
	if (memoryManager->GetBase() == 0) return;
	uintptr_t b = memoryManager->GetBase();
	if (!memoryManager->IsViceCity()) {
		// GTA III CHud::Draw (0x111AC00) returns when TheCamera.m_WideScreenOn (0x4D9F8F6) != 0, or when the byte at
		// 0x50385AA differs from 2 (its meaning is not known yet, only logged).
		auto wideScreen = reinterpret_cast<volatile uint8_t*>(b + 0x4D9F8F6);
		uint8_t gate = *reinterpret_cast<volatile uint8_t*>(b + 0x50385AA);
		uint8_t ws = *wideScreen;
		if (hudGateLogCount < 30 && (ws != lastHudWide || gate != lastHudWants)) {
			hudGateLogCount++;
			Utilities::Probe("hud gates (GTA III): widescreen=%d byte50385AA=%d", ws, gate);
		}
		lastHudWide = ws; lastHudWants = gate;
		if (ws != 0) *wideScreen = 0;
		return;
	}
	auto wantsHud = reinterpret_cast<volatile uint8_t*>(b + 0x51154F6);
	auto wideScreen = reinterpret_cast<volatile uint8_t*>(b + 0x4E2A26D);
	uint8_t altHud = *reinterpret_cast<volatile uint8_t*>(b + 0x545894C);
	uint8_t skipHud = *reinterpret_cast<volatile uint8_t*>(b + 0x545DB98);
	uintptr_t sprite = *reinterpret_cast<volatile uintptr_t*>(b + 0x545E168);
	int weaponType = -1, fireType = -1;
	uintptr_t ped = memoryManager->GetPlayerPed();
	if (ped != 0) {
		int8_t slot = *reinterpret_cast<int8_t*>(ped + 0x734);
		if (slot >= 0 && slot < 10) {
			weaponType = *reinterpret_cast<int32_t*>(ped + 0x5E8 + slot * 0x20);
			int idx = (weaponType >= 0 && weaponType < 0x25) ? weaponType : 0;
			fireType = *reinterpret_cast<int32_t*>(b + 0x53B9380 + idx * 0x68);
		}
	}
	uint8_t w = *wantsHud, ws = *wideScreen;
	auto now = std::chrono::steady_clock::now();
	bool changed = w != lastHudWants || ws != lastHudWide || weaponType != lastHudWeapon;
	if (hudGateLogCount < 30 && (changed || now - lastHudGateLog > std::chrono::seconds(3))) {
		hudGateLogCount++;
		lastHudGateLog = now;
		Utilities::Probe("hud gates: wantsHud=%d widescreen=%d altHud=%d skipHud=%d weapon=%d fireType=%d(0=melee) sprite=%s",
			w, ws, altHud, skipHud, weaponType, fireType, sprite ? "ok" : "null");
	}
	lastHudWants = w; lastHudWide = ws; lastHudWeapon = weaponType;
	if (w == 0) *wantsHud = 1;
	if (ws != 0) *wideScreen = 0;
}

void WeaponManager::ProcessGameCrosshair(bool active)
{
	active = active && settingsManager->keepGameCrosshair;
	if (active) KeepHudCrosshairFlags();
	static auto widget_c = uevr::API::get()->find_uobject<uevr::API::UClass>(L"Class /Script/UMG.Widget");
	auto isShown = [](uevr::API::UObject* w) -> bool {
		struct { bool ret; } v{ false };
		w->call_function(L"IsVisible", &v);
		if (!v.ret) return false;
		struct { float ret; } op{ 1.0f };
		w->call_function(L"GetRenderOpacity", &op);
		return op.ret >= 0.5f;
	};
	// (removed: the widget scan that diagnosed the sniper black band. It went over every UMG widget every 5 s and
	// made the frame rate drop more and more as the game created widgets.)
	(void)widget_c; (void)isShown;
	// The crosshair is drawn on the AHUD canvas. With UEVR's AHUD compatibility on it vanishes after a second, with it
	// off it shows on the VR render target but centred on the game window size (top left): turn the compatibility off
	// while manning the gun and move the crosshair to the centre of the VR canvas.
	if (active) {
		if (!gameCrosshairActive) {
			gameCrosshairActive = true;
			savedAhudCompat = uevr::API::VR::get_mod_value<std::string>("VR_Compatibility_AHUD");
			// With the compatibility off the HUD canvas lands in the left eye only. ScopeBothEyes keeps it on for the
			// sniper / rocket / camera reticle: the HUD is then the UEVR UI layer, which follows the view in these modes
			// (SetUiFollowView), so the centred reticle shows in both eyes straight ahead.
			const bool bothEyes = settingsManager->scopeBothEyes && cameraController->currentCameraMode != CameraController::HelicannonFirstPerson;
			// runtime value and config file, then reload (the runtime set alone did not take effect in build 18)
			uevr::API::get()->param()->vr->set_mod_value("VR_Compatibility_AHUD", bothEyes ? "true" : "false");
			settingsManager->SetUevrBoolAndReload("VR_Compatibility_AHUD", bothEyes);
			Utilities::Probe("game crosshair: reticle on the %s", bothEyes ? "UI layer (both eyes)" : "VR render target (left eye)");
			loggedCrosshairSizes = false;
			crosshairDetailLogCount = 0;
			crosshairEntryTime = std::chrono::steady_clock::now();
			widgetDiffDone = false;
			lastAhudValue.clear();
			ahudLogCount = 0;
		}
		if ((int)cameraController->currentCameraMode != lastCrosshairMode) {
			// another first person view (crosshair <-> sniper scope): its sprites have another size
			lastCrosshairMode = (int)cameraController->currentCameraMode;
			MemoryManager::crosshairHook.drawn = 0;
			// mapping of the last time in this view, so the first frame is already placed (no visible resize)
			auto cached = crosshairMappingByMode.find(lastCrosshairMode);
			auto& hk = MemoryManager::crosshairHook;
			if (cached != crosshairMappingByMode.end()) {
				hk.centreX = cached->second[0]; hk.centreY = cached->second[1]; hk.targetX = cached->second[2];
				hk.targetY = cached->second[3]; hk.scale = cached->second[4];
			}
			else { hk.centreX = 0.0f; hk.centreY = 0.0f; hk.targetX = 0.0f; hk.targetY = 0.0f; hk.scale = 1.0f; }
			loggedCrosshairSizes = false;
			crosshairDetailLogCount = 0;
		}
		std::string ahud = uevr::API::VR::get_mod_value<std::string>("VR_Compatibility_AHUD");
		if (ahud != lastAhudValue && ahudLogCount < 10) { ahudLogCount++; Utilities::Probe("game crosshair: AHUD compatibility now '%s'", ahud.c_str()); }
		lastAhudValue = ahud;
		bool compatOff = ahud == "false" || ahud == "0";
		int vw = memoryManager->GetGameScreenWidth(), vh = memoryManager->GetGameScreenHeight();
		int cw = (int)uevr::API::VR::get_hmd_width(), ch = (int)uevr::API::VR::get_hmd_height();
		auto& hook = MemoryManager::crosshairHook;
		// Aim correction for the head aim, from where the crosshair was drawn last frame
		crosshairAimValid = false;
		auto pl = uevr::API::VR::get_ue_projection_matrix(uevr::API::VR::Eye::LEFT);
		auto pr = uevr::API::VR::get_ue_projection_matrix(uevr::API::VR::Eye::RIGHT);
		bool projOk = fabsf(pl.m[0][0]) > 0.01f && fabsf(pr.m[0][0]) > 0.01f && fabsf(pl.m[1][1]) > 0.01f && fabsf(pr.m[1][1]) > 0.01f;
		if (compatOff && cw > 0 && ch > 0) {
			// With the compatibility off, the HUD canvas is drawn 1:1 in pixels on each eye image, clipped to the game window size.
			// Put the crosshair where "straight ahead" projects in the eyes (lenses are off centre), using the UE projection
			// matrices: forward (0,0,1) -> NDC (m[2][0], m[2][1]).
			float tx = cw * 0.5f, ty = ch * 0.5f;
			if (projOk) {
				// The HUD canvas only lands in one eye (left by default): use that eye's projection. CrosshairEye 2 = average.
				int eye = settingsManager->crosshairEye;
				float txL = (pl.m[2][0] + 1.0f) * 0.5f * cw, txR = (pr.m[2][0] + 1.0f) * 0.5f * cw;
				float tyL = (1.0f - pl.m[2][1]) * 0.5f * ch, tyR = (1.0f - pr.m[2][1]) * 0.5f * ch;
				tx = eye == 0 ? txL : eye == 1 ? txR : (txL + txR) * 0.5f;
				ty = eye == 0 ? tyL : eye == 1 ? tyR : (tyL + tyR) * 0.5f;
			}
			tx += settingsManager->crosshairOffsetX;
			ty += settingsManager->crosshairOffsetY;
			// Offset for the next frame from the box of this frame's (unmoved) sprites: box centre on the target,
			// whole box kept inside the HUD canvas (game window size), so a big sniper scope can sit higher than a small
			// crosshair. Head aim then goes through where the centre really is.
			// Rocket launcher: its target is only drawn with RenderOneXLUSprite, which does not feed the box. The game draws
			// it at the centre of its window: use that point (zero size box) so it lands on the target like the others.
			bool synthetic = !hook.drawn && vw > 0 && vh > 0 &&
				crosshairMappingByMode.find((int)cameraController->currentCameraMode) == crosshairMappingByMode.end();
			bool haveBox = hook.drawn || synthetic;
			if (haveBox) {
				float bx = synthetic ? vw * 0.5f : (hook.boxMinX + hook.boxMaxX) * 0.5f;
				float by = synthetic ? vh * 0.5f : (hook.boxMinY + hook.boxMaxY) * 0.5f;
				float hw = synthetic ? 0.0f : (hook.boxMaxX - hook.boxMinX) * 0.5f;
				float hh = synthetic ? 0.0f : (hook.boxMaxY - hook.boxMinY) * 0.5f;
				float cx = tx, cy = ty;
				// keep the target inside the canvas
				if (vw > 0) cx = std::clamp(cx, 2.0f, vw - 2.0f);
				if (vh > 0) cy = std::clamp(cy, 2.0f, vh - 2.0f);
				// scale the sprites down (never up) so the whole box fits around the target inside the canvas
				float s = 1.0f;
				if (settingsManager->scopeScaleToFit) {
					float margin = settingsManager->scopeMargin;
					if (hw > 1.0f && vw > 0) s = std::min(s, std::min(cx - margin, vw - margin - cx) / hw);
					if (hh > 1.0f && vh > 0) s = std::min(s, std::min(cy - margin, vh - margin - cy) / hh);
					s = std::max(s, 0.05f);
				}
				else {
					// no scaling: move the box inside the canvas instead (the centre then leaves the target)
					if (vw > 0) cx = std::clamp(cx, std::min(hw + 2.0f, vw * 0.5f), std::max(vw - 2.0f - hw, vw * 0.5f));
					if (vh > 0) cy = std::clamp(cy, std::min(hh + 2.0f, vh * 0.5f), std::max(vh - 2.0f - hh, vh * 0.5f));
				}
				hook.centreX = bx; hook.centreY = by; hook.scale = s;
				hook.targetX = cx; hook.targetY = cy;
				if (!synthetic) crosshairMappingByMode[(int)cameraController->currentCameraMode] = { bx, by, cx, cy, s };
				crosshairActualX = cx; crosshairActualY = cy;
				crosshairTargetX = tx; crosshairTargetY = ty;
				crosshairScale = s;
			}
			if (haveBox && projOk) {
				float ndcx = crosshairActualX / cw * 2.0f - 1.0f, ndcy = 1.0f - crosshairActualY / ch * 2.0f;
				int eye = settingsManager->crosshairEye;
				float tanXL = (ndcx - pl.m[2][0]) / pl.m[0][0], tanXR = (ndcx - pr.m[2][0]) / pr.m[0][0];
				float tanYL = (ndcy - pl.m[2][1]) / pl.m[1][1], tanYR = (ndcy - pr.m[2][1]) / pr.m[1][1];
				crosshairAimTanX = eye == 0 ? tanXL : eye == 1 ? tanXR : (tanXL + tanXR) * 0.5f;
				crosshairAimTanY = eye == 0 ? tanYL : eye == 1 ? tanYR : (tanYL + tanYR) * 0.5f;
				crosshairAimValid = settingsManager->crosshairAimCorrection;
			}
		}
		else {
			// With the compatibility on, the HUD canvas is the UI texture (game screen size): the crosshair is already centred
			hook.centreX = 0.0f; hook.centreY = 0.0f; hook.targetX = 0.0f; hook.targetY = 0.0f; hook.scale = 1.0f; // identity
		}
		bool wasDrawn = hook.drawn != 0;
		hook.drawn = 0;
		// Laser scope dot: the game puts it where its own laser line from the ped's hand hits, which wanders around the
		// head-aimed reticle in VR. The reticle centre is the aim, so the dot is drawn there in the sniper view.
		const bool wasSniperDot = hook.hideXlu != 0;
		hook.hideXlu = cameraController->currentCameraMode == CameraController::Sniper ? 1 : 0;
		// The game sizes the dot with the zoomed projection and the laser's hit distance (it grows when zooming): keep the
		// size it had when the scope view started unzoomed, for the whole scope view.
		// Scoped sniper / laser view: GTAVCDE_Scope.lua shows the zoom lens with its own reticle in both eyes, the game's
		// scope sprites and laser dot (left eye only) are hidden
		hook.hideSprites = (hook.hideXlu && UsesScreenCrosshairAim()) ? 1 : 0;
		if (hook.hideSprites) { hook.dotSize = 0.001f; }
		else if (!hook.hideXlu || !wasSniperDot || hook.dotSize == 0.001f) { hook.dotSize = 0.0f; hook.lastDotH = 0.0f; }
		else if (hook.dotSize == 0.0f && hook.lastDotH > 0.5f && memoryManager->IsViceCity() && memoryManager->cameraModeAddress) {
			const float fov = *reinterpret_cast<float*>(memoryManager->cameraModeAddress - G->CCam_Mode + 0x8);
			if (fov >= 60.0f) {
				hook.dotSize = hook.lastDotH;
				Utilities::Probe("laser dot size fixed at %.1f px (game FOV %.1f)", (float)hook.dotSize, fov);
			}
		}
		hook.enabled = 1;
		if (!loggedCrosshairSizes || (wasDrawn && crosshairDetailLogCount < 3)) {
			if (wasDrawn) crosshairDetailLogCount++;
			loggedCrosshairSizes = true;
			Utilities::Probe("game crosshair (mode %d): AHUD was '%s' now '%s'. game screen %dx%d, VR eye %dx%d, proj L(%.3f %.3f | %.3f %.3f) R(%.3f %.3f | %.3f %.3f), sprites box (%.0f %.0f - %.0f %.0f), target (%.0f %.0f) drawn at (%.0f %.0f), aim tan (%.3f %.3f) scale %.2f %s",
				(int)cameraController->currentCameraMode, savedAhudCompat.c_str(), ahud.c_str(), vw, vh, cw, ch,
				pl.m[0][0], pl.m[1][1], pl.m[2][0], pl.m[2][1], pr.m[0][0], pr.m[1][1], pr.m[2][0], pr.m[2][1],
				hook.boxMinX, hook.boxMinY, hook.boxMaxX, hook.boxMaxY,
				crosshairTargetX, crosshairTargetY, crosshairActualX, crosshairActualY, crosshairAimTanX, crosshairAimTanY, crosshairScale,
				memoryManager->crosshairHookInstalled ? "" : "HOOK MISSING");
		}
		return;
	}
	if (!gameCrosshairActive) return;
	gameCrosshairActive = false;
	MemoryManager::crosshairHook.enabled = 0;
	MemoryManager::crosshairHook.hideXlu = 0;
	MemoryManager::crosshairHook.dotSize = 0.0f;
	MemoryManager::crosshairHook.hideSprites = 0;
	crosshairAimValid = false;
	if (!savedAhudCompat.empty()) {
		uevr::API::get()->param()->vr->set_mod_value("VR_Compatibility_AHUD", savedAhudCompat.c_str());
		settingsManager->SetUevrBoolAndReload("VR_Compatibility_AHUD", savedAhudCompat == "true" || savedAhudCompat == "1");
	}
	loggedShownAtEntry = false;
	for (auto& [w, v] : forcedWidgetVisibility) {
		if (!uevr::API::UObjectHook::exists(w)) continue;
		struct { uint8_t v; } ov{ v };
		w->call_function(L"SetVisibility", &ov);
	}
	for (auto& [w, o] : forcedWidgetOpacity) {
		if (!uevr::API::UObjectHook::exists(w)) continue;
		struct { float v; } oo{ o };
		w->call_function(L"SetRenderOpacity", &oo);
	}
	forcedWidgetVisibility.clear();
	forcedWidgetOpacity.clear();
	gameCrosshairWidgets.clear();
	shownAtEntry.clear();
}

void WeaponManager::SetCrosshairVisible(bool visible)
{
	if (crosshairDot == nullptr || !uevr::API::UObjectHook::exists(crosshairDot)) { crosshairDot = nullptr; return; }
	if (visible == crosshairDotVisible) return;
	struct { bool v; bool propagate; } vis{ visible, false };
	crosshairDot->call_function(L"SetVisibility", &vis);
	crosshairDotVisible = visible;
}

bool WeaponManager::ProcessHeadAim()
{
	auto anchor = GetHmdAnchor();
	if (anchor == nullptr)
		return false;
	headAimActiveThisFrame = true;
	if (settingsManager->showCrosshair && GetCrosshairDot(anchor) != nullptr) {
		KeepCrosshairAttached(anchor);
		SetCrosshairVisible(true);
	}
	Utilities::ParameterSingleVector3 forward{}, location{};
	anchor->call_function(L"GetForwardVector", &forward);
	anchor->call_function(L"K2_GetComponentLocation", &location);
	if (glm::length(forward.vec3Value) < 0.5f)
		return false;
	// Aim through the game crosshair where it is drawn (it can't always be at the view centre, see ProcessGameCrosshair)
	if (crosshairAimValid) {
		Utilities::ParameterSingleVector3 right{}, up{};
		anchor->call_function(L"GetRightVector", &right);
		anchor->call_function(L"GetUpVector", &up);
		glm::fvec3 dir = forward.vec3Value + right.vec3Value * crosshairAimTanX + up.vec3Value * crosshairAimTanY;
		if (glm::length(dir) > 0.5f) forward.vec3Value = glm::normalize(dir);
	}
	*(reinterpret_cast<float*>(memoryManager->cameraPositionAddresses[0])) = location.vec3Value.x * 0.01f;
	*(reinterpret_cast<float*>(memoryManager->cameraPositionAddresses[1])) = -location.vec3Value.y * 0.01f;
	*(reinterpret_cast<float*>(memoryManager->cameraPositionAddresses[2])) = location.vec3Value.z * 0.01f;
	*(reinterpret_cast<float*>(memoryManager->aimForwardVectorAddresses[0])) = forward.vec3Value.x;
	*(reinterpret_cast<float*>(memoryManager->aimForwardVectorAddresses[1])) = -forward.vec3Value.y;
	*(reinterpret_cast<float*>(memoryManager->aimForwardVectorAddresses[2])) = forward.vec3Value.z;
	cameraController->forwardVectorUE = forward.vec3Value;
	if (!loggedHeadAim) {
		loggedHeadAim = true;
		Utilities::Probe("head aim: anchor at (%.0f %.0f %.0f) forward (%.2f %.2f %.2f)", location.vec3Value.x, location.vec3Value.y, location.vec3Value.z,
			forward.vec3Value.x, forward.vec3Value.y, forward.vec3Value.z);
	}
	// Crosshair diagnostics: a few samples, 3 s apart
	auto now = std::chrono::steady_clock::now();
	if (crosshairDot != nullptr && crosshairLogCount < 5 && now - lastCrosshairLog > std::chrono::seconds(3)) {
		lastCrosshairLog = now;
		crosshairLogCount++;
		struct { bool ret; } isVis{ false };
		crosshairDot->call_function(L"IsVisible", &isVis);
		Utilities::ParameterSingleVector3 dotLoc{};
		crosshairDot->call_function(L"K2_GetComponentLocation", &dotLoc);
		struct { uevr::API::UObject* ret; } owner{ nullptr };
		crosshairDot->call_function(L"GetOwner", &owner);
		Utilities::Probe("crosshair: visible=%d hiddenInGame=%d ownerHidden=%d playerHidden=%d dot (%.0f %.0f %.0f) anchor (%.0f %.0f %.0f) dist %.0f",
			isVis.ret, crosshairDot->get_bool_property(L"bHiddenInGame"), owner.ret ? owner.ret->get_bool_property(L"bHidden") : -1,
			playerManager->playerActor->get_bool_property(L"bHidden"),
			dotLoc.vec3Value.x, dotLoc.vec3Value.y, dotLoc.vec3Value.z, location.vec3Value.x, location.vec3Value.y, location.vec3Value.z,
			glm::length(dotLoc.vec3Value - location.vec3Value));
	}
	return true;
}

void WeaponManager::ProcessWeaponVisibility()
{
	if (settingsManager->debugMod) uevr::API::get()->log_info("HandleWeaponVisibility()");

	if (firstWeaponMesh == nullptr)
		return;

	bool hideWeapon = false;
	switch (currentWeaponEquipped)
	{
	case NightVision:
		hideWeapon = true;
		break;
	case Infrared:
		hideWeapon = true;
		break;
	case Parachute:
		hideWeapon = true;
		break;
	default:
		hideWeapon = false;
		break;
	}

	Utilities::ParameterSingleBool setOwnerNoSee_params;
	setOwnerNoSee_params.boolValue = playerManager->isInControl ? hideWeapon : false; //Enable visibility when in cutscenes
	firstWeaponMesh->call_function(L"SetOwnerNoSee", &setOwnerNoSee_params);
	firstWeaponMesh->set_bool_property(L"bVisible", !setOwnerNoSee_params.boolValue);
}

void WeaponManager::ProcessWeaponHandling(float delta)
{
	if (settingsManager->debugMod) uevr::API::get()->log_info("ProcessWeaponHandling()");

	//Forces the weapon to get back in it's original position when entering a vehicle. No 6dof possible in cars for now, devs removed the 
	// "free aiming in car" cheat that was in the original game. Would require more reverse engineering.
	if (playerManager->isInVehicle && !playerManager->wasInVehicle)
	{
		UpdateActualWeaponMesh();
		UnhookAndRepositionWeapon();
	}

	if (!playerManager->isInVehicle && playerManager->wasInVehicle)
	{
		UpdateActualWeaponMesh();
	}

	if (firstWeaponMesh == nullptr || (playerManager->isInVehicle && cameraController->currentCameraMode != CameraController::AimWeaponFromCar)) //check a shooting on car scenario before deleting
		return;

	// If weapon equipped doesn't have a muzzle flash, we need to detect the shoot from memory. HelicannonFirstPerson cam mod never has muzzle flash.
	bool shootDetectionFromMemory = cameraController->currentCameraMode == CameraController::HelicannonFirstPerson ? true : false;

	glm::fvec3 positionRecoilForce = { 0.0f, 0.0f, 0.0f };
	glm::fvec3 rotationRecoilForceEuler = { 0.0f, 0.0f, 0.0f };
	switch (currentWeaponEquipped)
	{
	case Pistol:
		positionRecoilForce = { 0.0f, -0.005f, -0.5f };
		rotationRecoilForceEuler = { -0.08f, 0.0f, 0.0f };
		break;
	case PistolSilenced:
		positionRecoilForce = { 0.0f, -0.005f, -0.5f };
		rotationRecoilForceEuler = { -0.05f, 0.0f, 0.0f };
		break;
	case DesertEagle:
		positionRecoilForce = { 0.0f, -0.005f, -2.5f };
		rotationRecoilForceEuler = { -0.15f, 0.0f, 0.0f };
		break;
	case Shotgun:
		positionRecoilForce = { 0.0f, -0.005f, -5.0f };
		rotationRecoilForceEuler = { -0.3f, 0.0f, 0.0f };
		break;
	case Sawnoff:
		positionRecoilForce = { 0.0f, -0.005f, -5.0f };
		rotationRecoilForceEuler = { -0.3f, 0.0f, 0.0f };
		break;
	case Spas12:
		positionRecoilForce = { 0.0f, -0.005f, -5.0f };
		rotationRecoilForceEuler = { -0.3f, 0.0f, 0.0f };
		break;
	case MicroUzi:
		positionRecoilForce = { 0.0f, -0.005f, -1.0f };
		rotationRecoilForceEuler = { -0.01f, 0.0f, 0.0f };
		break;
	case Mp5:
		positionRecoilForce = { 0.0f, -0.005f, -1.0f };
		rotationRecoilForceEuler = { -0.01f, 0.0f, 0.0f };
		break;
	case Ak47:
		positionRecoilForce = { 0.0f, -0.005f, -1.0f };
		rotationRecoilForceEuler = { -0.01f, 0.0f, 0.0f };
		break;
	case M4:
		positionRecoilForce = { 0.0f, -0.005f, -1.0f };
		rotationRecoilForceEuler = { -0.01f, 0.0f, 0.0f };
		break;
	case Tec9:
		positionRecoilForce = { 0.0f, -0.005f, -1.0f };
		rotationRecoilForceEuler = { -0.01f, 0.0f, 0.0f };
		break;
	case Rifle: // "cuntgun"
		positionRecoilForce = { 0.0f, -0.005f, -2.0f };
		rotationRecoilForceEuler = { -0.02f, 0.0f, 0.0f };
		shootDetectionFromMemory = true;

		break;
	case Sniper:
		positionRecoilForce = { 0.0f, -0.005f, -2.0f };
		rotationRecoilForceEuler = { -0.02f, 0.0f, 0.0f };
		shootDetectionFromMemory = true;
		break;
	case RocketLauncher:
		positionRecoilForce = { 0.0f, -0.005f, -3.0f };
		rotationRecoilForceEuler = { -0.02f, 0.0f, 0.0f };
		shootDetectionFromMemory = true;
		break;
	case RocketLauncherHs : // RocketLauncherHeatSeek
		positionRecoilForce = { 0.0f, -0.005f, -3.0f };
		rotationRecoilForceEuler = { -0.02f, 0.0f, 0.0f };
		shootDetectionFromMemory = true;
		break;
	case Flamethrower:
		positionRecoilForce = { -0.0f, 0.5f, -0.5f };
		rotationRecoilForceEuler = { -0.0f, 0.0f, 0.0f };
		break;
	case Minigun:	
		//positionRecoilForce = { 0.0f, -0.005f, -5.0f };
		//rotationRecoilForceEuler = { -0.3f, 0.0f, 0.0f };
		positionRecoilForce = { 0.0f, -0.005f, -1.5f };
		rotationRecoilForceEuler = { -0.01f, 0.0f, 0.0f };
		break;
	case Detonator:
		return;
	case SprayCan:
		return;
	case Extinguisher:
		return;
	case Camera:
		// held in the hand like the other weapons unless the game controls the camera view (CameraHeadAim=false)
		if (cameraController->cameraViewByGame) HandleCameraWeaponAiming();
		return;
	case GenericRanged:
		positionRecoilForce = { 0.0f, -0.005f, -1.0f };
		rotationRecoilForceEuler = { -0.02f, 0.0f, 0.0f };
		break;

	default:

		UnhookAndRepositionWeapon();
		return;
	}

	// SA detected shots of weapons without muzzle flash with hardware breakpoints on SA code.
	// Not mapped for Vice City: those weapons only get recoil when a muzzle particle is detected.
	(void)shootDetectionFromMemory;

	ApplyRecoil(firstWeaponMesh, firstWeaponIsShooting, positionRecoilForce, rotationRecoilForceEuler, delta);
	if (secondWeaponMesh)
		ApplyRecoil(secondWeaponMesh, secondWeaponIsShooting, positionRecoilForce, rotationRecoilForceEuler, delta);
}

void WeaponManager::ApplyRecoil(uevr::API::UObject* weaponMesh, bool isShooting, const glm::fvec3& positionRecoilForce, const glm::fvec3& rotationRecoilForceEuler, float delta)
{
	auto motionState = uevr::API::UObjectHook::get_motion_controller_state(weaponMesh);
	auto [recoilPosPtr, recoilRotPtr] = GetRecoilState(weaponMesh);
	auto& recoilPos = *recoilPosPtr;
	auto& recoilRot = *recoilRotPtr;

	if (isShooting)
	{
		recoilPos += positionRecoilForce;
		recoilRot += rotationRecoilForceEuler;

		glm::fquat rotQuat = glm::fquat(recoilRot);
		UEVR_Vector3f pos = { recoilPos.x, recoilPos.y, recoilPos.z };
		UEVR_Quaternionf rot = { rotQuat.w, rotQuat.x, rotQuat.y, rotQuat.z };

		motionState->set_location_offset(&pos);
		motionState->set_rotation_offset(&rot);
		motionState->set_permanent(true);
	}
	else
	{
		// Smoothly return position to base
		recoilPos = glm::mix(recoilPos, defaultWeaponPosition, delta * recoilPositionRecoverySpeed);

		glm::fquat currentQuat = glm::fquat(recoilRot);
		glm::fquat targetQuat = glm::fquat(defaultWeaponRotationEuler);
		glm::fquat smoothedQuat = glm::slerp(currentQuat, targetQuat, delta * recoilRotationRecoverySpeed);
		recoilRot = glm::eulerAngles(smoothedQuat);

		UEVR_Vector3f pos = { recoilPos.x, recoilPos.y, recoilPos.z };
		UEVR_Quaternionf rot = { smoothedQuat.w, smoothedQuat.x, smoothedQuat.y, smoothedQuat.z };

		motionState->set_location_offset(&pos);
		motionState->set_rotation_offset(&rot);
	}
}

WeaponManager::WeaponRecoilState WeaponManager::GetRecoilState(uevr::API::UObject* weaponMesh) {
	if (weaponMesh == firstWeaponMesh)
		return { &currentFirstWeaponRecoilPosition, &currentFirstWeaponRecoilRotationEuler };
	else
		return { &currentSecondWeaponRecoilPosition, &currentSecondWeaponRecoilRotationEuler };
}

// Puts the camera weapon back on the hand socket it was detached from for the camera view (see below).
void WeaponManager::ReattachCameraMesh()
{
	auto mesh = cameraDetachedMesh;
	cameraDetachedMesh = nullptr;
	if (mesh == nullptr || cameraDetachedParent == nullptr ||
		!uevr::API::UObjectHook::exists(mesh) || !uevr::API::UObjectHook::exists(cameraDetachedParent))
		return;
	struct { uevr::API::UObject* parent; uevr::API::FName socket; uint8_t locRule, rotRule, scaleRule; bool weld; bool ret; }
		attach{ cameraDetachedParent, uevr::API::FName(cameraDetachedSocket.empty() ? L"None" : cameraDetachedSocket), 2, 2, 2, true, false }; // SnapToTarget
	mesh->call_function(L"K2_AttachToComponent", &attach);
	Utilities::Parameter_K2_SetWorldOrRelativeLocation loc{};
	loc.newLocation = cameraDetachedRelLoc; loc.bSweep = false; loc.bTeleport = true;
	mesh->call_function(L"K2_SetRelativeLocation", &loc);
	Utilities::Parameter_K2_SetWorldOrRelativeRotation rot{};
	rot.newRotation = cameraDetachedRelRot; rot.bSweep = false; rot.bTeleport = true;
	mesh->call_function(L"K2_SetRelativeRotation", &rot);
	struct { glm::fvec3 scale; } sc{ cameraDetachedRelScale };
	mesh->call_function(L"SetRelativeScale3D", &sc);
	Utilities::Probe("camera weapon re-attached to %ls (attach %s)", cameraDetachedParent->get_fname()->to_string().c_str(), attach.ret ? "ok" : "failed");
}

void WeaponManager::HandleCameraWeaponAiming()
{
	//The camera aiming vector doesn't works like every weapons. Instead it's based on the camera matrix (the original game's one, not the UEVR).
	//So the aiming has to be manually controlled with joystick.

	if (settingsManager->debugMod) uevr::API::get()->log_info("HandleCameraWeaponAiming()");

	// detaching the weaponMesh from motion controls
	if (cameraController->currentCameraMode == CameraController::Camera  && cameraController->previousCameraMode != CameraController::Camera )
	{
		uevr::API::UObjectHook::remove_motion_controller_state(firstWeaponMesh);

		// Remember where the camera hangs (the hand socket component and the relative transform) to put it back
		// when the camera view ends: the weapon is found through the player mesh attachments, so a detached camera
		// would be lost and stay floating where it was left.
		struct { uevr::API::UObject* ret; } parent{ nullptr };
		firstWeaponMesh->call_function(L"GetAttachParent", &parent);
		auto socket = firstWeaponMesh->get_property_data<uevr::API::FName>(L"AttachSocketName");
		auto relLoc = firstWeaponMesh->get_property_data<glm::fvec3>(L"RelativeLocation");
		auto relRot = firstWeaponMesh->get_property_data<Utilities::FRotator>(L"RelativeRotation");
		auto relScale = firstWeaponMesh->get_property_data<glm::fvec3>(L"RelativeScale3D");
		cameraDetachedMesh = parent.ret != nullptr ? firstWeaponMesh : nullptr;
		cameraDetachedParent = parent.ret;
		cameraDetachedSocket = socket ? socket->to_string() : std::wstring(L"None");
		cameraDetachedRelLoc = relLoc ? *relLoc : glm::fvec3(0.0f);
		if (relRot) cameraDetachedRelRot = *relRot; else cameraDetachedRelRot = {};
		cameraDetachedRelScale = relScale ? *relScale : glm::fvec3(1.0f);

		Utilities::ParameterDetachFromParent detachFromParent_params;
		detachFromParent_params.maintainWorldPosition = true;
		detachFromParent_params.callModify = false;
		firstWeaponMesh->call_function(L"DetachFromParent", &detachFromParent_params);
	}

	if (cameraController->currentCameraMode != CameraController::Camera  && cameraController->previousCameraMode == CameraController::Camera )
	{
		ReattachCameraMesh();
		uevr::API::UObjectHook::get_or_add_motion_controller_state(firstWeaponMesh);
	}

	// Manually sets the camera Mesh to a position in front of the player.
	if (cameraController->currentCameraMode == CameraController::Camera)
	{
		glm::fvec3 cameraOffsetsPoint1 = { 13.8476, -11.6162, -1.72577 };
		glm::fvec3 cameraOffsetsPoint2 = { 27.6432, -11.6162, -2.84382 };

		// Convert local offsets into world positions
		glm::fvec3 worldOffset1 = (cameraController->forwardVectorUE * cameraOffsetsPoint1.x) + ( cameraController->rightVectorUE * cameraOffsetsPoint1.y) + (cameraController->upVectorUE* cameraOffsetsPoint1.z);
		glm::fvec3 worldOffset2 = (cameraController->forwardVectorUE * cameraOffsetsPoint2.x) + ( cameraController->rightVectorUE * cameraOffsetsPoint2.y) + (cameraController->upVectorUE * cameraOffsetsPoint2.z);

		glm::fvec3 weaponPoint1 = cameraController->cameraPositionUE + (cameraController->forwardVectorUE * 35.0f) + worldOffset1;
		glm::fvec3 weaponPoint2 = cameraController->cameraPositionUE + (cameraController->forwardVectorUE * 35.0f) + worldOffset2;

		// Apply position to weaponMesh
		Utilities::Parameter_K2_SetWorldOrRelativeLocation setWorldLocation_params{};
		setWorldLocation_params.bSweep = false;
		setWorldLocation_params.bTeleport = true;
		setWorldLocation_params.newLocation = weaponPoint1;
		firstWeaponMesh->call_function(L"K2_SetWorldLocation", &setWorldLocation_params);

		// FindLookAtRotation from Point1 to Point2
		Utilities::ParameterFindLookAtRotation lookAtRotationParams;
		lookAtRotationParams.start = weaponPoint1;
		lookAtRotationParams.target = weaponPoint2;
		Utilities::KismetMathLibrary->call_function(L"FindLookAtRotation", &lookAtRotationParams);

		// Apply rotation to weaponMesh
		Utilities::Parameter_K2_SetWorldOrRelativeRotation setWorldRotation_params{};
		setWorldRotation_params.bSweep = false;
		setWorldRotation_params.bTeleport = true;
		setWorldRotation_params.newRotation = lookAtRotationParams.outRotation;
		firstWeaponMesh->call_function(L"K2_SetWorldRotation", &setWorldRotation_params);
	}
}

bool WeaponManager::IsMeleeOrUnarmed() const
{
	return firstWeaponMesh == nullptr || (int)currentWeaponEquipped <= (int)Molotov;
}

void WeaponManager::UnhookAndRepositionWeapon()
{
	if (settingsManager->debugMod) uevr::API::get()->log_info("UnhookAndRepositionWeapon()");

	if (firstWeaponMesh == nullptr)
		return;
	if (!uevr::API::UObjectHook::get_motion_controller_state(firstWeaponMesh))
		return;

	uevr::API::UObjectHook::remove_motion_controller_state(firstWeaponMesh);

	//Reset weapon position and rotation for melee weapons
	Utilities::Parameter_K2_SetWorldOrRelativeLocation setRelativeLocation_params{};
	setRelativeLocation_params.bSweep = false;
	setRelativeLocation_params.bTeleport = true;
	setRelativeLocation_params.newLocation = glm::fvec3(0.0f, 0.0f, 0.0f);
	firstWeaponMesh->call_function(L"K2_SetRelativeLocation", &setRelativeLocation_params);

	Utilities::Parameter_K2_SetWorldOrRelativeRotation setRelativeRotation_params{};
	setRelativeRotation_params.bSweep = false;
	setRelativeRotation_params.bTeleport = true;
	setRelativeRotation_params.newRotation = { 0.0f, 0.0f, 0.0f };
	firstWeaponMesh->call_function(L"K2_SetRelativeRotation", &setRelativeRotation_params);

	if (secondWeaponMesh == nullptr)
		return;

	uevr::API::UObjectHook::remove_motion_controller_state(secondWeaponMesh);
	secondWeaponMesh->call_function(L"K2_SetRelativeLocation", &setRelativeLocation_params);
	secondWeaponMesh->call_function(L"K2_SetRelativeRotation", &setRelativeRotation_params);
}
