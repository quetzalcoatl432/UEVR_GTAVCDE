#include <cmath>
#include <windows.h>
#include <cstring>

#include "uevr/API.hpp"
#include "MemoryManager.h"
#include "Utilities.h"

PatchSite::PatchSite(uintptr_t addr, const char* hex) : address(addr) {
	auto nib = [](char c) -> uint8_t {
		if (c >= '0' && c <= '9') return c - '0';
		if (c >= 'a' && c <= 'f') return c - 'a' + 10;
		if (c >= 'A' && c <= 'F') return c - 'A' + 10;
		return 0;
	};
	for (size_t i = 0; hex[i] && hex[i + 1]; i += 2)
		bytes.push_back((nib(hex[i]) << 4) | nib(hex[i + 1]));
}

// ---------------------------------------------------------------------------------------------
// Instructions writing the camera matrix / CCam Source, Front, Up and pitch in ViceCity.exe.
// Same groups as the San Andreas plugin, mapped to the equivalent Vice City functions:
//   CCamera::Process             0x108B2B0   (SA 0x111C770)
//   CCam::Process dispatcher     0x10797C0   (SA 0x11048C0)
//   Process_FollowPed            0x107EB90 + helper 0x107E020   (SA 0x1108480)
//   Process_Sniper / Camera      0x1080370   (SA 0x110D580)
//   Process_M16 / Helicannon 1st 0x107F400   (SA 0x110D580)
//   Process_Rocket               0x107FE00   (SA 0x110E4B0)
//   Process_Fixed                0x107CA60   (SA 0x110D050)
//   Process_BehindCar/OnAString  0x107C6B0   (SA 0x110ACB0)
//   Process_1stPerson (car)      0x107A470   (SA 0x110C930)
//   Up vector helper             0x1078000   (SA 0x1105800)
//   Front/Up init helper         0x1078220   (SA 0x1105A20)
// ---------------------------------------------------------------------------------------------
// Patch groups of one game. Member order matters for the initializers below.
struct GamePatches {
	PatchGroup matrixRotation, matrixPosition, cameraPosition, cameraPositionSniperCam, pitchAxisAiming, freeAimFront,
		aimingForward, aimingUp, rocketAiming, sniperAiming, carAiming;
};

// ---------------------------------------------------------------------------------------------
// ViceCity.exe 1.0.113. Same groups as the San Andreas plugin, mapped to the Vice City functions:
//   CCamera::Process 0x108B2B0, CCam::Process 0x10797C0, FollowPed 0x107EB90 (+0x107E020),
//   Sniper/Camera 0x1080370, M16/Helicannon 0x107F400, Rocket 0x107FE00, Fixed 0x107CA60,
//   BehindCar/OnAString 0x107C6B0, 1stPerson car 0x107A470, Syphon (free aim) 0x1080CC0,
//   Up helper 0x1078000, Front/Up init 0x1078220
// ---------------------------------------------------------------------------------------------
static GamePatches vcPatches{
/*matrixRotation*/ PatchGroup{ "MatrixRotation", {
	{0x108CA1E, "f30f117314"}, {0x108CA2B, "f3440f114310"}, {0x108CA31, "f30f115320"},
	{0x108CA3A, "f30f115b24"}, {0x108CA42, "f30f117b18"}, {0x108CA4B, "f30f116328"},
	{0x108CA50, "f30f110b"}, {0x108CA81, "f30f114b04"}, {0x108CA8B, "f30f117308"},
} },
	/*matrixPosition*/ PatchGroup{ "MatrixPosition", {
	{0x108CA6A, "f30f114330"}, {0x108CA79, "f30f114334"}, {0x108CA98, "f30f114b38"},
	{0x108CB01, "f30f114330"}, {0x108CB16, "f30f114334"}, {0x108CB2B, "f30f114338"},
} },
	/*cameraPosition*/ PatchGroup{ "CameraPosition", {
	{0x107EE90, "f20f118300010000"}, {0x107EE98, "898308010000"}, {0x107EFEF, "f30f119300010000"},
	{0x107EFF7, "f30f118304010000"}, {0x107EFFF, "f30f118b08010000"},
	{0x107E174, "f2410f114500"}, {0x107E17A, "41894508"}, {0x107E6E7, "f2410f114500"}, {0x107E6ED, "41894508"},
	{0x107E7E5, "f2410f114500"}, {0x107E7EB, "41894508"}, {0x107E98A, "f2410f114500"}, {0x107E9A0, "41894508"},
	{0x107CAB6, "f20f118100010000"}, {0x107CABE, "898108010000"},
} },
	/*cameraPositionSniperCam*/ PatchGroup{ "CameraPositionSniper", {
	{0x1080486, "f20f1106"}, {0x108048A, "894608"}, {0x10804B5, "f30f118708010000"}, {0x10804DF, "f30f119f00010000"},
	{0x10804F8, "f30f119704010000"}, {0x1080511, "f30f111e"}, {0x1080526, "f30f119704010000"}, {0x1080540, "f30f119f00010000"},
	{0x1080551, "f30f118704010000"}, {0x1080746, "f30f111e"}, {0x108074A, "f30f114604"}, {0x108074F, "f30f114e08"},
	{0x108093E, "f30f1106"}, {0x108094B, "f30f114604"}, {0x1080959, "f30f114608"},
	{0x107F5BD, "f20f118300010000"}, {0x107F5CD, "898308010000"}, {0x107F610, "f30f119b00010000"}, {0x107F618, "f30f11a304010000"},
	{0x107F620, "f30f11ab08010000"}, {0x107F65A, "f30f119b00010000"}, {0x107F662, "f30f11a304010000"}, {0x107F66A, "f30f11ab08010000"},
	{0x107F9E4, "f20f1107"}, {0x107F9E8, "894708"}, {0x107FA1A, "f3440f119308010000"}, {0x107FA3E, "f3440f118300010000"},
	{0x107FA58, "f30f119304010000"}, {0x107FA72, "f3440f1107"}, {0x107FA93, "f3440f118300010000"}, {0x107FAA5, "f30f119304010000"},
	{0x107FB7A, "f30f1107"}, {0x107FB7E, "f30f114f04"}, {0x107FB83, "f30f115708"},
	{0x107FD54, "f30f1107"}, {0x107FD58, "f30f114f04"}, {0x107FD66, "f30f114f08"},
} },
	/*pitchAxisAiming*/ PatchGroup{ "PitchAxisAiming", {
	{0x108059B, "f30f1127"}, {0x107F4EF, "f30f1123"}, {0x1080E52, "f3410f114d00"},
} },
	// Vice City DE free aim uses camera mode 11 (Syphon), function 0x1080CC0
	/*freeAimFront*/ PatchGroup{ "FreeAimFront", {
	{0x10812CC, "f2410f1185f4000000"}, {0x10812D5, "418985fc000000"},
} },
	/*aimingForward*/ PatchGroup{ "AimingForward", {
	{0x1078247, "f20f1189f4000000"}, {0x1078260, "8981fc000000"}, {0x107F360, "f20f1101"}, {0x107F364, "894108"},
	{0x107E0DE, "f20f1186f4000000"}, {0x107E0E6, "8986fc000000"}, {0x107CAFD, "f2410f1100"}, {0x107CB02, "41894008"},
} },
	/*aimingUp*/ PatchGroup{ "AimingUp", {
	{0x1078040, "f20f118118010000"}, {0x1078054, "898120010000"}, {0x1078200, "f20f118218010000"}, {0x1078208, "898220010000"},
} },
	/*rocketAiming*/ PatchGroup{ "RocketAiming", {
	{0x1080039, "f20f114500"}, {0x108003E, "894508"},
} },
	/*sniperAiming*/ PatchGroup{ "SniperAiming", {
	{0x108067F, "f20f1187f4000000"}, {0x1080687, "8987fc000000"}, {0x10806E6, "f30f11a7f8000000"},
	{0x10806F2, "f30f11affc000000"}, {0x1080704, "f30f119ff4000000"},
	{0x107F922, "f20f1183f4000000"}, {0x107F92D, "8983fc000000"}, {0x107FB2F, "f20f1106"}, {0x107FB33, "894608"},
} },
	/*carAiming*/ PatchGroup{ "CarAiming", {
	{0x107CA18, "f20f1101"}, {0x107CA1C, "894108"}, {0x107A785, "f20f1106"}, {0x107A789, "894608"},
	{0x107AD02, "f20f1102"}, {0x107AD06, "894208"},
} },

};

