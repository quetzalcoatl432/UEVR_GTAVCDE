// UEVR plugin for GTA Vice City - The Definitive Edition.
// Port by quetzalcoatl432 of Holydh's GTA San Andreas DE plugin (https://github.com/Holydh/UEVR_GTASADE) to Vice City.
#include "uevr/Plugin.hpp"
#include "uevr/API.hpp"
#include "MemoryManager.h"
#include "SettingsManager.h"
#include "CameraController.h"
#include "PlayerManager.h"
#include "WeaponManager.h"
#include "Utilities.h"

using namespace uevr;

#define PLUGIN_LOG_ONCE(...) {\
    static bool _logged_ = false; \
    if (!_logged_) { \
        _logged_ = true; \
        (void)0; /* logging off */ \
    }}

class GTAVCDE_Plugin : public uevr::Plugin {
private:
	SettingsManager settingsManager;
	MemoryManager memoryManager;
	PlayerManager playerManager;
	CameraController cameraController;
	WeaponManager weaponManager;

	// probe log state
	int lastLoggedMode = -999, lastLoggedPedZoom = -999, lastLoggedCarZoom = -999, lastLoggedControls = -1;
	int lastLoggedInVehicle = -1, lastLoggedVehType = -999, lastLoggedActiveCam = -1, lastLoggedWheel = -1;
	int lastLoggedState = -1;
	float bulletTraceRetryTimer = 0.0f;
	uevr::API::UObject* headVisibilityTarget = nullptr;
	bool headHidden = false;
	bool headFeetMode = false;

public:
	GTAVCDE_Plugin() : memoryManager(&settingsManager),
		playerManager(&settingsManager),
		cameraController(&memoryManager, &settingsManager, &playerManager),
		weaponManager(&playerManager, &cameraController, &memoryManager, &settingsManager) {}

	void on_dllmain() override {}

	void on_dllmain_detach() override {
		memoryManager.DisableCameraHook();
		memoryManager.ToggleAllMemoryInstructions(true);
	}

	void on_initialize() override {
		settingsManager.InitSettingsManager();
		Utilities::probeFilePath = settingsManager.GetProfileFilePath("GTAVCDE_probe.txt");
		DeleteFileA(Utilities::probeFilePath.c_str());
		Utilities::probeEnabled = settingsManager.probeLog;
		Utilities::Probe("GTA VC/III VR plugin initializing (build 71)");
		memoryManager.InitMemoryManager();
		memoryManager.InstallCameraHook();
		memoryManager.InstallCrosshairHook();
		Utilities::InitHelperClasses();
		perfPath = settingsManager.GetProfileFilePath("GTAVCDE_perf.txt");
		DeleteFileA(perfPath.c_str());
	}

	// ---- PerfLog=true: frame time, time spent in the plugin, and counts of objects that could pile up over a long
	// session (controller children, scene captures and how many of them capture, dynamic materials, actors), written
	// to GTAVCDE_perf.txt every 10 s. Off by default: nothing runs.
	struct PerfAcc { double tickMs = 0, drawMs = 0, tickMax = 0, frameMs = 0, frameMax = 0; int frames = 0, slow = 0; };
	PerfAcc perf;
	ULONGLONG perfLastWrite = 0;
	std::string perfPath;
	static double NowMs() { LARGE_INTEGER c, f; QueryPerformanceCounter(&c); QueryPerformanceFrequency(&f); return c.QuadPart * 1000.0 / f.QuadPart; }
	struct ScopedTimer {
		bool on; double start; double& sum; double* mx;
		ScopedTimer(bool enabled, double& s, double* m) : on(enabled), start(enabled ? NowMs() : 0), sum(s), mx(m) {}
		~ScopedTimer() { if (!on) return; double d = NowMs() - start; sum += d; if (mx && d > *mx) *mx = d; }
	};
	int CountObjects(const wchar_t* className, int* capturing = nullptr)
	{
		auto c = API::get()->find_uobject<API::UClass>(className);
		if (c == nullptr) return -1;
		auto objs = API::UObjectHook::get_objects_by_class(c, false);
		if (capturing) {
			*capturing = 0;
			for (auto o : objs) {
				if (o == nullptr || !API::UObjectHook::exists(o)) continue;
				if (o->get_bool_property(L"bCaptureEveryFrame")) (*capturing)++;
			}
		}
		return (int)objs.size();
	}
	void PerfFrame(float delta)
	{
		if (!settingsManager.perfLog) return;
		double ms = delta * 1000.0;
		perf.frameMs += ms; if (ms > perf.frameMax) perf.frameMax = ms;
		if (ms > 50.0) perf.slow++;
		perf.frames++;
		if (GetTickCount64() - perfLastWrite < 10000) return;
		perfLastWrite = GetTickCount64();
		int children = -1;
		if (auto pc = API::get()->get_player_controller(0)) {
			auto ch = pc->get_property_data<API::TArray<API::UObject*>>(L"Children");
			if (ch) children = ch->count;
		}
		int capturing = 0;
		int captures = CountObjects(L"Class /Script/Engine.SceneCaptureComponent2D", &capturing);
		int mids = CountObjects(L"Class /Script/Engine.MaterialInstanceDynamic");
		int smcs = CountObjects(L"Class /Script/Engine.StaticMeshComponent");
		int actors = CountObjects(L"Class /Script/Engine.Actor");
		FILE* f = fopen(perfPath.c_str(), "a");
		if (f) {
			int n = perf.frames > 0 ? perf.frames : 1;
			time_t t = time(nullptr); char ts[16]; strftime(ts, sizeof(ts), "%H:%M:%S", localtime(&t));
			fprintf(f, "[%s] %.1f fps (avg %.1f ms, max %.1f, %d frames >50ms) | plugin tick %.2f ms (max %.2f) draw %.2f ms | "
				"controller children %d, scene captures %d (%d capturing), dynamic materials %d, static mesh comps %d, actors %d | state %d veh %d mode %d\n",
				ts, 1000.0 * n / (perf.frameMs > 0 ? perf.frameMs : 1), perf.frameMs / n, perf.frameMax, perf.slow, perf.tickMs / n, perf.tickMax,
				perf.drawMs / n, children, captures, capturing, mids, smcs, actors,
				(int)pluginStateApplied, playerManager.isInVehicle ? 1 : 0, (int)cameraController.currentCameraMode);
			fclose(f);
		}
		perf = PerfAcc{};
	}

