#pragma once

struct edict_t;

void ZaeroWeaponFlareGun(edict_t *player);
bool ZaeroMonsterBlinded(const edict_t *monster);
bool ZaeroFleeFlare(edict_t *monster, float distance);
void ZaeroFlareBlend(edict_t *player);
