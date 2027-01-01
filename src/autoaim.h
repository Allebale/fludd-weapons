// Auto aim ("auto_aim"): a shot, or a goop weapon's stream, goes to the enemy nearest where the player aims, within a
// cone the setting gives. The game's small enemies, its bosses while water does something to them, and other mods'
// own enemies: those are no objects of the game's, so they are asked for with others.h's "fludd-weapons.shot" along
// thin lines across the cone (sure 0: nobody is hurt), which each such mod answers already.
#pragma once
#include "others.h"
#include "shots.h"

#include <vector>

namespace autoaim {

using shots::V;

enum Strength { OFF = 0, LOWEST, LOW, LIGHT, NORMAL, STRONG }; // ("auto_aim")

struct Found {
	SmsObject enemy = 0; // the game's (0: another mod's, or a boss only aimed at)
	V at;
	float score = 1e9f;
	bool any = false;
	bool on  = false; // the crosshair is on it as it is: nothing to help with
};

struct AutoAim {
	shots::Engine* eng     = nullptr;
	others::Others* theirs = nullptr;
	int strength           = OFF;

	// what is dead already (Brutal Mario's corpses roll about a while: no more aimed at)
	struct Dead {
		SmsObject o = 0;
		double at   = -100;
	};
	Dead dead[32];
	int nextDead = 0;
	void died(SmsObject o)
	{
		Dead& d = dead[nextDead++ % 32];
		d.o = o, d.at = eng->time;
	}
	bool isDead(SmsObject o) const
	{
		for (int i = 0; i < 32; i++)
			if (dead[i].o == o && eng->time - dead[i].at < 12.0)
				return true;
		return eng->leaveBe && eng->leaveBe(eng->leaveCtx, o);
	}

	// how far off the aim an enemy may be (degrees): with a crosshair; in third person without one, across and up or down
	static float cone(int s) { return s == LOWEST ? 1.0f : s == LOW ? 2.0f : s == LIGHT ? 3.0f : s == NORMAL ? 7.0f : 13.0f; }
	static float wide(int s) { return s == LOWEST ? 5.0f : s == LOW ? 12.0f : s == LIGHT ? 20.0f : s == NORMAL ? 32.0f : 45.0f; }
	static float high(int s) { return s <= LIGHT ? 14.0f : s == NORMAL ? 22.0f : 32.0f; }

	// the way `across` and `up` degrees off f
	struct Frame {
		V f, right, up;
		explicit Frame(const V& way) : f(way.unit())
		{
			right = V(f.z, 0.0f, -f.x);
			right = right.len() > 0.01f ? right.unit() : V(1, 0, 0);
			up    = V(f.y * right.z - f.z * right.y, f.z * right.x - f.x * right.z, f.x * right.y - f.y * right.x);
		}
		V off(float across, float upward) const
		{
			const float k = 3.14159265f / 180.0f;
			return (f + right * tanf(across * k) + up * tanf(upward * k)).unit();
		}
		// how far off (degrees), or false behind
		bool angles(const V& d, float* across, float* upward) const
		{
			const float z = d.dot(f);
			if (z < 1.0f)
				return false;
			*across = atan2f(d.dot(right), z) * 57.29578f, *upward = atan2f(d.dot(up), z) * 57.29578f;
			return true;
		}
	};

	bool seen(const V& eye, const V& at) const // nothing of the map between
	{
		const V d     = at - eye;
		const float l = d.len();
		if (l < 60.0f)
			return true;
		const SmsVec3 a = eye.s(), b = (eye + d * ((l - 40.0f) / l)).s();
		return !eng->api->game->ray(&a, &b, nullptr);
	}

	static float rate(float across, float upward, float w, float h, float l, float reach, bool crosshair)
	{
		const float off = sqrtf((across / w) * (across / w) + (upward / h) * (upward / h));
		return off + l / reach * (crosshair ? 0.15f : 0.9f); // (without a crosshair the near ones first)
	}

