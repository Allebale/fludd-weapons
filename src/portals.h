// The Portal gun (Allebale, Dec 25): R fires a portal onto the wall, floor or ceiling aimed at, blue and
// orange in turn (D-pad up: the other colour next; held: both closed). Mario going into one comes out of the
// other, his speed turned with him (into a floor portal from high up: flung out of the wall one). The portals
// are drawn as glowing ovals (no view through them).
//
// How: the shot is a ray on the stage's map (game->ray), the surface's way out from two more rays beside it;
// a portal needs its corners on that surface and room in front of it (moved a little to fit, else it
// fizzles). Each tick each player's body is checked against each open portal of a linked pair: in it,
// moving in, he is put out of the other (player->set_position, set_yaw, set_forward_speed, set_velocity).
#pragma once
#include "shots.h"
#include <math.h>

#include "portal_sound.inc"

extern "C" int fw_first_person_turn(int player, int face, float degrees); // first_person_link.cpp

namespace portals {

using shots::V;

const float kHalfW = 62.0f, kHalfH = 100.0f; // half the oval's width and height
const float kReach = 15000.0f;                // how far a shot goes
const float kBoltSpeed = 14000.0f;            // units a second
const float kEvery = 0.3f;                    // seconds between shots
const uint32_t kSoundShot = 0x0811;           // MSD_SE_SY_SELECT_POMP
const uint32_t kSoundFizzle = 0x480F;         // MSD_SE_SY_CURSOR

inline V cross(const V& a, const V& b) { return V(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }

// the two colours: blue, orange (rim, and the inside's darker one)
const int kRim[2][3] = {{70, 160, 255}, {255, 150, 30}};
const int kInside[2][3] = {{20, 60, 150}, {150, 70, 10}};

struct Portal {
	bool on = false;
	V pos, n, right, up; // its middle (on the surface), the way out of it, its right and up as seen from in front
	double opened = 0;
};

struct Bolt {
	bool on = false;
	int color = 0;
	V from, to;
	double start = 0, arrive = 0;
	bool ok = false; // a portal opens where it lands (else it fizzles)
	Portal place;
};

struct Spark {
	V at, vel;
	float life = 0;
	int color = 0;
};

struct Gun {
	const SmsApi* api = nullptr;
	SmsMod* mod = nullptr;
	Portal portal[2];
	Bolt bolts[6];
	Spark sparks[48];
	int nextColor[2] = {0, 0};
	double ready[2] = {0, 0};
	double warpedAt[2] = {-10, -10};
	// black goop: his glide (a frame) put in before warp, so that speed goes through too; what came out after
	bool firstPerson = false; // set before warp: in third person he keeps his facing (Allebale)
	float entry = 1; // how much bigger than the portal he can go in (the portal_entry setting)
	bool haveGlide = false;
	float glideVX = 0, glideVZ = 0;
	bool warped = false;
	V outVel, outPos;
	double noFallUntil[2] = {-10, -10}; // out of a portal: no fall damage till then
	bool noFall(double now) const { return now < noFallUntil[0] || now < noFallUntil[1]; }
	V airVel[2];
	float freeVel[2] = {0, 0}, gravity[2] = {24.0f, 24.0f}; // a second
	float gStartV[2] = {0, 0};
	double gStartAt[2] = {-1.0, -1.0};
	double freeAt[2] = {0, 0};
	double airAt[2] = {-10, -10};
	int warpedOut[2] = {-1, -1}; // the portal a player last came out of (not gone into again until away from it)
	bool upWas[2] = {false, false};
	double upSince[2] = {0, 0};
	bool cleared[2] = {false, false};
	SmsCorner corners[9000];
	int count = 0;

	bool hasRay() const { return SHOTS_HAS(api->game, SmsGameApi, ray); }
	bool ray(const V& a, const V& b, V* hit) const
	{
		SmsVec3 sa = a.s(), sb = b.s(), h;
		if (!api->game->ray(&sa, &sb, &h))
			return false;
		if (hit)
			*hit = V(h);
		return true;
	}

	void reset()
	{
		for (Portal& p : portal)
			p.on = false;
		for (Bolt& b : bolts)
			b.on = false;
		for (Spark& s : sparks)
			s.life = 0;
		warpedOut[0] = warpedOut[1] = -1;
	}

	// where a shot from `eye` along `f` makes a portal (its surface, turned and moved to fit): 1, with the
	// hit point; 0 fizzles (nothing hit: hit is where it ran out)
	bool surface(const V& eye, const V& f, int color, Portal& out, V& hit) const
	{
		if (!ray(eye, eye + f * kReach, &hit)) {
			hit = eye + f * kReach;
			return false;
		}
		// the way out: two more rays a little beside this one
		V a = cross(f, fabsf(f.y) < 0.9f ? V(0, 1, 0) : V(1, 0, 0)).unit(), b = cross(f, a).unit();
		V h1, h2, n;
		const float kSide = 6.0f;
		if (ray(eye + a * kSide, eye + a * kSide + f * kReach, &h1) && ray(eye + b * kSide, eye + b * kSide + f * kReach, &h2))
			n = cross(h1 - hit, h2 - hit).unit();
		if (n.len() < 0.5f)
			n = f * -1.0f;
		if (n.dot(f) > 0.0f)
			n = n * -1.0f;
		if (n.dot(f) > -0.05f) // a surface along the shot: none to stick to
			return false;
		// nearly level or nearly upright: made exactly so (floors and walls stay straight)
		if (fabsf(n.y) > 0.94f)
			n = V(0, n.y > 0 ? 1.0f : -1.0f, 0);
		else if (fabsf(n.y) < 0.12f)
			n = V(n.x, 0, n.z).unit();
		V up;
		if (fabsf(n.y) < 0.7f) // a wall: its up the world's
			up = (V(0, 1, 0) - n * n.y).unit();
		else { // a floor or a ceiling: its up the way the shot went
			up = (f - n * f.dot(n)).unit();
			if (up.len() < 0.5f)
				up = (V(0, 0, 1) - n * n.z).unit();
		}
		out.n = n, out.up = up, out.right = cross(up, n).unit();
		out.pos = hit;
		// fitted: its corners on the surface, the other portal not in the way
		for (int tries = 0; tries < 8; tries++) {
			V push;
			bool ok = true;
			const float cs[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {0.75f, 0.75f}, {-0.75f, 0.75f}, {0.75f, -0.75f}, {-0.75f, -0.75f}};
			for (int k = 0; k < 8; k++) {
				const V off = out.right * (cs[k][0] * kHalfW) + out.up * (cs[k][1] * kHalfH);
				const V c   = out.pos + off;
				V on;
				if (!ray(c + n * 25.0f, c - n * 25.0f, &on) || fabsf((on - out.pos).dot(n)) > 12.0f) {
					ok = false;
					push = push - off * 0.35f; // back from the edge
				}
			}
			const Portal& o = portal[1 - color];
			if (o.on && o.n.dot(n) > 0.9f && fabsf((o.pos - out.pos).dot(n)) < 20.0f) {
				V d = out.pos - o.pos;
				d = d - n * d.dot(n);
				const float du = d.dot(out.up) / kHalfH, dr = d.dot(out.right) / kHalfW;
				if (du * du + dr * dr < 4.0f) { // overlapping the other: moved off it
					ok = false;
					push = push + (d.len() > 1.0f ? d.unit() : out.right) * 40.0f;
				}
			}
			if (ok) {
				// room in front for Mario to come out
				V block;
				if (ray(out.pos + n * 5.0f, out.pos + n * 90.0f, &block))
					return false;
				return true;
			}
			out.pos = out.pos + push;
			V on; // back onto the surface
			if (!ray(out.pos + n * 40.0f, out.pos - n * 40.0f, &on))
				return false;
			out.pos = on;
		}
		return false;
	}

	// a shot from the muzzle, aimed from `eye` along `f`: `pick` 0 blue, 1 orange, -1 the next one in turn
	void fire(int player, const V& muzzle, const V& eye, const V& f, double now, int pick)
	{
		if (!hasRay() || now < ready[player])
			return;
		ready[player] = now + kEvery;
		const int color = pick == 0 || pick == 1 ? pick : nextColor[player];
		nextColor[player] = 1 - color;
		Bolt* b = &bolts[0];
		for (Bolt& c : bolts)
			if (!c.on) {
				b = &c;
				break;
			}
		*b = Bolt();
		V hit;
		b->ok    = surface(eye, f, color, b->place, hit);
		b->on    = true;
		b->color = color;
		b->from  = muzzle;
		b->to    = hit;
		b->start = now;
		b->arrive = now + (hit - muzzle).len() / kBoltSpeed;
		// the shot's own sound (Allebale's), else the game's
		if (api->audio && api->audio->size >= offsetof(SmsAudioApi, play_clip) + sizeof(void*) && api->audio->play_clip)
			api->audio->play_clip(kPortalShotPcm, kPortalShotFrames, kPortalShotRate, 0.8f);
		else
			sound(kSoundShot, muzzle);
	}

	void sound(uint32_t id, const V& at) const
	{
		if (api->audio && api->audio->size >= offsetof(SmsAudioApi, play_sound_at) + sizeof(void*) && api->audio->play_sound_at) {
			const SmsVec3 p = at.s();
			api->audio->play_sound_at(id, &p);
		}
	}

	void burst(const V& at, const V& n, int color, int many, float speed)
	{
		uint32_t seed = (uint32_t)(at.x * 13.0f + at.z * 7.0f) | 1u;
		for (int i = 0; i < many; i++) {
			Spark* s = &sparks[0];
			for (Spark& c : sparks)
				if (c.life <= 0) {
					s = &c;
					break;
				}
			seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5;
			const float a = (seed & 1023) / 1023.0f * 6.2832f, e = ((seed >> 10) & 1023) / 1023.0f;
			V t1 = cross(n, fabsf(n.y) < 0.9f ? V(0, 1, 0) : V(1, 0, 0)).unit(), t2 = cross(n, t1);
			s->at    = at + n * 4.0f;
			s->vel   = (t1 * cosf(a) + t2 * sinf(a)) * (speed * (0.4f + 0.6f * e)) + n * (speed * 0.5f);
			s->life  = 0.4f + 0.3f * e;
			s->color = color;
		}
	}

	// the shots flying, the portals opening; `dt` seconds
	void tick(double now, float dt)
	{
		for (Bolt& b : bolts) {
			if (!b.on || now < b.arrive)
				continue;
			b.on = false;
			if (b.ok) {
				portal[b.color]        = b.place;
				portal[b.color].on     = true;
				portal[b.color].opened = now;
				warpedOut[0] = warpedOut[1] = -1;
				burst(b.place.pos, b.place.n, b.color, 10, 500.0f);
			} else {
				sound(kSoundFizzle, b.to);
				burst(b.to, (b.from - b.to).unit(), b.color, 8, 350.0f);
			}
		}
		for (Spark& s : sparks)
			if (s.life > 0) {
				s.life -= dt;
				s.at = s.at + s.vel * dt;
				s.vel.y -= 900.0f * dt;
			}
	}

	// D-pad up: the other colour next; held a second: both closed
	void upButton(int player, bool down, double now)
	{
		if (down && !upWas[player])
			upSince[player] = now, cleared[player] = false;
		if (down && !cleared[player] && now - upSince[player] > 0.8) {
			cleared[player] = true;
			for (Portal& p : portal)
				if (p.on) {
					burst(p.pos, p.n, (int)(&p - portal), 10, 300.0f);
					p.on = false;
				}
			sound(kSoundFizzle, portal[0].pos);
		}
		if (!down && upWas[player] && !cleared[player])
			nextColor[player] = 1 - nextColor[player];
		upWas[player] = down;
	}

	// ---------------------------------------------------------------- things through the portals

	// a point on one of the open portals (within its oval, on its surface): a shot aimed there goes into it
	bool onPortal(const V& p) const
	{
		if (!portal[0].on || !portal[1].on)
			return false;
		for (const Portal& a : portal) {
			const V d = p - a.pos;
			const float dn = d.dot(a.n), er = d.dot(a.right) / kHalfW, eu = d.dot(a.up) / kHalfH;
			if (dn > -30.0f && dn < 30.0f && er * er + eu * eu < 1.0f)
				return true;
		}
		return false;
	}

	// Something at `p` going `v` (units a tick) that reaches an open portal within `ahead` ticks, inside its
	// oval (`grow` more round it): put out of the other one, mirrored across it as Mario is, `out` from its
	// surface. `touch`: how far from the surface it counts as there (a drop lands with its middle that far
	// up: coming in at a slant it never gets nearer). Returns which portal it came out of (0 blue, 1 orange), -1 none.
	int pass(const V& p, const V& v, float ahead, float grow, float out, V* np, V* nv, float touch = 0.0f, float leastOut = 0.0f) const
	{
		if (!portal[0].on || !portal[1].on)
			return -1;
		for (int i = 0; i < 2; i++) {
			const Portal& a = portal[i];
			const Portal& b = portal[1 - i];
			const float vn = v.dot(a.n);
			if (vn > -0.01f)
				continue; // not going into it
			const float dn = (p - a.pos).dot(a.n);
			if (dn < -grow - 5.0f)
				continue; // behind it
			const float t = dn > touch ? (dn - touch) / -vn : 0.0f;
			if (t > ahead)
				continue; // not there yet
			const V c = p + v * t - a.pos;
			const float dr = c.dot(a.right), du = c.dot(a.up);
			const float er = dr / (kHalfW + grow), eu = du / (kHalfH + grow);
			if (er * er + eu * eu >= 1.0f)
				continue;
			float on = -vn, vr = -v.dot(a.right), vu = v.dot(a.up);
			const float sp = v.len();
			// between a floor and a wall its going along one becomes going up or down the other: water would only
			// run up the wall, so then it comes out mostly straight out of it
			const float least = fabsf(a.n.dot(b.n)) < 0.5f && leastOut > 0.0f ? 0.75f : leastOut;
			if (on < least * sp) { // skimming out along its surface it would hit it at once: turned out a bit
				const float keep = sqrtf(fmaxf(0.0f, sp * sp - least * sp * least * sp)) / fmaxf(0.001f, sqrtf(vr * vr + vu * vu));
				on = least * sp, vr *= keep, vu *= keep;
			}
			*nv = b.n * on + b.right * vr + b.up * vu;
			*np = b.pos + b.n * out + b.right * (-dr) + b.up * du;
			return 1 - i;
		}
		return -1;
	}

	// Characters (Piantas, Nokis) and walking enemies through the portals: one standing or walking on a floor
	// portal falls in, one walking or thrown into a wall or ceiling one goes in; out of the other with its
	// speed turned (falling out of a floor portal at least a little), in the air (the game's fall brings it
	// down). Each is let back in only once it is away from the portal it came out of.
	struct Through {
		SmsObject actor = 0;
		int out = -1;
		double at = -10;
	};
	Through through[24];

	bool nearMario(const V& p, float r) const
	{
		SmsPlayer m = SmsPlayer();
		m.size      = sizeof m;
		if (!api->player->get(&m) || !m.valid)
			return false;
		const V d = p - V(m.position);
		return d.dot(d) < r * r;
	}

	Through* throughOf(SmsObject o)
	{
		Through* free = &through[0];
		for (Through& t : through) {
			if (t.actor == o)
				return &t;
			if (t.at < free->at)
				free = &t;
		}
		free->actor = o, free->out = -1, free->at = -10;
		return free;
	}

	// `items`: also any other moving thing (a thrown fruit, a barrel, a coin flying) that is no character or enemy
	void passActors(double now, bool people, bool items)
	{
		if (!portal[0].on || !portal[1].on || !api->actor || api->actor->size < offsetof(SmsActorApi, set_yaw) + sizeof(void*)
		    || !api->actor->near || !api->actor->set_position)
			return;
		for (int i = 0; i < 2; i++) {
			const Portal& a = portal[i];
			const Portal& b = portal[1 - i];
			const bool floor = a.n.y > 0.5f, ceiling = a.n.y < -0.5f;
			SmsObject found[32];
			const SmsVec3 c = a.pos.s();
			const uint32_t kPeople = SMS_ACTOR_FLAG_CHARACTER | SMS_ACTOR_FLAG_WALKS | SMS_ACTOR_FLAG_SMALL_ENEMY;
			const int n = api->actor->near(&c, 400.0f, items ? 0u : kPeople, found, 32);
			for (int k = 0; k < n && k < 32; k++) {
				const SmsObject o = found[k];
				SmsVec3 sp;
				if (!api->game->object_position(o, &sp))
					continue;
				const uint32_t fl = api->actor->flags ? api->actor->flags(o) : 0;
				const bool person = (fl & kPeople) != 0;
				if (person ? !people : !items)
					continue;
				bool item = false;
				if (!person) { // an item: only one moving or in the air (no lamp post or tree), never near a Mario
					SmsVec3 iv = SmsVec3();
					if (!api->actor->velocity || !api->actor->velocity(o, &iv))
						continue;
					if (!(fl & SMS_ACTOR_FLAG_AIRBORNE) && iv.x * iv.x + iv.y * iv.y + iv.z * iv.z < 1.0f)
						continue;
					if (nearMario(V(sp), 130.0f))
						continue; // (held, or Mario himself)
					item = true;
				}
				float radius = 40.0f, height = 120.0f;
				if (api->actor->hit_size)
					api->actor->hit_size(o, &radius, &height);
				const V feet(sp);
				const V point = floor ? feet : ceiling ? feet + V(0, height, 0) : feet + V(0, height * 0.5f, 0);
				const V d     = point - a.pos;
				const float dn = d.dot(a.n), dr = d.dot(a.right), du = d.dot(a.up);
				const float er = dr / (kHalfW + 10.0f), eu = du / (kHalfH + 10.0f);
				const bool inside = er * er + eu * eu < 1.0f;
				Through* t = throughOf(o);
				if (t->out == i) { // just came out of this one: not back in till it is away from it
					if (!inside || dn > 140.0f)
						t->out = -1;
					continue;
				}
				if (!inside || now - t->at < 0.3)
					continue;
				SmsVec3 sv = SmsVec3();
				if (api->actor->velocity)
					api->actor->velocity(o, &sv);
				const V vel(sv);
				const float vn = vel.dot(a.n);
				const bool go = floor ? dn < 30.0f + (vn < 0.0f ? -vn * 1.5f : 0.0f) && dn > -80.0f && vn <= 0.5f
				                      : dn < radius + 30.0f && dn > -60.0f && vn < -0.5f;
				if (!go)
					continue;
				float outN = -vn;
				if (outN < 6.0f)
					outN = 6.0f; // standing on a floor portal it drops through and pops out a little
				const V out = b.n * outN + b.right * (-vel.dot(a.right)) + b.up * vel.dot(a.up);
				const bool bFloor = b.n.y > 0.5f, bCeiling = b.n.y < -0.5f;
				const float D = bFloor ? 30.0f : bCeiling ? height + 40.0f : radius + 40.0f;
				const V mid = b.pos + b.n * D + b.right * (-(dr < -30.0f ? -30.0f : dr > 30.0f ? 30.0f : dr));
				const V at  = bFloor ? mid : bCeiling ? mid - V(0, height, 0) : mid - V(0, height * 0.5f, 0);
				const SmsVec3 ap = at.s();
				api->actor->set_position(o, &ap);
				const SmsVec3 ov = out.s();
				// a fruit or a ball: thrown that way as by a blast (its own throw); else in the air with that speed
				const bool knocked = item && api->actor->size >= offsetof(SmsActorApi, knock) + sizeof(void*) && api->actor->knock
				                     && api->actor->knock(o, &ov);
				if (!knocked) {
					if (api->actor->set_flags)
						api->actor->set_flags(o, SMS_ACTOR_FLAG_AIRBORNE, 0); // in the air: the game's own fall
					if (api->actor->set_velocity)
						api->actor->set_velocity(o, &ov);
				}
				const float h = sqrtf(out.x * out.x + out.z * out.z);
				if (api->actor->set_yaw && (h > 1.0f || (!bFloor && !bCeiling)))
					api->actor->set_yaw(o, h > 1.0f ? atan2f(out.x, out.z) * (180.0f / 3.14159265f) : atan2f(b.n.x, b.n.z) * (180.0f / 3.14159265f));
				t->out = 1 - i, t->at = now;
				burst(b.pos, b.n, 1 - i, 4, 250.0f);
				api->core->log(mod, SMS_LOG_INFO, "portal: %s through the %s one, out at %.0f a tick (in %.0f %.0f %.0f)",
					               api->actor->kind && api->actor->size >= offsetof(SmsActorApi, kind) + sizeof(void*) && api->actor->kind(o) == SMS_KIND_CHARACTER ? "a character" : item ? "an item" : "an enemy",
					               i ? "orange" : "blue", out.len(), vel.x, vel.y, vel.z);
			}
		}
	}

	// The water's drops (FLUDD's, the goop's, the guns' shots and the bazooka's) through the portals:
	// `warped(ctx, tag, at, v)` told of each one sent through
	template <class F> void passDrops(F warped)
	{
		if (!portal[0].on || !portal[1].on || !api->water || !api->water->count)
			return;
		const int n = api->water->count();
		for (int i = 0; i < n; i++) {
			SmsWaterDrop d = SmsWaterDrop();
			d.size         = sizeof d;
			if (!api->water->get(i, &d) || d.alive <= 0 || d.landed)
				continue;
			V np, nv;
			const V v(d.velocity);
			const int o = pass(V(d.position), v, 2.0f, 4.0f, 50.0f + v.len() * 0.5f, &np, &nv, 40.0f, 0.3f);
			if (o < 0)
				continue;
			d.position = np.s(), d.velocity = nv.s();
			api->water->set(i, &d);
			warped(d.tag, np, nv);
		}
	}

	// Each tick (portals or not): how fast he would be falling without the game's limit of 75 a frame (its
	// gravity, 0.8 a frame each frame, carried on past it); in the air only, his own speed while under it
	void freeFall(int player, double now)
	{
		SmsPlayer m = SmsPlayer();
		m.size      = sizeof m;
		const double was = freeAt[player];
		freeAt[player]   = now;
		if (!api->player->get(&m) || !m.valid)
			return;
		if (!m.on_ground) {
			// the game's own gravity a tick, as it is (a mod of the game's moves may change it), from his speed
			// falling under the limit
			// (a second: ticks may come more often than the game moves him)
			if (m.velocity.y < -5.0f && m.velocity.y > -74.0f) {
				if (gStartAt[player] < 0.0)
					gStartAt[player] = now, gStartV[player] = m.velocity.y;
				else if (now - gStartAt[player] > 0.3) {
					const float g = (gStartV[player] - m.velocity.y) / (float)(now - gStartAt[player]);
					if (g > 5.0f && g < 120.0f)
						gravity[player] = g;
				}
			} else
				gStartAt[player] = -1.0;
			if (m.velocity.y > -74.0f || now - was > 0.2)
				freeVel[player] = m.velocity.y;
			else
				freeVel[player] -= gravity[player] * (float)(now - was);
			airVel[player] = V(m.velocity), airAt[player] = now;
		} else {
			gStartAt[player] = -1.0;
			if (now - airAt[player] > 0.15)
				freeVel[player] = 0.0f;
		}
	}

	// the selected player through a portal, when he is in one of a linked pair moving in
	void warp(int player, double now)
	{
		warped = false;
		// no fall damage for 5 s out of a portal: his fall counted from where he is now, each tick
		if (now < noFallUntil[player] && SMS_API_HAS(api->player, set_fall_start) && api->player->set_fall_start) {
			SmsPlayer f = SmsPlayer();
			f.size      = sizeof f;
			if (api->player->get(&f) && f.valid)
				api->player->set_fall_start(f.position.y);
		}
		freeFall(player, now);
		if (!portal[0].on || !portal[1].on || now - warpedAt[player] < 0.25)
			return;
		SmsPlayer m = SmsPlayer();
		m.size      = sizeof m;
		if (!api->player->get(&m) || !m.valid || m.on_yoshi)
			return;
		const V feet(m.position);
		const float yaw = m.yaw * (3.14159265f / 180.0f);
		// how he moves: on the ground his speed along his facing, in the air his velocity
		V vel(m.velocity);
		if (m.on_ground)
			vel = V(sinf(yaw) * m.forward_speed, vel.y, cosf(yaw) * m.forward_speed);
		// falling: his speed kept; just landed (the floor round a floor portal caught him a moment before):
		// the fall's speed, not the landing's stop
		if (m.on_ground && now - airAt[player] < 0.15 && airVel[player].y < -10.0f)
			vel = airVel[player];
		if (m.on_ground && now - airAt[player] < 0.15 && freeVel[player] < vel.y)
			vel.y = freeVel[player];
		// a long fall's speed: the game holds a fall to 75 a frame, so past that it goes in as fast as the fall
		// would be without that limit (freeFall, counted every tick)
		if (vel.y < -60.0f && freeVel[player] < vel.y)
			vel.y = freeVel[player] < -220.0f ? -220.0f : freeVel[player];
		if (haveGlide && glideVX * glideVX + glideVZ * glideVZ > vel.x * vel.x + vel.z * vel.z)
			vel = V(glideVX, vel.y, glideVZ); // gliding on black goop: that speed, not his own step
		for (int i = 0; i < 2; i++) {
			const Portal& a = portal[i];
			const Portal& b = portal[1 - i];
			const bool floor = a.n.y > 0.5f, ceiling = a.n.y < -0.5f;
			const V point = floor ? feet : ceiling ? feet + V(0, 160.0f, 0) : feet + V(0, 80.0f, 0);
			const V d = point - a.pos;
			const float dn = d.dot(a.n), dr = d.dot(a.right), du = d.dot(a.up);
			const float er = dr / ((kHalfW + (floor || ceiling ? 15.0f : 5.0f)) * entry), eu = du / ((kHalfH + (floor || ceiling ? 15.0f : 20.0f)) * entry);
			const bool inside = er * er + eu * eu < 1.0f;
			if (warpedOut[player] == i) { // just out of it: not back in till he is away from it
				if (!inside || dn > 140.0f)
					warpedOut[player] = -1;
				continue;
			}
			if (!inside)
				continue;
			const float vn = vel.dot(a.n);
			bool go;
			// a bigger entry also reaches further out in front of it, more the faster he comes (a tick ahead)
			const float ahead = (entry - 1.0f) * (60.0f + (vn < 0 ? -vn : 0.0f));
			if (floor)
				go = dn < 30.0f + ahead + (vn < 0.0f ? -vn * 1.5f : 0.0f) && dn > -80.0f && vn <= 0.5f; // falling fast: a tick and a half ahead, before the floor stops him
			else if (ceiling)
				go = dn < 40.0f + ahead && dn > -80.0f && vn < -0.5f;
			else
				go = dn < 80.0f + ahead && dn > -60.0f && vn < -0.5f;
			if (!go)
				continue;
			// out of the other: across it mirrored, his speed turned with him
			const float vr = vel.dot(a.right), vu = vel.dot(a.up);
			float outN = -vn;
			if (outN < 4.0f)
				outN = 4.0f;
			V out = b.n * outN + b.right * (-vr) + b.up * vu;
			const bool bFloor = b.n.y > 0.5f, bCeiling = b.n.y < -0.5f;
			const float D = bFloor ? 85.0f : bCeiling ? 110.0f : 70.0f;
			const float side = dr < -30.0f ? -30.0f : dr > 30.0f ? 30.0f : dr;
			const float along = bFloor || bCeiling ? (du < -30.0f ? -30.0f : du > 30.0f ? 30.0f : du) : 0.0f;
			const V middle = b.pos + b.n * D + b.right * (-side) + b.up * along;
			V at = middle - V(0, 80.0f, 0);
			const SmsVec3 p = at.s();
			api->player->set_position(&p);
			const float h = sqrtf(out.x * out.x + out.z * out.z);
			// third person on a game without camera->behind: he keeps facing the way he went in (the camera
			// stays where it was); with it he faces out and the camera is put behind him
			const bool camTurns = !firstPerson && api->camera && SMS_API_HAS(api->camera, behind) && api->camera->behind;
			if (!firstPerson && !camTurns)
				;
			else if (h > 1.0f)
				api->player->set_yaw(atan2f(out.x, out.z) * (180.0f / 3.14159265f));
			else if (!bFloor && !bCeiling)
				api->player->set_yaw(atan2f(b.n.x, b.n.z) * (180.0f / 3.14159265f));
			if (out.y > 3.0f || !m.on_ground || floor || ceiling || bCeiling || vel.y < -10.0f) // (into a floor or out of a ceiling: falling)
				// in the air out of it: as falling (0x88C), not a jump: a jump's status lets the game cut his speed up
				// by a quarter every frame while A is not held (TMario::isFallCancel), so out of a floor he barely rose
				api->player->set_status(0x88Cu, 0);
			api->player->set_forward_speed(h);
			const SmsVec3 v = out.s();
			api->player->set_velocity(&v);
			// the sound of coming out of it (Allebale's: blue and orange each their own), at once
			if (api->audio && api->audio->size >= offsetof(SmsAudioApi, play_clip) + sizeof(void*) && api->audio->play_clip) {
				if (1 - i == 0)
					api->audio->play_clip(kPortalOutBluePcm, kPortalOutBlueFrames, kPortalOutRate, 0.8f);
				else
					api->audio->play_clip(kPortalOutOrangePcm, kPortalOutOrangeFrames, kPortalOutRate, 0.8f);
			}
			warpedAt[player]  = now;
			freeVel[player] = out.y;
			warped = true, outVel = out, outPos = at;
			noFallUntil[player] = now + 5.0;
			// the First Person mod's view turned with him: wall to wall by as much as the way in is turned
			// into the way out, out of a wall from a floor or ceiling looking out of it
			if (camTurns) { // the camera behind him, looking the way he faces now
				SmsPlayer o = SmsPlayer();
				o.size      = sizeof o;
				if (api->player->get(&o) && o.valid)
					api->camera->behind(o.yaw);
			}
			if (firstPerson && !bFloor && !bCeiling) {
				const float outYaw = atan2f(b.n.x, b.n.z) * (180.0f / 3.14159265f);
				if (!floor && !ceiling)
					fw_first_person_turn(player, 0, outYaw - atan2f(-a.n.x, -a.n.z) * (180.0f / 3.14159265f));
				else
					fw_first_person_turn(player, 1, outYaw);
			}
			warpedOut[player] = 1 - i;
			burst(b.pos, b.n, 1 - i, 6, 300.0f);
			api->core->log(mod, SMS_LOG_INFO, "portal: player %d through the %s one, out at %.0f a tick (in %.0f %.0f %.0f, falling free %.0f, gravity %.0f a second, %s, status 0x%X)", player + 1,
			               i ? "orange" : "blue", out.len(), vel.x, vel.y, vel.z, freeVel[player], gravity[player], m.on_ground ? "on the ground" : "in the air", m.status);
			return;
		}
	}

	// ---------------------------------------------------------------- drawing

	void corner(const V& p, const int* rgb, int a, float light = 1.0f)
	{
		if (count >= 9000)
			return;
		SmsCorner& c = corners[count++];
		c.x = p.x, c.y = p.y, c.z = p.z;
		const float k = light;
		c.r = (uint8_t)fminf(255.0f, rgb[0] * k), c.g = (uint8_t)fminf(255.0f, rgb[1] * k), c.b = (uint8_t)fminf(255.0f, rgb[2] * k);
		c.a = (uint8_t)a;
	}
	void tri(const V& a, const V& b, const V& c, const int* rgb, int alpha, float light = 1.0f)
	{
		corner(a, rgb, alpha, light), corner(b, rgb, alpha, light), corner(c, rgb, alpha, light);
	}
	// a small glowing diamond facing every way (a shot, a spark)
	void blob(const V& c, float r, const int* rgb, int alpha)
	{
		const V x(r, 0, 0), y(0, r, 0), z(0, 0, r);
		const V pts[6] = {c + x, c - x, c + y, c - y, c + z, c - z};
		const int faces[8][3] = {{0, 2, 4}, {2, 1, 4}, {1, 3, 4}, {3, 0, 4}, {2, 0, 5}, {1, 2, 5}, {3, 1, 5}, {0, 3, 5}};
		for (int k = 0; k < 8; k++)
			tri(pts[faces[k][0]], pts[faces[k][1]], pts[faces[k][2]], rgb, alpha, k < 4 ? 1.3f : 0.9f);
	}

	void drawPortal(const Portal& p, int color, double now)
	{
		const float open = fminf(1.0f, (float)(now - p.opened) / 0.25f);
		const float s = open * open * (3.0f - 2.0f * open);
		const bool linked = portal[1 - color].on;
		const V o = p.pos + p.n * 1.5f;
		const int kSeg = 40;
		const float t = (float)now;
		for (int k = 0; k < kSeg; k++) {
			const float a0 = k * 6.2832f / kSeg, a1 = (k + 1) * 6.2832f / kSeg;
			const V e0 = p.right * cosf(a0) + p.up * sinf(a0) * (kHalfH / kHalfW);
			const V e1 = p.right * cosf(a1) + p.up * sinf(a1) * (kHalfH / kHalfW);
			const float wob0 = 1.0f + 0.03f * sinf(a0 * 5.0f + t * 6.0f), wob1 = 1.0f + 0.03f * sinf(a1 * 5.0f + t * 6.0f);
			const V in0 = o + e0 * (kHalfW * s), in1 = o + e1 * (kHalfW * s);
			const V out0 = o + e0 * ((kHalfW + 10.0f * wob0) * s) + p.n * 0.5f, out1 = o + e1 * ((kHalfW + 10.0f * wob1) * s) + p.n * 0.5f;
			const float glow = 1.15f + 0.25f * sinf(a0 * 3.0f - t * 8.0f);
			// the rim
			tri(in0, out0, out1, kRim[color], 255, glow);
			tri(in0, out1, in1, kRim[color], 255, glow);
			// the inside: a slow swirl, brighter at the middle once linked
			const float sw = 0.6f + 0.4f * sinf(a0 * 2.0f + t * (linked ? 3.0f : 1.2f));
			tri(o - p.n * 0.5f, in0 - p.n * 0.5f, in1 - p.n * 0.5f, kInside[color], linked ? 235 : 200, sw * (linked ? 1.2f : 0.9f));
		}
	}

	void draw(double now)
	{
		if (!api->models || api->models->size < offsetof(SmsModelApi, draw_triangles) + sizeof(void*) || !api->models->draw_triangles)
			return;
		count = 0;
		for (int i = 0; i < 2; i++)
			if (portal[i].on)
				drawPortal(portal[i], i, now);
		for (const Bolt& b : bolts) {
			if (!b.on)
				continue;
			const float k = (float)((now - b.start) / (b.arrive - b.start > 1e-4 ? b.arrive - b.start : 1e-4));
			const V way = b.to - b.from;
			for (int j = 0; j < 6; j++) { // the shot and its trail
				const float kk = k - j * 0.025f;
				if (kk < 0.0f)
					break;
				blob(b.from + way * (kk > 1.0f ? 1.0f : kk), 14.0f - j * 2.0f, kRim[b.color], 255);
			}
		}
		for (const Spark& s : sparks)
			if (s.life > 0)
				blob(s.at, 5.0f * (s.life / 0.7f + 0.3f), kRim[s.color], 255);
		if (count >= 3)
			api->models->draw_triangles(corners, count);
	}
};

} // namespace portals
