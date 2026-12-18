-- Sniper scope / camera screen for GTA Vice City Definitive Edition (UEVR)
-- Original script by Mutar for Stalker 2, tweaked by Holydh for GTA SA DE,
-- adapted for Vice City DE.
--
-- Vice City asset names are not guaranteed to match San Andreas. Every name
-- below is a candidate list: the first one found in the game is used. Turn
-- debugMode on and watch the UEVR console ("New weapon: ...") to find the
-- exact mesh names for your weapons, then add them to the lists.

local debugMode = false
local api = uevr.api

-- ===================== User settings =====================

-- You can lower these values for better performance. Keep the aspect ratio to avoid stretching.
local sniperRenderTargetResolution = {1024, 1024}   -- default {1024, 1024}
local cameraRenderTargetResolution = {720, 1280}    -- default {720, 1280}

-- Weapon static mesh names that get a scope (sniper rifle, laser-scope rifle)
local sniper_fnames = { "SM_sniper", "SM_laser", "SM_lasersniper", "SM_m40", "SM_psg1" }
-- Weapon static mesh names that get a camera screen (Martha's Mug Shot camera)
local camera_fnames = { "SM_camera" }

-- Texture used for the red dot in the scope. The first one found is used.
-- If none is found the scope still works, just without the red dot.
local red_dot_texture_names = {
    "Texture2D /Game/ViceCity/Textures/gta3/Tilables/T_carpet_red_256_BC.T_carpet_red_256_BC",
    "Texture2D /Game/ViceCity/Textures/Tilables/T_carpet_red_256_BC.T_carpet_red_256_BC",
    "Texture2D /Game/Common/Textures/Tilables/T_carpet_red_256_BC.T_carpet_red_256_BC",
    "Texture2D /Engine/EngineMaterials/DefaultDiffuse.DefaultDiffuse",
}

-- Socket on the weapon mesh the scope is attached to. "None" = the mesh origin, the same frame the plugin aims
-- in (the Vice City "gunflash" socket is not in the San Andreas place, which put the scope off the bullet line).
local weapon_socket = "None"

-- ==========================================================

local emissive_material_name = "Material /Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"
local cylinder_mesh_name = "StaticMesh /Engine/BasicShapes/Cylinder.Cylinder"
local plane_mesh_name = "StaticMesh /Engine/BasicShapes/Plane.Plane"
local weapon_class_names = { "Class /Script/GTABase.GTAWeapon" }
local unarmed_fname = "unarmed"

local ftransform_c, flinearColor_c, hitresult_c, game_engine_c = nil, nil, nil, nil
local Statics, KismetStringLibrary, KismetMathLibrary, KismetRenderingLibrary = nil, nil, nil, nil
local KismetMaterialLibrary, KismetSystemLibrary = nil, nil
local actor_c, static_mesh_c, texture2D_c, scene_capture_component_c = nil, nil, nil, nil
local static_mesh_component_c, cameraManager_c, weapon_c = nil, nil, nil
local emissive_material_amplifier = 2.0

local scope_actor = nil
local scope_plane_component = nil
local red_dot_plane_component = nil
local scene_capture_component_mesh = nil
local scene_capture_component = nil
local cameraRenderTarget = nil
local sniperRenderTarget = nil
local reusable_hit_result = nil
local temp_vec3 = Vector3d.new(0, 0, 0)
local temp_vec3f = Vector3f.new(0, 0, 0)
local zero_color = nil
local zero_transform = nil
local isSniper = false
local static_ready = false
local previous_weapon_fname = nil
local current_weapon = nil
local last_level = nil
-- Camera / sniper zoom sent by the plugin (the game's FOV: camera 3..70, sniper 12..70 degrees). Unreal's camera manager FOV does not
-- follow the game zoom in VR.
local game_camera_fov = nil
-- Scoped head-aim view (plugin event "scopeView"): the zoom lens is put in front of the eyes instead of on the rifle,
-- so the game's zoom shows in both eyes. Lens: 30 degrees wide at 30 cm, the capture camera just in front of it.
local scope_view = false
local scope_on_hmd = false
local hmd_root = nil
local scene_component_c = nil
local hmd_lens_distance = 30.0
-- lens circle seen from the eyes, degrees wide (the zoom fills it; the rest of the view is black)
local hmd_lens_angle = 40.0
local plugin_anchor_name = nil
local plugin_anchor = nil
local lens_root = nil
local last_logged_fov = -100
local hmd_diag_ticks = 0
-- scope reticle: black crosshair lines (thickness as a fraction of the lens circle width) and a red dot in the centre
local reticle_thickness = 0.006
local use_red_dot = true
local red_dot_size = 0.012
-- round lens: the circle is cut out of black quads around the square lens (more sides = rounder)
local mask_sides = 32
-- Scope lens on the rifle when not scoped (weapon mesh cm, forward/right/up, and circle radius). Measured on the
-- San Andreas rifle: move these if the lens does not sit in the Vice City rifle's scope ring.
local rifle_lens_pos = { 5.91537, -2.75402, 13.1992 }
local rifle_lens_radius = 1.65
-- scope rig (built once per scope actor, see ensure_rig)
local rig_material = nil
local rig_plane_mesh = nil
local rig = nil
local rig_lens = nil
local rig_parts = {}
local rig_mask = {}

local function log(msg)
    if not debugMode then return end -- set debugMode = true at the top to get the scope messages in the UEVR log
    print("[GTAVCDE_Scope] " .. msg)
    -- also in the UEVR log (print output is not saved there)
    pcall(function() uevr.params.functions.log_error("[GTAVCDE_Scope] " .. msg) end)
end

local function contains(list, value)
    for _, v in ipairs(list) do
        if v == value then return true end
    end
    return false
end

local function find_object(name)
    local obj = api:find_uobject(name)
    if not obj then log("Cannot find " .. name) end
    return obj
end

local function find_first_object(names)
    for _, n in ipairs(names) do
        local obj = api:find_uobject(n)
        if obj then return obj end
    end
    return nil
end

local function find_object_no_cache(class, full_name)
    if class == nil then return nil end
    local matches = class:get_objects_matching(false)
    for _, obj in ipairs(matches) do
        if obj ~= nil and obj:get_full_name() == full_name then
            return obj
        end
    end
    return nil
end

local function find_static_class(name)
    local c = find_object(name)
    if not c then return nil end
    return c:get_class_default_object()
end

local function validate_object(object)
    if object == nil or not UEVR_UObjectHook.exists(object) then
        return nil
    end
    return object
end

local function destroy_component(component)
    if validate_object(component) then
        pcall(function() component:K2_DestroyComponent(component) end)
    end
    return nil
end

local function destroy_actor(actor)
    if validate_object(actor) then
        pcall(function()
            if actor.K2_DestroyActor ~= nil then actor:K2_DestroyActor() end
        end)
    end
    return nil
end

local function init_static_objects()
    ftransform_c = find_object("ScriptStruct /Script/CoreUObject.Transform")
    flinearColor_c = find_object("ScriptStruct /Script/CoreUObject.LinearColor")
    hitresult_c = find_object("ScriptStruct /Script/Engine.HitResult")
    game_engine_c = find_object("Class /Script/Engine.GameEngine")
    Statics = find_static_class("Class /Script/Engine.GameplayStatics")
    KismetStringLibrary = find_static_class("Class /Script/Engine.KismetStringLibrary")
    KismetMathLibrary = find_static_class("Class /Script/Engine.KismetMathLibrary")
    KismetRenderingLibrary = find_static_class("Class /Script/Engine.KismetRenderingLibrary")
    KismetMaterialLibrary = find_static_class("Class /Script/Engine.KismetMaterialLibrary")
    KismetSystemLibrary = find_static_class("Class /Script/Engine.KismetSystemLibrary")
    actor_c = find_object("Class /Script/Engine.Actor")
    static_mesh_component_c = find_object("Class /Script/Engine.StaticMeshComponent")
    static_mesh_c = find_object("Class /Script/Engine.StaticMesh")
    scene_capture_component_c = find_object("Class /Script/Engine.SceneCaptureComponent2D")
    cameraManager_c = find_object("Class /Script/Engine.PlayerCameraManager")
    scene_component_c = find_object("Class /Script/Engine.SceneComponent")
    texture2D_c = find_object("Class /Script/Engine.Texture2D")
    weapon_c = find_first_object(weapon_class_names)
    if not weapon_c then log("GTA weapon class not found") end

    if not (ftransform_c and flinearColor_c and hitresult_c and Statics and KismetStringLibrary
        and KismetMathLibrary and KismetRenderingLibrary and actor_c and static_mesh_component_c
        and static_mesh_c and scene_capture_component_c and cameraManager_c and texture2D_c and weapon_c) then
        return false
    end

    reusable_hit_result = StructObject.new(hitresult_c)
    zero_color = StructObject.new(flinearColor_c)
    zero_transform = StructObject.new(ftransform_c)
    zero_transform.Rotation.W = 1.0
    zero_transform.Scale3D = temp_vec3:set(1.0, 1.0, 1.0)

    log("init done")
    return true
end

local function reset_static_objects()
    static_ready = false
    reusable_hit_result = nil
    zero_color = nil
    zero_transform = nil
end

local function reset_instance_objects()
    red_dot_plane_component = destroy_component(red_dot_plane_component)
    scope_plane_component = destroy_component(scope_plane_component)
    scene_capture_component = destroy_component(scene_capture_component)
    scene_capture_component_mesh = destroy_component(scene_capture_component_mesh)
    scope_actor = destroy_actor(scope_actor)
    -- the rig's components go with the actor
    rig, rig_lens, rig_parts, rig_mask = nil, nil, {}, {}
end

local function spawn_actor(world_context, actor_class)
    local actor = Statics:BeginDeferredActorSpawnFromClass(world_context, actor_class, zero_transform, 1, nil)
    if actor == nil then
        log("Failed to spawn actor")
        return nil
    end
    Statics:FinishSpawningActor(actor, zero_transform)
    return actor
end

local function get_equipped_weapon(playerController)
    if not playerController or not weapon_c then return nil end
    local children = playerController.Children
    if children == nil then return nil end
    local weapon = nil
    for _, child in ipairs(children) do
        if child ~= nil and child:is_a(weapon_c) then
            weapon = child
        end
    end
    if weapon ~= nil then
        return weapon.WeaponMesh
    end
    return nil
end

-- Vice City: the weapon actor is not a child of the controller, its root hangs under the player mesh
-- (Mesh -> weapon Root -> WeaponMesh), like the plugin finds it.
local player_actor_c = nil
local function get_player_weapon_mesh()
    if player_actor_c == nil then
        player_actor_c = api:find_uobject("Class /Script/GTABase.GTAPlayerActor")
        if player_actor_c == nil then return nil end
    end
    local player = UEVR_UObjectHook.get_first_object_by_class(player_actor_c)
    if player == nil then return nil end
    local mesh = player.Mesh or player.RootComponent
    if mesh == nil or mesh.AttachChildren == nil then return nil end
    for _, child in ipairs(mesh.AttachChildren) do
        if child ~= nil and child.AttachChildren ~= nil then
            for _, gc in ipairs(child.AttachChildren) do
                if gc ~= nil and gc:is_a(static_mesh_component_c) and gc.StaticMesh ~= nil then
                    return gc
                end
            end
        end
    end
    return nil
end

local function get_render_target(world, sniper)
    sniperRenderTarget = validate_object(sniperRenderTarget)
    cameraRenderTarget = validate_object(cameraRenderTarget)
    if sniper then
        if sniperRenderTarget == nil then
            sniperRenderTarget = KismetRenderingLibrary:CreateRenderTarget2D(world, sniperRenderTargetResolution[1], sniperRenderTargetResolution[2], 6, zero_color, false)
        end
        return sniperRenderTarget
    end
    if cameraRenderTarget == nil then
        cameraRenderTarget = KismetRenderingLibrary:CreateRenderTarget2D(world, cameraRenderTargetResolution[1], cameraRenderTargetResolution[2], 6, zero_color, false)
    end
    return cameraRenderTarget
end

local function make_material(mesh_component, wanted_mat, texture, intensity)
    local mat = mesh_component:CreateAndSetMaterialInstanceDynamicFromMaterial(0, wanted_mat)
    if mat == nil then return nil end
    mat:SetTextureParameterValue(KismetStringLibrary:Conv_StringToName("LinearColor"), texture)
    local color = StructObject.new(flinearColor_c)
    color.R, color.G, color.B, color.A = intensity, intensity, intensity, intensity
    mat:SetVectorParameterValue(KismetStringLibrary:Conv_StringToName("Color"), color)
    return mat
end

local function spawn_scope_plane(rt, sniper)
    local wanted_mat = api:find_uobject(emissive_material_name)
    if wanted_mat == nil then
        log("Failed to find emissive material")
        return
    end
    wanted_mat:set_property("TwoSided", false)
    wanted_mat:set_property("BlendMode", 0)
    wanted_mat:set_property("bDisableDepthTest", true)
    wanted_mat:set_property("MaterialDomain", 0)
    wanted_mat:set_property("ShadingModel", 0)

    -- The engine cylinder is not in the Vice City game files: the sniper lens falls back to the plane (same 100 unit size,
    -- flat along Z, so the same transforms work), then to any loaded mesh named like a cylinder / plane.
    local mesh = nil
    local names = sniper and { cylinder_mesh_name, plane_mesh_name } or { plane_mesh_name }
    for _, n in ipairs(names) do
        mesh = find_object_no_cache(static_mesh_c, n) or api:find_uobject(n)
        if mesh ~= nil then break end
    end
    if mesh == nil and static_mesh_c ~= nil then
        for _, key in ipairs({ "Cylinder", "Plane" }) do
            for _, obj in ipairs(static_mesh_c:get_objects_matching(false)) do
                if obj ~= nil and obj:get_fname():to_string() == key then mesh = obj break end
            end
            if mesh ~= nil then break end
        end
    end
    if mesh == nil then
        log("Failed to find a lens mesh (cylinder or plane)")
        return
    end
    log("Lens mesh: " .. mesh:get_full_name())

    local scope_mesh = scope_actor:AddComponentByClass(static_mesh_component_c, false, zero_transform, false)
    if scope_mesh == nil then
        log("Failed to spawn scope mesh")
        return
    end
    scope_mesh:SetStaticMesh(mesh)
    scope_mesh:SetVisibility(false)
    scope_mesh:SetCollisionEnabled(0)
    make_material(scope_mesh, wanted_mat, rt, emissive_material_amplifier)
    scope_plane_component = scope_mesh

    log("Scope plane spawned")
end

local function spawn_scene_capture_component(rt)
    scene_capture_component_mesh = scope_actor:AddComponentByClass(static_mesh_component_c, false, zero_transform, false)
    scene_capture_component = scope_actor:AddComponentByClass(scene_capture_component_c, false, zero_transform, false)
    if scene_capture_component == nil or scene_capture_component_mesh == nil then
        log("Failed to spawn scene capture")
        return
    end
    scene_capture_component.TextureTarget = rt
    scene_capture_component:SetVisibility(false)
    scene_capture_component_mesh:SetVisibility(false)
end

local function spawn_scope(game_engine, weaponMesh, sniper)
    local viewport = game_engine.GameViewport
    if viewport == nil then return false end
    local world = viewport.World
    if world == nil or weaponMesh == nil then return false end

    local rt = get_render_target(world, sniper)
    if rt == nil then
        log("Failed to create render target")
        reset_instance_objects()
        return false
    end

    if not validate_object(scope_actor) then
        reset_instance_objects()
        scope_actor = spawn_actor(world, actor_c)
        if scope_actor == nil then return false end
        -- Own empty root: otherwise the first lens becomes the actor's root, and Unreal does not attach a root
        -- component to another component of the same actor (the lens stayed on the rifle).
        if scene_component_c ~= nil then
            scope_actor:AddComponentByClass(scene_component_c, false, zero_transform, false)
        end
    end

    -- the sniper lens is part of the scope rig (ensure_rig), the camera's screen is a plane of its own
    if not sniper and not validate_object(scope_plane_component) then
        spawn_scope_plane(rt, sniper)
    end
    if not validate_object(scene_capture_component) then
        spawn_scene_capture_component(rt)
    end
    if scene_capture_component == nil or (not sniper and scope_plane_component == nil) then
        return false
    end
    scene_capture_component.TextureTarget = rt
    return true
end

local function attach(component, parent, scale_rule)
    component:K2_AttachToComponent(parent, weapon_socket, 2, 2, scale_rule, true)
end

-- Offsets were measured on the San Andreas weapon meshes. If the scope looks
-- misplaced on a Vice City weapon, tweak the numbers in this function.
local function attach_components_to_weapon(weapon_mesh, sniper)
    if not weapon_mesh then return end

    local rotation
    if sniper then
        -- Look straight along the mesh forward axis, like the plugin's sniper aim (the San Andreas barrel line
        -- (5.9,-2.8,13.2)->(30.7,-0.2,15.7) is ~8 degrees off on the Vice City rifle)
        rotation = KismetMathLibrary:FindLookAtRotation(temp_vec3:set(0, 0, 0), temp_vec3f:set(1, 0, 0))
    else
        rotation = KismetMathLibrary:FindLookAtRotation(temp_vec3:set(13.8476, -11.6162, 1.72577), temp_vec3f:set(27.6432, -11.6162, 2.84382))
    end

    if scene_capture_component ~= nil and scene_capture_component_mesh ~= nil then
        attach(scene_capture_component_mesh, weapon_mesh, 0)
        if sniper then
            scene_capture_component_mesh:K2_SetRelativeRotation(rotation, false, reusable_hit_result, false)
            scene_capture_component_mesh:K2_SetRelativeLocation(temp_vec3:set(30.6871, -0.22823, 15.6848), false, reusable_hit_result, false)
        else
            scene_capture_component_mesh:K2_SetRelativeRotation(temp_vec3:set(rotation.x, rotation.y, rotation.z - 90), false, reusable_hit_result, false)
            scene_capture_component_mesh:K2_SetRelativeLocation(temp_vec3:set(27.6432, -11.6162, 2.84382), false, reusable_hit_result, false)
        end
        scene_capture_component_mesh:SetVisibility(false)
        attach(scene_capture_component, scene_capture_component_mesh, 0)
        scene_capture_component:SetVisibility(false)
    end

    if scope_plane_component ~= nil then
        attach(scope_plane_component, weapon_mesh, 2)
        scope_plane_component:K2_SetRelativeRotation(temp_vec3:set(rotation.x + 90, rotation.y, rotation.z), false, reusable_hit_result, false)
        if sniper then
            scope_plane_component:K2_SetRelativeLocation(temp_vec3:set(5.91537, -2.75402, 13.1992), false, reusable_hit_result, false)
            scope_plane_component:SetWorldScale3D(temp_vec3:set(0.033, 0.033, 0.000001))
            if red_dot_plane_component ~= nil then
                attach(red_dot_plane_component, scope_plane_component, 2)
                red_dot_plane_component:K2_SetRelativeLocation(temp_vec3:set(0, 0, 11800), false, reusable_hit_result, false)
                red_dot_plane_component:SetWorldScale3D(temp_vec3:set(0.0018, 0.0018, 0.000001))
                red_dot_plane_component:SetVisibility(false)
            end
        else
            scope_plane_component:K2_SetRelativeLocation(temp_vec3:set(4.1, -12.494, 1.537), false, reusable_hit_result, false)
            scope_plane_component:SetWorldScale3D(temp_vec3:set(0.06, 0.106, 0))
        end
        scope_plane_component:SetVisibility(false)
        log("Scope attached")
    end
end

-- The plugin's HMD anchor (a component on the player that UEVR keeps on the headset, the one head aim uses):
-- the plugin sends its full name before "scopeView" 1. Own anchor on the headset as a fallback.
local function get_hmd_root()
    if plugin_anchor_name ~= nil then
        if not validate_object(plugin_anchor) then
            plugin_anchor = api:find_uobject(plugin_anchor_name)
            if plugin_anchor == nil and scene_component_c ~= nil then
                plugin_anchor = find_object_no_cache(scene_component_c, plugin_anchor_name)
            end
            log("plugin HMD anchor " .. plugin_anchor_name .. (plugin_anchor and " found" or " NOT found"))
        end
        if plugin_anchor ~= nil then return plugin_anchor end
    end
    if validate_object(hmd_root) then return hmd_root end
    hmd_root = nil
    if not validate_object(scope_actor) or scene_component_c == nil then return nil end
    hmd_root = scope_actor:AddComponentByClass(scene_component_c, true, zero_transform, false)
    if hmd_root == nil then return nil end
    pcall(function()
        local st = UEVR_UObjectHook.get_or_add_motion_controller_state(hmd_root)
        st:set_hand(2) -- HMD
        st:set_permanent(true)
    end)
    return hmd_root
end

-- ===================== Sniper scope rig =====================
-- One rig per scope actor, built once and moved between the head (scoped view) and the rifle (not scoped):
-- lens (square plane showing the zoom), round mask (black quads around the lens circle), crosshair lines, red dot,
-- zoom camera. Rig units: centimetres in front of the eyes on the head (lens circle radius R at distance D); on the
-- rifle the whole rig is scaled down to the rifle's scope circle.
local function lens_radius() return hmd_lens_distance * math.tan(math.rad(hmd_lens_angle * 0.5)) end

local function rig_set(comp, loc, rot, scale)
    comp:K2_SetRelativeRotation(temp_vec3:set(rot[1], rot[2], rot[3]), false, reusable_hit_result, false)
    comp:K2_SetRelativeLocation(temp_vec3:set(loc[1], loc[2], loc[3]), false, reusable_hit_result, false)
    if scale then comp:SetRelativeScale3D(temp_vec3:set(scale[1], scale[2], scale[3])) end
end

local function rig_quad(parent, texture, intensity)
    local q = scope_actor:AddComponentByClass(static_mesh_component_c, true, zero_transform, false)
    if q == nil then return nil end
    q:SetStaticMesh(rig_plane_mesh)
    q:SetCollisionEnabled(0)
    pcall(function() q:SetCastShadow(false) end)
    make_material(q, rig_material, texture, intensity)
    q:K2_AttachToComponent(parent, "None", 0, 0, 0, true)
    table.insert(rig_parts, q)
    return q
end

-- outer: how far the black reaches out from the lens circle (rig units)
local function rig_set_mask(outer)
    local R = lens_radius()
    local n = #rig_mask
    if n == 0 then return end
    local tangential = 2 * (R + outer) * math.tan(math.pi / n) * 1.15
    for _, q in ipairs(rig_mask) do
        -- quad: plane pitched to face the eye, its local X = pivot up (radial), Y = tangential
        rig_set(q, { hmd_lens_distance - 0.3, 0, R + outer * 0.5 }, { 90, 0, 0 }, { outer / 100, tangential / 100, 0.000001 })
    end
end

local function ensure_rig(rt)
    if rig ~= nil then return true end
    rig_material = api:find_uobject(emissive_material_name)
    rig_plane_mesh = find_object_no_cache(static_mesh_c, plane_mesh_name) or api:find_uobject(plane_mesh_name)
    if rig_material == nil or rig_plane_mesh == nil or scene_component_c == nil then
        log("Scope rig: material or plane mesh missing")
        return false
    end
    rig_material:set_property("TwoSided", false)
    rig_material:set_property("BlendMode", 0)
    rig_material:set_property("bDisableDepthTest", true)
    rig_material:set_property("MaterialDomain", 0)
    rig_material:set_property("ShadingModel", 0)
    rig = scope_actor:AddComponentByClass(scene_component_c, true, zero_transform, false)
    if rig == nil then return false end
    rig_parts = {}
    rig_mask = {}
    local R = lens_radius()
    local D = hmd_lens_distance
    -- lens
    rig_lens = rig_quad(rig, rt, emissive_material_amplifier)
    if rig_lens == nil then return false end
    rig_set(rig_lens, { D, 0, 0 }, { 90, 0, 0 }, { 2 * R / 100, 2 * R / 100, 0.000001 })
    -- round mask: mask_sides black quads, each on a pivot turned around the view axis
    for i = 0, mask_sides - 1 do
        local pivot = scope_actor:AddComponentByClass(scene_component_c, true, zero_transform, false)
        if pivot ~= nil then
            pivot:K2_AttachToComponent(rig, "None", 0, 0, 0, true)
            rig_set(pivot, { 0, 0, 0 }, { 0, 0, i * 360 / mask_sides }, { 1, 1, 1 })
            local q = rig_quad(pivot, rt, 0.0) -- emissive 0 = black
            if q ~= nil then table.insert(rig_mask, q) end
        end
    end
    rig_set_mask(R)
    -- crosshair: thin black lines across the circle
    local w = 2 * R * reticle_thickness
    local v = rig_quad(rig, rt, 0.0)
    if v then rig_set(v, { D - 0.5, 0, 0 }, { 90, 0, 0 }, { 2 * R / 100, w / 100, 0.000001 }) end
    local h = rig_quad(rig, rt, 0.0)
    if h then rig_set(h, { D - 0.5, 0, 0 }, { 90, 0, 0 }, { w / 100, 2 * R / 100, 0.000001 }) end
    -- red dot in the centre
    if use_red_dot then
        local tex = nil
        for _, name in ipairs(red_dot_texture_names) do
            tex = find_object_no_cache(texture2D_c, name) or api:find_uobject(name)
            if tex then break end
        end
        if tex then
            local d = rig_quad(rig, tex, 0.6)
            local s = 2 * R * red_dot_size
            if d then rig_set(d, { D - 0.7, 0, 0 }, { 90, 0, 0 }, { s / 100, s / 100, 0.000001 }) end
        else
            log("No red dot texture found, scope will have no red dot")
        end
    end
    log("Scope rig built (" .. #rig_parts .. " parts)")
    return true
end

local function rig_place(parent, loc, scale, mask_outer, capture_x)
    rig:K2_AttachToComponent(parent, "None", 0, 0, 0, true)
    rig_set(rig, loc, { 0, 0, 0 }, { scale, scale, scale })
    rig_set_mask(mask_outer)
    -- zoom camera just in front of the lens, rolled like the camera weapon's capture (the plane maps its texture turned)
    scene_capture_component:K2_AttachToComponent(rig, "None", 0, 0, 0, true)
    rig_set(scene_capture_component, { capture_x or (hmd_lens_distance + 5.0), 0, 0 }, { 0, 0, -90 }, nil)
end

local function rig_visible(state)
    for _, c in ipairs(rig_parts) do pcall(function() c:SetVisibility(state) end) end
end

local function attach_scope_to_hmd()
    local root = get_hmd_root()
    if root == nil or rig == nil then
        log("Lens root could not be created")
        return false
    end
    lens_root = root
    -- black reaches far out: the whole view around the lens is black, like the flat game's scope
    rig_place(root, { 0, 0, 0 }, 1.0, 400)
    log("Scope lens in front of the eyes")
    return true
end

-- Not scoped: the rig shrunk into the rifle's scope ring, black only over the lens corners
local function attach_scope_to_rifle(weapon_mesh)
    if rig == nil or weapon_mesh == nil then return end
    local s = rifle_lens_radius / lens_radius()
    -- rig origin behind the lens by the (scaled) lens distance, looking along the mesh forward axis
    local origin_x = rifle_lens_pos[1] - hmd_lens_distance * s
    -- zoom camera at the front of the scope (mesh x 30.7), not inside the scope model
    rig_place(weapon_mesh, { origin_x, rifle_lens_pos[2], rifle_lens_pos[3] }, s, lens_radius() * 0.5, (30.6871 - origin_x) / s)
    log("Scope lens on the rifle")
end

local function switch_scope_state(state)
    -- A hidden scene capture still renders the whole scene into its target every frame: stop it while no scope is
    -- shown, else the frame rate stays down after the sniper rifle or camera has been held once.
    if validate_object(scene_capture_component) then
        scene_capture_component.bCaptureEveryFrame = state
        scene_capture_component.bCaptureOnMovement = state
        scene_capture_component:SetVisibility(state)
    end
    if validate_object(scope_plane_component) then scope_plane_component:SetVisibility(state) end
    if rig ~= nil then rig_visible(state and isSniper) end
end

local function mapRange(value, minSource, maxSource, minTarget, maxTarget)
    return minTarget + ((value - minSource) / (maxSource - minSource)) * (maxTarget - minTarget)
end

static_ready = init_static_objects()

uevr.sdk.callbacks.on_pre_engine_tick(function(engine, delta)
    if not static_ready then
        -- Classes may not be loaded yet (main menu / late injection). Retry.
        static_ready = init_static_objects()
        if not static_ready then return end
    end

    local viewport = engine.GameViewport
    if viewport then
        local world = viewport.World
        if world then
            local level = world.PersistentLevel
            if last_level ~= level then
                log("Level changed, resetting")
                reset_instance_objects()
                previous_weapon_fname = nil
                reset_static_objects()
                static_ready = init_static_objects()
                last_level = level
                if not static_ready then return end
            end
        end
    end

    local weapon_mesh = get_equipped_weapon(api:get_player_controller())
    if weapon_mesh == nil then
        local ok, m = pcall(get_player_weapon_mesh)
        if ok then weapon_mesh = m end
    end
    local current_weapon_fname
    if weapon_mesh ~= nil and weapon_mesh.StaticMesh ~= nil then
        current_weapon_fname = weapon_mesh.StaticMesh:get_fname():to_string()
    else
        weapon_mesh = nil
        current_weapon_fname = unarmed_fname
    end

    if previous_weapon_fname ~= current_weapon_fname or weapon_mesh ~= current_weapon then
        log("New weapon: " .. current_weapon_fname .. " (previous: " .. (previous_weapon_fname or "none") .. ")")
        red_dot_plane_component = destroy_component(red_dot_plane_component)
        scope_plane_component = destroy_component(scope_plane_component)
        current_weapon = weapon_mesh

        isSniper = contains(sniper_fnames, current_weapon_fname)
        local isCamera = contains(camera_fnames, current_weapon_fname)
        local ok = (isSniper or isCamera) and spawn_scope(engine, weapon_mesh, isSniper)
        if ok and isSniper then ok = ensure_rig(get_render_target(engine.GameViewport.World, true)) end
        if ok then
            if isSniper then attach_scope_to_rifle(weapon_mesh) else attach_components_to_weapon(weapon_mesh, false) end
            switch_scope_state(true)
        else
            switch_scope_state(false)
        end
        previous_weapon_fname = current_weapon_fname
        scope_on_hmd = false
    end

    local want_hmd = scope_view and isSniper and rig ~= nil and validate_object(scene_capture_component) ~= nil
    if want_hmd ~= scope_on_hmd then
        if want_hmd then
            want_hmd = attach_scope_to_hmd()
        elseif current_weapon ~= nil then
            if isSniper then attach_scope_to_rifle(current_weapon) else attach_components_to_weapon(current_weapon, false) end
        end
        switch_scope_state(true)
        scope_on_hmd = want_hmd
    end

    if scope_on_hmd then
        hmd_diag_ticks = hmd_diag_ticks + 1
        if hmd_diag_ticks % 120 == 1 and hmd_diag_ticks < 1000 then
            pcall(function()
                local r = lens_root:K2_GetComponentLocation()
                local f = lens_root:GetForwardVector()
                local l = rig_lens:K2_GetComponentLocation()
                local p = rig.AttachParent
                log(string.format("on head: anchor (%.0f %.0f %.0f) fwd (%.2f %.2f %.2f), lens (%.0f %.0f %.0f) parent %s", r.x, r.y, r.z,
                    f.x, f.y, f.z, l.x, l.y, l.z, p and p:get_fname():to_string() or "none"))
            end)
        end
    else
        hmd_diag_ticks = 0
    end

    if validate_object(scene_capture_component) then
        local cam = UEVR_UObjectHook.get_first_object_by_class(cameraManager_c)
        if cam ~= nil then
            local fov = cam.CameraCachePrivate.POV.FOV
            if game_camera_fov ~= nil then fov = game_camera_fov end
            if fov >= 70 then fov = 70 end
            if isSniper and fov < 12 then fov = 12 end
            if fov < 3 then fov = 3 end
            if isSniper and scope_on_hmd then
                -- lens as wide as the game's view at no zoom: 70 degrees of game view fill the lens
                scene_capture_component.FOVAngle = fov * hmd_lens_angle / 70
            elseif isSniper then
                scene_capture_component.FOVAngle = mapRange(fov, 12, 70, 0.75, 2.6)
            else
                scene_capture_component.FOVAngle = mapRange(fov, 3, 70, 3, 50)
            end
            if debugMode or (scope_on_hmd and math.abs(fov - last_logged_fov) > 5) then
                last_logged_fov = fov
                log(string.format("FOV %.1f (from plugin: %s) capture %.2f", fov, tostring(game_camera_fov ~= nil), scene_capture_component.FOVAngle))
            end
        end
    end
end)

uevr.sdk.callbacks.on_lua_event(function(event_name, event_string)
    if event_name == "cameraFov" then
        game_camera_fov = tonumber(event_string)
    elseif event_name == "hmdAnchor" then
        plugin_anchor_name = event_string
        plugin_anchor = nil
    elseif event_name == "scopeView" then
        scope_view = event_string == "1"
        log("scope view " .. event_string .. " (sniper weapon: " .. tostring(isSniper) .. ")")
    end
end)

uevr.sdk.callbacks.on_script_reset(function()
    reset_instance_objects()
    sniperRenderTarget = nil
    cameraRenderTarget = nil
    reset_static_objects()
end)
