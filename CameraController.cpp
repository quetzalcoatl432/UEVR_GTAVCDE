#include "CameraController.h"


void CameraController::ProcessCameraMatrix(float delta) {
	if (settingsManager->debugMod) uevr::API::get()->log_info("ProcessCameraMatrix()");
	if (playerManager->playerHead == nullptr)
		return;

	// Update the camera position based on the head's socket location
	Utilities::ParameterGetSocketLocation socketLocation_params{};
	if (playerManager->singleMesh) {
		// Vice City: head bone of the player mesh
		glm::fvec3 bone{};
		float pedPos[3];
		bool hasPed = memoryManager->GetPlayerPedPosition(pedPos);
		glm::fvec3 pedUE = hasPed ? glm::fvec3(pedPos[0] * 100.0f, -pedPos[1] * 100.0f, pedPos[2] * 100.0f) : glm::fvec3(0.0f);
		if (!playerManager->GetHeadBoneWorldPosition(bone)) {
			if (!hasPed) return;
			bone = pedUE + glm::fvec3(0.0f, 0.0f, settingsManager->headHeightOffset);
		}
		socketLocation_params.outLocation = bone;
	}
	else {
		socketLocation_params.inSocketName = uevr::API::FName(L"head");
		playerManager->playerHead->call_function(L"GetSocketLocation", &socketLocation_params);
	}

	Utilities::ParameterSingleVector3 forwardVector_params{};
	Utilities::ParameterSingleVector3 upVector_params{};
	Utilities::ParameterSingleVector3 rightVector_params{};
	playerManager->playerHead->call_function(L"GetForwardVector", &forwardVector_params);
	playerManager->playerHead->call_function(L"GetUpVector", &upVector_params);
	playerManager->playerHead->call_function(L"GetRightVector", &rightVector_params);


	// Camera Matrix rotation ---------------------------------------------------
	UEVR_Vector2f rightJoystick{};
	uevr::API::get()->param()->vr->get_joystick_axis(uevr::API::get()->param()->vr->get_right_joystick_source(), &rightJoystick);

	// Create a rotation matrix from the head's forward, up, and right vectors
	glm::mat4 headRotationMatrix = glm::mat4(1.0f);

	headRotationMatrix[0] = glm::vec4(-forwardVector_params.vec3Value.x, forwardVector_params.vec3Value.y, -forwardVector_params.vec3Value.z, 0.0f);
	headRotationMatrix[1] = glm::vec4(-rightVector_params.vec3Value.x, rightVector_params.vec3Value.y, -rightVector_params.vec3Value.z, 0.0f); // Right vector
	headRotationMatrix[2] = glm::vec4(upVector_params.vec3Value.x, -upVector_params.vec3Value.y, upVector_params.vec3Value.z, 0.0f);      // Up vector 

	float joystickYaw = 0.0f;

	// Reset the accumulated joystick rotation when going in or out of a vehicle
	if (playerManager->isInVehicle && !playerManager->wasInVehicle)
	{
		accumulatedJoystickRotation = glm::mat4(1.0f);
	}
	if ((!playerManager->isInVehicle && playerManager->wasInVehicle) || (!playerManager->isInVehicle && camResetRequested) || (WasGameCameraView() && !IsGameCameraView()))
	{
		accumulatedJoystickRotation = glm::mat4(1.0f);
		baseHeadRotation = headRotationMatrix;
	}

	// Calculate the delta rotation matrix, basically the rotation of the vehicle we're driving if any. 
	glm::mat4 deltaRotationMatrix = playerManager->isInVehicle && currentCameraMode != AimWeaponFromCar ? glm::inverse(accumulatedJoystickRotation) * headRotationMatrix : glm::inverse(accumulatedJoystickRotation) * baseHeadRotation;

	// Joystick input to adjust the camera yaw rotation
	if (abs(rightJoystick.x) > settingsManager->joystickDeadzone) {
		joystickYaw = -rightJoystick.x * delta * settingsManager->xAxisSensitivity;
	}

	// Convert joystick yaw to radians
	float yawRadians = joystickYaw * (3.14159265358979f / 180.0f);

	// Create rotation matrice
	glm::mat4 joystickYawRotation = glm::rotate(glm::mat4(1.0f), yawRadians, glm::vec3(0.0f, 0.0f, 1.0f)); // Rotate around world Y-axis

	// Combine the accumulatedJoystickRotation with the joystick rotations
	accumulatedJoystickRotation = accumulatedJoystickRotation * joystickYawRotation;

	// Combine the accumulatedJoystickRotation with the delta rotation so camera follows the car when driving
	glm::mat4 totalDeltaRotation = accumulatedJoystickRotation * deltaRotationMatrix;

	// Combine the head rotation matrix with the joystick rotations
	glm::mat4 finalRotationMatrix = accumulatedJoystickRotation * totalDeltaRotation;

	// Copy the modified matrix back to cameraMatrixValues
	for (int i = 0; i < 16; ++i) {
		cameraMatrixValues[i] = finalRotationMatrix[i / 4][i % 4];
	}

	//Runs if player loads a save or after a cinematic, resets the camera to the camera heading direction
	if (camResetRequested) {
		cameraMatrixValues[0] = -1;
		cameraMatrixValues[5] = 1;
		cameraMatrixValues[10] = 1;
	}
	// Letting the original code manage ingame camera position (not the uevr one) fixes the aim in car issue but 
	// also keeps the original audio listener position. Attempt to mitigate it by disabling the overwrite only when shooting in car.
	if (currentCameraMode == AimWeaponFromCar || !playerManager->isInVehicle || !playerManager->shootFromCarInput)
	{
		glm::fvec3 offsetedPosition = Utilities::OffsetLocalPositionFromWorld(socketLocation_params.outLocation, forwardVector_params.vec3Value, upVector_params.vec3Value, rightVector_params.vec3Value, glm::fvec3(playerManager->singleMesh ? settingsManager->cameraForwardOffset : 49.5f, 0.0, 0.0));

		cameraMatrixValues[12] = offsetedPosition.x * 0.01f;
		cameraMatrixValues[13] = -offsetedPosition.y * 0.01f;
		cameraMatrixValues[14] = offsetedPosition.z * 0.01f;
	}

	// Vice City: express the camera position in the local frame of the vehicle (or the ped on foot), smooth it
	// there (removes the walk head bob, keeps crouching), and let the hook at the end of CCamera::Process
	// apply it with the entity matrix of the current frame.
	if (playerManager->singleMesh) {
		uintptr_t entity = playerManager->isInVehicle ? memoryManager->GetPlayerVehicle() : memoryManager->GetPlayerPed();
		float r[3], f[3], u[3], p[3];
		if (entity && !(playerManager->isInVehicle && vehicleUsesGamePosition) && !IsGameCameraView() &&
			memoryManager->GetEntityMatrix(entity, r, f, u, p)) {
			float d[3] = { cameraMatrixValues[12] - p[0], cameraMatrixValues[13] - p[1], cameraMatrixValues[14] - p[2] };
			glm::fvec3 local(d[0] * r[0] + d[1] * r[1] + d[2] * r[2], d[0] * f[0] + d[1] * f[1] + d[2] * f[2], d[0] * u[0] + d[1] * u[1] + d[2] * u[2]);
			if (!headOffsetInitialized || camResetRequested || entity != smoothedEntity || glm::length(local - smoothedHeadOffset) > 1.0f) {
				smoothedHeadOffset = local;
				headOffsetInitialized = true;
				smoothedEntity = entity;
			}
			float a = settingsManager->cameraSmoothing > 0.0f ? 1.0f - expf(-delta / settingsManager->cameraSmoothing) : 1.0f;
			smoothedHeadOffset += (local - smoothedHeadOffset) * a;
			float off[3] = { smoothedHeadOffset.x, smoothedHeadOffset.y, smoothedHeadOffset.z };
			memoryManager->SetCameraHook(entity, off);
			for (int i = 0; i < 3; ++i)
				cameraMatrixValues[12 + i] = p[i] + r[i] * off[0] + f[i] * off[1] + u[i] * off[2];
		}
		else {
			memoryManager->DisableCameraHook();
			headOffsetInitialized = false;
		}
	}

	UpdateCameraMatrix();

	// Update some vars. The game's source code doesn't use the Unreal Engine unit scale. 
	// GTA SA original unit scale = UE Scale / 100.
	playerManager->actualPlayerPositionUE = socketLocation_params.outLocation;
	// Vice City: the SA plugin read the head height from game memory. Here it comes from the head bone of the
	// torso mesh, or from the ped position plus an offset when the bone isn't available.
	float pedPos[3] = { 0.0f, 0.0f, 0.0f };
	bool hasPedPos = memoryManager->GetPlayerPedPosition(pedPos);
	glm::fvec3 headBone{};
	float headZ = socketLocation_params.outLocation.z;
	if (currentCameraMode == HelicannonFirstPerson && hasPedPos)
		headZ = (pedPos[2] + 0.5f) * 100.0f;
	else if (playerManager->singleMesh)
		headZ = socketLocation_params.outLocation.z;
	else if (playerManager->GetHeadBoneWorldPosition(headBone))
		headZ = headBone.z;
	else if (hasPedPos)
		headZ = pedPos[2] * 100.0f + settingsManager->headHeightOffset;
	playerManager->actualPlayerHeadPositionUE = glm::fvec3(playerManager->actualPlayerPositionUE.x,
		playerManager->actualPlayerPositionUE.y, headZ);

	cameraPositionUE = glm::fvec3(*(reinterpret_cast<float*>(memoryManager->cameraPositionAddresses[0])) * 100,
		-*(reinterpret_cast<float*>(memoryManager->cameraPositionAddresses[1])) * 100,
		*(reinterpret_cast<float*>(memoryManager->cameraPositionAddresses[2])) * 100);

	rightVectorUE = glm::fvec3(*(reinterpret_cast<float*>(memoryManager->cameraMatrixAddresses[0])),
		-*(reinterpret_cast<float*>(memoryManager->cameraMatrixAddresses[1])),
		*(reinterpret_cast<float*>(memoryManager->cameraMatrixAddresses[2])));

	upVectorUE = glm::fvec3(*(reinterpret_cast<float*>(memoryManager->cameraMatrixAddresses[8])),
		-*(reinterpret_cast<float*>(memoryManager->cameraMatrixAddresses[9])),
		*(reinterpret_cast<float*>(memoryManager->cameraMatrixAddresses[10])));
	
	camResetRequested = false;
}

