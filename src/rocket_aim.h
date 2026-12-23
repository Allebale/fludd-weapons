// Carried rockets fly to the middle of the screen: the bottle rockets FLUDD takes on its nozzle (Pinna Park's
// coaster, Super Mario Eclipse's Warship Island and Mario's dream) are let go by the game the way the nozzle's model
// happens to point (TNerveRocketFly: its emit matrix, which moves with Mario's animation) and then fall in an arc.
// As one is fired (the game's MSD_SE_PO_PETBOTTLE_FLY at the rocket), the rocket is found by its place, and once
// the game has given it its speed it is turned, at that speed, to pass through what the middle of the screen shows:
// the first actor along the camera's middle line, else the stage there, else far along it; its arc (its own fly
// gravity, actor->gravity) is counted in, as low a one as reaches.
#pragma once
#include <cmath>
#include <cstddef>
#include "sms_mod.h"

namespace rocket_aim {

static const uint32_t kFlySound = 0x0003; // MSD_SE_PO_PETBOTTLE_FLY

struct Aim {
	const SmsApi* api = nullptr;
	SmsObject rocket = 0;
	SmsVec3 at = {0, 0, 0};
	int wait = 0;           // ticks left to see it start
	bool found = false;

	bool ready() const
	{
		return api && SMS_API_HAS(api, actor) && api->actor && api->actor->size >= offsetof(SmsActorApi, gravity) + sizeof(void*) &&
		       api->actor->near && api->actor->velocity && api->actor->set_velocity && api->actor->gravity && api->camera && api->camera->get;
	}
	// the game's fly sound: the rocket is where it plays
	void onSound(const SmsEvSound& e)
	{
		if (e.id != kFlySound || !e.has_position || !ready())
			return;
		at = e.position, wait = 6, found = false, rocket = 0;
		SmsObject near[16];
		const int n = api->actor->near(&at, 160.0f, 0, near, 16);
		float best = 1e30f;
		for (int i = 0; i < n && i < 16; i++) {
			SmsVec3 v;
			if (!api->actor->velocity(near[i], &v))
				continue;
			float d = dist2(where(near[i]), at);
			if (d < best)
				best = d, rocket = near[i];
		}
	}
	// each tick: the rocket given its speed by the game is turned to the middle of the screen
	void tick(const SmsVec3& mario)
	{
		if (wait <= 0 || !ready())
			return;
		wait--;
		if (!rocket)
			return;
		SmsVec3 v;
		if (!api->actor->velocity(rocket, &v))
			return;
		const float speed = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
		if (speed < 1.0f)
			return; // not off yet
		wait = 0;
		SmsVec3 from = where(rocket), to;
		if (!target(from, mario, to))
			return;
		SmsVec3 out;
		if (!launch(from, to, speed, api->actor->gravity(rocket), out))
			return;
		api->actor->set_velocity(rocket, &out);
		if (api->actor->set_yaw)
			api->actor->set_yaw(rocket, std::atan2(out.x, out.z) * 57.29578f);
	}

	static float dist2(const SmsVec3& a, const SmsVec3& b)
	{
		const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
		return x * x + y * y + z * z;
	}
	SmsVec3 where(SmsObject o) const
	{
		SmsVec3 p = {0, 0, 0};
		if (api->game && api->game->object_position)
			api->game->object_position(o, &p);
		return p;
	}
	// what the middle of the screen shows: the first actor along the camera's middle line (not the rocket, nothing
	// at Mario), else the stage, else 20,000 along it
	bool target(const SmsVec3& from, const SmsVec3& mario, SmsVec3& out) const
	{
		SmsCamera c = SmsCamera();
		c.size = sizeof c;
		if (!api->camera->get(&c) || !c.valid)
			return false;
		SmsVec3 d = {c.target.x - c.position.x, c.target.y - c.position.y, c.target.z - c.position.z};
		const float len = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
		if (len < 1e-3f)
			return false;
		d.x /= len, d.y /= len, d.z /= len;
		float reach = 20000.0f;
		const SmsVec3 end = {c.position.x + d.x * reach, c.position.y + d.y * reach, c.position.z + d.z * reach};
		SmsVec3 hit;
		if (api->game && api->game->ray && api->game->ray(&c.position, &end, &hit))
			reach = std::sqrt(dist2(hit, c.position));
		// (from the rocket's distance on: what is nearer the camera than the rocket is no aim)
		const float start = std::fmax(0.0f, (from.x - c.position.x) * d.x + (from.y - c.position.y) * d.y + (from.z - c.position.z) * d.z) + 150.0f;
		for (float s = start; s < reach; s += 200.0f) {
			const SmsVec3 p = {c.position.x + d.x * s, c.position.y + d.y * s, c.position.z + d.z * s};
			SmsObject near[8];
			const int n = api->actor->near(&p, 220.0f, 0, near, 8);
			bool any = false;
			for (int i = 0; i < n && i < 8 && !any; i++)
				any = near[i] != rocket && dist2(where(near[i]), mario) > 200.0f * 200.0f;
			if (any) {
				reach = s;
				break;
			}
		}
		out.x = c.position.x + d.x * reach, out.y = c.position.y + d.y * reach, out.z = c.position.z + d.z * reach;
		return true;
	}
	// the velocity at `speed` that takes it from `a` through `b` falling `g` more each tick: the low arc (faster
	// than `speed` only when that could never reach it)
	static bool launch(const SmsVec3& a, const SmsVec3& b, float speed, float g, SmsVec3& out)
	{
		const float dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
		const float flat = std::sqrt(dx * dx + dz * dz);
		const float all = std::sqrt(flat * flat + dy * dy);
		if (all < 1.0f)
			return false;
		float up = dy / all, across = flat / all; // straight at it
		if (g > 1e-5f && flat > 1.0f) {
			// too slow to get there at all: as fast as it must be (a little more), so it still does
			const float least = std::sqrt(g * (dy + all)) * 1.05f;
			if (speed < least)
				speed = least;
			const float s2 = speed * speed, k = s2 * s2 - g * (g * flat * flat + 2 * dy * s2);
			if (k >= 0) {
				const float t = (s2 - std::sqrt(k)) / (g * flat); // tan of the low arc's angle
				across = 1.0f / std::sqrt(1 + t * t), up = t * across;
			}
		}
		const float hx = flat > 1e-3f ? dx / flat : 0, hz = flat > 1e-3f ? dz / flat : 0;
		out.x = hx * across * speed, out.y = up * speed, out.z = hz * across * speed;
		return true;
	}
};

} // namespace rocket_aim
