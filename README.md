Vice City / GTA III port by quetzalcoatl432 of Holydh's 6DoF UEVR C++ plugin for GTA San Andreas Definitive Edition
([UEVR_GTASADE](https://github.com/Holydh/UEVR_GTASADE), MIT) to **GTA Vice City Definitive Edition** (ViceCity.exe) and
**GTA III Definitive Edition** (LibertyCity.exe), Steam 1.0.113.49697469. One DLL serves both games: it picks the address set
from the exe name.

Build: run `build.ps1` (MinGW-w64 g++, C++20). It writes `build\UEVR_GTAVCDE.dll` and copies it to
`%APPDATA%\UnrealVRMod\ViceCity\plugins` and `%APPDATA%\UnrealVRMod\LibertyCity\plugins`.
Or open `UEVR_GTAVCDE.sln` in Visual Studio 2022 and build `Release|x64` (output in `x64\Release\UEVR_GTAVCDE.dll`, copy it
to the profiles' `plugins` folders yourself).

`LUA/GTAVCDE_LuaEvents.lua` is an example listing every value the plugin sends to Lua scripts.

### How the addresses were ported
The SA plugin uses hardcoded RVAs in SanAndreas.exe. Vice City DE is a separate build of the same engine port,
so each SA address was mapped to Vice City by matching the surrounding functions, and GTA III was then mapped from Vice City:
- Camera mode functions were paired through the `CCam::Process` switch tables of both games (mode number -> function).
- Struct offsets were read from matching code (e.g. CCam Front 0x110 -> 0xF4, Up 0x134 -> 0x118, Mode 0x28 -> 0x26).
- `TheCamera` = 0x4E2A200 (SA 0x53E23D0). Camera matrix at `TheCamera+0` (SA +0x830).
- `CPad::DisablePlayerControls` = 0x5244950 (SA 0x53E8840), `CWorld::Players` = 0x5247A90.
- Player in vehicle / vehicle type are read through the player ped instead of SA's fixed addresses.

All patched instructions are listed in `MemoryManager.cpp` with their original bytes. The plugin compares them
with the running game before patching and disables a group if they differ (`Patch group ... INVALID` in the probe log).

### Not ported yet (San Andreas only features)
- Recoil for weapons without muzzle flash (sniper, rocket launcher): SA detected those shots with hardware breakpoints on SA code.
- Spray weapon up/down aim fix, "shoot from car" input detection.
- Bullet trace hiding uses a name search instead of SA's fixed map path.
- Vice City / GTA III have no SA "AimWeapon" camera modes (53/55/65). Free aim uses camera mode 11, the other aiming modes
  are the original ones (Sniper, M16, Rocket, ...). Extra ones can be added with `ExtraAimCameraModes`.

### Troubleshooting
The plugin writes `GTAVCDE_probe.txt` in the profile folder (also in UEVR's `log.txt` at error level): patch groups,
player actor / mesh / bones, weapon mesh names, and every camera mode, camera view, vehicle and plugin state change.

Switches in `UEVR_GTAVCDE_config.txt` (profile folder):
- `EnableMemoryPatches=false` turns all game code patches off (plugin keeps running).
- `Patch_<Group>=false` turns a single patch group off.
- `RequireCloseCamera` (default true, like the SA mod): only use 6DOF in the closest game camera view, on foot view
  `OnFootCloseCameraValue` (0) and car views 0 (first person) to `VehicleCloseCameraValue` (1). False = VR in every view.
- `ExtraAimCameraModes=34,4` adds camera modes where the aim follows the gun.
- `HidePlayerBody`, `HideHead`: hide the player mesh (shadow kept) / only the head bone.
- `ShowFeet` (with `HidePlayerBody`): keep the shoes visible like the SA mod. The single player mesh is collapsed to the
  feet after the game poses it each frame (pelvis scaled to 0, both feet put back), so the shadow only shows the feet.
  Falls back to hiding the whole body if the skeleton has no Pelvis / L_Foot / R_Foot bones.
- `CameraSmoothing` (seconds, 0 = off) filters the walk head bob, `CameraForwardOffset` (cm) moves the camera in front of the head bone.
- `HeadHeightOffset` camera height fallback (cm above the ped origin) when the head bone can't be read.
- `VehicleCameraFromGame`: 0 = always head position, 1 = game position in the first person car view, 2 = always game position.
- `HelicannonAim` (Vice City helicopter gunner): 0 = aim with the gun, 1 = aim with the head. `KeepGameCrosshair` shows the game's own crosshair there (turns UEVR's AHUD compatibility off while on the gun and moves the crosshair to the centre of the VR canvas, `CrosshairOffsetX` / `CrosshairOffsetY` in pixels to fine tune); `ShowCrosshair` (off by default), `CrosshairDistance`, `CrosshairSize` for an optional red dot instead.
- `ProbeLog`, `DebugLog` diagnostics.

 #### Thanks to
- Holydh for the original San Andreas plugin.
- Praydog for his universal UE VR injector.
- ⒹⒿ, Pande4360, markmon, Mutar and Ashok for sharing knowledge.
- Mutar for his Stalker 2 Scope lua script.