void CameraController::UpdateCameraMatrix()
{	
	if (settingsManager->debugMod) uevr::API::get()->log_info("UpdateCameraMatrix()");
		
	if (IsGameCameraView())
		return;

	// Write the modified matrix back to memory
	// SA lets the game handle the camera position when driving (the VR view follows the hooked head part instead).
	// Vice City has no head part to hook, so the position is always written.
	int arrayMaxIndex = playerManager->isInVehicle && (!playerManager->singleMesh || vehicleUsesGamePosition) ? 12 : 15;
	for (int i = 0; i < arrayMaxIndex; ++i) {
		*(reinterpret_cast<float*>(memoryManager->cameraMatrixAddresses[i])) = cameraMatrixValues[i];
	}
}

//Handles the VR camera height. Allows it to follow the crouch animation or to be correctly positioned in different camera mods.
void CameraController::ProcessHookedHeadPosition(float delta)
{
	if (settingsManager->debugMod) uevr::API::get()->log_info("ProcessHookedHeadPosition()");
	if (playerManager->singleMesh)
		return; // moving the component would move the whole Vice City player mesh

	if (currentCameraMode != Fixed  && previousCameraMode == Fixed  )
		keepCameraHeight = true ;

	//Workaround : Forces the VR camera height when player is in his garage.
	if ((playerManager->isInVehicle || currentCameraMode == Fixed || keepCameraHeight) && playerManager->playerHead != nullptr)
	{
		Utilities::Parameter_K2_SetWorldOrRelativeLocation setRelativeLocation_params{};
		setRelativeLocation_params.bSweep = false;
		setRelativeLocation_params.bTeleport = true;
		// check vehicleType == 13 to offset the bikes camera position 
		setRelativeLocation_params.newLocation = playerManager->vehicleType == 13 && playerManager->isInVehicle ? playerManager->defaultPlayerHeadLocalPositionUE + playerManager->defaultBikeLocalOffsetUE : playerManager->defaultPlayerHeadLocalPositionUE;
		playerManager->playerHead->call_function(L"K2_SetRelativeLocation", &setRelativeLocation_params);

		keepCameraHeightTimer += keepCameraHeight ? delta : 0.0f;
		if (keepCameraHeightTimer >= keepCameraHeightTime)
		{
			keepCameraHeight = false;
			keepCameraHeightTimer = 0.0f;
		}
		return;
	}

	if (playerManager->playerHead == nullptr)
		return;
	//Fixes the VR camera height when player handles the camera weapon.
	if (currentCameraMode == Camera )
	{
		Utilities::Parameter_K2_SetWorldOrRelativeLocation setWorldLocation_params{};
		setWorldLocation_params.bSweep = false;
		setWorldLocation_params.bTeleport = true;
		setWorldLocation_params.newLocation = cameraPositionUE;
		playerManager->playerHead->call_function(L"K2_SetWorldLocation", &setWorldLocation_params);
		return;
	}

	Utilities::Parameter_K2_SetWorldOrRelativeLocation setWorldLocation_params{};
	setWorldLocation_params.bSweep = false;
	setWorldLocation_params.bTeleport = true;
	setWorldLocation_params.newLocation = playerManager->actualPlayerHeadPositionUE;
	playerManager->playerHead->call_function(L"K2_SetWorldLocation", &setWorldLocation_params);
}

