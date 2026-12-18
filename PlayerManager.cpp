#include "PlayerManager.h"
#include <algorithm>
#include <cstring>
#include <cmath>
#include <glm/gtc/quaternion.hpp>

void PlayerManager::FetchPlayerUObjects()
{
	if (settingsManager->debugMod) uevr::API::get()->log_info("FetchPlayerUObjects()");
	playerController = uevr::API::get()->get_player_controller(0);
	playerActor = nullptr;
	playerHead = nullptr;
	playerTorso = nullptr;
	if (playerController == nullptr)
		return;

	static auto gta_playerActor_c = uevr::API::get()->find_uobject<uevr::API::UClass>(L"Class /Script/GTABase.GTAPlayerActor");
	static bool loggedClass = false;
	if (!loggedClass) { loggedClass = true; Utilities::Probe("GTAPlayerActor class %s", gta_playerActor_c ? "found" : "NOT FOUND"); }

	auto childrenPtr = playerController->get_property_data<uevr::API::TArray<uevr::API::UObject*>>(L"Children");
	if (childrenPtr == nullptr)
		return;
	const auto& children = *childrenPtr;

	auto isPlayerObject = [&](uevr::API::UObject* obj) -> bool {
		if (obj == nullptr) return false;
		if (gta_playerActor_c != nullptr && obj->is_a(gta_playerActor_c)) return true;
		auto cls = obj->get_class();
		if (cls == nullptr) return false;
		auto name = cls->get_fname()->to_string();
		return name.find(L"Player_Character") != std::wstring::npos && name.find(L"Cutscene") == std::wstring::npos;
	};
	auto hasHead = [](uevr::API::UObject* obj) -> bool {
		auto head = obj->get_property_data<uevr::API::UObject*>(L"head");
		return head != nullptr && *head != nullptr;
	};

	// 1. cached actor from a previous frame
	if (cachedActor != nullptr && !uevr::API::UObjectHook::exists(cachedActor))
		cachedActor = nullptr;
	if (cachedActor != nullptr)
		playerActor = cachedActor;

	// 2. San Andreas: the player actor is a child of the player controller
	if (playerActor == nullptr) {
		for (auto child : children) {
			if (isPlayerObject(child)) { playerActor = child; break; }
		}
	}
	// 3. Vice City: the player character is not attached to the controller. Try the pawn, then search the world.
	if (playerActor == nullptr) {
		auto pawn = uevr::API::get()->get_local_pawn(0);
		if (isPlayerObject(pawn)) playerActor = pawn;
	}
	if (playerActor == nullptr && gta_playerActor_c != nullptr && GetTickCount64() - lastActorSearch > 1000) {
		lastActorSearch = GetTickCount64();
		auto objects = uevr::API::UObjectHook::get_objects_by_class(gta_playerActor_c, false);
		uevr::API::UObject* best = nullptr;
		for (auto obj : objects) {
			if (obj == nullptr) continue;
			auto full = obj->get_full_name();
			if (full.find(L"Default__") != std::wstring::npos || full.find(L"Cutscene") != std::wstring::npos) continue;
			if (best == nullptr || (hasHead(obj) && !hasHead(best))) best = obj;
		}
		if (objects.size() != lastLoggedCandidateCount) {
			lastLoggedCandidateCount = objects.size();
			Utilities::Probe("GTAPlayerActor instances in world: %d", (int)objects.size());
			int n = 0;
			for (auto obj : objects) {
				if (obj == nullptr || n++ > 20) continue;
				Utilities::Probe("  candidate: %ls (head=%s)", obj->get_full_name().c_str(), hasHead(obj) ? "yes" : "no");
			}
		}
		playerActor = best;
	}

	if (playerActor != nullptr) {
		if (playerActor != cachedActor) {
			cachedHead = nullptr;
			cachedTorso = nullptr;
			lastComponentSearch = 0;
		}
		cachedActor = playerActor;
		auto head = playerActor->get_property_data<uevr::API::UObject*>(L"head");
		auto torso = playerActor->get_property_data<uevr::API::UObject*>(L"torso");
		playerHead = head ? *head : nullptr;
		playerTorso = torso ? *torso : nullptr;

		// Vice City: the blueprint has no "head"/"torso" properties and the player is one mesh ("Mesh", below). The
		// search by component name only runs when there is no such mesh: in Vice City it never found anything, yet it
		// ran every second, going over every poseable component in the world and crashing on destroyed ones.
		auto meshProp = playerActor->get_property_data<uevr::API::UObject*>(L"Mesh");
		bool hasSingleMesh = meshProp != nullptr && *meshProp != nullptr;
		if ((playerHead == nullptr || playerTorso == nullptr) && !hasSingleMesh) {
			if (cachedHead != nullptr && !uevr::API::UObjectHook::exists(cachedHead)) cachedHead = nullptr;
			if (cachedTorso != nullptr && !uevr::API::UObjectHook::exists(cachedTorso)) cachedTorso = nullptr;
			if ((cachedHead == nullptr || cachedTorso == nullptr) && GetTickCount64() - lastComponentSearch > 1000) {
				lastComponentSearch = GetTickCount64();
				FindComponentsByName(playerActor);
			}
			if (playerHead == nullptr) playerHead = cachedHead;
			if (playerTorso == nullptr) playerTorso = cachedTorso;
		}
		singleMesh = false;
		if (playerHead == nullptr) {
			auto mesh = playerActor->get_property_data<uevr::API::UObject*>(L"Mesh");
			if (mesh != nullptr && *mesh != nullptr) {
				singleMesh = true;
				playerHead = *mesh;
				playerTorso = *mesh;
				if (headBoneMesh != *mesh) FindHeadBone(*mesh);
			}
		}
	}

	// Diagnostics: dump what was found whenever it changes
	if (Utilities::probeEnabled && (playerActor != lastLoggedActor || playerHead != lastLoggedHead)) {
		lastLoggedActor = playerActor;
		lastLoggedHead = playerHead;
		Utilities::Probe("player actor: %ls", playerActor ? playerActor->get_full_name().c_str() : L"none");
		Utilities::Probe("  head: %ls", playerHead ? playerHead->get_full_name().c_str() : L"none");
		Utilities::Probe("  torso: %ls", playerTorso ? playerTorso->get_full_name().c_str() : L"none");
		if (playerActor != nullptr && playerHead == nullptr) {
			auto comps = playerActor->get_property_data<uevr::API::TArray<uevr::API::UObject*>>(L"BlueprintCreatedComponents");
			if (comps != nullptr) {
				int n = 0;
				for (auto comp : *comps) {
					if (comp == nullptr || n++ > 60) continue;
					Utilities::Probe("  actor component: %ls", comp->get_full_name().c_str());
				}
			}
		}
		if (playerActor == nullptr || playerHead == nullptr) {
			int n = 0;
			for (auto child : children) {
				if (child == nullptr || n++ > 40) continue;
				Utilities::Probe("  controller child: %ls", child->get_full_name().c_str());
			}
		}
	}
}

