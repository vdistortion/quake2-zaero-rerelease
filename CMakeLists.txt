cmake_minimum_required(VERSION 3.24)
project(quake2-zaero-rerelease LANGUAGES CXX)

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Quake II Enhanced requires a Windows x64 target.")
endif()

include(FetchContent)
FetchContent_Declare(quake2_sdk
    GIT_REPOSITORY https://github.com/id-Software/quake2-rerelease-dll.git
    GIT_TAG 8dc1fc9794c01ece06881e703851b768fb3994de
    SOURCE_SUBDIR rerelease
)
FetchContent_Declare(jsoncpp
    GIT_REPOSITORY https://github.com/open-source-parsers/jsoncpp.git
    GIT_TAG 89e2973c754a9c02a49974d839779b151e95afd6
    SOURCE_SUBDIR unused
)
FetchContent_Declare(fmt9
    GIT_REPOSITORY https://github.com/fmtlib/fmt.git
    GIT_TAG a33701196adfad74917046096bf5a2aa0ab0bb50
    SOURCE_SUBDIR unused
)
FetchContent_MakeAvailable(quake2_sdk jsoncpp fmt9)

set(sdk_upstream "${quake2_sdk_SOURCE_DIR}/rerelease")
option(ZAERO_FULL "Build the complete Team Evolve game with the Enhanced interface" ON)
if(ZAERO_FULL)
    include(full.cmake)
    return()
endif()
set(sdk "${CMAKE_CURRENT_BINARY_DIR}/sdk")
file(GLOB_RECURSE sdk_files RELATIVE "${sdk_upstream}"
    "${sdk_upstream}/*.h" "${sdk_upstream}/*.cpp"
)
foreach(source IN LISTS sdk_files)
    if(source MATCHES "\\.cpp$")
        list(APPEND sdk_sources "${sdk}/${source}")
    endif()
    if(source MATCHES "^(g_spawn|g_items|g_save|p_client|p_view|g_cmds|g_ai|p_hud|cg_main)\\.cpp$"
       OR source MATCHES "^(g_local|bg_local)\\.h$")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${sdk_upstream}/${source}")
    else()
        configure_file("${sdk_upstream}/${source}" "${sdk}/${source}" COPYONLY)
    endif()
endforeach()

# Extend the pinned SDK in the build tree without modifying the downloaded tree.
function(edit_sdk_source variable from to)
    string(FIND "${${variable}}" "${from}" position)
    if(position EQUAL -1)
        message(FATAL_ERROR "Expected text missing from the pinned SDK: ${from}")
    endif()
    string(REPLACE "${from}" "${to}" edited "${${variable}}")
    set("${variable}" "${edited}" PARENT_SCOPE)
endfunction()

file(READ "${sdk_upstream}/g_spawn.cpp" spawn_source)
set(spawn_anchor "\t{ \"misc_explobox\", SP_misc_explobox },")
string(PREPEND spawn_source "#include \"zaero_entities.h\"\n#include \"zaero_visor.h\"\n")
edit_sdk_source(spawn_source "\tSaveClientData();"
    [=[	for (uint32_t slot = 1; slot <= game.maxclients; ++slot)
		ZaeroStopVisor(&g_edicts[slot], false);

	SaveClientData();]=])
