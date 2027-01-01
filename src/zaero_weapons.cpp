#include "g_local.h"
#include "zaero_weapons.h"

// Based on Team Evolve / Yamagi Zaero, src/zaero/weapon.c.
constexpr float flare_radius = 256.f;
constexpr float flare_speed = 600.f;
constexpr auto player_flash_cap = 2500_ms;

bool ZaeroMonsterBlinded(const edict_t *monster)
{
	return (monster->svflags & SVF_MONSTER) && monster->zaero_flash_until > level.time;
}

bool ZaeroFleeFlare(edict_t *monster, float distance)
{
	if (!ZaeroMonsterBlinded(monster))
		return false;

	vec3_t away = monster->s.origin - monster->zaero_flash_origin;
	away.z = 0;
	if (away.lengthSquared())
		monster->ideal_yaw = vectoyaw(away);
	M_ChangeYaw(monster);
	M_walkmove(monster, monster->s.angles[YAW], distance);
	return true;
}

void ZaeroFlareBlend(edict_t *player)
{
	if (player->health > 0 && player->zaero_flash_until > level.time)
	{
		const float alpha = (player->zaero_flash_until - level.time).seconds() / 3.f;
		G_AddBlend(1.f, 1.f, 1.f, alpha, player->client->ps.screen_blend);
	}
}

static void FlashNearby(edict_t *flare)
{
	for (edict_t *target = nullptr; (target = findradius(target, flare->s.origin, flare_radius));)
	{
		if ((!target->client && !(target->svflags & SVF_MONSTER)) || target->health <= 0 ||
			target->deadflag || !visible(flare, target))
			continue;

		vec3_t direction = flare->s.origin - target->s.origin;
		const float distance = direction.normalize();
		vec3_t forward;
		AngleVectors(target->client ? target->client->v_angle : target->s.angles, forward, nullptr, nullptr);
		const float exposure = clamp(1.f - distance / flare_radius, 0.f, 1.f) *
			max(0.f, forward.dot(direction));
		if (exposure <= 0)
			continue;

		if (target->client)
		{
			const auto ends = max(level.time, target->zaero_flash_until) + player_flash_cap * exposure;
			target->zaero_flash_until = min(level.time + player_flash_cap, ends);
			continue;
		}

		if (target->classname && !Q_strcasecmp(target->classname, "monster_zboss"))
			continue;

		const auto ends = level.time + 15_sec * exposure;
		if (ends > target->zaero_flash_until)
		{
			target->zaero_flash_until = ends;
			target->zaero_flash_origin = flare->s.origin;
		}
		if (!target->enemy && !(target->monsterinfo.aiflags & AI_GOOD_GUY) &&
			flare->owner && flare->owner->inuse && flare->owner->client && flare->owner->health > 0)
		{
			target->enemy = flare->owner;
			FoundTarget(target);
		}
	}
}

THINK(zaero_flare_burn)(edict_t *self) -> void
{
	if (level.time >= self->timestamp)
	{
		self->s.effects &= ~EF_ROCKET;
		self->s.frame = 0;
		self->s.sound = 0;
		self->think = G_FreeEdict;
		self->nextthink = level.time + 4_sec;
		return;
	}

	if (++self->s.frame > 14)
		self->s.frame = 5;
	self->s.sound = gi.soundindex("weapons/flare/flarehis.wav");
	self->s.loop_attenuation = ATTN_NORM;
	FlashNearby(self);
	self->nextthink = level.time + 10_hz;
}

static void FireFlare(edict_t *player)
{
	vec3_t start, direction;
	P_ProjectSource(player, player->client->v_angle, { 8, 8, -8 }, start, direction);

	auto *flare = G_Spawn();
	flare->classname = "zaero_flare";
	flare->s.origin = start;
	flare->s.angles = vectoangles(direction);
	vec3_t up;
	AngleVectors(flare->s.angles, nullptr, nullptr, up);
	flare->velocity = direction * flare_speed + up * (200.f + 10.f * crandom());
	flare->movetype = MOVETYPE_BOUNCE;
	flare->clipmask = MASK_PROJECTILE;
	if (!G_ShouldPlayersCollide(true))
		flare->clipmask &= ~CONTENTS_PLAYER;
	flare->svflags |= SVF_PROJECTILE;
	flare->flags |= FL_DODGE;
	flare->solid = SOLID_BBOX;
	flare->mins = { -4, -4, -4 };
	flare->maxs = { 4, 4, 4 };
	flare->s.effects = EF_ROCKET;
	flare->s.modelindex = gi.modelindex("models/objects/flare/tris.md2");
	flare->owner = player;
	flare->timestamp = level.time + 13_sec;
	flare->think = zaero_flare_burn;
	flare->nextthink = level.time + 1_sec;
	gi.linkentity(flare);

	++player->client->ps.gunframe;
	gi.sound(player, CHAN_VOICE, gi.soundindex("weapons/flare/shoot.wav"),
		is_silenced ? 0.4f : 1.f, ATTN_NORM, 0);
	PlayerNoise(player, start, PNOISE_WEAPON);
	G_RemoveAmmo(player);
}

void ZaeroWeaponFlareGun(edict_t *player)
{
	constexpr int pause_frames[] = { 15, 25, 35, 0 };
	constexpr int fire_frames[] = { 8, 0 };
	Weapon_Generic(player, 5, 14, 44, 48, pause_frames, fire_frames, FireFlare);
}