	void on_pre_engine_tick(API::UGameEngine* engine, float delta) override {
		PerfFrame(delta);
		ScopedTimer perfTimer(settingsManager.perfLog, perf.tickMs, &perf.tickMax);
		PLUGIN_LOG_ONCE("[GTAVCDE] Pre Engine Tick: %f", delta);
		if (!memoryManager.exeLooksValid)
			return;

		FetchRequiredValuesFromMemory();
		playerManager.FetchPlayerUObjects();
		if (!cameraController.underwaterViewFixed && playerManager.isInControl)
			cameraController.FixUnderwaterView(true);

		bulletTraceRetryTimer -= delta;
		if (bulletTraceRetryTimer <= 0.0f) {
			bulletTraceRetryTimer = 5.0f;
			weaponManager.HideBulletTrace();
		}

		bool useGamePos = playerManager.isInVehicle && (settingsManager.vehicleCameraFromGame == 2 ||
			(settingsManager.vehicleCameraFromGame == 1 && (int)cameraController.currentVehicleCameraMode == 0)); // 0 = first person car view
		cameraController.vehicleUsesGamePosition = useGamePos;
		memoryManager.keepMatrixPositionWhileDriving = playerManager.singleMesh && !useGamePos;
		ManagePluginState(true);
		// VR: the head does the looking around, keep the game's look direction forward (radar turned 180 degrees in cars)
		Utilities::probeEnabled = settingsManager.probeLog;
		MemoryManager::cameraHook.forceLookForward = pluginStateApplied != VRdisabled ? 1 : 0;
		MemoryManager::cameraHook.fixRadarHeading = settingsManager.fixRadarInVehicle && pluginStateApplied != VRdisabled &&
			playerManager.isInVehicle && MemoryManager::cameraHook.theCamera != 0 ? 1 : 0;
		if (pluginStateApplied == Driving && playerManager.singleMesh)
			memoryManager.SetMatrixPositionPatched(!useGamePos);

		// Vice City: hide the head mesh in first person (the SA profile did it with UObjectHook paths
		// that go through the player controller, which doesn't own the character in Vice City).
		if (playerManager.playerHead != nullptr) {
			bool wantHidden = (settingsManager.hideHead || settingsManager.hidePlayerBody) && pluginStateApplied != VRdisabled;
			bool feet = playerManager.FeetOnlyWanted();
			if (playerManager.playerHead != headVisibilityTarget || wantHidden != headHidden || feet != headFeetMode) {
				playerManager.SetHeadHidden(wantHidden);
				headVisibilityTarget = playerManager.playerHead;
				headHidden = wantHidden;
				headFeetMode = feet;
			}
		}

		weaponManager.headAimActiveThisFrame = false;
		// Main VR functions :
		if (pluginStateApplied != VRdisabled && playerManager.playerHead != nullptr)
		{
			weaponManager.UpdateActualWeaponMesh();

			if (!playerManager.weaponWheelEnabled)
			{
				cameraController.ProcessCameraMatrix(delta);
				cameraController.ProcessHookedHeadPosition(delta);
				weaponManager.UpdateShootingState(!weaponManager.firstWeaponShotDone);
				weaponManager.ProcessAiming(!weaponManager.firstWeaponShotDone);
			}

			weaponManager.ProcessWeaponHandling(delta);
			weaponManager.ProcessWeaponVisibility();
		}
		if (!weaponManager.headAimActiveThisFrame) weaponManager.SetCrosshairVisible(false);
		weaponManager.ProcessGameCrosshair(pluginStateApplied != VRdisabled &&
			(cameraController.currentCameraMode == CameraController::HelicannonFirstPerson || weaponManager.UsesScreenCrosshairAim()));
		settingsManager.SetUiFollowView(pluginStateApplied != VRdisabled && weaponManager.UsesScreenCrosshairAim());
		// Camera weapon view: UEVR's 2D screen mode while it is up, so the game shows it as it draws it (its own
		// viewfinder and zoom: a VR view always keeps the headset's field of view, so the zoom cannot show there).
		Set2DScreenMode(false); // (2D screen mode for the camera view was tried and dropped: only resets a leftover setting)
		SendStatesToLua();
		ProbeLog(delta);
		// (config file watching removed: settings are read once at start; restart the game after editing them)
		UpdatePreviousStates();
	}

	// The game poses the player mesh during the world tick, and the frame is drawn at the end of the engine tick
	// (on_post_engine_tick is already after the draw). Collapse the body to the feet right before the viewport draws:
	// the changed bones are sent to the renderer when the view family starts rendering.
	void on_pre_viewport_client_draw(UEVR_UGameViewportClientHandle, UEVR_FViewportHandle, UEVR_FCanvasHandle) override {
		ScopedTimer perfTimer(settingsManager.perfLog, perf.drawMs, nullptr);
		if (!memoryManager.exeLooksValid)
			return;
		FixRadarHeading();
		playerManager.ApplyFeetOnly(playerManager.FeetOnlyWanted() && pluginStateApplied != VRdisabled && playerManager.playerHead != nullptr);
	}

