#include "g_local.h"
#include "zaero_visor.h"

// Based on Team Evolve / Yamagi Zaero, src/zaero/item.c and src/player/view.c.

constexpr auto visor_full_charge = 30_sec;
constexpr auto visor_prediction_flags = PMF_NO_POSITIONAL_PREDICTION | PMF_NO_ANGULAR_PREDICTION;

static bool IsActiveCamera(const edict_t &ent)
{
	return ent.inuse && ent.classname && !Q_strcasecmp(ent.classname, "misc_securitycamera") && ent.count;
}

static edict_t *NextCamera(const edict_t *current)
{
	edict_t *first = nullptr;
	for (int i = 1; i < globals.num_edicts; ++i)
	{
		auto &ent = g_edicts[i];
		if (!IsActiveCamera(ent))
			continue;
		if (!current || &ent > current)
			return &ent;
		if (!first)
			first = &ent;
	}
	return first;
}

bool ZaeroPickupVisor(edict_t *item, edict_t *player)
{
	auto &pers = player->client->pers;
	if (pers.zaero_visor_charge >= visor_full_charge)
		return false;

	if (item->spawnflags.has(SPAWNFLAG_ITEM_DROPPED))
	{
		if (item->count <= 0)
			return false;
		pers.zaero_visor_charge = min(visor_full_charge, pers.zaero_visor_charge + gtime_t::from_ms(item->count));
	}
	else
	{
		pers.zaero_visor_charge = visor_full_charge;
		if (deathmatch->integer)
			SetRespawn(item, visor_full_charge);
	}
	pers.inventory[IT_ZAERO_VISOR] = 1;
	return true;
}

void ZaeroUseVisor(edict_t *player, gitem_t *)
{
	auto &client = *player->client;
	if (level.intermissiontime || client.awaiting_respawn || client.resp.spectator ||
		client.chase_target || client.pers.zaero_visor_charge <= 0_ms)
		return;

	edict_t *camera = NextCamera(client.zaero_visor_camera);
	if (!camera)
	{
		gi.LocCenter_Print(player, "No cameras are available");
		return;
	}
	if (camera == client.zaero_visor_camera)
		return;

	if (!client.zaero_visor_camera)
	{
		client.zaero_visor_updated = level.time;
		client.zaero_visor_buttons = client.buttons;
		client.buttons = client.oldbuttons = client.latched_buttons = BUTTON_NONE;
	}
	client.zaero_visor_camera = camera;
	gi.sound(player, CHAN_AUTO, gi.soundindex("items/visor/act.wav"), 1, ATTN_NORM, 0);
	gi.LocCenter_Print(player, "Tracking {} ({} s)", camera->message ? camera->message : "camera",
		(client.pers.zaero_visor_charge.milliseconds() + 999) / 1000);
}

void ZaeroStopVisor(edict_t *player, bool play_sound)
{
	if (!player->client || !player->client->zaero_visor_camera)
		return;

	auto &client = *player->client;
	client.zaero_visor_camera = nullptr;
	client.ps.pmove.pm_flags &= ~visor_prediction_flags;
	client.ps.pmove.origin = player->s.origin;
	client.ps.pmove.velocity = player->velocity;
	client.ps.pmove.viewheight = player->viewheight;
	client.ps.viewangles = client.v_angle;

	if (player->health > 0 && !player->deadflag && !level.intermissiontime && client.pers.weapon)
		client.ps.gunindex = gi.modelindex(client.pers.weapon->view_model);
	if (play_sound)
		gi.sound(player, CHAN_AUTO, gi.soundindex("items/visor/deact.wav"), 1, ATTN_NORM, 0);
}

void ZaeroDropVisor(edict_t *player, gitem_t *item)
{
	ZaeroStopVisor(player);
	auto &pers = player->client->pers;
	auto *dropped = Drop_Item(player, item);
	dropped->spawnflags |= SPAWNFLAG_ITEM_DROPPED_PLAYER;
	dropped->svflags &= ~SVF_INSTANCED;
	dropped->count = pers.zaero_visor_charge.milliseconds();
	pers.zaero_visor_charge = 0_ms;
	pers.inventory[IT_ZAERO_VISOR] = 0;
	ValidateSelectedItem(player);
}

bool ZaeroVisorInput(edict_t *player, const usercmd_t &input)
{
	auto &client = *player->client;
	if (!client.zaero_visor_camera)
		return false;

	const auto pressed = input.buttons & ~client.zaero_visor_buttons;
	client.zaero_visor_buttons = input.buttons;
	client.buttons = client.oldbuttons = client.latched_buttons = BUTTON_NONE;
	if (pressed & (BUTTON_ATTACK | BUTTON_JUMP))
		ZaeroStopVisor(player);
	return true;
}

void ZaeroUpdateVisor(edict_t *player)
{
	auto &client = *player->client;
	if (!client.zaero_visor_camera)
		return;

	auto &charge = client.pers.zaero_visor_charge;
	charge = max(0_ms, charge - (level.time - client.zaero_visor_updated));
	client.zaero_visor_updated = level.time;
	if (!charge)
	{
		client.pers.inventory[IT_ZAERO_VISOR] = 0;
		ValidateSelectedItem(player);
	}
	if (!charge || !IsActiveCamera(*client.zaero_visor_camera) ||
		player->deadflag || player->health <= 0 || level.intermissiontime || client.awaiting_respawn)
		ZaeroStopVisor(player);
}

void ZaeroVisorView(edict_t *player)
{
	auto &client = *player->client;
	const auto *camera = client.zaero_visor_camera;
	if (!camera)
		return;

	auto &ps = client.ps;
	ps.pmove.pm_type = PM_FREEZE;
	ps.pmove.pm_flags |= visor_prediction_flags;
	ps.pmove.origin = camera->move_origin;
	ps.pmove.velocity = {};
	ps.pmove.viewheight = 0;
	ps.viewangles = camera->move_angles;
	ps.viewangles[YAW] += sinf(level.time.seconds() * (2 * PIf / 6.4f)) * 15.f;
	ps.viewoffset = {};
	ps.kick_angles = {};
	ps.gunindex = 0;
	ps.stats[STAT_LAYOUTS] |= LAYOUTS_HIDE_CROSSHAIR;
}