// Looks for the actor's scene components named "head" / "torso" (as seen in the SA UObjectHook paths),
// and logs every object property of the actor once so the names can be checked in GTAVCDE_probe.txt.
void PlayerManager::FindComponentsByName(uevr::API::UObject* actor)
{
	static auto sceneComponent_c = uevr::API::get()->find_uobject<uevr::API::UClass>(L"Class /Script/Engine.SceneComponent");
	std::wstring actorName = actor->get_fname()->to_string();

	// 1. object properties of the actor (walks the class hierarchy)
	bool dump = actor != lastDumpedActor;
	lastDumpedActor = actor;
	int dumped = 0;
	for (auto s = static_cast<uevr::API::UStruct*>(actor->get_class()); s != nullptr; s = s->get_super()) {
		for (auto f = s->get_child_properties(); f != nullptr; f = f->get_next()) {
			auto fc = f->get_class();
			if (fc == nullptr) continue;
			std::wstring typeName = fc->get_fname()->to_string();
			if (typeName.find(L"ObjectProperty") == std::wstring::npos) continue;
			auto prop = static_cast<uevr::API::FProperty*>(f);
			auto value = *reinterpret_cast<uevr::API::UObject**>(reinterpret_cast<uintptr_t>(actor) + prop->get_offset());
			std::wstring propName = f->get_fname()->to_string();
			if (dump && dumped++ < 120)
				Utilities::Probe("  actor property %ls (%ls) = %ls", propName.c_str(), s->get_fname()->to_string().c_str(),
					value ? value->get_full_name().c_str() : L"null");
			if (value == nullptr || sceneComponent_c == nullptr || !value->is_a(sceneComponent_c)) continue;
			std::wstring objName = value->get_fname()->to_string();
			if (cachedHead == nullptr && (_wcsicmp(propName.c_str(), L"head") == 0 || _wcsicmp(objName.c_str(), L"head") == 0)) cachedHead = value;
			if (cachedTorso == nullptr && (_wcsicmp(propName.c_str(), L"torso") == 0 || _wcsicmp(objName.c_str(), L"torso") == 0)) cachedTorso = value;
		}
	}

	// 2. any GTAPoseableComponent owned by this actor
	if (cachedHead == nullptr || cachedTorso == nullptr) {
		static auto poseable_c = uevr::API::get()->find_uobject<uevr::API::UClass>(L"Class /Script/GTABase.GTAPoseableComponent");
		if (poseable_c != nullptr) {
			int logged = 0;
			for (auto comp : uevr::API::UObjectHook::get_objects_by_class(poseable_c, false)) {
				if (comp == nullptr) continue;
				std::wstring full = comp->get_full_name();
				if (full.find(actorName + L".") == std::wstring::npos) continue;
				if (dump && logged++ < 60) Utilities::Probe("  poseable component: %ls", full.c_str());
				std::wstring objName = comp->get_fname()->to_string();
				if (cachedHead == nullptr && _wcsicmp(objName.c_str(), L"head") == 0) cachedHead = comp;
				if (cachedTorso == nullptr && _wcsicmp(objName.c_str(), L"torso") == 0) cachedTorso = comp;
			}
		}
		else if (dump) Utilities::Probe("  GTAPoseableComponent class NOT FOUND");
	}
	if (dump || cachedHead != nullptr)
		Utilities::Probe("  component search: head=%ls torso=%ls", cachedHead ? cachedHead->get_full_name().c_str() : L"none",
			cachedTorso ? cachedTorso->get_full_name().c_str() : L"none");
}