// ---------------------------------------------------------------------------------------------
// LibertyCity.exe (GTA III) 1.0.113, mapped from the Vice City functions:
//   CCamera::Process 0x1066DF0, CCam::Process 0x1056FD0, FollowPed 0x105E180 (+0x105D740),
//   Sniper 0x105F300, M16 0x105E8C0, Rocket 0x105EDB0, Fixed 0x105C190, BehindCar/OnAString 0x105A1C0,
//   1stPerson car 0x1057F20, Syphon (free aim) 0x105FAF0, Up helper 0x1056860, Front/Up init 0x1056A80
// ---------------------------------------------------------------------------------------------
static GamePatches lcPatches{
	/*matrixRotation*/ PatchGroup{ "MatrixRotation", {
		{0x1069283, "f30f11772c"}, {0x10692A1, "f3440f114f1c"}, {0x10692AB, "f3440f115f18"}, {0x10692B6, "f3440f114728"},
		{0x10692BC, "f30f114f08"}, {0x10692C9, "f3440f115720"}, {0x10692CF, "f30f117f30"}, {0x1069307, "f30f114f0c"},
		{0x1069319, "f3440f114f10"},
		{0x106951B, "f30f117720"}, {0x1069536, "f30f116730"}, {0x1069546, "f30f116f2c"}, {0x1069553, "f30f115f1c"},
		{0x1069573, "f30f114f28"}, {0x1069578, "f30f115718"}, {0x10695A8, "f3440f115708"}, {0x10695BA, "f3440f115f0c"},
		{0x10695DB, "f3440f116f10"},
	} },
	/*matrixPosition*/ PatchGroup{ "MatrixPosition", {
		{0x10692E5, "f30f114738"}, {0x10692FF, "f30f114740"}, {0x1069314, "f30f114f3c"},
		{0x1069383, "f30f114738"}, {0x1069398, "f30f11473c"}, {0x10693B0, "f30f114740"},
		{0x1069524, "f3440f114738"}, {0x10695A3, "f30f114f40"}, {0x10695CA, "f30f11473c"},
	} },
	/*cameraPosition*/ PatchGroup{ "CameraPosition", {
		{0x105E434, "f20f1183e8000000"}, {0x105E43C, "8983f0000000"}, {0x105E573, "f30f1183e8000000"},
		{0x105E584, "f30f118bec000000"}, {0x105E594, "f30f1183f0000000"},
		{0x105D885, "f2410f114500"}, {0x105D88B, "41894508"}, {0x105DDB6, "f2410f114500"}, {0x105DDBC, "41894508"},
		{0x105DF76, "f2410f114500"}, {0x105DF8C, "41894508"},
		{0x105C1A5, "f20f1181e8000000"}, {0x105C1D4, "8981f0000000"},
	} },
	/*cameraPositionSniperCam*/ PatchGroup{ "CameraPositionSniper", {
		{0x105F3FA, "f20f1106"}, {0x105F3FE, "894608"}, {0x105F41A, "f30f1187f0000000"}, {0x105F44E, "f30f110e"},
		{0x105F45E, "f30f118fec000000"}, {0x105F5D0, "f30f1106"}, {0x105F5D4, "f30f114e04"}, {0x105F5D9, "f30f115608"},
		{0x105F7C1, "f30f115604"}, {0x105F7CF, "f30f1106"}, {0x105F7D3, "f30f115608"},
		{0x105E9F4, "f3440f119bf0000000"}, {0x105EA3F, "f30f113f"}, {0x105EA43, "f3440f1183ec000000"},
		{0x105EB1B, "f30f1107"}, {0x105EB1F, "f30f114f04"}, {0x105EB24, "f30f115708"},
		{0x105ECF7, "f30f115704"}, {0x105ED05, "f30f1107"}, {0x105ED09, "f30f115708"},
	} },
	/*pitchAxisAiming*/ PatchGroup{ "PitchAxisAiming", {
		{0x105F48F, "f30f1137"}, {0x105E9CF, "f30f1123"}, {0x105FC32, "f3410f114500"},
	} },
	/*freeAimFront*/ PatchGroup{ "FreeAimFront", {
		{0x105FFEC, "f2410f1185dc000000"}, {0x105FFF5, "418985e4000000"},
	} },
	/*aimingForward*/ PatchGroup{ "AimingForward", {
		{0x1056AA7, "f20f1189dc000000"}, {0x1056AC0, "8981e4000000"}, {0x105E815, "f20f1101"}, {0x105E819, "894108"},
		{0x105D805, "f2410f1187dc000000"}, {0x105D80E, "418987e4000000"}, {0x105C216, "f20f1181dc000000"}, {0x105C21E, "8981e4000000"},
	} },
	/*aimingUp*/ PatchGroup{ "AimingUp", {
		{0x10568A0, "f20f118100010000"}, {0x10568B4, "898108010000"}, {0x1056A60, "f20f118200010000"}, {0x1056A68, "898208010000"},
	} },
	/*rocketAiming*/ PatchGroup{ "RocketAiming", {
		{0x105EFDA, "f20f114500"}, {0x105EFDF, "894508"},
	} },
	/*sniperAiming*/ PatchGroup{ "SniperAiming", {
		{0x105F58C, "f20f1103"}, {0x105F590, "894308"}, {0x105EAC8, "f20f1106"}, {0x105EACC, "894608"},
	} },
	/*carAiming*/ PatchGroup{ "CarAiming", {
		{0x105A53A, "f20f1101"}, {0x105A53E, "894108"}, {0x10581BD, "f20f1106"}, {0x10581C1, "894608"},
		{0x1058593, "f20f1102"}, {0x105859B, "894208"},
	} },};