	void consider(Found& best, SmsObject o, bool boss, const V& c, float r, float tall, const V& eye, const Frame& fr, float w, float h, float reach, bool crosshair) const
	{
		const V d     = c - eye;
		const float l = d.len();
		float across, upward;
		if (l > reach || l < 20.0f || !fr.angles(d, &across, &upward))
			return;
		// from its edge, not its middle
		const float ew = atan2f(r, l) * 57.29578f, eh = atan2f(tall * 0.5f, l) * 57.29578f;
		across = fmaxf(0.0f, fabsf(across) - ew), upward = fmaxf(0.0f, fabsf(upward) - eh);
		if (across > w || upward > h)
			return;
		const float s = rate(across, upward, w, h, l, reach, crosshair);
		if (s >= best.score)
			return;
		V at = c;
		if (!seen(eye, at)) { // its middle behind something low: its top
			at.y += tall * 0.35f;
			if (!seen(eye, at))
				return;
		}
		best.any = true, best.score = s, best.enemy = boss ? 0 : o, best.at = at;
		best.on = crosshair && across <= 0.0f && upward <= 0.0f;
	}

	void newStage() { bossCount = 0, bossesAt = -10.0, locks[0] = locks[1] = Lock(), lasts[0] = lasts[1] = Last(); }
	SmsObject bosses[16];
	int bossCount  = 0;
	double bossesAt = -10.0;
	void lookForBosses(const V& eye)
	{
		if (eng->time - bossesAt < 1.0)
			return;
		bossesAt  = eng->time;
		bossCount = 0;
		if (!eng->hasKinds())
			return;
		const SmsVec3 e = eye.s();
		int n           = eng->api->actor->near(&e, 9000.0f, 0, eng->everyone, 1024);
		n               = n < 1024 ? n : 1024;
		for (int i = 0; i < n && bossCount < 16; i++) {
			const int kd = eng->api->actor->kind(eng->everyone[i]);
			if (kd == SMS_KIND_SHADOW_MARIO || kd == SMS_KIND_PROTO_PIRANHA || kd == SMS_KIND_PETEY_PIRANHA || kd == SMS_KIND_BIG_CHAIN_CHOMP
			    || kd == SMS_KIND_PHANTAMANTA || kd == SMS_KIND_EELY_MOUTH_TOOTH)
				bosses[bossCount++] = eng->everyone[i];
		}
	}

	void games(Found& best, const V& eye, const Frame& fr, float w, float h, float reach, bool crosshair)
	{
		SmsObject near_[256];
		const SmsVec3 e = eye.s();
		int n           = eng->api->actor->near(&e, reach + 200.0f, SMS_ACTOR_FLAG_SMALL_ENEMY, near_, 256);
		n               = n < 256 ? n : 256;
		V c;
		float r, tall;
		for (int i = 0; i < n; i++)
			if (!isDead(near_[i]) && eng->middle(near_[i], &c, &r, &tall))
				consider(best, near_[i], false, c, r, tall, eye, fr, w, h, reach, crosshair);
		lookForBosses(eye);
		for (int i = 0; i < bossCount; i++) {
			SmsWaterMeter m;
			const int kd = eng->api->actor->kind(bosses[i]);
			if (kd == SMS_KIND_OTHER || (eng->meter(bosses[i], &m) && !m.open) || !eng->middle(bosses[i], &c, &r, &tall))
				continue;
			consider(best, bosses[i], kd != SMS_KIND_SHADOW_MARIO && kd != SMS_KIND_PROTO_PIRANHA, c, r, tall, eye, fr, w, h, reach, crosshair);
		}
	}

	// Another mod's enemy on the line from eye (0 none): its number, and how far along
	uint32_t ask(const V& eye, const V& way, float reach, float radius, int weapon, int player, float* dist) const
	{
		others::Shot e;
		memset(&e, 0, sizeof e);
		e.size = sizeof e, e.from = eye.s(), e.to = (eye + way * reach).s(), e.radius = radius, e.weapon = weapon, e.player = player, e.dist = 1e9f;
		eng->api->core->emit(eng->mod, theirs->shotEvent, &e, sizeof e);
		const uint32_t what = (e.owner >> 16) & 0xFF;
		if (!e.hit || what == 0x40 || what == 0x60) // (others.h: a body lying there, a thing to shoot at)
			return 0;
		*dist = e.dist;
		return e.owner;
	}