void PlayerManager::FindHeadBone(uevr::API::UObject* mesh)
{
	headBoneMesh = mesh;
	headBoneName.clear();
	static const wchar_t* candidates[] = { L"head", L"Head", L"Bip01 Head", L"Bip01_Head", L"bip01_head", L"HEAD" };
	for (auto c : candidates) {
		struct { uevr::API::FName name; bool result; } p{ uevr::API::FName(c), false };
		mesh->call_function(L"DoesSocketExist", &p);
		if (p.result) { headBoneName = c; break; }
	}
	// Dump the skeleton so the bone names can be checked
	struct { int32_t result; } num{ 0 };
	mesh->call_function(L"GetNumBones", &num);
	Utilities::Probe("single mesh player: %ls, %d bones, head bone: %ls", mesh->get_full_name().c_str(), num.result,
		headBoneName.empty() ? L"NOT FOUND" : headBoneName.c_str());
	std::wstring list;
	for (int i = 0; i < num.result && i < 120; ++i) {
		struct { int32_t index; uevr::API::FName result; } bn{ i, uevr::API::FName(L"None") };
		mesh->call_function(L"GetBoneName", &bn);
		std::wstring name = bn.result.to_string();
		list += name + L", ";
		if (headBoneName.empty()) {
			std::wstring lower = name;
			for (auto& ch : lower) ch = towlower(ch);
			if (lower.find(L"head") != std::wstring::npos && lower.find(L"nub") == std::wstring::npos) headBoneName = name;
		}
	}
	Utilities::Probe("  bones: %ls", list.c_str());
	if (!headBoneName.empty()) Utilities::Probe("  using head bone: %ls", headBoneName.c_str());
}

