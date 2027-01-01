#include "g_local.h"
#include "zaero_entities.h"

// Based on Team Evolve / Yamagi Zaero, src/zaero/item.c.
// The original visual animations step at 10 Hz.

TOUCH(zaero_crate_touch)(edict_t *self, edict_t *other, const trace_t &, bool other_touching_self) -> void
{
	if (!other_touching_self || !other->client || other->groundentity == self)
		return;

	const auto direction = self->s.origin - other->s.origin;
	const float mass_ratio = static_cast<float>(other->mass) / self->mass;
	M_walkmove(self, vectoyaw(direction), 20 * mass_ratio * gi.frame_time_s);
}

THINK(zaero_crate_drop)(edict_t *self) -> void
{
	M_droptofloor(self);
}

static void SpawnPushableProp(edict_t *self, const char *model, float radius, float height)
{
	self->model = model;
	self->s.modelindex = gi.modelindex(model);
	self->mins = { -radius, -radius, 0 };
	self->maxs = { radius, radius, height };
	self->solid = SOLID_BBOX;
	self->movetype = MOVETYPE_STEP;

	if (self->mass <= 0)
		self->mass = 400;

	self->touch = zaero_crate_touch;
	self->think = zaero_crate_drop;
	self->nextthink = level.time + 200_ms;
	gi.linkentity(self);
}

void SP_misc_crate(edict_t *self)
{
	SpawnPushableProp(self, "models/objects/crate/crate64.md2", 32, 64);
}

void SP_misc_crate_medium(edict_t *self)
{
	SpawnPushableProp(self, "models/objects/crate/crate48.md2", 24, 48);
}

void SP_misc_crate_small(edict_t *self)
{
	SpawnPushableProp(self, "models/objects/crate/crate32.md2", 16, 32);
}

void SP_misc_seat(edict_t *self)
{
	SpawnPushableProp(self, "models/objects/seat/tris.md2", 16, 40);
}

USE(zaero_camera_toggle)(edict_t *self, edict_t *, edict_t *) -> void
{
	self->count = !self->count;
}

THINK(zaero_camera_think)(edict_t *self) -> void
{
	if (self->count)
		self->s.frame = (self->s.frame + 1) % 60;

	if (level.time >= self->timestamp)
	{
		self->s.effects &= ~EF_COLOR_SHELL;
		self->s.renderfx &= ~RF_SHELL_GREEN;
	}

	self->nextthink = level.time + 10_hz;
}

PAIN(zaero_camera_pain)(edict_t *self, edict_t *, float, int, const mod_t &) -> void
{
	self->timestamp = level.time + 200_ms;
	self->s.effects |= EF_COLOR_SHELL;
	self->s.renderfx |= RF_SHELL_GREEN;
}

void SP_misc_securitycamera(edict_t *self)
{
	self->model = "models/objects/camera/tris.md2";
	self->s.modelindex = gi.modelindex(self->model);
	self->mins = { -16, -16, -32 };
	self->maxs = { 16, 16, 0 };
	self->solid = SOLID_BBOX;
	self->movetype = MOVETYPE_NONE;
	self->s.angles = { 0, self->move_angles[YAW], 0 };
	vec3_t forward;
	AngleVectors(self->s.angles, forward, nullptr, nullptr);
	self->move_origin = self->s.origin + forward * 8 + vec3_t { 0, 0, -32 };

	if (self->targetname)
		self->use = zaero_camera_toggle;
	self->count = !self->targetname;
	self->think = zaero_camera_think;
	self->nextthink = level.time + 10_hz;
	self->health = 1;
	self->takedamage = true;
	self->flags |= FL_IMMORTAL;
	self->pain = zaero_camera_pain;
	gi.linkentity(self);
}
