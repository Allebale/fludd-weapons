// The weapons' own models (made in Blender from simple shapes, low-poly, their light baked into
// their colours as the GameCube's games looked): held in FLUDD's place in first person, and in third
// person FLUDD drawn as the weapon's pack with the weapon on it, through api->models. Each triangle's
// corners: their place (x right, y forward to the muzzle, z up) and colour.
#pragma once
#include "sms_mod.h"

#include <cmath>
#include <algorithm>
#include <cstdlib>
#include <vector>

namespace wmodels {

#include "models/rifle_model.inc"
#include "models/bazooka_model.inc"
#include "models/smg_model.inc"
#include "models/rifle_pack.inc"
#include "models/bazooka_pack.inc"
#include "models/smg_pack.inc"
#include "models/rifle_pack_gun.inc"
#include "models/bazooka_pack_gun.inc"
#include "models/smg_pack_gun.inc"
#include "models/shotgun.inc"
#include "models/shotgun_pump.inc"
#include "models/shotgun_shell.inc"
#include "models/shotgun_pack.inc"
#include "models/shotgun_pack_gun.inc"
#include "models/shotgun_pack_pump.inc"

struct Source {
	const float* pos;
	const unsigned char* col;
	int corners;
};
const int GUNS = 4;
// 0 the rifle, 1 the bazooka, 2 the submachine gun, 3 the shotgun: held, the pack, the pack's gun
const Source kHeld[GUNS] = {{kRiflePos, kRifleCol, kRifleCorners}, {kBazookaPos, kBazookaCol, kBazookaCorners}, {kSmgPos, kSmgCol, kSmgCorners},
                            {kShotgunPos, kShotgunCol, kShotgunCorners}};
const Source kPack[GUNS] = {{kRiflePackPos, kRiflePackCol, kRiflePackCorners},
                         {kBazookaPackPos, kBazookaPackCol, kBazookaPackCorners},
                         {kSmgPackPos, kSmgPackCol, kSmgPackCorners},
                         {kShotgunPackPos, kShotgunPackCol, kShotgunPackCorners}};
const Source kPackGun[GUNS] = {{kRiflePackGunPos, kRiflePackGunCol, kRiflePackGunCorners},
                            {kBazookaPackGunPos, kBazookaPackGunCol, kBazookaPackGunCorners},
                            {kSmgPackGunPos, kSmgPackGunCol, kSmgPackGunCorners},
                            {kShotgunPackGunPos, kShotgunPackGunCol, kShotgunPackGunCorners}};
// the shotgun's pump (held, and the pack's gun's) and its spent shell: drawn moving (tools/shotgun_model.py)
const Source kPump[2] = {{kShotgunPumpPos, kShotgunPumpCol, kShotgunPumpCorners}, {kShotgunPackPumpPos, kShotgunPackPumpCol, kShotgunPackPumpCorners}};
const Source kShell   = {kShotgunShellPos, kShotgunShellCol, kShotgunShellCorners};
const float kPumpBack = 0.30f;                          // how far the pump slides (held units)
const float kPackK = 37.0f, kPackY = 4.0f, kPackZ = 29.5f; // the held gun's units on the pack
const float kHeldMuzzle[GUNS] = {kRifleMuzzle, kBazookaMuzzle, kSmgMuzzle, kShotgunMuzzle}; // their fronts, forward (own units)
const float kHeldScale[GUNS]  = {12.5f, 15.0f, 15.0f, 14.0f};                    // to about 50 and 47 of the game's long
const float kHeldAhead[GUNS]  = {4.0f, 6.0f, 4.0f, 4.0f};                        // the muzzle past the water's start
const float kKickBack[GUNS]   = {6.0f, 9.0f, 3.5f, 9.0f};                        // the pack's gun's kick: back, and its tilt
const float kKickTilt[GUNS]   = {0.25f, 0.2f, 0.12f, 0.3f};
const float* const kPackGunMuzzleAt[GUNS] = {kRiflePackGunMuzzleAt, kBazookaPackGunMuzzleAt, kSmgPackGunMuzzleAt, kShotgunPackGunMuzzleAt}; // (its units)
const float kPivotY = 2.0f, kPivotZ = 21.0f; // where the pack's gun sits on its neck (the pack's units)

inline std::vector<SmsCorner> cornersOf(const Source& s)
{
	std::vector<SmsCorner> c((size_t)s.corners);
	for (int i = 0; i < s.corners; i++) {
		c[i].x = s.pos[i * 3], c[i].y = s.pos[i * 3 + 1], c[i].z = s.pos[i * 3 + 2];
		c[i].r = s.col[i * 4], c[i].g = s.col[i * 4 + 1], c[i].b = s.col[i * 4 + 2], c[i].a = s.col[i * 4 + 3];
	}
	return c;
}
inline std::vector<SmsCorner> smgNoHandleCorners();
inline SmsMesh make(const SmsModelApi* m, SmsMod* mod, const Source& s)
{
	std::vector<SmsCorner> c((size_t)s.corners);
	for (int i = 0; i < s.corners; i++) {
		c[i].x = s.pos[i * 3], c[i].y = s.pos[i * 3 + 1], c[i].z = s.pos[i * 3 + 2];
		c[i].r = s.col[i * 4], c[i].g = s.col[i * 4 + 1], c[i].b = s.col[i * 4 + 2], c[i].a = s.col[i * 4 + 3];
	}
	return m->create(mod, c.data(), s.corners);
}

// the held Submachine gun without its carrying handle (the grey bar on two legs along its top: the red dot
// sight sits there in its place)
inline SmsMesh makeSmgNoHandle(const SmsModelApi* m, SmsMod* mod)
{
	const std::vector<SmsCorner> c = smgNoHandleCorners();
	return m->create(mod, c.data(), (int)c.size());
}
inline std::vector<SmsCorner> smgNoHandleCorners()
{
	const Source& s = kHeld[2];
	std::vector<SmsCorner> c;
	for (int t = 0; t + 2 < s.corners; t += 3) {
		bool handle = std::abs((int)s.col[t * 4] - (int)s.col[t * 4 + 2]) < 20; // grey
		for (int k = 0; k < 3 && handle; k++) {
			const float* p = s.pos + (t + k) * 3;
			handle = std::fabs(p[0]) <= 0.036f && std::fabs(p[1]) <= 0.31f && p[2] >= 0.14f;
		}
		if (handle)
			continue;
		for (int k = 0; k < 3; k++) {
			const int i = t + k;
			SmsCorner q;
			q.x = s.pos[i * 3], q.y = s.pos[i * 3 + 1], q.z = s.pos[i * 3 + 2];
			q.r = s.col[i * 4], q.g = s.col[i * 4 + 1], q.b = s.col[i * 4 + 2], q.a = s.col[i * 4 + 3];
			c.push_back(q);
		}
	}
	return c;
}

// a model's corners with blood over them (Brutal Mario's coat on Mario): `rgba` its colour and how much (alpha);
// thicker in patches (by where each corner is), darker in its shading, its brightest shine kept a little
inline std::vector<SmsCorner> bloodied(std::vector<SmsCorner> c, uint32_t rgba)
{
	const float tr = (float)(rgba >> 24), tg = (float)((rgba >> 16) & 255), tb = (float)((rgba >> 8) & 255), k = (float)(rgba & 255) / 255.0f;
	for (size_t i = 0; i < c.size(); i++) {
		SmsCorner& q = c[i];
		// patches: a coarse wobble over the model (its own units are about a metre's tenth)
		const float n = 0.5f + 0.25f * sinf(q.x * 23.0f + q.y * 7.0f) + 0.25f * sinf(q.z * 19.0f - q.y * 13.0f + q.x * 5.0f);
		const float a = std::min(1.0f, k * (0.55f + 0.7f * n));
		const float l = (0.299f * q.r + 0.587f * q.g + 0.114f * q.b) / 255.0f;
		const float s = std::min(1.0f, std::max(0.12f, l * 1.45f)), hi = std::max(0.0f, l - 0.88f) * 1.6f * 255.0f;
		q.r = (uint8_t)std::min(255.0f, q.r * (1 - a) + (tr * s + hi) * a);
		q.g = (uint8_t)std::min(255.0f, q.g * (1 - a) + (tg * s + hi) * a);
		q.b = (uint8_t)std::min(255.0f, q.b * (1 - a) + (tb * s + hi) * a);
	}
	return c;
}

} // namespace wmodels