	struct Line {
		uint32_t owner;
		float across, upward, dist;
	};
	std::vector<Line> lines;

	// its middle, looked for with thin lines round `to` (`span` degrees each way)
	bool middleOf(uint32_t owner, const V& eye, const Frame& to, float span, float reach, int weapon, int player, V* at)
	{
		span = fminf(span, 50.0f);
		float sa = 0, su = 0, along = 0;
		int hits = 0;
		for (int u = -2; u <= 2; u++)
			for (int a = -3; a <= 3; a++) {
				float d = 0;
				const float oa = span * (float)a / 3.0f, ou = span * 1.3f * (float)u / 2.0f;
				if (ask(eye, to.off(oa, ou), reach, 2.0f, weapon, player, &d) == owner)
					sa += oa, su += ou, along += d, hits++;
			}
		if (!hits)
			return false;
		*at = eye + to.off(sa / (float)hits, su / (float)hits) * (along / (float)hits + 25.0f); // (a little into it)
		return seen(eye, *at);
	}

	// the last one found, for each player: the next shots look only there (the whole cone again every 0.3 s)
	struct Last {
		uint32_t owner = 0;
		V at;
		double looked = -10;
		double none   = -10; // nobody found then
	};
	Last lasts[2];

	void mods(Found& best, const V& eye, const Frame& fr, float w, float h, float reach, bool crosshair, int weapon, int player)
	{
		if (!theirs || !theirs->shotEvent)
			return;
		Last& last = lasts[player & 1];
		float across, upward, d0;
		if (last.owner && eng->time - last.looked < 0.3 && eng->time >= last.looked) {
			const V d     = last.at - eye;
			const float l = d.len();
			if (l > 20.0f && l < reach && fr.angles(d, &across, &upward) && fabsf(across) <= w && fabsf(upward) <= h) {
				const float s = rate(across, upward, w, h, l, reach, crosshair);
				V at;
				if (s < best.score && middleOf(last.owner, eye, Frame(d), atan2f(75.0f, fmaxf(l, 60.0f)) * 57.29578f, reach, weapon, player, &at)) {
					best.any = true, best.score = s, best.enemy = 0, best.at = last.at = at;
					best.on = crosshair && ask(eye, fr.f, reach, 2.0f, weapon, player, &d0) == last.owner;
					return;
				}
			}
		}
		last.owner = 0;
		if (eng->time >= last.none && eng->time - last.none < 0.12)
			return; // (nobody just now: not all of it again for each bullet)
		// across the cone, close enough together that none of it slips between two lines
		const float fat = crosshair ? 30.0f : 60.0f, stepA = crosshair ? 1.6f : 3.6f, stepU = crosshair ? 2.6f : 6.0f;
		const int na = (int)ceilf(w / stepA), nu = (int)ceilf(h / stepU);
		lines.clear();
		for (int u = -nu; u <= nu; u++)
			for (int a = -na; a <= na; a++) {
				Line l;
				l.across = w * (float)a / (float)na, l.upward = h * (float)u / (float)nu;
				if (crosshair && l.across * l.across + l.upward * l.upward > w * w * 1.1f)
					continue; // (a round cone)
				l.owner = ask(eye, fr.off(l.across, l.upward), reach, fat, weapon, player, &l.dist);
				if (l.owner)
					lines.push_back(l);
			}
		// the best seen of them, each once: the line to it that is best, then its middle looked for round there
		for (int tries = 0; tries < 4 && !lines.empty(); tries++) {
			size_t pick = 0;
			float s     = 1e9f;
			for (size_t i = 0; i < lines.size(); i++) {
				const float q = rate(lines[i].across, lines[i].upward, w, h, lines[i].dist, reach, crosshair);
				if (q < s)
					s = q, pick = i;
			}
			if (s >= best.score)
				return;
			const Line l = lines[pick];
			const Frame to(fr.off(l.across, l.upward));
			V at;
			if (middleOf(l.owner, eye, to, atan2f(fat + 70.0f, fmaxf(l.dist, 60.0f)) * 57.29578f, reach, weapon, player, &at)) {
				// (the lines are fat: how far off it really is, from about its edge as the game's enemies)
				const V d     = at - eye;
				const float q = fmaxf(d.len(), 1.0f);
				if (!fr.angles(d, &across, &upward))
					return;
				across = fmaxf(0.0f, fabsf(across) - atan2f(45.0f, q) * 57.29578f), upward = fmaxf(0.0f, fabsf(upward) - atan2f(80.0f, q) * 57.29578f);
				s      = rate(across, upward, w, h, q, reach, crosshair);
				if (across > w || upward > h || s >= best.score)
					return;
				best.any = true, best.score = s, best.enemy = 0, best.at = at;
				best.on     = crosshair && ask(eye, fr.f, reach, 2.0f, weapon, player, &d0) == l.owner;
				last.owner  = l.owner, last.at = at, last.looked = eng->time;
				return;
			}
			for (size_t i = lines.size(); i-- > 0;) // hidden: the next
				if (lines[i].owner == l.owner)
					lines.erase(lines.begin() + (long)i);
		}
		last.none = eng->time;
	}