static GamePatches* P = &vcPatches;

const GameOffsets ViceCityOffsets{
	"Vice City", "ViceCity",
	0x4E2A200, 0x000, 0x074, 0x0E8, 0x0D0, 0x190, 0x158,
	0x026, 0x0F4, 0x100, 0x118,
	0x5244950,
	0x5247A90, 0x1A8, 0x508749B,
	0x038, 0x550, 0x558,
	0x3DC,
	0x4E3F810,
	0x108CB30, { 0x0f, 0xb6, 0x05, 0x3d, 0xd7, 0xd9, 0x03 }, 7, 0,
};
const GameOffsets LibertyCityOffsets{
	"GTA III", "LibertyCity",
	0x4D9F880, 0x008, 0x07A, 0x14C, 0x134, 0x1A0, 0x140,
	0x026, 0x0DC, 0x0E8, 0x100,
	0x516D4F0,
	0x516E060, 0x178, 0x4FC306F,
	0x038, 0x498, 0x4A0,
	0x3CC,
	0x4DC8B40,
	0x10693B5, { 0xe8, 0xd6, 0x08, 0x00, 0x00 }, 5, 0x1069C90,
};
const GameOffsets* G = &ViceCityOffsets;
static std::vector<PatchGroup*> allGroups;
// Groups restored while driving (everything except the camera rotation and car aiming)
static std::vector<PatchGroup*> vehicleRelatedGroups;
static bool Readable(uintptr_t p, size_t n) {
	// VirtualQuery instead of IsBadReadPtr: IsBadReadPtr raises (and swallows) an access violation for every bad
	// pointer, thousands per minute here, each one a full exception dispatch through every handler in the process.
	if (p <= 0x10000 || p >= 0x7FFFFFFF0000ull) return false;
	uintptr_t end = p + n;
	while (p < end) {
		MEMORY_BASIC_INFORMATION mbi;
		if (VirtualQuery(reinterpret_cast<const void*>(p), &mbi, sizeof(mbi)) == 0) return false;
		if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) || (mbi.Protect & 0xFF) == PAGE_EXECUTE) return false;
		p = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
	}
	return true;
}

bool MemoryManager::IsReadable(uintptr_t p, size_t n) { return Readable(p, n); }

void MemoryManager::VerifyGroup(PatchGroup& g) {
	g.valid = true;
	for (auto& s : g.sites) {
		if (!Readable(s.address, s.bytes.size()) || memcmp(reinterpret_cast<void*>(s.address), s.bytes.data(), s.bytes.size()) != 0) {
			g.valid = false;
			Utilities::Probe("ERROR Patch group %s: unexpected bytes at RVA 0x%llX, group disabled (different game version?)",
				g.name, (unsigned long long)(s.address - base));
			return;
		}
	}
}

bool MemoryManager::GroupEnabled(const PatchGroup& g) {
	return g.valid && settingsManager->enableMemoryPatches && settingsManager->IsPatchGroupEnabled(g.name);
}

void MemoryManager::Nop(PatchGroup& g) {
	if (g.noped || !GroupEnabled(g)) return;
	for (auto& s : g.sites) {
		DWORD oldProtect;
		VirtualProtect(reinterpret_cast<LPVOID>(s.address), s.bytes.size(), PAGE_EXECUTE_READWRITE, &oldProtect);
		memset(reinterpret_cast<void*>(s.address), 0x90, s.bytes.size());
		VirtualProtect(reinterpret_cast<LPVOID>(s.address), s.bytes.size(), oldProtect, &oldProtect);
	}
	FlushInstructionCache(GetCurrentProcess(), nullptr, 0);
	g.noped = true;
}

