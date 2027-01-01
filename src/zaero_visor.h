#pragma once

struct edict_t;
struct gitem_t;
struct usercmd_t;

bool ZaeroPickupVisor(edict_t *item, edict_t *player);
void ZaeroUseVisor(edict_t *player, gitem_t *item);
void ZaeroDropVisor(edict_t *player, gitem_t *item);
void ZaeroStopVisor(edict_t *player, bool play_sound = true);
bool ZaeroVisorInput(edict_t *player, const usercmd_t &input);
void ZaeroUpdateVisor(edict_t *player);
void ZaeroVisorView(edict_t *player);