	// ---------------------------------------------------------------- third person, no crosshair
	// The nearest enemy round Mario, those he faces or the camera looks at before the others: kept (`lock`) till it is
	// gone, out of reach or another is a good deal nearer. Mario turns to it (the mod's faceLock).
	static float round(int s) { return s == LOWEST ? 15.0f : s == LOW ? 30.0f : s == LIGHT ? 45.0f : s == NORMAL ? 90.0f : 180.0f; } // degrees off those ways
	// Lowest and Very light: only ahead of him as he starts, let go of once it is out to the side
	bool ahead() const { return strength == LOWEST || strength == LOW; }
	bool turnMario = false; // "auto_turning": Mario turns to the enemy
	// neither he nor his weapon turns to it: none further round than a shot can leave him for
	bool limited    = false;
	float limitFace = 0;
	bool within(const V& d) const { return !limited || fabsf(remainderf(yawOf(d) - limitFace, 360.0f)) < 75.0f; }
	struct Lock {
		bool any = false;
		SmsObject enemy = 0, body = 0; // what the shot is told it hits, the game's object it is (0: another mod's)
		uint32_t owner = 0;
		V at;
		double looked = -10;
	};
	Lock locks[2];

	struct Ways {
		float face, cam; // degrees (SmsPlayer.yaw's)
		bool haveCam;
		float off(float yaw) const
		{
			const float a = fabsf(remainderf(yaw - face, 360.0f));
			return haveCam ? fminf(a, fabsf(remainderf(yaw - cam, 360.0f))) : a;
		}
	};
	static float yawOf(const V& d) { return atan2f(d.x, d.z) * 57.29578f; }
	// how good a one is, less better; false when it is not to be taken
	bool worth(const Ways& ways, const V& d, float r, float reach, float* s) const
	{
		const float flat = sqrtf(d.x * d.x + d.z * d.z), l = d.len();
		if (!within(d) || l > reach || fabsf(d.y) > 250.0f + flat * 0.9f)
			return false;
		const float a = fmaxf(0.0f, ways.off(yawOf(d)) - atan2f(r, fmaxf(flat, 1.0f)) * 57.29578f);
		if (a > round(strength) && (l > 250.0f || ahead())) // (one right at him: whichever way)
			return false;
		*s = l + a * 12.0f; // (90 degrees round as 11 metres further)
		return true;
	}
	bool spot(const V& eye, const V& c, float tall, V* at) const // where of it is seen
	{
		*at = c;
		if (seen(eye, *at))
			return true;
		at->y += tall * 0.35f;
		return seen(eye, *at);
	}