void MemoryManager::Restore(PatchGroup& g) {
	if (!g.noped) return;
	for (auto& s : g.sites) {
		DWORD oldProtect;
		VirtualProtect(reinterpret_cast<LPVOID>(s.address), s.bytes.size(), PAGE_EXECUTE_READWRITE, &oldProtect);
		memcpy(reinterpret_cast<void*>(s.address), s.bytes.data(), s.bytes.size());
		VirtualProtect(reinterpret_cast<LPVOID>(s.address), s.bytes.size(), oldProtect, &oldProtect);
	}
	FlushInstructionCache(GetCurrentProcess(), nullptr, 0);
	g.noped = false;
}

void MemoryManager::InitMemoryManager()
{
	base = reinterpret_cast<uintptr_t>(GetModuleHandle(nullptr));

	char exePath[MAX_PATH] = {};
	GetModuleFileNameA(nullptr, exePath, MAX_PATH);
	std::string exe = exePath;
	exeLooksValid = true;
	if (exe.find("LibertyCity") != std::string::npos) { G = &LibertyCityOffsets; P = &lcPatches; }
	else if (exe.find("ViceCity") != std::string::npos) { G = &ViceCityOffsets; P = &vcPatches; }
	else exeLooksValid = false;
	Utilities::Probe("Game exe: %s (base 0x%llX), using %s addresses", exePath, (unsigned long long)base, exeLooksValid ? G->name : "no");
	if (!exeLooksValid)
		Utilities::Probe("ERROR This plugin is made for ViceCity.exe / LibertyCity.exe. Memory features disabled.");
	allGroups = { &P->matrixRotation, &P->matrixPosition, &P->cameraPosition, &P->cameraPositionSniperCam, &P->pitchAxisAiming,
		&P->aimingForward, &P->aimingUp, &P->rocketAiming, &P->sniperAiming, &P->carAiming, &P->freeAimFront };
	vehicleRelatedGroups = { &P->matrixPosition, &P->cameraPosition, &P->cameraPositionSniperCam, &P->pitchAxisAiming,
		&P->aimingForward, &P->aimingUp, &P->rocketAiming, &P->sniperAiming, &P->freeAimFront };

	for (auto* g : allGroups) {
		for (auto& s : g->sites) s.address += base;
		if (exeLooksValid) VerifyGroup(*g); else g->valid = false;
		Utilities::Probe("Patch group %s: %s (%d sites)", g->name, g->valid ? "OK" : "INVALID", (int)g->sites.size());
	}
	// The data addresses are only trusted if the core camera code matched
	if (!P->matrixRotation.valid || !P->matrixPosition.valid) {
		Utilities::Probe("ERROR Camera code does not match this plugin's game version. VR camera features disabled.");
		exeLooksValid = false;
	}

	for (int i = 0; i < 16; ++i)
		cameraMatrixAddresses[i] = base + G->TheCamera + G->Cam_Matrix + i * 4;
	vehicleCameraModeAddress = base + G->TheCamera + G->Cam_CarZoomIndicator;
	onFootCameraModeAddress = base + G->TheCamera + G->Cam_PedZoomIndicator;
	disablePlayerControlsAddress = base + G->DisablePlayerControls;
	weaponWheelCountAddress = base + G->WeaponWheelCount;
	UpdateDynamicAddresses();
}

int MemoryManager::GetActiveCamIndex() {
	uint8_t idx = *reinterpret_cast<uint8_t*>(base + G->TheCamera + G->Cam_ActiveCam);
	return idx < 3 ? idx : 0;
}

void MemoryManager::UpdateDynamicAddresses()
{
	uintptr_t cam = base + G->TheCamera + G->Cam_Cams + GetActiveCamIndex() * G->CCam_Size;
	cameraModeAddress = cam + G->CCam_Mode;
	for (int i = 0; i < 3; ++i) {
		aimForwardVectorAddresses[i] = cam + G->CCam_Front + i * 4;
		cameraPositionAddresses[i] = cam + G->CCam_Source + i * 4;
	}
}

uintptr_t MemoryManager::GetPlayerPed()
{
	uint8_t focus = *reinterpret_cast<uint8_t*>(base + G->PlayerInFocus);
	if (focus > 1) focus = 0;
	uintptr_t ped = *reinterpret_cast<uintptr_t*>(base + G->Players + focus * G->PlayerInfo_Size);
	return Readable(ped, G->Ped_InVehicle + 1) ? ped : 0;
}

uintptr_t MemoryManager::GetPlayerVehicle()
{
	uintptr_t ped = GetPlayerPed();
	if (!ped || *reinterpret_cast<uint8_t*>(ped + G->Ped_InVehicle) == 0) return 0;
	uintptr_t veh = *reinterpret_cast<uintptr_t*>(ped + G->Ped_MyVehicle);
	return Readable(veh, G->Vehicle_Type + 4) ? veh : 0;
}

// CPlayerInfo::m_pRemoteVehicle (RC Bandit / Baron / Raider / Goblin), right after m_pPed. Only accepted when it
// points to something that looks like a vehicle.
uintptr_t MemoryManager::GetRemoteVehicle()
{
	uint8_t focus = *reinterpret_cast<uint8_t*>(base + G->PlayerInFocus);
	if (focus > 1) focus = 0;
	uintptr_t info = base + G->Players + focus * G->PlayerInfo_Size;
	uintptr_t veh = *reinterpret_cast<uintptr_t*>(info + sizeof(uintptr_t));
	if (veh == 0 || (veh & 7) != 0 || !Readable(veh, G->Vehicle_Type + 4)) return 0;
	int type = *reinterpret_cast<int*>(veh + G->Vehicle_Type);
	if (type < 0 || type > 5) return 0;
	uintptr_t ped = GetPlayerPed();
	if (ped == 0 || veh == ped) return 0;
	return veh;
}

