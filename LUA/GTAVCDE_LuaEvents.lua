-- Example script: every value the UEVR_GTAVCDE C++ plugin sends to Lua, received in uevr's lua event callback.
-- Not needed by the mod. Copy what you need into your own script in the profile's scripts folder.
local api = uevr.api
local vr = uevr.params.vr

-- Sent when the value changes:
local playerState;              -- String. OnFoot, CarOrBoat, Bike, Helicopter, Plane
local vehicleCameraMode;        -- String. Road, FPS, Normal, Far, Cinematic
local onFootCameraMode;         -- String. FPS, Normal, Far
-- Sent when the plugin settings are loaded:
local leftHandedMode = 0;       -- Int. 0 = Disabled, 1 = triggers swap, 2 = Full input swap
local leftHandedOnlyWhileOnFoot = true;
-- Vice City / GTA III additions:
local cameraFov;                -- Float (degrees). Game zoom of the camera / sniper / laser scope view, sent while zooming.
local scopeView = false;        -- "1" when the scoped sniper / laser view is aimed with the head, "0" when it ends.
local hmdAnchorName;            -- String. Full name of the plugin's HMD anchor component, sent just before scopeView "1".

uevr.sdk.callbacks.on_lua_event(function(event_name, event_string)
    if (event_name == "playerState") then
        playerState = event_string
        print("Player State : " .. event_string)
    elseif (event_name == "onFootCameraMode") then
        onFootCameraMode = event_string
        print("On Foot Camera Mode : " .. event_string)
    elseif (event_name == "vehicleCameraMode") then
        vehicleCameraMode = event_string
        print("Vehicle Camera Mode : " .. event_string)
    elseif (event_name == "playerIsLeftHanded") then
        local value = tonumber(event_string)
        if value and value == math.floor(value) then
            leftHandedMode = value
        end
        print("Left handed mode : " .. tostring(leftHandedMode))
    elseif (event_name == "leftHandedOnlyWhileOnFoot") then
        leftHandedOnlyWhileOnFoot = (event_string == "true")
        print("Left handed only while on foot : " .. tostring(leftHandedOnlyWhileOnFoot))
    elseif (event_name == "cameraFov") then
        cameraFov = tonumber(event_string)
    elseif (event_name == "hmdAnchor") then
        hmdAnchorName = event_string
        print("HMD anchor : " .. event_string)
    elseif (event_name == "scopeView") then
        scopeView = (event_string == "1")
        print("Scope view : " .. tostring(scopeView))
    end
end)
