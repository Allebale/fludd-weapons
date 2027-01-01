// Other mods' own enemies (drawn and moved by a mod: no objects of the game's, so the game's water hits
// never reach them): each tick every shot in flight, every burst and the goop's stream are told as custom
// events, and a mod whose enemy is in the way says so. A mod needs none of this mod's code: it subscribes
// to the events by name and copies the structs below.
//
//   "fludd-weapons.shot"     Shot, once a shot in flight each tick: it flew from `from` to `to`, `radius`
//                            round. A mod with an enemy in the way sets hit to 1 and at to where, unless
//                            hit is 1 already with an `at` nearer `from` (dist: how far along). Then told
//                            again with sure 1 for the nearest one only: the mod whose hit it is (id, any
//                            number of its own given back) hurts the enemy. Auto aim asks the same way with share 0.
//   "fludd-weapons.blast"    Blast: the Bazooka's burst; every enemy within `radius` of `at` is hurt. Add
//                            to `hits` for each (a burst that hurts one can cost Mario no health).
//   "fludd-weapons.goop_at"  GoopAt, asked by the other mod: which goop is on the ground at `at`.
//
// `share` is how much of an enemy's defeat it is: 1 defeats it (0.5: two shots do), as the player's
// settings have it for the game's own enemies; 0 when the settings let the weapons defeat nothing.
#pragma once
#include "goop.h"
#include "shots.h"

#include <vector>

namespace others {

struct Shot {
	uint32_t size;
	SmsVec3 from, to;
	float radius;
	int weapon; // 1 shotgun, 2 rifle, 3 bazooka, 4 submachine gun, 5 fire, 6 electric, 7 black, 8 ice goop,
	            // 10 the chainsaw, 11 a punch or a kick
	int player;
	uint32_t shot; // its number: the same for a shot's every tick (goop: 0)
	float share;
	int sure;
	int hit; // out
	SmsVec3 at;
	float dist;
	uint32_t owner; // out: any number that tells the other mod's enemy, and which mod (make it unlikely). Auto aim
	                // (autoaim.h) leaves it alone when its second byte is 0x40 (a body lying there) or 0x60 (a wall, a button)
};

struct Blast {
	uint32_t size;
	SmsVec3 at;
	float radius;
	int weapon, player;
	uint32_t shot;
	float share;
	int hits; // out
};

struct GoopAt {
	uint32_t size;
	SmsVec3 at;
	float reach;  // how far off the puddle's edge still counts
	int kind;     // out: 0 none, 5 fire, 6 electric, 7 black, 8 ice
	float defeat; // out: seconds in it that defeat an enemy (0: it defeats none)
};

struct Others {
	uint32_t shotEvent = 0, goopEvent = 0;

	// where each drop was last tick, by its place in the game's list
	struct Seen {
		uint32_t tag = 0;
		shots::V at;
	};
	std::vector<Seen> seen;