	// its place now, if it is still there to be shot at
	bool still(Lock& k, int player, int weapon, const V& eye, float reach)
	{
		V c;
		float r, tall;
		if (k.body)
			return there(k.body) && !isDead(k.body) && eng->middle(k.body, &c, &r, &tall) && (c - eye).len() < reach * 1.1f && spot(eye, c, tall, &k.at);
		const V d = k.at - eye;
		return k.owner && d.len() < reach * 1.1f && middleOf(k.owner, eye, Frame(d), atan2f(120.0f, fmaxf(d.len(), 60.0f)) * 57.29578f, reach * 1.1f, weapon, player, &k.at);
	}
	SmsObject list[256];
	int listed = 0;
	bool there(SmsObject o) const // among the enemies just listed (a dead one's object may be gone)
	{
		for (int i = 0; i < listed; i++)
			if (list[i] == o)
				return true;
		for (int i = 0; i < bossCount; i++)
			if (bosses[i] == o)
				return true;
		return false;
	}
	bool bossOpen(SmsObject o)
	{
		SmsWaterMeter m;
		return eng->api->actor->kind(o) != SMS_KIND_OTHER && !(eng->meter(o, &m) && !m.open);
	}

	// Looked for 10 times a second; where it is, each tick
	const Lock& around(int player, int weapon, const V& eye, const Ways& ways, float reach)
	{
		Lock& k = locks[player & 1];
		if (strength == OFF || !eng->ready()) {
			k = Lock();
			return k;
		}
		const SmsVec3 e = eye.s();
		listed          = eng->api->actor->near(&e, reach * 1.1f + 200.0f, SMS_ACTOR_FLAG_SMALL_ENEMY, list, 256);
		listed          = listed < 256 ? listed : 256;
		lookForBosses(eye);
		if (k.any && (!still(k, player, weapon, eye, reach) || !within(k.at - eye) || (ahead() && ways.off(yawOf(k.at - eye)) > round(strength) + 15.0f)))
			k.any = false;
		if (k.any && k.body && eng->hasKinds() && eng->kindOf(k.body) != SMS_KIND_SMALL_ENEMY && !bossOpen(k.body))
			k.any = false;
		if (eng->time >= k.looked && eng->time - k.looked < (k.any ? 0.25 : 0.1))
			return k;
		k.looked = eng->time;
		float best = 1e9f, s;
		if (k.any) // another only when it is a good deal nearer
			best = worth(ways, k.at - eye, 50.0f, reach * 1.1f, &s) ? s * 0.6f : 1e9f;
		V c, at;
		float r, tall;
		for (int i = 0; i < listed + bossCount; i++) {
			const bool boss   = i >= listed;
			const SmsObject o = boss ? bosses[i - listed] : list[i];
			if ((boss ? !bossOpen(o) : isDead(o)) || !eng->middle(o, &c, &r, &tall) || !worth(ways, c - eye, r, reach, &s) || s >= best || !spot(eye, c, tall, &at))
				continue;
			const int kd = boss ? eng->api->actor->kind(o) : 0;
			best = s, k.any = true, k.body = o, k.owner = 0, k.at = at;
			k.enemy = boss && kd != SMS_KIND_SHADOW_MARIO && kd != SMS_KIND_PROTO_PIRANHA ? 0 : o;
		}
		if (!theirs || !theirs->shotEvent)
			return k;
		// other mods': lines all round, level, up and down
		const float far_ = fminf(reach, 2500.0f);
		int tries = 0;
		lines.clear();
		for (int u = -2; u <= 2; u++)
			for (int a = 0; a < 48; a++) {
				const float yaw = ways.face + 7.5f * (float)a, p = 15.0f * (float)u / 57.29578f;
				const V way(sinf(yaw / 57.29578f) * cosf(p), sinf(p), cosf(yaw / 57.29578f) * cosf(p));
				Line l;
				l.owner = ask(eye, way, far_, 110.0f, weapon, player, &l.dist);
				if (!l.owner || !worth(ways, way * (l.dist + 130.0f), 50.0f, reach, &s) || s >= best)
					continue;
				l.across = yaw, l.upward = s, l.dist = p; // (its way, how good it is)
				lines.push_back(l);
			}
		while (tries < 6 && !lines.empty()) {
			size_t pick = 0;
			for (size_t i = 1; i < lines.size(); i++)
				if (lines[i].upward < lines[pick].upward)
					pick = i;
			const Line l = lines[pick];
			tries++;
			const float yaw = l.across / 57.29578f;
			const V way(sinf(yaw) * cosf(l.dist), sinf(l.dist), cosf(yaw) * cosf(l.dist));
			float d = 0;
			if (ask(eye, way, far_, 110.0f, weapon, player, &d) == l.owner
			    && middleOf(l.owner, eye, Frame(way), atan2f(180.0f, fmaxf(d, 60.0f)) * 57.29578f, far_ + 200.0f, weapon, player, &at)) {
				k.any = true, k.enemy = k.body = 0, k.owner = l.owner, k.at = at;
				return k;
			}
			for (size_t i = lines.size(); i-- > 0;)
				if (lines[i].owner == l.owner)
					lines.erase(lines.begin() + (long)i);
		}
		return k;
	}