bool MemoryManager::GetPlayerPedPosition(float out[3])
{
	uintptr_t ped = GetPlayerPed();
	if (!ped) return false;
	memcpy(out, reinterpret_cast<void*>(ped + G->Ped_Position), sizeof(float) * 3);
	return true;
}

MemoryManager::CameraHookData MemoryManager::cameraHook{};

static void __cdecl CameraHookCallback()
{
	auto& h = MemoryManager::cameraHook;
	if (h.forceLookForward && h.camsAddr) {
		uint8_t idx = *reinterpret_cast<uint8_t*>(h.activeCamAddr);
		if (idx < 3) {
			uintptr_t cam = h.camsAddr + idx * h.camStride;
			int16_t mode = *reinterpret_cast<int16_t*>(cam + h.camModeOffset);
			if (mode >= 0 && mode <= 0x16 && ((0x450010u >> mode) & 1u))
				*reinterpret_cast<int32_t*>(cam + 0x40) = 3; // DirectionWasLooking = LOOKING_FORWARD
		}
	}
	if (h.fixRadarHeading && h.theCamera && h.cameraMatrix) {
		const float* cm = reinterpret_cast<const float*>(h.cameraMatrix);
		float fx = cm[4], fy = cm[5];
		float len = sqrtf(fx * fx + fy * fy);
		if (len > 0.01f) {
			fx /= len; fy /= len;
			// atan2(fy, fx) in [0, 2pi) without a library call (the stub only saves the integer registers)
			float ax = fabsf(fx), ay = fabsf(fy);
			float mn = ax < ay ? ax : ay, mx = ax < ay ? ay : ax;
			float a = mn / mx, s = a * a;
			float r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;
			if (ay > ax) r = 1.57079637f - r;
			if (fx < 0.0f) r = 3.14159274f - r;
			if (fy < 0.0f) r = -r;
			if (r < 0.0f) r += 6.28318548f;
			float* c = reinterpret_cast<float*>(h.theCamera);
			c[h.radarAngle1 / 4] = r;
			c[h.radarAngle2 / 4] = r;
			for (int k = 0; k < 2; ++k) {
				float* v = c + (k == 0 ? h.radarFront : h.radarBack) / 4;
				float m2 = sqrtf(v[0] * v[0] + v[1] * v[1]);
				if (m2 < 0.001f) m2 = 1.0f;
				float sg = k == 0 ? 1.0f : -1.0f;
				v[0] = sg * fx * m2;
				v[1] = sg * fy * m2;
			}
		}
	}
	if (!h.enabled || !h.entity) return;
	const float* m = reinterpret_cast<const float*>(h.entity + 0x08); // CEntity matrix: right(0) fwd(4) up(8) pos(12)
	float* cam = reinterpret_cast<float*>(h.cameraMatrix);
	for (int i = 0; i < 3; ++i)
		cam[12 + i] = m[12 + i] + m[0 + i] * h.offset[0] + m[4 + i] * h.offset[1] + m[8 + i] * h.offset[2];
}

