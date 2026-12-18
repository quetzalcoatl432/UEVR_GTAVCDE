#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <array>
#include <windows.h>

#include "SettingsManager.h"

// One instruction that the plugin can NOP out and later restore.
// Original bytes come from ViceCity.exe (Steam, 1.0.113.49697469) and are verified at startup.
struct PatchSite {
	uintptr_t address;
	std::vector<uint8_t> bytes;
	PatchSite(uintptr_t addr, const char* hex);
};

struct PatchGroup {
	const char* name;
	std::vector<PatchSite> sites;
	bool valid = true;     // all original bytes matched at startup
	bool noped = false;
};

// Game specific RVAs (Steam 1.0.113 executables). Vice City values were mapped from the San Andreas plugin,
// GTA III (LibertyCity.exe) values were mapped from Vice City (same engine port, older game code).
struct GameOffsets {
	const char* name;
	const char* exeName;
	// CCamera TheCamera
	uintptr_t TheCamera;
	uintptr_t Cam_Matrix;           // CPlaceable matrix (right, flags, forward, pad, up, pad, pos, pad)
	uintptr_t Cam_ActiveCam;        // uint8
	uintptr_t Cam_CarZoomIndicator; // int, vehicle camera view (0 = first person)
	uintptr_t Cam_PedZoomIndicator; // int, on foot camera view
	uintptr_t Cam_Cams;             // CCam Cams[3]
	uintptr_t CCam_Size;
	// CCam members
	uintptr_t CCam_Mode;            // int16
	uintptr_t CCam_Front;           // CVector
	uintptr_t CCam_Source;          // CVector
	uintptr_t CCam_Up;              // CVector
	// CPad::DisablePlayerControls (uint16 flags, 0 = player has control)
	uintptr_t DisablePlayerControls;
	// CWorld::Players / PlayerInFocus
	uintptr_t Players;              // CPlayerInfo[], m_pPed at +0
	uintptr_t PlayerInfo_Size;
	uintptr_t PlayerInFocus;        // uint8
	// CPed
	uintptr_t Ped_Position;         // CVector (matrix pos)
	uintptr_t Ped_MyVehicle;        // CVehicle*
	uintptr_t Ped_InVehicle;        // uint8 bool
	// CVehicle
	uintptr_t Vehicle_Type;         // int: 0 car, 1 boat, 2 train, 3 heli, 4 plane, 5 bike
	// UE side array count (SA "weapon wheel displayed" value)
	uintptr_t WeaponWheelCount;
	// Hook at the end of CCamera::Process (after the camera shake)
	uintptr_t HookSite;
	uint8_t HookBytes[7];
	int HookLength;                 // 7 = "movzx eax, byte [TheCamera.ActiveCam]" (VC), 5 = "call rel32" (III)
	uintptr_t HookCallTarget;       // III: original call target
};
extern const GameOffsets* G;
extern const GameOffsets ViceCityOffsets;
extern const GameOffsets LibertyCityOffsets;
class MemoryManager {
private:
	SettingsManager* const settingsManager;
	uintptr_t base = 0;

	void Nop(PatchGroup& g);
	void Restore(PatchGroup& g);
	void VerifyGroup(PatchGroup& g);
	bool GroupEnabled(const PatchGroup& g);

public:
	MemoryManager(SettingsManager* sm) : settingsManager(sm) {};

	bool exeLooksValid = false;
	uintptr_t GetBase() const { return base; }
	bool IsViceCity() const { return G == &ViceCityOffsets; }

	// absolute addresses, refreshed each frame for the active CCam
	std::array<uintptr_t, 16> cameraMatrixAddresses{};
	std::array<uintptr_t, 3> aimForwardVectorAddresses{};
	std::array<uintptr_t, 3> cameraPositionAddresses{};
	uintptr_t cameraModeAddress = 0;
	uintptr_t vehicleCameraModeAddress = 0;
	uintptr_t onFootCameraModeAddress = 0;
	uintptr_t disablePlayerControlsAddress = 0;
	uintptr_t weaponWheelCountAddress = 0;

	void InitMemoryManager();
	void UpdateDynamicAddresses();
	uintptr_t GetPlayerPed();
	uintptr_t GetPlayerVehicle();
	uintptr_t GetRemoteVehicle();
	bool GetPlayerPedPosition(float out[3]);
	int GetActiveCamIndex();

	void ToggleAllMemoryInstructions(bool restoreInstructions);
	void NopVehicleRelatedMemoryInstructions();
	void RestoreVehicleRelatedMemoryInstructions();
	bool vehicleRelatedMemoryInstructionsNoped = false;
	bool keepMatrixPositionWhileDriving = false;
	void SetMatrixPositionPatched(bool patched);