	// The DE radar is an Unreal actor (AGTARadar). Logs its rotation and the Unreal camera / control rotations (UE yaw,
	// degrees) to find what turns the map 180 degrees in cars.
	std::vector<API::UObject*> radarActors;
	bool radarSearched = false;
	void ProbeRadarActors()
	{
		struct Rot { float pitch, yaw, roll; };
		if (!radarSearched) {
			radarSearched = true;
			auto actor_c = API::get()->find_uobject<API::UClass>(L"Class /Script/Engine.Actor");
			if (actor_c != nullptr) {
				for (auto a : actor_c->get_objects_matching(false)) {
					if (a == nullptr || a->get_class() == nullptr) continue;
					std::wstring cn = a->get_class()->get_fname()->to_string();
					if (cn.find(L"Radar") == std::wstring::npos) continue;
					radarActors.push_back(a);
					Utilities::Probe("  radar actor: %ls", a->get_full_name().c_str());
					// object/struct properties of the radar class, to see what it follows
					std::wstring props;
					for (auto s = static_cast<API::UStruct*>(a->get_class()); s != nullptr; s = s->get_super()) {
						std::wstring sn = s->get_fname()->to_string();
						if (sn == L"Actor") break;
						for (auto p = s->get_child_properties(); p != nullptr; p = p->get_next()) {
							auto pc = p->get_class();
							props += p->get_fname()->to_string() + L":" + (pc ? pc->get_fname()->to_string() : L"?") + L" ";
						}
					}
					Utilities::Probe("  radar class %ls properties: %ls", cn.c_str(), props.c_str());
				}
			}
			if (radarActors.empty()) Utilities::Probe("  radar actor: none found");
		}
		std::string line;
		char buf[256];
		{
			auto m = [&](int i) { return *reinterpret_cast<float*>(memoryManager.cameraMatrixAddresses[i]); };
			snprintf(buf, sizeof(buf), "%s game cam heading %.0f; ", playerManager.isInVehicle ? "CAR" : "FOOT",
				atan2f(-m(4), m(5)) * 57.29578f);
			line += buf;
		}
		for (auto a : radarActors) {
			if (!API::UObjectHook::exists(a)) continue;
			Rot r{};
			a->call_function(L"K2_GetActorRotation", &r);
			snprintf(buf, sizeof(buf), "radar actor yaw %.0f; ", r.yaw);
			line += buf;
			auto cam = a->get_property<API::UObject*>(L"CameraComponent");
			if (cam != nullptr && API::UObjectHook::exists(cam)) {
				Rot w{};
				cam->call_function(L"K2_GetComponentRotation", &w);
				auto rel = cam->get_property_data<Rot>(L"RelativeRotation");
				snprintf(buf, sizeof(buf), "radar camera world (p %.0f y %.0f r %.0f) relative (p %.0f y %.0f r %.0f); ",
					w.pitch, w.yaw, w.roll, rel ? rel->pitch : 0.0f, rel ? rel->yaw : 0.0f, rel ? rel->roll : 0.0f);
				line += buf;
			}
		}
		auto pc = API::get()->get_player_controller(0);
		if (pc != nullptr) {
			Rot cr{};
			pc->call_function(L"GetControlRotation", &cr);
			snprintf(buf, sizeof(buf), "control yaw %.0f; ", cr.yaw);
			line += buf;
			auto cm = pc->get_property<API::UObject*>(L"PlayerCameraManager");
			if (cm != nullptr) {
				Rot camr{};
				cm->call_function(L"GetCameraRotation", &camr);
				snprintf(buf, sizeof(buf), "UE camera yaw %.0f; ", camr.yaw);
				line += buf;
			}
		}
		if (playerManager.playerActor != nullptr) {
			Rot ar{};
			playerManager.playerActor->call_function(L"K2_GetActorRotation", &ar);
			snprintf(buf, sizeof(buf), "player actor yaw %.0f", ar.yaw);
			line += buf;
		}
		Utilities::Probe("  radar check UE: %s", line.c_str());
	}

	// Radar fix (driving in VR): the radar blueprint points its map camera (BP_Radar_VC.CameraComponent, pitch -38)
	// along the camera -> player direction. With the VR camera at the head, very close to the player, that direction
	// can point backwards in a car: the map turned 180 degrees. On foot it follows the Unreal camera yaw, so in cars the
	// map camera is set to that yaw, orbiting around the point it looks at on the map so the map stays centred.
	API::UObject* radarCamera = nullptr;
	API::UObject* radarActor = nullptr;
	unsigned long long lastRadarSearch = 0;
	int radarFixLogCount = 0;
	void FixRadarHeading()
	{
		if (!settingsManager.fixRadarInVehicle || pluginStateApplied == VRdisabled || !playerManager.isInVehicle) return;
		struct Rot { float pitch, yaw, roll; };
		if (radarCamera == nullptr || !API::UObjectHook::exists(radarCamera) || !API::UObjectHook::exists(radarActor)) {
			radarCamera = nullptr;
			if (GetTickCount64() - lastRadarSearch < 2000) return;
			lastRadarSearch = GetTickCount64();
			static auto actor_c = API::get()->find_uobject<API::UClass>(L"Class /Script/Engine.Actor");
			if (actor_c == nullptr) return;
			for (auto a : actor_c->get_objects_matching(false)) {
				if (a == nullptr || a->get_class() == nullptr) continue;
				if (a->get_class()->get_fname()->to_string().find(L"BP_Radar") == std::wstring::npos) continue;
				auto cam = a->get_property<API::UObject*>(L"CameraComponent");
				if (cam != nullptr) { radarActor = a; radarCamera = cam; break; }
			}
			if (radarCamera == nullptr) return;
		}
		auto pc = API::get()->get_player_controller(0);
		if (pc == nullptr) return;
		struct { bool ret; } paused{ false };
		pc->call_function(L"IsPaused", &paused);
		if (paused.ret) return; // pause menu map
		auto cm = pc->get_property<API::UObject*>(L"PlayerCameraManager");
		if (cm == nullptr) return;
		Rot ue{};
		cm->call_function(L"GetCameraRotation", &ue);
		Rot cur{};
		radarCamera->call_function(L"K2_GetComponentRotation", &cur);
		// only the in-game radar (map camera tilted ~-38 degrees); the pause menu map uses the same actor and camera
		if (cur.pitch > -20.0f || cur.pitch < -60.0f) return;
		float diff = fmodf(ue.yaw - cur.yaw + 540.0f, 360.0f) - 180.0f;
		if (MemoryManager::cameraHook.fixRadarHeading) {
			// fixed at the source (camera hook): only check that the radar now follows the view
			static unsigned long long lastCheck = 0;
			static int checks = 0;
			if (checks < 20 && GetTickCount64() - lastCheck > 3000) {
				lastCheck = GetTickCount64();
				checks++;
				Utilities::Probe("radar source fix: radar camera yaw %.0f, view yaw %.0f, diff %.0f", cur.yaw, ue.yaw, diff);
			}
			return;
		}
		if (fabsf(diff) < 0.5f) return;

		Utilities::ParameterSingleVector3 loc{}, actorLoc{};
		radarCamera->call_function(L"K2_GetComponentLocation", &loc);
		radarActor->call_function(L"K2_GetActorLocation", &actorLoc);
		// pivot: where the camera ray meets the map plane (radar actor height)
		const float d2r = 0.01745329f;
		glm::fvec3 dir(cosf(cur.pitch * d2r) * cosf(cur.yaw * d2r), cosf(cur.pitch * d2r) * sinf(cur.yaw * d2r), sinf(cur.pitch * d2r));
		glm::fvec3 p = loc.vec3Value;
		glm::fvec3 newLoc = p;
		if (dir.z < -0.05f && actorLoc.vec3Value.z < p.z) {
			float t = (actorLoc.vec3Value.z - p.z) / dir.z;
			glm::fvec3 pivot = p + dir * t;
			float c = cosf(diff * d2r), s = sinf(diff * d2r);
			glm::fvec2 off(p.x - pivot.x, p.y - pivot.y);
			newLoc = glm::fvec3(pivot.x + off.x * c - off.y * s, pivot.y + off.x * s + off.y * c, p.z);
			if (radarFixLogCount < 3) {
				radarFixLogCount++;
				Utilities::Probe("radar fix: camera yaw %.0f -> %.0f, camera (%.0f %.0f %.0f), radar actor (%.0f %.0f %.0f), pivot (%.0f %.0f %.0f)",
					cur.yaw, ue.yaw, p.x, p.y, p.z, actorLoc.vec3Value.x, actorLoc.vec3Value.y, actorLoc.vec3Value.z, pivot.x, pivot.y, pivot.z);
			}
		}
		Utilities::Parameter_K2_SetWorldOrRelativeLocation setLoc{};
		setLoc.newLocation = newLoc; setLoc.bSweep = false; setLoc.bTeleport = true;
		radarCamera->call_function(L"K2_SetWorldLocation", &setLoc);
		Utilities::Parameter_K2_SetWorldOrRelativeLocation setRot{};
		setRot.newLocation = glm::fvec3(cur.pitch, ue.yaw, cur.roll); // FRotator has the same layout as FVector here
		setRot.bSweep = false; setRot.bTeleport = true;
		radarCamera->call_function(L"K2_SetWorldRotation", &setRot);
		if (newLoc != p) {
			float t = (actorLoc.vec3Value.z - p.z) / dir.z;
			FixEdgeSprites(p + dir * t, diff);
		}
	}