void CameraController::FixUnderwaterView(bool enableFix)
{
	if (settingsManager->debugMod) uevr::API::get()->log_info("FixUnderwaterView()");
	const auto underwaterMaterial = uevr::API::get()->find_uobject(L"MaterialInstanceConstant /Game/Common/Materials/VGD/Instances/MI_Underwater_VGD.MI_Underwater_VGD");
	//API::get()->log_info("underwaterMaterial : %ls", underwaterMaterial->get_full_name().c_str());
	if (underwaterMaterial == nullptr) { underwaterViewFixed = true; return; }
	underwaterMaterial->set_bool_property(L"bHasStaticPermutationResource", enableFix);
	underwaterViewFixed = enableFix;
}

std::string CameraController::VehicleCameraModeToString(VehicleCameraMode cameraMode)
{
	switch (cameraMode) {
	case VehicleCameraMode::Road:			return "Road";
	case VehicleCameraMode::Close:			return "FPS";
	case VehicleCameraMode::Normal:			return "Normal";
	case VehicleCameraMode::Far:			return "Far";
	case VehicleCameraMode::Cinematic:		return "Cinematic";
	}
	return "Unknown";
}

std::string CameraController::OnFootCameraModeToString(OnFootCameraMode cameraMode)
{
	switch (cameraMode) {
	case OnFootCameraMode::Close:			return "FPS";
	case OnFootCameraMode::Normal:			return "Normal";
	case OnFootCameraMode::Far:			return "Far";
	}
	return "Unknown";
}