void PlayerManager::SetHeadHidden(bool hidden)
{
	if (playerHead == nullptr) return;
	if (!singleMesh) {
		struct { bool newVisibility; bool propagateToChildren; } vis{ !hidden, true };
		playerHead->call_function(L"SetVisibility", &vis);
		return;
	}
	if (settingsManager->hidePlayerBody) {
		// Feet only: the mesh stays in the main pass, ApplyFeetOnly hides every section but the shoes
		struct { bool value; } p{ !hidden || (FeetOnlyWanted() && feetState != 2) };
		playerHead->call_function(L"SetRenderInMainPass", &p);
		return;
	}
	if (headBoneName.empty()) return;
	if (hidden) {
		struct { uevr::API::FName bone; uint8_t physBodyOption; } p{ uevr::API::FName(headBoneName), 0 };
		playerHead->call_function(L"HideBoneByName", &p);
	}
	else {
		struct { uevr::API::FName bone; } p{ uevr::API::FName(headBoneName) };
		playerHead->call_function(L"UnHideBoneByName", &p);
	}
}

// ---- Feet only body ----
bool PlayerManager::FeetOnlyWanted() const
{
	return singleMesh && settingsManager->hidePlayerBody && settingsManager->showFeet;
}

// Material slots of the player mesh that are shoes (slot or material named like shoes / feet). All slots are logged
// once, so a wrong or missing match can be fixed from the probe.
bool PlayerManager::FindShoeSlots(uevr::API::UObject* mesh)
{
	shoeSlots.clear();
	struct { int32_t ret; } nm{ 0 };
	mesh->call_function(L"GetNumMaterials", &nm);
	static const wchar_t* keys[] = { L"shoe", L"feet", L"foot", L"boot", L"sneak", L"trainer", L"sandal" };
	std::wstring list;
	bool any = false;
	for (int i = 0; i < nm.ret && i < 32; i++) {
		struct { int32_t index; uint8_t pad[4]; uevr::API::UObject* ret; } gm{ i, {}, nullptr };
		mesh->call_function(L"GetMaterial", &gm);
		std::wstring matName = gm.ret ? gm.ret->get_fname()->to_string() : L"none";
		std::wstring both = matName;
		for (auto& c : both) c = (wchar_t)towlower(c);
		bool shoe = false;
		for (auto k : keys) if (both.find(k) != std::wstring::npos) shoe = true;
		shoeSlots.push_back(shoe);
		any = any || shoe;
		list += L" " + std::to_wstring(i) + L":" + matName + (shoe ? L"(shoes)" : L"");
	}
	Utilities::Probe("feet only: player materials%ls -> %s", list.c_str(), any ? "only the shoe sections shown" : "no shoe section, whole body hidden");
	return any;
}

void PlayerManager::ShowSections(uevr::API::UObject* mesh, bool shoesOnly)
{
	struct { int32_t ret; } lods{ 1 };
	mesh->call_function(L"GetNumLODs", &lods);
	int nLod = lods.ret > 0 && lods.ret < 8 ? lods.ret : 4;
	for (int lod = 0; lod < nLod; lod++) {
		if (!shoesOnly) {
			struct { int32_t lod; } all{ lod };
			mesh->call_function(L"ShowAllMaterialSections", &all);
			continue;
		}
		for (int i = 0; i < (int)shoeSlots.size(); i++) {
			struct { int32_t materialId; int32_t sectionIndex; bool show; uint8_t pad[3]; int32_t lod; } p{ i, 0, (bool)shoeSlots[i], {}, lod };
			mesh->call_function(L"ShowMaterialSection", &p);
		}
	}
}