	// Distant markers clamped to the radar's outer ring: BP_Radar.EdgeSprites, an array of RadarEdgeSprite structs (2D UI
	// entries: Texture@0 UVs@8 Offsets@28 Anchors@44 ...). The game places them on the ring with its own (flipped) heading,
	// so their screen position is turned by the same angle as the map camera: around the radar centre (anchor 0.5, 0.5)
	// when the anchors hold the position, else the Offsets position around its anchor. The game's value is kept when it did
	// not rewrite an entry since our last write, so the turn is not applied twice.
	struct EdgeState { float set[4]; float orig[4]; bool valid; };
	EdgeState edgeStates[64] = {};
	int edgeLogCount = 0;
	unsigned long long edgeLastLog = 0;
	void FixEdgeSprites(glm::fvec3 /*pivot*/, float diff)
	{
		struct RawArray { uint8_t* data; int32_t count; int32_t capacity; };
		static int offOffsets = -1, offAnchors = -1, size = 0, arrOffset = -1;
		static bool resolved = false;
		if (!resolved) {
			resolved = true;
			auto prop = radarActor->get_class()->find_property(L"EdgeSprites");
			if (prop == nullptr) return;
			arrOffset = prop->get_offset();
			auto inner = static_cast<API::FArrayProperty*>(prop)->get_inner();
			if (inner == nullptr || inner->get_class() == nullptr || inner->get_class()->get_fname()->to_string() != L"StructProperty") return;
			auto st = static_cast<API::FStructProperty*>(inner)->get_struct();
			if (st == nullptr) return;
			size = st->get_struct_size();
			std::wstring structs;
			for (auto f = st->get_child_properties(); f != nullptr; f = f->get_next()) {
				std::wstring n = f->get_fname()->to_string();
				int o = static_cast<API::FProperty*>(f)->get_offset();
				if (n == L"Offsets") offOffsets = o;
				if (n == L"Anchors") offAnchors = o;
				if (f->get_class() && f->get_class()->get_fname()->to_string() == L"StructProperty") {
					auto fs = static_cast<API::FStructProperty*>(static_cast<API::FProperty*>(f))->get_struct();
					structs += n + L"=" + (fs ? fs->get_fname()->to_string() : L"?") + L" ";
				}
			}
			Utilities::Probe("radar edge sprites: size %d, Offsets @%d, Anchors @%d, %ls", size, offOffsets, offAnchors, structs.c_str());
		}
		if (size <= 0 || offOffsets < 0 || offAnchors < 0 || arrOffset < 0) return;
		auto arr = reinterpret_cast<RawArray*>(reinterpret_cast<uintptr_t>(radarActor) + arrOffset);
		if (arr->data == nullptr || arr->count <= 0 || arr->count > 64) return;

		const float d2r = 0.01745329f;
		// the map camera turned clockwise (seen from above) by diff: on screen (y down) the world turns counter-clockwise
		float c = cosf(diff * d2r), s = sinf(diff * d2r);
		auto rot = [&](float x, float y, float& ox, float& oy) { ox = x * c + y * s; oy = -x * s + y * c; };
		bool log = edgeLogCount < 6 && GetTickCount64() - edgeLastLog > 1000;
		std::string line;
		for (int i = 0; i < arr->count; i++) {
			uint8_t* e = arr->data + i * size;
			float* anchors = reinterpret_cast<float*>(e + offAnchors); // Minimum (x, y), Maximum (x, y)
			float* offsets = reinterpret_cast<float*>(e + offOffsets); // Left, Top, Right, Bottom
			auto& st = edgeStates[i];
			bool anchorIsPos = fabsf(anchors[0] - anchors[2]) < 0.001f && fabsf(anchors[1] - anchors[3]) < 0.001f &&
				(fabsf(anchors[0] - 0.5f) > 0.01f || fabsf(anchors[1] - 0.5f) > 0.01f);
			float* v = anchorIsPos ? anchors : offsets;
			bool untouched = st.valid && memcmp(v, st.set, sizeof(st.set)) == 0;
			if (!untouched) memcpy(st.orig, v, sizeof(st.orig));
			if (log && i < 2) {
				char b[256];
				snprintf(b, sizeof(b), "[%d] anchors (%.3f %.3f %.3f %.3f) offsets (%.1f %.1f %.1f %.1f) %s %s; ", i, anchors[0], anchors[1],
					anchors[2], anchors[3], offsets[0], offsets[1], offsets[2], offsets[3], anchorIsPos ? "anchor" : "offset", untouched ? "kept" : "new");
				line += b;
			}
			float x, y;
			if (anchorIsPos) {
				rot(st.orig[0] - 0.5f, st.orig[1] - 0.5f, x, y);
				v[0] = v[2] = 0.5f + x; v[1] = v[3] = 0.5f + y;
			} else {
				rot(st.orig[0], st.orig[1], x, y);
				v[0] = x; v[1] = y; v[2] = st.orig[2]; v[3] = st.orig[3];
			}
			memcpy(st.set, v, sizeof(st.set));
			st.valid = true;
		}
		if (log) {
			edgeLogCount++;
			edgeLastLog = GetTickCount64();
			Utilities::Probe("radar edge sprites x%d (diff %.0f): %s", arr->count, diff, line.c_str());
		}
	}