	// The enemy to shoot at from `eye` aiming along f: with a crosshair (first person, the shoulder aim), or ahead of
	// Mario. `zoom`: the view zoomed in (1 not): the cone as much smaller.
	Found find(int player, int weapon, const V& eye, const V& f, float reach, bool crosshair, float zoom)
	{
		Found best;
		if (strength == OFF || !eng->ready() || f.len() < 0.5f)
			return best;
		const float w = crosshair ? cone(strength) * zoom : wide(strength), h = crosshair ? w : high(strength);
		const Frame fr(f);
		games(best, eye, fr, w, h, reach, crosshair);
		reach = fminf(reach, crosshair ? 5000.0f : 2500.0f);
		mods(best, eye, fr, w, h, reach, crosshair, weapon, player);
		return best;
	}

	// The Chainsaw: the way from Mario to the nearest enemy in front of him that he could reach with a step
	bool beside(int player, const V& at, V* way)
	{
		if (strength == OFF || !eng->ready())
			return false;
		const float w = wide(strength) + 15.0f, reach = 220.0f;
		const Frame fr(*way);
		float best = 1e9f;
		V to;
		SmsObject near_[64];
		const SmsVec3 e = (at + V(0, 70, 0)).s();
		int n           = eng->api->actor->near(&e, reach + 150.0f, SMS_ACTOR_FLAG_SMALL_ENEMY, near_, 64);
		n               = n < 64 ? n : 64;
		for (int i = 0; i < n; i++) {
			V c;
			float r, tall, across, upward;
			if (isDead(near_[i]) || !eng->middle(near_[i], &c, &r, &tall) || fabsf(c.y - at.y - 70.0f) > 60.0f + tall * 0.5f + 60.0f)
				continue;
			const V d     = V(c.x - at.x, 0, c.z - at.z);
			const float l = d.len() - r;
			if (l > reach || !fr.angles(d, &across, &upward) || fabsf(across) > w)
				continue;
			const float s = l + fabsf(across) * 2.0f;
			if (s < best && seen(at + V(0, 70, 0), c))
				best = s, to = d.unit();
		}
		if (theirs && theirs->shotEvent) {
			uint32_t who[32];
			int many = 0, pick = -1;
			for (int i = 0; i < 32; i++) {
				const float a = -w + 2.0f * w * (float)i / 31.0f;
				float d       = 0;
				who[i]        = ask(at + V(0, 70, 0), fr.off(a, 0), reach, 20.0f, 10, player, &d);
				if (who[i] && d + fabsf(a) * 2.0f < best)
					best = d + fabsf(a) * 2.0f, pick = i;
			}
			float sum = 0;
			for (int i = 0; i < 32 && pick >= 0; i++) // (the middle of it)
				if (who[i] == who[pick])
					sum += -w + 2.0f * w * (float)i / 31.0f, many++;
			if (many)
				to = fr.off(sum / (float)many, 0);
		}
		if (best > 1e8f)
			return false;
		*way = to;
		return true;
	}
};

} // namespace autoaim