// Called each frame after the engine tick. Re-applied every 2 s in case the game resets the mesh (outfit change).
void PlayerManager::ApplyFeetOnly(bool enable)
{
	uevr::API::UObject* mesh = singleMesh ? playerTorso : nullptr;
	if (mesh == nullptr || !uevr::API::UObjectHook::exists(mesh)) { feetOnlyActive = false; feetMesh = nullptr; feetState = -1; return; }
	unsigned long long now = GetTickCount64();
	int want = 0;
	if (enable) {
		if (mesh != feetMesh) { feetMesh = mesh; feetState = -1; FindShoeSlots(mesh); }
		bool any = false;
		for (bool s : shoeSlots) any = any || s;
		want = any ? 1 : 2;
	}
	else if (mesh != feetMesh) { feetMesh = mesh; feetState = -1; }
	if (want == feetState && (want == 0 || now - lastFeetApply < 2000)) return;
	lastFeetApply = now;
	if (want == 0) {
		// VR off / option off: all sections back (the head hiding code handles the main pass)
		if (feetState == 1) ShowSections(mesh, false);
		feetState = 0;
		return;
	}
	if (want == 1) ShowSections(mesh, true);
	// shoes only: mesh drawn; no shoe section: whole mesh out of the main pass (keeps its shadow)
	struct { bool value; } p{ want == 1 };
	mesh->call_function(L"SetRenderInMainPass", &p);
	feetState = want;
	feetOnlyActive = false; // the head bone stays usable (nothing is collapsed)
}

// World position of the head bone read from the torso mesh (which the plugin never moves).
bool PlayerManager::GetHeadBoneWorldPosition(glm::fvec3& out)
{
	if (playerTorso == nullptr)
		return false;
	// Feet only mode: the head bone is collapsed. Keep the camera as before (DoesSocketExist below fails on the
	// Vice City mesh, so the camera has always used the HeadHeightOffset fallback): report no head bone.
	if (feetOnlyActive)
		return false;
	std::wstring bone = singleMesh ? headBoneName : std::wstring(L"head");
	if (bone.empty())
		return false;
	struct { uevr::API::FName name; bool result; } exists_params{ uevr::API::FName(bone), false };
	playerTorso->call_function(L"DoesSocketExist", &exists_params);
	if (!exists_params.result)
		return false;
	Utilities::ParameterGetSocketLocation socketLocation_params{};
	socketLocation_params.inSocketName = uevr::API::FName(bone);
	playerTorso->call_function(L"GetSocketLocation", &socketLocation_params);
	out = socketLocation_params.outLocation;
	return true;
}

void PlayerManager::RepositionUnhookedUobjects()
{
	if (settingsManager->debugMod) uevr::API::get()->log_info("RepositionUnhookedUobjects()");

	if (playerHead == nullptr || singleMesh)
		return;
	//Reset head position during cutscene
	Utilities::Parameter_K2_SetWorldOrRelativeLocation setRelativeLocation_params{};
	setRelativeLocation_params.bSweep = false;
	setRelativeLocation_params.bTeleport = true;
	setRelativeLocation_params.newLocation = glm::fvec3(0.0f, 0.0f, 0.0f);
	playerHead->call_function(L"K2_SetRelativeLocation", &setRelativeLocation_params);
}

PlayerManager::VehicleType PlayerManager::FromViceCityVehicleType(int vcType)
{
	switch (vcType) {
	case 3:  return Helicopter;
	case 4:  return Plane;
	case 5:  return Bike;
	case 0:
	case 1:
	case 2:  return CarOrBoat;
	default: return OnFoot;
	}
}

std::string PlayerManager::VehicleTypeToString(VehicleType type) {
	switch (type) {
	case OnFoot:      return "OnFoot";
	case CarOrBoat:   return "CarOrBoat";
	case Bike:        return "Bike";
	case Helicopter:  return "Helicopter";
	case Plane:       return "Plane";
	default:          return "OnFoot";
	}
};