	// Finds the game value the radar takes its heading from (expected: TheCamera.Orientation, which the game computes
	// from the camera position relative to the player; with the VR camera at the head the two almost coincide and the
	// heading becomes arbitrary). Each time the radar map camera yaw (as the game set it, before our correction) has
	// changed, every float of TheCamera is tested as a heading (radians or degrees, both signs, 0/90/180/270 shift),
	// and every float pair as a direction vector. Offsets that keep matching are logged after 40 samples.
	static constexpr int kCamSearchFloats = 0x1800 / 4;
	static constexpr int kCamSearchTransforms = 24;
	uint16_t camSearchHits[kCamSearchFloats][kCamSearchTransforms] = {};
	int camSearchSamples = 0;
	float camSearchLastYaw = 1000.0f;
	bool camSearchDone = false;
	void SearchRadarHeadingSource(float radarYaw)
	{
		if (camSearchDone || memoryManager.GetBase() == 0) return;
		auto angDiff = [](float a, float b) { return fabsf(fmodf(a - b + 540.0f, 360.0f) - 180.0f); };
		if (camSearchLastYaw < 999.0f && angDiff(radarYaw, camSearchLastYaw) < 5.0f) return;
		camSearchLastYaw = radarYaw;
		camSearchSamples++;
		const float* p = reinterpret_cast<const float*>(memoryManager.GetBase() + G->TheCamera);
		for (int i = 0; i < kCamSearchFloats; i++) {
			float v = p[i];
			if (!std::isfinite(v) || fabsf(v) > 400.0f) continue;
			for (int t = 0; t < kCamSearchTransforms; t++) {
				float deg;
				if (t < 16) deg = (t & 8) ? v : v * 57.29578f;
				else {
					if (i + 1 >= kCamSearchFloats) continue;
					float y = p[i + 1];
					if (!std::isfinite(y) || v * v + y * y < 0.01f || v * v + y * y > 4.0f) continue;
					deg = atan2f(-v, y) * 57.29578f;
				}
				float pred = ((t & 4) ? -deg : deg) + (t & 3) * 90.0f;
				if (angDiff(pred, radarYaw) < 3.0f && camSearchHits[i][t] < 60000) camSearchHits[i][t]++;
			}
		}
		if (camSearchSamples < 40) return;
		camSearchDone = true;
		std::string line;
		int found = 0;
		for (int i = 0; i < kCamSearchFloats && found < 12; i++)
			for (int t = 0; t < kCamSearchTransforms; t++)
				if (camSearchHits[i][t] >= camSearchSamples * 6 / 10) {
					char b[160];
					snprintf(b, sizeof(b), " +0x%X t%d (%s%s%s +%d) %d/%d value %.3f;", i * 4, t,
						t >= 16 ? "vector" : (t & 8) ? "deg" : "rad", (t & 4) ? " neg" : "", "", (t & 3) * 90,
						camSearchHits[i][t], camSearchSamples, p[i]);
					line += b;
					if (++found >= 12) break;
				}
		Utilities::Probe("radar heading source search (TheCamera, %d samples):%s", camSearchSamples, found ? line.c_str() : " no match");
	}

	// Diagnostics for the radar markers (upside down after the map camera fix): what the sprite component is and how
	// it is turned, logged a few times with the map camera flipped (|diff| > 90) and not flipped.
	int radarSpriteLogFlipped = 0, radarSpriteLogOk = 0;
	void ProbeRadarSprites(float diff)
	{
		bool flipped = fabsf(diff) > 90.0f;
		int& count = flipped ? radarSpriteLogFlipped : radarSpriteLogOk;
		static unsigned long long last = 0;
		if (count >= 3 || GetTickCount64() - last < 3000 || radarActor == nullptr) return;
		last = GetTickCount64();
		count++;
		struct Rot { float pitch, yaw, roll; };
		std::string line;
		char buf[512];
		for (const wchar_t* name : { L"SpritesComponent", L"FlyingComponent", L"PathComponent" }) {
			auto comp = radarActor->get_property<API::UObject*>(name);
			if (comp == nullptr || !API::UObjectHook::exists(comp)) continue;
			Rot w{};
			comp->call_function(L"K2_GetComponentRotation", &w);
			struct { API::UObject* ret; } parent{ nullptr };
			comp->call_function(L"GetAttachParent", &parent);
			struct { int32_t ret; } inst{ -1 };
			comp->call_function(L"GetInstanceCount", &inst);
			snprintf(buf, sizeof(buf), "%ls: %ls rot (p %.0f y %.0f r %.0f) parent %ls instances %d",
				name, comp->get_class()->get_fname()->to_string().c_str(), w.pitch, w.yaw, w.roll,
				parent.ret ? parent.ret->get_fname()->to_string().c_str() : L"none", inst.ret);
			line += buf;
			if (inst.ret > 0) {
				// first instance rotation (world): FTransform rotation quaternion -> yaw
				struct alignas(16) { int32_t index; uint8_t pad[12]; float xf[12]; bool world; bool ret; uint8_t pad2[14]; } it{};
				it.index = 0; it.world = true;
				comp->call_function(L"GetInstanceTransform", &it);
				float qx = it.xf[0], qy = it.xf[1], qz = it.xf[2], qw = it.xf[3];
				float yaw = atan2f(2.0f * (qw * qz + qx * qy), 1.0f - 2.0f * (qy * qy + qz * qz)) * 57.29578f;
				snprintf(buf, sizeof(buf), " (instance 0 yaw %.0f ok %d)", yaw, it.ret);
				line += buf;
			}
			line += "; ";
		}
		Utilities::Probe("radar sprites (%s, map camera diff %.0f): %s", flipped ? "FLIPPED" : "ok", diff, line.c_str());
	}

	// Probe only: finds the active CCam field holding the camera weapon view's yaw (the game starts that view from the
	// player model heading, ~90 degrees from where the head looks). Every float of the active CCam is tested as a
	// heading against the game camera matrix while the view turns; offsets that keep matching are logged.
	uint16_t camYawHits[0x160 / 4][16] = {};
	int camYawSamples = 0;
	float camYawLast = 1000.0f;
	bool camYawDone = false;
	void SearchCameraViewYaw()
	{
		if (camYawDone || !Utilities::probeEnabled || cameraController.currentCameraMode != CameraController::Camera) return;
		auto& h = MemoryManager::cameraHook;
		if (!h.camsAddr || !h.cameraMatrix) return;
		uint8_t idx = *reinterpret_cast<uint8_t*>(h.activeCamAddr);
		if (idx > 2) return;
		const float* cam = reinterpret_cast<const float*>(h.camsAddr + idx * h.camStride);
		const float* m = reinterpret_cast<const float*>(h.cameraMatrix);
		float heading = atan2f(-m[4], m[5]) * 57.29578f;
		auto angDiff = [](float a, float b) { return fabsf(fmodf(a - b + 540.0f, 360.0f) - 180.0f); };
		if (camYawLast < 999.0f && angDiff(heading, camYawLast) < 5.0f) return;
		camYawLast = heading;
		camYawSamples++;
		int n = (int)(h.camStride / 4); if (n > 0x160 / 4) n = 0x160 / 4;
		for (int i = 0; i < n; i++) {
			float v = cam[i];
			if (!std::isfinite(v) || fabsf(v) > 400.0f) continue;
			for (int t = 0; t < 16; t++) {
				float deg = (t & 8) ? v : v * 57.29578f;
				float pred = ((t & 4) ? -deg : deg) + (t & 3) * 90.0f;
				if (angDiff(pred, heading) < 3.0f && camYawHits[i][t] < 60000) camYawHits[i][t]++;
			}
		}
		if (camYawSamples < 25) return;
		camYawDone = true;
		std::string line; char b[96];
		for (int i = 0; i < n; i++) for (int t = 0; t < 16; t++)
			if (camYawHits[i][t] >= camYawSamples * 7 / 10) {
				snprintf(b, sizeof(b), " +0x%X t%d (%s%s +%d) %d/%d value %.3f;", i * 4, t, (t & 8) ? "deg" : "rad", (t & 4) ? " neg" : "", (t & 3) * 90, camYawHits[i][t], camYawSamples, cam[i]);
				line += b;
			}
		Utilities::Probe("camera view yaw search (CCam %d, %d samples):%s", idx, camYawSamples, line.empty() ? " no match" : line.c_str());
	}