	// Hook at the end of CCamera::Process (0x108CB30): places the camera at an offset in the local frame
	// of an entity (player vehicle or ped) using that entity's matrix of the current frame. This removes
	// the one frame lag of writing the position before the game update (jitter when driving).
	struct CameraHookData {
		volatile int32_t enabled;
		int32_t pad;
		volatile uintptr_t entity;   // CEntity*, matrix at +0x08
		volatile float offset[3];    // right, forward, up (RW units)
		uintptr_t cameraMatrix;      // TheCamera matrix
		// Radar fix: CCamera::GetLookDirection() returns Cams[ActiveCam].DirectionWasLooking (+0x40) in camera modes
		// 4/16/18/22 (follow ped, 1st person car, car behind cam, boat). 0 = LOOKING_BEHIND turns the radar 180 degrees.
		// In VR the player turns the head instead, so it is kept at 3 (LOOKING_FORWARD).
		volatile int32_t forceLookForward;
		int32_t pad2;
		uintptr_t activeCamAddr;     // uint8 TheCamera.ActiveCam
		uintptr_t camsAddr;          // TheCamera.Cams
		uintptr_t camStride;
		uintptr_t camModeOffset;
		// Radar heading fix (Vice City): the radar takes its heading from TheCamera values the game derives from the
		// camera position minus the player position (found by the build 41 search: angles at +0x1A0 / +0x210, radians,
		// atan2(y, x) of the camera front; direction vectors at +0x284 (front) and +0x2A8 (opposite)). With the VR camera
		// at the head the two positions almost coincide and the heading is arbitrary, so at the end of CCamera::Process
		// they are rewritten from the view direction (camera matrix forward).
		volatile int32_t fixRadarHeading;
		int32_t pad3;
		uintptr_t theCamera;
		// offsets in TheCamera: two angles, front vector, opposite vector (Vice City 0x1A0 0x210 0x284 0x2A8,
		// GTA III 0x1B0 0x200 0x27C 0x2A0)
		uint32_t radarAngle1, radarAngle2, radarFront, radarBack;
	};
	static CameraHookData cameraHook;
	bool cameraHookInstalled = false;
	void InstallCameraHook();
	void SetCameraHook(uintptr_t entity, const float localOffset[3]);
	void DisableCameraHook() { cameraHook.enabled = 0; }
	// Vice City only: hook on the CSprite2d::Draw call of the first person weapon crosshair in CHud::Draw (0x116D014,
	// helicopter gun / M16 / sniper / rocket modes). Moves the rect by (dx, dy) pixels: with UEVR's AHUD compatibility
	// off the HUD canvas is the VR render target, but the game centres the crosshair on the (smaller) window size.
	// Every sprite of the first person crosshair section (crosshair, 4 sniper scope quarters, laser dot, rocket target)
	// is moved by (dx, dy). The hook also records the box around the unmoved sprites of the frame, the plugin uses it to
	// choose the next offset (scope centred on the eye's forward point, whole box kept inside the HUD canvas).
	// Sprites are mapped with p' = target + (p - centre) * scale (scale < 1 shrinks a big sniper scope so it fits
	// centred inside the HUD canvas, which only covers the top of the eye image).
	struct CrosshairHookData {
		volatile int32_t enabled;         // offset 0  (asm stub)
		volatile float centreX, centreY;  // offsets 4, 8 (asm stub): centre of the unmoved sprites
		volatile float scale;             // offset 12 (asm stub)
		volatile float targetX, targetY;  // offsets 16, 20 (asm stub)
		volatile int32_t drawn;           // a sprite was drawn since the plugin last reset it
		volatile float boxMinX, boxMinY, boxMaxX, boxMaxY;
		volatile int32_t hideXlu;         // offset 44 (asm stub): draw RenderOneXLUSprite at the target (laser dot on the reticle centre)
		volatile float dotSize = 0.0f;    // offset 48 (asm stub): laser dot height in pixels (0 = the game's size), width scaled alike
		volatile float lastDotH = 0.0f;   // offset 52 (asm stub): height the game asked for in the last laser dot draw
		volatile int32_t hideSprites = 0; // first person sprites drawn off screen (box still recorded)
	};
	static CrosshairHookData crosshairHook;
	bool crosshairHookInstalled = false;
	void InstallCrosshairHook();
	int GetGameScreenWidth();
	int GetGameScreenHeight();

	bool GetEntityMatrix(uintptr_t entity, float right[3], float forward[3], float up[3], float pos[3]);
	static bool IsReadable(uintptr_t p, size_t n);
};