edit_sdk_source(spawn_source "${spawn_anchor}"
    "${spawn_anchor}
	{ \"misc_crate\", SP_misc_crate },
	{ \"misc_crate_medium\", SP_misc_crate_medium },
	{ \"misc_crate_small\", SP_misc_crate_small },
	{ \"misc_seat\", SP_misc_seat },
	{ \"misc_securitycamera\", SP_misc_securitycamera },"
)
edit_sdk_source(spawn_source "char  keyname[256];" [=[char  keyname[256];
	vec3_t camera_angles;
	bool has_camera_angles = false;]=]
)
edit_sdk_source(spawn_source "ED_ParseField(keyname, com_token, ent);"
    [=[if (!Q_strcasecmp(keyname, "mangle"))
		{
			camera_angles = type_loaders_t::load<vec3_t>(com_token);
			has_camera_angles = true;
		}
		ED_ParseField(keyname, com_token, ent);]=]
)
edit_sdk_source(spawn_source "\n\tif (!init)\n\t\tmemset(ent, 0, sizeof(*ent));"
    "\n\tif (has_camera_angles && ent->classname && !Q_strcasecmp(ent->classname, \"misc_securitycamera\"))
		ent->move_angles = camera_angles;

	if (!init)
		memset(ent, 0, sizeof(*ent));"
)
file(CONFIGURE OUTPUT "${sdk}/g_spawn.cpp" CONTENT "${spawn_source}" @ONLY)

file(READ "${sdk_upstream}/g_local.h" local_header)
edit_sdk_source(local_header "\tIT_ITEM_COMPASS,"
    [=[	IT_ITEM_COMPASS,
	IT_ZAERO_KEY_CLEARANCE_PASS,
	IT_ZAERO_VISOR,
	IT_ZAERO_AMMO_FLARES,
	IT_ZAERO_WEAPON_FLAREGUN,]=])
edit_sdk_source(local_header "\tint32_t spawn_count; // [Paril-KEX] used to differentiate different entities that may be in the same slot"
    [=[	gtime_t zaero_flash_until;
	vec3_t zaero_flash_origin;

	int32_t spawn_count; // [Paril-KEX] used to differentiate different entities that may be in the same slot]=])
edit_sdk_source(local_header "\tstd::array<int32_t, IT_TOTAL>\t  inventory;"
    "\tstd::array<int32_t, IT_TOTAL>\t  inventory;\n\tgtime_t zaero_visor_charge;")
edit_sdk_source(local_header "\tclient_persistant_t pers;"
    [=[	client_persistant_t pers;
	edict_t *zaero_visor_camera;
	gtime_t zaero_visor_updated;
	button_t zaero_visor_buttons;]=])
file(CONFIGURE OUTPUT "${sdk}/g_local.h" CONTENT "${local_header}" @ONLY)

file(READ "${sdk_upstream}/bg_local.h" shared_header)
edit_sdk_source(shared_header "    AMMO_MAX" "\tAMMO_ZAERO_FLARES,\n\tAMMO_MAX")
edit_sdk_source(shared_header "NUM_BITS_FOR_AMMO * AMMO_MAX"
    "NUM_BITS_FOR_AMMO * AMMO_ZAERO_FLARES")
edit_sdk_source(shared_header "\tSTAT_ACTIVE_WEAPON,"
    "\tSTAT_ACTIVE_WEAPON,\n\tSTAT_ZAERO_FLARE_AMMO,")
file(CONFIGURE OUTPUT "${sdk}/bg_local.h" CONTENT "${shared_header}" @ONLY)

file(READ "${sdk_upstream}/g_items.cpp" items_source)
string(PREPEND items_source "#include \"zaero_visor.h\"\n#include \"zaero_weapons.h\"\n")
edit_sdk_source(items_source "\treturn G_AddAmmoAndCap(ent, item->id, ent->client->pers.max_ammo[item->tag], count);"
    [=[	const int max_ammo = item->id == IT_ZAERO_AMMO_FLARES ? 30 : ent->client->pers.max_ammo[item->tag];
	return G_AddAmmoAndCap(ent, item->id, max_ammo, count);]=])
edit_sdk_source(items_source "\t\titemlist[i].ammo_wheel_index = cs_index;"
    [=[		// The mod's ammo is appended to the stock wheel slots.
		if (i == IT_ZAERO_AMMO_FLARES && cs_index != AMMO_ZAERO_FLARES)
			gi.Com_Error("unexpected flare ammo wheel index");
		itemlist[i].ammo_wheel_index = cs_index;]=])
edit_sdk_source(items_source "\n\t\t/* sort_id */ -2\n\t}\n};"
    "\n\t\t/* sort_id */ -2\n\t},\n#include \"zaero_items.inc\"\n};")
file(CONFIGURE OUTPUT "${sdk}/g_items.cpp" CONTENT "${items_source}" @ONLY)

file(READ "${sdk_upstream}/g_save.cpp" save_source)
edit_sdk_source(save_source "\tFIELD_SIMPLE(inventory, ST_INVENTORY),"
    "\tFIELD_SIMPLE(inventory, ST_INVENTORY),\n\tFIELD_AUTO(zaero_visor_charge),")
edit_sdk_source(save_source "\tFIELD_STRUCT(pers, client_persistant_t),"
    [=[	FIELD_STRUCT(pers, client_persistant_t),
	FIELD_AUTO(zaero_visor_camera),
	FIELD_AUTO(zaero_visor_updated),
	FIELD_AUTO(zaero_visor_buttons),]=])
edit_sdk_source(save_source "\tFIELD_AUTO(spawn_count),"
    "\tFIELD_AUTO(spawn_count),\n\tFIELD_AUTO(zaero_flash_until),\n\tFIELD_AUTO(zaero_flash_origin),")
file(CONFIGURE OUTPUT "${sdk}/g_save.cpp" CONTENT "${save_source}" @ONLY)

file(READ "${sdk_upstream}/p_client.cpp" client_source)
string(PREPEND client_source "#include \"zaero_visor.h\"\n")
edit_sdk_source(client_source "\tclient->cmd = *ucmd;"
    "\tclient->cmd = *ucmd;\n\n\tif (ZaeroVisorInput(ent, *ucmd))\n\t\treturn;")
file(CONFIGURE OUTPUT "${sdk}/p_client.cpp" CONTENT "${client_source}" @ONLY)

file(READ "${sdk_upstream}/p_view.cpp" view_source)
string(PREPEND view_source "#include \"zaero_visor.h\"\n#include \"zaero_weapons.h\"\n")
edit_sdk_source(view_source "\tSV_CalcBlend(ent);"
    "\tSV_CalcBlend(ent);\n\tZaeroFlareBlend(ent);")
edit_sdk_source(view_source "\tfloat bobtime, bobtime_run;"
    "\tZaeroUpdateVisor(ent);\n\n\tfloat bobtime, bobtime_run;")
edit_sdk_source(view_source "\tCompass_Update(ent, false);"
    "\tCompass_Update(ent, false);\n\tZaeroVisorView(ent);")
file(CONFIGURE OUTPUT "${sdk}/p_view.cpp" CONTENT "${view_source}" @ONLY)

file(READ "${sdk_upstream}/g_cmds.cpp" commands_source)
string(PREPEND commands_source "#include \"zaero_visor.h\"\n")
edit_sdk_source(commands_source "void Cmd_PutAway_f(edict_t *ent)\n{"
    "void Cmd_PutAway_f(edict_t *ent)\n{\n\tZaeroStopVisor(ent);")
file(CONFIGURE OUTPUT "${sdk}/g_cmds.cpp" CONTENT "${commands_source}" @ONLY)

file(READ "${sdk_upstream}/g_ai.cpp" ai_source)
string(PREPEND ai_source "#include \"zaero_weapons.h\"\n")
edit_sdk_source(ai_source "bool visible(edict_t *self, edict_t *other, bool through_glass)\n{"
    "bool visible(edict_t *self, edict_t *other, bool through_glass)\n{\n    if (ZaeroMonsterBlinded(self))\n        return false;\n")
edit_sdk_source(ai_source "bool ai_checkattack(edict_t *self, float dist)\n{"
    "bool ai_checkattack(edict_t *self, float dist)\n{\n    if (ZaeroMonsterBlinded(self))\n        return false;\n")
edit_sdk_source(ai_source "void ai_run(edict_t *self, float dist)\n{"
    "void ai_run(edict_t *self, float dist)\n{\n    if (ZaeroFleeFlare(self, dist))\n        return;\n")
file(CONFIGURE OUTPUT "${sdk}/g_ai.cpp" CONTENT "${ai_source}" @ONLY)

file(READ "${sdk_upstream}/p_hud.cpp" hud_source)
edit_sdk_source(hud_source "ammoIndex < AMMO_MAX" "ammoIndex < AMMO_ZAERO_FLARES")
edit_sdk_source(hud_source "\t// armor\n"
    [=[	ent->client->ps.stats[STAT_ZAERO_FLARE_AMMO] =
		G_CheckInfiniteAmmo(GetItemByIndex(IT_ZAERO_AMMO_FLARES)) ? AMMO_VALUE_INFINITE :
		clamp(ent->client->pers.inventory[IT_ZAERO_AMMO_FLARES], 0, AMMO_VALUE_INFINITE - 1);

	// armor
]=])
file(CONFIGURE OUTPUT "${sdk}/p_hud.cpp" CONTENT "${hud_source}" @ONLY)

file(READ "${sdk_upstream}/cg_main.cpp" cgame_source)
edit_sdk_source(cgame_source "uint16_t ammo = G_GetAmmoStat((uint16_t *) &ps->stats[STAT_AMMO_INFO_START], ammo_id);"
    [=[	if (ammo_id < 0 || ammo_id > AMMO_ZAERO_FLARES)
		return -1;

	uint16_t ammo = ammo_id == AMMO_ZAERO_FLARES ? ps->stats[STAT_ZAERO_FLARE_AMMO] :
		G_GetAmmoStat((uint16_t *) &ps->stats[STAT_AMMO_INFO_START], ammo_id);]=])
file(CONFIGURE OUTPUT "${sdk}/cg_main.cpp" CONTENT "${cgame_source}" @ONLY)

add_library(game_x64 SHARED ${sdk_sources}
    src/zaero_entities.cpp
    src/zaero_visor.cpp
    src/zaero_weapons.cpp
    "${jsoncpp_SOURCE_DIR}/src/lib_json/json_reader.cpp"
    "${jsoncpp_SOURCE_DIR}/src/lib_json/json_value.cpp"
    "${jsoncpp_SOURCE_DIR}/src/lib_json/json_writer.cpp"
    "${fmt9_SOURCE_DIR}/src/format.cc"
)
set_target_properties(game_x64 PROPERTIES
    PREFIX "" CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES
)
target_compile_definitions(game_x64 PRIVATE
    KEX_Q2_GAME KEX_Q2GAME_EXPORTS KEX_Q2GAME_DYNAMIC NO_FMT_SOURCE
    _CRT_SECURE_NO_WARNINGS NOMINMAX
)
target_include_directories(game_x64 PRIVATE
    "${sdk}" "${CMAKE_CURRENT_SOURCE_DIR}/src" "${jsoncpp_SOURCE_DIR}/include"
    "${fmt9_SOURCE_DIR}/include"
)
if(MSVC)
    target_compile_options(game_x64 PRIVATE /bigobj /Zc:__cplusplus)
elseif(MINGW AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(game_x64 PRIVATE -fms-extensions)
    target_link_options(game_x64 PRIVATE -static)
endif()

install(TARGETS game_x64 RUNTIME DESTINATION .)