	bool screenMode2D = true; // so the first frame writes "off" (in case the game was closed during a camera view)
	void Set2DScreenMode(bool on)
	{
		if (on == screenMode2D) return;
		screenMode2D = on;
		API::get()->param()->vr->set_mod_value("VR_2DScreenMode", on ? "true" : "false");
		settingsManager.SetUevrBoolAndReload("VR_2DScreenMode", on);
		Utilities::Probe("2D screen mode %s (camera view)", on ? "on" : "off");
	}

	uintptr_t lastRemoteVehicle = 0;
	void ManagePluginState(bool enableVR)
	{
		if (settingsManager.debugMod) API::get()->log_info("ManagePluginState");

		// We need to fetch the weapon one last time after player lost control so the plugin can correctly reset the weapon position for cutscenes.
		if (!playerManager.isInControl && playerManager.wasInControl && playerManager.playerHead != nullptr)
			weaponManager.UpdateActualWeaponMesh();

		bool viewRequiresDisabledVR = false;
		if (settingsManager.requireCloseCamera)
		{
			int pedZoom = *reinterpret_cast<int*>(memoryManager.onFootCameraModeAddress);
			int carZoom = *reinterpret_cast<int*>(memoryManager.vehicleCameraModeAddress);
			viewRequiresDisabledVR = playerManager.isInControl &&
				((!playerManager.isInVehicle && pedZoom != settingsManager.onFootCloseCameraValue) ||
				 (playerManager.isInVehicle && carZoom > settingsManager.vehicleCloseCameraValue)); // car views 0 (first person) .. value
		}

		// RC vehicles: the game camera follows the remote vehicle while the player sits elsewhere (e.g. in the Top Fun
		// van), so the head view would stay with the player. Use the game's own camera, like the far views.
		uintptr_t remote = memoryManager.GetRemoteVehicle();
		if (remote != lastRemoteVehicle) {
			Utilities::Probe("remote vehicle %p (type %d), player vehicle %p", reinterpret_cast<void*>(remote),
				remote ? *reinterpret_cast<int*>(remote + G->Vehicle_Type) : -1, reinterpret_cast<void*>(memoryManager.GetPlayerVehicle()));
			lastRemoteVehicle = remote;
		}
		if (remote != 0 && remote != memoryManager.GetPlayerVehicle())
			viewRequiresDisabledVR = true;

		bool noPlayer = playerManager.playerHead == nullptr;

		if (pluginStateApplied != VRdisabled && (!playerManager.isInControl || viewRequiresDisabledVR || !enableVR || noPlayer))
		{
			ApplyVRdisabledState();
			return;
		}

		if (!playerManager.isInControl || viewRequiresDisabledVR || !enableVR || noPlayer)
			return;

		if (pluginStateApplied != OnFoot && !playerManager.isInVehicle && !cameraController.IsGameCameraView())
			ApplyBaseState();

		// Toggles the game's original instructions when going in or out of a vehicle, then sets UEVR settings according to the vehicle type
		if (pluginStateApplied != Driving && playerManager.isInVehicle)
		{
			ApplyBaseState();
			ApplyDrivingState();
		}

		// Toggles the game's original instructions for the camera weapon controls
		if (pluginStateApplied != CameraWeapon && cameraController.IsGameCameraView())
			ApplyCameraWeaponState();
	}

	void FetchRequiredValuesFromMemory()
	{
		if (settingsManager.debugMod) API::get()->log_info("FetchRequiredValuesFromMemory");
		memoryManager.UpdateDynamicAddresses();
		playerManager.isInControl = *(reinterpret_cast<uint16_t*>(memoryManager.disablePlayerControlsAddress)) == 0 && memoryManager.GetPlayerPed() != 0;
		uintptr_t vehicle = memoryManager.GetPlayerVehicle();
		playerManager.isInVehicle = vehicle != 0;
		playerManager.rawVehicleType = vehicle ? *reinterpret_cast<int*>(vehicle + G->Vehicle_Type) : -1;
		playerManager.vehicleType = vehicle ? PlayerManager::FromViceCityVehicleType(playerManager.rawVehicleType) : PlayerManager::OnFoot;
		playerManager.shootFromCarInput = false; // not mapped for Vice City
		playerManager.weaponWheelEnabled = *(reinterpret_cast<int*>(memoryManager.weaponWheelCountAddress)) > 30;
		cameraController.cameraViewByGame = !settingsManager.cameraHeadAim || !memoryManager.crosshairHookInstalled;
		cameraController.currentCameraMode = static_cast<CameraController::CameraMode>(*(reinterpret_cast<int16_t*>(memoryManager.cameraModeAddress)));
		cameraController.currentOnFootCameraMode = static_cast<CameraController::OnFootCameraMode>(*(reinterpret_cast<int*>(memoryManager.onFootCameraModeAddress)));
		cameraController.currentVehicleCameraMode = static_cast<CameraController::VehicleCameraMode>(*(reinterpret_cast<int*>(memoryManager.vehicleCameraModeAddress)));
		// The "weapon wheel" count jumps to ~460 a few seconds into the helicopter gunner view (no wheel there): ignore it
		if (cameraController.currentCameraMode == CameraController::HelicannonFirstPerson)
			playerManager.weaponWheelEnabled = false;
	}