void MemoryManager::InstallCameraHook()
{
	if (cameraHookInstalled || !exeLooksValid) return;
	const uintptr_t site = base + G->HookSite;
	const int hookLen = G->HookLength;
	if (memcmp(reinterpret_cast<void*>(site), G->HookBytes, hookLen) != 0) {
		Utilities::Probe("ERROR camera hook site has unexpected bytes, hook not installed");
		return;
	}
	cameraHook.cameraMatrix = base + G->TheCamera + G->Cam_Matrix;
	cameraHook.activeCamAddr = base + G->TheCamera + G->Cam_ActiveCam;
	cameraHook.camStride = G->CCam_Size;
	cameraHook.camModeOffset = G->CCam_Mode;
	cameraHook.camsAddr = base + G->TheCamera + G->Cam_Cams;
	cameraHook.theCamera = base + G->TheCamera;
	if (IsViceCity()) { cameraHook.radarAngle1 = 0x1A0; cameraHook.radarAngle2 = 0x210; cameraHook.radarFront = 0x284; cameraHook.radarBack = 0x2A8; }
	else { cameraHook.radarAngle1 = 0x1B0; cameraHook.radarAngle2 = 0x200; cameraHook.radarFront = 0x27C; cameraHook.radarBack = 0x2A0; }

	// Allocate the stub within +-2GB of the game code so a rel32 jmp reaches it
	uint8_t* stub = nullptr;
	SYSTEM_INFO si; GetSystemInfo(&si);
	for (uintptr_t addr = (site & ~(uintptr_t)0xFFFF) - 0x10000; addr > site - 0x7FF00000 && !stub; addr -= si.dwAllocationGranularity)
		stub = static_cast<uint8_t*>(VirtualAlloc(reinterpret_cast<void*>(addr), 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
	if (!stub) { Utilities::Probe("ERROR camera hook: no memory near the game module"); return; }

	std::vector<uint8_t> c;
	auto emit = [&](std::initializer_list<uint8_t> b) { c.insert(c.end(), b); };
	auto emit64 = [&](uint64_t v) { for (int i = 0; i < 8; ++i) c.push_back((v >> (8 * i)) & 0xFF); };
	emit({ 0x9C, 0x50, 0x51, 0x52, 0x41, 0x50, 0x41, 0x51, 0x41, 0x52, 0x41, 0x53 }); // pushfq, rax rcx rdx r8-r11
	emit({ 0x48, 0x81, 0xEC, 0x80, 0x00, 0x00, 0x00 });                                // sub rsp, 0x80 (keeps rsp 16 byte aligned)
	emit({ 0x0F, 0x11, 0x44, 0x24, 0x20, 0x0F, 0x11, 0x4C, 0x24, 0x30, 0x0F, 0x11, 0x54, 0x24, 0x40,
	       0x0F, 0x11, 0x5C, 0x24, 0x50, 0x0F, 0x11, 0x64, 0x24, 0x60, 0x0F, 0x11, 0x6C, 0x24, 0x70 }); // save xmm0-5
	emit({ 0x48, 0xB8 }); emit64(reinterpret_cast<uint64_t>(&CameraHookCallback));     // mov rax, callback
	emit({ 0xFF, 0xD0 });                                                              // call rax
	emit({ 0x0F, 0x10, 0x44, 0x24, 0x20, 0x0F, 0x10, 0x4C, 0x24, 0x30, 0x0F, 0x10, 0x54, 0x24, 0x40,
	       0x0F, 0x10, 0x5C, 0x24, 0x50, 0x0F, 0x10, 0x64, 0x24, 0x60, 0x0F, 0x10, 0x6C, 0x24, 0x70 }); // restore xmm0-5
	emit({ 0x48, 0x81, 0xC4, 0x80, 0x00, 0x00, 0x00 });                                // add rsp, 0x80
	emit({ 0x41, 0x5B, 0x41, 0x5A, 0x41, 0x59, 0x41, 0x58, 0x5A, 0x59, 0x58, 0x9D });  // pop r11-r8 rdx rcx rax, popfq
	if (hookLen == 7) {
		emit({ 0x48, 0xB8 }); emit64(base + G->TheCamera + G->Cam_ActiveCam);       // original: movzx eax, byte [TheCamera.ActiveCam]
		emit({ 0x0F, 0xB6, 0x00 });
	}
	else {
		emit({ 0x48, 0xB8 }); emit64(base + G->HookCallTarget);                     // original: call target
		emit({ 0xFF, 0xD0 });
	}
	emit({ 0xFF, 0x25, 0x00, 0x00, 0x00, 0x00 }); emit64(site + hookLen);              // jmp back
	memcpy(stub, c.data(), c.size());
	FlushInstructionCache(GetCurrentProcess(), stub, c.size());

	uint8_t patch[7] = { 0xE9, 0, 0, 0, 0, 0x90, 0x90 };
	int32_t rel = static_cast<int32_t>(reinterpret_cast<intptr_t>(stub) - static_cast<intptr_t>(site + 5));
	memcpy(patch + 1, &rel, 4);
	DWORD oldProtect;
	VirtualProtect(reinterpret_cast<LPVOID>(site), hookLen, PAGE_EXECUTE_READWRITE, &oldProtect);
	memcpy(reinterpret_cast<void*>(site), patch, hookLen);
	VirtualProtect(reinterpret_cast<LPVOID>(site), hookLen, oldProtect, &oldProtect);
	FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(site), hookLen);
	cameraHookInstalled = true;
	Utilities::Probe("camera hook installed (stub at %p)", stub);
}

MemoryManager::CrosshairHookData MemoryManager::crosshairHook{};

static void __cdecl CrosshairHookCallback(float* rect)
{
	auto& h = MemoryManager::crosshairHook;
	if (!h.enabled || rect == nullptr) return;
	// rect = left, bottom, right, top (y grows downwards). Box of the unmoved sprites of this frame.
	float x0 = fminf(rect[0], rect[2]), x1 = fmaxf(rect[0], rect[2]);
	float y0 = fminf(rect[1], rect[3]), y1 = fmaxf(rect[1], rect[3]);
	if (!h.drawn) { h.boxMinX = x0; h.boxMaxX = x1; h.boxMinY = y0; h.boxMaxY = y1; h.drawn = 1; }
	else {
		if (x0 < h.boxMinX) h.boxMinX = x0;
		if (x1 > h.boxMaxX) h.boxMaxX = x1;
		if (y0 < h.boxMinY) h.boxMinY = y0;
		if (y1 > h.boxMaxY) h.boxMaxY = y1;
	}
	rect[0] = h.targetX + (rect[0] - h.centreX) * h.scale; rect[2] = h.targetX + (rect[2] - h.centreX) * h.scale; // left, right
	rect[1] = h.targetY + (rect[1] - h.centreY) * h.scale; rect[3] = h.targetY + (rect[3] - h.centreY) * h.scale; // bottom, top
	// scope lens on the head (GTAVCDE_Scope.lua draws its own reticle in both eyes): the sprite is drawn off screen
	if (h.hideSprites) { rect[0] = rect[2] = -10000.0f; rect[1] = rect[3] = -10000.0f; }
}

// First person crosshair section of CHud::Draw (0x116CC00): calls to CSprite2d::Draw (crosshair, mode 41 sight,
// the 4 sniper scope quarters) and to CSprite::RenderOneXLUSprite (laser scope dot, rocket launcher target).
// GTA III (LibertyCity.exe): same CHud::Draw section at 0x111AC00, found by signature: CSprite2d::Draw calls for the
// crosshair and the 4 sniper scope quarters, one RenderOneXLUSprite call (rocket launcher target, no laser scope).
struct HudHookAddrs {
	uintptr_t drawCalls[8]; int nDraw;
	uintptr_t xluCalls[4]; int nXlu;
	uintptr_t sprite2dDraw, renderOneXLUSprite, screenWidth, screenHeight; // screen size: GameViewport->Viewport->GetSizeXY()
};
static const HudHookAddrs VC_Hud{ { 0x116D014, 0x116D22E, 0x116D3B6, 0x116D429, 0x116D493, 0x116D4FA }, 6,
	{ 0x116D5D5, 0x116D74C }, 2, 0x1180260, 0x117F9E0, 0xBF9040, 0xBF90B0 };
static const HudHookAddrs LC_Hud{ { 0x111AF35, 0x111B212, 0x111B2E7, 0x111B3C0, 0x111B498 }, 5,
	{ 0x111B551 }, 1, 0x112B4F0, 0x112AE90, 0xBF44F0, 0xBF4560 };
static const HudHookAddrs* Hud() { return G == &ViceCityOffsets ? &VC_Hud : G == &LibertyCityOffsets ? &LC_Hud : nullptr; }

int MemoryManager::GetGameScreenWidth() { auto h = Hud(); return (h && base && exeLooksValid) ? reinterpret_cast<int(*)()>(base + h->screenWidth)() : 0; }
int MemoryManager::GetGameScreenHeight() { auto h = Hud(); return (h && base && exeLooksValid) ? reinterpret_cast<int(*)()>(base + h->screenHeight)() : 0; }

void MemoryManager::InstallCrosshairHook()
{
	const HudHookAddrs* hud = Hud();
	if (crosshairHookInstalled || !exeLooksValid || hud == nullptr) return;
	auto isCallTo = [&](uintptr_t site, uintptr_t target) {
		uint8_t expected[5] = { 0xE8, 0, 0, 0, 0 };
		int32_t r = static_cast<int32_t>((base + target) - (site + 5));
		memcpy(expected + 1, &r, 4);
		return memcmp(reinterpret_cast<void*>(site), expected, 5) == 0;
	};
	for (int i = 0; i < hud->nDraw; i++) if (uintptr_t s = hud->drawCalls[i]; !isCallTo(base + s, hud->sprite2dDraw)) {
		Utilities::Probe("ERROR crosshair hook site 0x%llX has unexpected bytes, hook not installed", (unsigned long long)s); return; }
	for (int i = 0; i < hud->nXlu; i++) if (uintptr_t s = hud->xluCalls[i]; !isCallTo(base + s, hud->renderOneXLUSprite)) {
		Utilities::Probe("ERROR crosshair hook site 0x%llX has unexpected bytes, hook not installed", (unsigned long long)s); return; }
	const uintptr_t site = base + hud->drawCalls[0];
	uint8_t* stub = nullptr;
	SYSTEM_INFO si; GetSystemInfo(&si);
	for (uintptr_t addr = (site & ~(uintptr_t)0xFFFF) - 0x20000; addr > site - 0x7FF00000 && !stub; addr -= si.dwAllocationGranularity)
		stub = static_cast<uint8_t*>(VirtualAlloc(reinterpret_cast<void*>(addr), 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
	if (!stub) { Utilities::Probe("ERROR crosshair hook: no memory near the game module"); return; }

	// Entered by "call": rsp = 8 mod 16. 8 pushes keep it at 8, sub 0x88 aligns it. Then tail-jump to CSprite2d::Draw
	// so its stack arguments stay where the caller put them.
	std::vector<uint8_t> c;
	auto emit = [&](std::initializer_list<uint8_t> b) { c.insert(c.end(), b); };
	auto emit64 = [&](uint64_t v) { for (int i = 0; i < 8; ++i) c.push_back((v >> (8 * i)) & 0xFF); };
	emit({ 0x9C, 0x50, 0x51, 0x52, 0x41, 0x50, 0x41, 0x51, 0x41, 0x52, 0x41, 0x53 }); // pushfq, rax rcx rdx r8-r11
	emit({ 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00 });                                // sub rsp, 0x88
	emit({ 0x0F, 0x11, 0x44, 0x24, 0x20, 0x0F, 0x11, 0x4C, 0x24, 0x30, 0x0F, 0x11, 0x54, 0x24, 0x40,
	       0x0F, 0x11, 0x5C, 0x24, 0x50, 0x0F, 0x11, 0x64, 0x24, 0x60, 0x0F, 0x11, 0x6C, 0x24, 0x70 }); // save xmm0-5
	emit({ 0x48, 0x89, 0xD1 });                                                        // mov rcx, rdx (rect)
	emit({ 0x48, 0xB8 }); emit64(reinterpret_cast<uint64_t>(&CrosshairHookCallback));  // mov rax, callback
	emit({ 0xFF, 0xD0 });                                                              // call rax
	emit({ 0x0F, 0x10, 0x44, 0x24, 0x20, 0x0F, 0x10, 0x4C, 0x24, 0x30, 0x0F, 0x10, 0x54, 0x24, 0x40,
	       0x0F, 0x10, 0x5C, 0x24, 0x50, 0x0F, 0x10, 0x64, 0x24, 0x60, 0x0F, 0x10, 0x6C, 0x24, 0x70 }); // restore xmm0-5
	emit({ 0x48, 0x81, 0xC4, 0x88, 0x00, 0x00, 0x00 });                                // add rsp, 0x88
	emit({ 0x41, 0x5B, 0x41, 0x5A, 0x41, 0x59, 0x41, 0x58, 0x5A, 0x59, 0x58, 0x9D });  // pop r11-r8 rdx rcx rax, popfq
	emit({ 0xFF, 0x25, 0x00, 0x00, 0x00, 0x00 }); emit64(base + hud->sprite2dDraw);      // jmp CSprite2d::Draw

	// Second stub for RenderOneXLUSprite(x = xmm0, y = xmm1, ...): add the same offset, then jump to it
	const size_t xluStart = (c.size() + 15) & ~(size_t)15;
	c.resize(xluStart, 0xCC);
	emit({ 0x48, 0xB8 }); emit64(reinterpret_cast<uint64_t>(&crosshairHook));         // mov rax, &crosshairHook
	emit({ 0x83, 0x38, 0x00 });                                                        // cmp dword [rax], 0 (enabled)
	emit({ 0x74, 0x24 });                                                              // je +36 (to the jump)
	emit({ 0x83, 0x78, 0x2C, 0x00 });                                                  // cmp dword [rax+44], 0 (hideXlu)
	emit({ 0x75, 0x2A });                                                              // jne +42 (to the centred draw)
	emit({ 0xF3, 0x0F, 0x5C, 0x40, 0x04 });                                            // subss xmm0, [rax+4]  (centreX)
	emit({ 0xF3, 0x0F, 0x59, 0x40, 0x0C });                                            // mulss xmm0, [rax+12] (scale)
	emit({ 0xF3, 0x0F, 0x58, 0x40, 0x10 });                                            // addss xmm0, [rax+16] (targetX)
	emit({ 0xF3, 0x0F, 0x5C, 0x48, 0x08 });                                            // subss xmm1, [rax+8]  (centreY)
	emit({ 0xF3, 0x0F, 0x59, 0x48, 0x0C });                                            // mulss xmm1, [rax+12] (scale)
	emit({ 0xF3, 0x0F, 0x58, 0x48, 0x14 });                                            // addss xmm1, [rax+20] (targetY)
	emit({ 0x48, 0xB8 }); emit64(base + hud->renderOneXLUSprite);                         // mov rax, RenderOneXLUSprite
	emit({ 0xFF, 0xE0 });                                                              // jmp rax
	// laser dot pinned on the reticle centre (the mapped target)
	emit({ 0xF3, 0x0F, 0x10, 0x40, 0x10 });                                            // movss xmm0, [rax+16] (targetX)
	emit({ 0xF3, 0x0F, 0x10, 0x48, 0x14 });                                            // movss xmm1, [rax+20] (targetY)
	// size: width xmm3, height = 5th argument (caller's [rsp+0x20] = [rsp+0x28] here). The game's height is recorded,
	// then (dotSize != 0) height = dotSize and width scaled by the same factor.
	emit({ 0xF3, 0x0F, 0x10, 0x64, 0x24, 0x28 });                                      // movss xmm4, [rsp+0x28]
	emit({ 0xF3, 0x0F, 0x11, 0x60, 0x34 });                                            // movss [rax+52], xmm4 (lastDotH)
	emit({ 0x83, 0x78, 0x30, 0x00 });                                                  // cmp dword [rax+48], 0 (dotSize)
	emit({ 0x74, 0x18 });                                                              // je +24 (game size)
	emit({ 0xF3, 0x0F, 0x10, 0x68, 0x30 });                                            // movss xmm5, [rax+48]
	emit({ 0xF3, 0x0F, 0x5E, 0xEC });                                                  // divss xmm5, xmm4
	emit({ 0xF3, 0x0F, 0x59, 0xDD });                                                  // mulss xmm3, xmm5
	emit({ 0xF3, 0x0F, 0x10, 0x60, 0x30 });                                            // movss xmm4, [rax+48]
	emit({ 0xF3, 0x0F, 0x11, 0x64, 0x24, 0x28 });                                      // movss [rsp+0x28], xmm4
	emit({ 0x48, 0xB8 }); emit64(base + hud->renderOneXLUSprite);                         // mov rax, RenderOneXLUSprite
	emit({ 0xFF, 0xE0 });                                                              // jmp rax
	static_assert(offsetof(CrosshairHookData, hideXlu) == 44, "stub offset");
	static_assert(offsetof(CrosshairHookData, dotSize) == 48, "stub offset");
	static_assert(offsetof(CrosshairHookData, lastDotH) == 52, "stub offset");
	memcpy(stub, c.data(), c.size());
	FlushInstructionCache(GetCurrentProcess(), stub, c.size());

	auto patchCall = [&](uintptr_t s, uint8_t* target) {
		uint8_t patch[5] = { 0xE8, 0, 0, 0, 0 };
		int32_t rel = static_cast<int32_t>(reinterpret_cast<intptr_t>(target) - static_cast<intptr_t>(s + 5));
		memcpy(patch + 1, &rel, 4);
		DWORD oldProtect;
		VirtualProtect(reinterpret_cast<LPVOID>(s), 5, PAGE_EXECUTE_READWRITE, &oldProtect);
		memcpy(reinterpret_cast<void*>(s), patch, 5);
		VirtualProtect(reinterpret_cast<LPVOID>(s), 5, oldProtect, &oldProtect);
		FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(s), 5);
	};
	for (int i = 0; i < hud->nDraw; i++) patchCall(base + hud->drawCalls[i], stub);
	for (int i = 0; i < hud->nXlu; i++) patchCall(base + hud->xluCalls[i], stub + xluStart);
	crosshairHookInstalled = true;
	Utilities::Probe("crosshair hook installed on %d sprite calls (stub at %p)", hud->nDraw + hud->nXlu, stub);
}

void MemoryManager::SetCameraHook(uintptr_t entity, const float localOffset[3])
{
	cameraHook.offset[0] = localOffset[0];
	cameraHook.offset[1] = localOffset[1];
	cameraHook.offset[2] = localOffset[2];
	cameraHook.entity = entity;
	cameraHook.enabled = entity != 0 ? 1 : 0;
}

bool MemoryManager::GetEntityMatrix(uintptr_t entity, float right[3], float forward[3], float up[3], float pos[3])
{
	if (!Readable(entity, 0x48)) return false;
	const float* m = reinterpret_cast<const float*>(entity + 0x08);
	for (int i = 0; i < 3; ++i) { right[i] = m[i]; forward[i] = m[4 + i]; up[i] = m[8 + i]; pos[i] = m[12 + i]; }
	return true;
}

void MemoryManager::SetMatrixPositionPatched(bool patched)
{
	if (patched) Nop(P->matrixPosition); else Restore(P->matrixPosition);
}

void MemoryManager::NopVehicleRelatedMemoryInstructions()
{
	for (auto* g : vehicleRelatedGroups) Nop(*g);
	vehicleRelatedMemoryInstructionsNoped = true;
}

void MemoryManager::RestoreVehicleRelatedMemoryInstructions()
{
	if (settingsManager->debugMod) uevr::API::get()->log_info("RestoreVehicleRelatedMemoryInstructions()");
	for (auto* g : vehicleRelatedGroups) {
		if (g == &P->matrixPosition && keepMatrixPositionWhileDriving) continue;
		Restore(*g);
	}
	vehicleRelatedMemoryInstructionsNoped = false;
}

void MemoryManager::ToggleAllMemoryInstructions(bool restoreInstructions)
{
	if (settingsManager->debugMod) uevr::API::get()->log_info("ToggleAllMemoryInstructions(restore : %i )", restoreInstructions);
	for (auto* g : allGroups) {
		if (restoreInstructions) Restore(*g); else Nop(*g);
	}
	vehicleRelatedMemoryInstructionsNoped = !restoreInstructions;
}