	void tick(shots::Engine& eng, goop::Goop& gp)
	{
		if (!shotEvent || !eng.ready())
			return;
		const SmsApi* api = eng.api;
		const int n       = api->water->count();
		if ((int)seen.size() < n)
			seen.resize((size_t)n);
		for (int i = n; i < (int)seen.size(); i++)
			seen[i].tag = 0;
		for (int i = 0; i < n; i++) {
			SmsWaterDrop d = SmsWaterDrop();
			d.size         = sizeof d;
			Seen& s        = seen[i];
			if (!api->water->get(i, &d) || d.landed || d.alive <= 0) {
				s.tag = 0;
				continue;
			}
			const bool gun  = shots::mine(d.tag);
			const int kind  = goop::kindOfTag(d.tag);
			const int w     = gun ? shots::tagWeapon(d.tag) : kind;
			if (!w || (gun && w == shots::PIECES)) {
				s.tag = 0;
				continue;
			}
			const shots::V to(d.position), vel(d.velocity);
			shots::V from = s.at;
			// new here (or through a portal, or its place taken by another): where it was a tick ago
			const float step = vel.len();
			if (s.tag != d.tag || (to - from).len() > step * 6.0f + 200.0f) {
				from = to - vel;
				if (gun) // its first tick: from the muzzle
					for (int q = 0; q < shots::kMostStraight; q++)
						if (eng.flights[q].shot == shots::tagShot(d.tag) && (eng.flights[q].from - to).len() < step * 6.0f + 400.0f)
							from = eng.flights[q].from;
			}
			s.tag = d.tag, s.at = to;
			Shot e;
			memset(&e, 0, sizeof e);
			e.size = sizeof e, e.from = from.s(), e.to = to.s(), e.weapon = w;
			e.radius = d.drop_size * (gun ? 2.0f : 1.0f) + 12.0f;
			e.player = gun ? shots::tagPlayer(d.tag) : (int)((d.tag >> 23) & 1);
			e.shot   = gun ? shots::tagShot(d.tag) : 0;
			e.dist   = 1e9f;
			if (gun) {
				const shots::Settings& st = eng.curSettings(w);
				e.share = st.defeat ? 1.0f / (float)(eng.cur(w).toDefeat > 0 ? eng.cur(w).toDefeat : 1) : 0.0f;
			} else
				e.share = gp.set.defeat && !goop::isSlick(kind) ? 0.2f : 0.0f; // a stream: five drops
			api->core->emit(eng.mod, shotEvent, &e, sizeof e);
			if (!e.hit)
				continue;
			e.sure = 1;
			if (gun && w == shots::BAZOOKA) { // it bursts there (the burst hurts what it hit)
				const uint32_t shot = shots::tagShot(d.tag);
				d.alive             = 0;
				api->water->set(i, &d);
				s.tag = 0;
				if (!eng.burstDone(shot)) {
					eng.markBurst(shot);
					eng.players[e.player].bazookaShot = 0;
					eng.burst(e.player, w, shot, shots::V(e.at), eng.cur(w), eng.curSettings(w), vel);
				}
				continue;
			}
			api->core->emit(eng.mod, shotEvent, &e, sizeof e);
			if (gun && api->game->particle)
				eng.hitMark(shots::V(e.at), e.shot);
			d.alive = 0; // used up on it
			api->water->set(i, &d);
			s.tag = 0;
		}
	}

	// a blow that is no drop (the chainsaw's bar, a punch or a kick): a short shot of its own from a to b. 1 when an
	// enemy of another mod's took it
	bool strike(shots::Engine& eng, int player, int weapon, const shots::V& a, const shots::V& b, float radius, float share)
	{
		if (!shotEvent)
			return false;
		Shot e;
		memset(&e, 0, sizeof e);
		e.size = sizeof e, e.from = a.s(), e.to = b.s(), e.radius = radius, e.weapon = weapon, e.player = player;
		e.shot = eng.nextShot++, e.share = share, e.dist = 1e9f;
		eng.api->core->emit(eng.mod, shotEvent, &e, sizeof e);
		if (!e.hit)
			return false;
		e.sure = 1;
		eng.api->core->emit(eng.mod, shotEvent, &e, sizeof e);
		return true;
	}

	void goopAt(const goop::Goop& gp, GoopAt& q) const
	{
		float best = 1e9f;
		q.kind = 0, q.defeat = 0;
		for (int i = 0; i < goop::Goop::kPuddles; i++) {
			const goop::Goop::Puddle& p = gp.puddles[i];
			if (!p.on || fabsf(q.at.y - p.y) > 80.0f)
				continue;
			const float dx = q.at.x - p.x, dz = q.at.z - p.z, off = sqrtf(dx * dx + dz * dz) - gp.sizeNow(p);
			if (off <= q.reach && off < best) {
				best     = off;
				q.kind   = p.kind;
				q.defeat = gp.set.defeat && !goop::isSlick(p.kind) ? fmaxf(gp.set.of(p.kind).defeat, 0.3f) : 0.0f;
			}
		}
	}
};

} // namespace others