	float probeHeartbeat = 0.0f;
	uint8_t pedSnapshot[0x900] = {};
	uintptr_t lastPed = 0;
	void ProbeLog(float delta)
	{
		if (!settingsManager.probeLog)
			return;
		int mode = (int)cameraController.currentCameraMode;
		int pedZoom = (int)cameraController.currentOnFootCameraMode;
		int carZoom = (int)cameraController.currentVehicleCameraMode;
		int controls = *(reinterpret_cast<uint16_t*>(memoryManager.disablePlayerControlsAddress));
		int inVeh = playerManager.isInVehicle ? 1 : 0;
		int vehType = playerManager.rawVehicleType;
		int activeCam = memoryManager.GetActiveCamIndex();
		int wheel = playerManager.weaponWheelEnabled ? 1 : 0;
		int state = (int)pluginStateApplied;
		if (mode != lastLoggedMode || pedZoom != lastLoggedPedZoom || carZoom != lastLoggedCarZoom || controls != lastLoggedControls ||
			inVeh != lastLoggedInVehicle || vehType != lastLoggedVehType || activeCam != lastLoggedActiveCam || wheel != lastLoggedWheel || state != lastLoggedState ||
			(probeHeartbeat -= delta) <= 0.0f)
		{
			probeHeartbeat = 10.0f;
			Utilities::Probe("probe: camMode=%d look=%d activeCam=%d pedZoom=%d carZoom=%d disableControls=0x%X inVehicle=%d vehType=%d weaponWheel=%d(count %d) pluginState=%d ped=%s head=%s torso=%s",
				mode, *reinterpret_cast<int*>(memoryManager.cameraModeAddress - G->CCam_Mode + 0x40), activeCam, pedZoom, carZoom, controls, inVeh, vehType, wheel, *(reinterpret_cast<int*>(memoryManager.weaponWheelCountAddress)), state,
				memoryManager.GetPlayerPed() ? "yes" : "no",
				playerManager.playerHead ? "yes" : "no", playerManager.playerTorso ? "yes" : "no");
			// Raw ped data, to verify the in-vehicle fields (bInVehicle +0x558, m_pMyVehicle +0x550)
			uintptr_t ped = memoryManager.GetPlayerPed();
			if (ped && !IsBadReadPtr(reinterpret_cast<void*>(ped), sizeof(pedSnapshot))) {
				float pos[3]; memoryManager.GetPlayerPedPosition(pos);
				Utilities::Probe("  ped=%p pos=(%.1f %.1f %.1f) [+550]=%p [+558]=%d",
					(void*)ped, pos[0], pos[1], pos[2], *reinterpret_cast<void**>(ped + 0x550), (int)*reinterpret_cast<uint8_t*>(ped + 0x558));
				// Radar check while driving: headings (degrees, atan2(-x, y) like the game) of the candidates the radar can use
				uintptr_t veh = memoryManager.GetPlayerVehicle();
				if (veh) {
					auto heading = [](float x, float y) { return atan2f(-x, y) * 57.29578f; };
					auto m = [&](int i) { return *reinterpret_cast<float*>(memoryManager.cameraMatrixAddresses[i]); };
					float* front = reinterpret_cast<float*>(memoryManager.aimForwardVectorAddresses[0]);
					float r[3], f[3], u[3], p[3];
					memoryManager.GetEntityMatrix(veh, r, f, u, p);
					Utilities::Probe("  radar check: cam matrix right %.0f fwd %.0f up(%.2f %.2f %.2f), cam Front %.0f, vehicle fwd %.0f",
						heading(m(0), m(1)), heading(m(4), m(5)), m(8), m(9), m(10), heading(front[0], front[1]), heading(f[0], f[1]));
				}
				ProbeRadarActors(); // on foot too: on foot the radar is right, it gives the reference
				// Fields that switched between zero and non-zero since the last probe line
				std::string diff;
				int count = 0;
				if (lastPed == ped) {
					for (int off = 0x300; off < 0x900 && count < 24; off += 8) {
						uint64_t now = *reinterpret_cast<uint64_t*>(ped + off);
						uint64_t before = 0; memcpy(&before, pedSnapshot + off, 8);
						if ((now == 0) != (before == 0)) {
							char item[64];
							snprintf(item, sizeof(item), " +%X:%llX->%llX", off, (unsigned long long)before, (unsigned long long)now);
							diff += item; count++;
						}
					}
				}
				if (!diff.empty()) Utilities::Probe("  ped changes:%s", diff.c_str());
				memcpy(pedSnapshot, reinterpret_cast<void*>(ped), sizeof(pedSnapshot));
				lastPed = ped;
			}
			lastLoggedMode = mode; lastLoggedPedZoom = pedZoom; lastLoggedCarZoom = carZoom; lastLoggedControls = controls;
			lastLoggedInVehicle = inVeh; lastLoggedVehType = vehType; lastLoggedActiveCam = activeCam; lastLoggedWheel = wheel; lastLoggedState = state;
		}
	}

	void UpdatePreviousStates()
	{
		if (settingsManager.debugMod) API::get()->log_info("UpdatePreviousStates");

		playerManager.wasInControl = playerManager.isInControl;
		playerManager.wasInVehicle = playerManager.isInVehicle;
		playerManager.previousVehicleType = playerManager.vehicleType;
		cameraController.previousCameraMode = cameraController.currentCameraMode;
		cameraController.previousOnFootCameraMode = cameraController.currentOnFootCameraMode;
		cameraController.previousVehicleCameraMode = cameraController.currentVehicleCameraMode;
		weaponManager.previousWeaponEquipped = weaponManager.currentWeaponEquipped;
	}

	enum PluginState {
		Uninitialized = 0,
		VRdisabled = 1,
		OnFoot = 2,
		Driving = 3,
		CameraWeapon = 4
	};

	PluginState pluginStateApplied = Uninitialized;

	void ApplyBaseState()
	{
		cameraController.camResetRequested = true;
		memoryManager.ToggleAllMemoryInstructions(false);
		uevr::API::UObjectHook::set_disabled(false);
		weaponManager.ResetShootingState();
		settingsManager.ApplyCameraSettings(SettingsManager::OnFoot);
		pluginStateApplied = OnFoot;
		Utilities::Probe("pluginStateApplied = OnFoot");
	}

	void ApplyDrivingState()
	{
		memoryManager.RestoreVehicleRelatedMemoryInstructions();
		switch (playerManager.vehicleType)
		{
		case PlayerManager::Plane:
		case PlayerManager::Helicopter:
			settingsManager.ApplyCameraSettings(SettingsManager::Flying);
			break;
		case PlayerManager::Bike:
			settingsManager.ApplyCameraSettings(SettingsManager::DrivingBike);
			break;
		default:
			settingsManager.ApplyCameraSettings(SettingsManager::DrivingCar);
			break;
		}
		weaponManager.UnhookAndRepositionWeapon();
		pluginStateApplied = Driving;
		Utilities::Probe("pluginStateApplied = Driving");
	}

	void ApplyCameraWeaponState()
	{
		memoryManager.DisableCameraHook();
		memoryManager.ToggleAllMemoryInstructions(true);
		// Left stick = zoom in the camera view. With head-relative movement (on foot setting) UEVR turns the stick by the
		// angle between the head and the game camera, so "up" arrived sideways: use the game's orientation here (the
		// on foot setting comes back with ApplyBaseState when the camera view ends).
		API::get()->param()->vr->set_mod_value("VR_MovementOrientation", "0");
		settingsManager.SetUevrIntAndReload("VR_MovementOrientation", 0);
		pluginStateApplied = CameraWeapon;
		Utilities::Probe("pluginStateApplied = Camera");
	}

	void ApplyVRdisabledState()
	{
		memoryManager.DisableCameraHook();
		memoryManager.ToggleAllMemoryInstructions(true);
		cameraController.FixUnderwaterView(false);
		uevr::API::UObjectHook::set_disabled(true);
		playerManager.RepositionUnhookedUobjects();
		weaponManager.UnhookAndRepositionWeapon();
		settingsManager.ApplyCameraSettings(SettingsManager::Cutscene);
		pluginStateApplied = VRdisabled;
		Utilities::Probe("pluginStateApplied = NoControls");
	}

	void SendStatesToLua()
	{
		if (playerManager.vehicleType != playerManager.previousVehicleType)
			API::get()->dispatch_lua_event("playerState", playerManager.VehicleTypeToString(playerManager.vehicleType));
		if (cameraController.previousOnFootCameraMode != cameraController.currentOnFootCameraMode)
			API::get()->dispatch_lua_event("onFootCameraMode", cameraController.OnFootCameraModeToString(cameraController.currentOnFootCameraMode));
		if (cameraController.previousVehicleCameraMode != cameraController.currentVehicleCameraMode)
			API::get()->dispatch_lua_event("vehicleCameraMode", cameraController.VehicleCameraModeToString(cameraController.currentVehicleCameraMode));
		SendCameraZoomToLua();
		// Scoped sniper / laser view aimed with the head: GTAVCDE_Scope.lua puts the zoomed scope lens in front of the
		// eyes (both eyes, the game's zoom shown in it) instead of on the rifle.
		bool scopeView = pluginStateApplied != VRdisabled && cameraController.currentCameraMode == CameraController::Sniper &&
			weaponManager.UsesScreenCrosshairAim();
		if (scopeView != lastScopeView) {
			lastScopeView = scopeView;
			// The scope lens hangs on the plugin's HMD anchor (the one head aim uses): sent first, by full name
			if (scopeView) {
				if (auto anchor = weaponManager.GetHmdAnchor()) {
					std::wstring w = anchor->get_full_name();
					std::string name(w.begin(), w.end());
					API::get()->dispatch_lua_event("hmdAnchor", name.c_str());
				}
			}
			API::get()->dispatch_lua_event("scopeView", scopeView ? "1" : "0");
			scopeProbeCount = 0;
		}
		ProbeScopeCapture();
	}
	bool lastScopeView = false;
	unsigned long long lastScopeProbe = 0;
	int scopeProbeCount = 0;
	// Probe: the scope script's capture cameras (where they hang, their FOV) while the scope view is up
	void ProbeScopeCapture()
	{
		if (!settingsManager.probeLog || !lastScopeView || scopeProbeCount >= 6 || GetTickCount64() - lastScopeProbe < 2000) return;
		lastScopeProbe = GetTickCount64();
		scopeProbeCount++;
		static auto cap_c = API::get()->find_uobject<API::UClass>(L"Class /Script/Engine.SceneCaptureComponent2D");
		if (cap_c == nullptr) return;
		auto caps = API::UObjectHook::get_objects_by_class(cap_c, false);
		Utilities::Probe("scope view: %d scene captures", (int)caps.size());
		for (auto c : caps) {
			if (c == nullptr) continue;
			auto fov = c->get_property_data<float>(L"FOVAngle");
			auto parent = c->get_property<API::UObject*>(L"AttachParent");
			Utilities::ParameterSingleVector3 loc;
			c->call_function(L"K2_GetComponentLocation", &loc);
			Utilities::Probe("  %ls fov %.2f every frame %d parent %ls at (%.0f %.0f %.0f), camera at (%.0f %.0f %.0f)", c->get_fname()->to_string().c_str(),
				fov ? *fov : -1.0f, c->get_bool_property(L"bCaptureEveryFrame") ? 1 : 0, parent ? parent->get_fname()->to_string().c_str() : L"none",
				loc.vec3Value.x, loc.vec3Value.y, loc.vec3Value.z, cameraController.cameraPositionUE.x, cameraController.cameraPositionUE.y, cameraController.cameraPositionUE.z);
		}
	}

	// Camera weapon zoom (Vice City): the game zooms by changing the active CCam's FOV (float at +0x8, 3..70 degrees,
	// clamped in the zoom helper 0xAC45D0 called by Process_Sniper/Camera). Unreal's camera manager FOV, which the scope
	// script used, does not follow it in VR, so the value is sent to the script for the camera's screen.
	float lastSentCameraFov = -1.0f;
	void SendCameraZoomToLua()
	{
		if (!memoryManager.IsViceCity() || memoryManager.cameraModeAddress == 0) return;
		// camera (3..70) and sniper / laser scope (12..70) views zoom the same way
		if (cameraController.currentCameraMode != CameraController::Camera && cameraController.currentCameraMode != CameraController::Sniper) {
			lastSentCameraFov = -1.0f; return; }
		const uintptr_t fovAddress = memoryManager.cameraModeAddress - G->CCam_Mode + 0x8; // TheCamera.Cams[active] (static)
		const float fov = *reinterpret_cast<float*>(fovAddress);
		if (!(fov >= 1.0f && fov <= 120.0f)) return;
		if (lastSentCameraFov >= 0.0f && (fov - lastSentCameraFov) < 0.05f && (lastSentCameraFov - fov) < 0.05f) return;
		if (lastSentCameraFov < 0.0f || (fov - lastSentCameraFov) > 2.0f || (lastSentCameraFov - fov) > 2.0f)
			Utilities::Probe("camera zoom: game FOV %.1f", fov);
		lastSentCameraFov = fov;
		char buf[32];
		snprintf(buf, sizeof(buf), "%.3f", fov);
		API::get()->dispatch_lua_event("cameraFov", buf);
	}
};

// Actually creates the plugin. Very important that this global is created.
std::unique_ptr<GTAVCDE_Plugin> g_plugin{ new GTAVCDE_Plugin() };
