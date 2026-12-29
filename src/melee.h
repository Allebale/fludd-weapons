// Punches and kicks (Allebale), as in Super Mario 64: B standing or walking slowly punches, punches again, then kicks,
// anybody there or not; in the air, slower than a run, B is a jump kick, once a jump. Running, B is the game's dive as
// ever, unless an enemy is right in front. The game's own B comes first: a talk, and what he can pick up (the punch
// goes with the game's reach for something, TAKE_POSE, which still takes it). Or a key of its own any time. His own
// animations (player->play_anim, a game that has it). An enemy hit is knocked back along the ground, one punch defeats
// a small one (as there); it goes back a moment first. (Enemies fall very slowly, gravity 0.15 a tick: a small lift
// goes high.)
//
// Told to other mods: "fludd-weapons.melee" (HitAt), for Brutal Mario.
#pragma once
#include "saw.h"

namespace melee {

using shots::V;

struct HitAt {
	SmsObject enemy;
	SmsVec3 at, way;
	int kick;   // 0 a punch, 1 a kick
	int corpse; // out: it is a corpse of the other mod's, pushed on: not counted as a hit
};

const uint32_t kSwing = 0x193A, kPunchHit = 0x1818, kKickHit = 0x181C; // MSD_SE_MA_FENCE_PUNCH, _KICK_ENEMY, _KICK_ENEMY_5
// what he does: reaching for something, picking it up, throwing it, putting it down
const uint32_t kTakePose = 0x384, kTake = 0x383, kPitch = 0x80000588, kPut = 0x80000387, kJumpThrow = 0x820008AB;
const float kRun      = 15.0f; // the game's mDoJumpCatchSp: faster, B on the ground is a dive
const uint32_t kStars = 0x39;                                          // PARTICLE_MS_M_AMIATTACK

struct Fists {
	shots::Engine* eng     = nullptr;
	others::Others* others = nullptr;
	saw::Chainsaw* saw     = nullptr;
	saw::Tools tools;
	uint32_t hitEvent = 0;
	// the menu's
	bool on = true, byButton = true;
	bool like64 = true;     // B with nobody there too
	int toDefeat = 1;
	float push   = 1.0f;

	struct Player {
		bool wasB = false, eaten = false, wasKey = false;
		bool again = false;     // pressed during a blow: the next one after it
		int blow = -1;          // 0, 1 a punch, 2 a kick; -1 none
		bool air = false, landed = false;
		double began = -10, ended = -10;
		int last = -1;          // the last one, for the next in the row
		bool holds = false;     // something in his hands (statusAsked)
		bool jumpKicked = false; // in this jump
	};
	Player ps[2];
	struct Count {
		SmsObject o = 0;
		int hits    = 0;
		double last = 0;
	};
	Count counts[32];
	struct Flying { // defeated once it has flown a little
		SmsObject o;
		double at;
		int player;
	};
	std::vector<Flying> flying;

	const SmsApi* api() const { return eng->api; }

	bool mario(SmsPlayer* m) const
	{
		*m      = SmsPlayer();
		m->size = sizeof *m;
		return api()->player->get(m) && m->valid && m->health > 0;
	}
	// he can: on his feet or in a jump of his, not on Yoshi, in water, holding on to something, knocked about
	static bool able(const SmsPlayer& m)
	{
		if (m.on_yoshi || m.in_water || (m.status & 0x30200000u))
			return false;
		return !(m.status & 0x820000u); // (hurt, thrown, knocked down; diving, pounding the ground)
	}
	static V facing(const SmsPlayer& m) { return V(sinf(m.yaw / 57.29578f), 0, cosf(m.yaw / 57.29578f)); }

	// a small enemy he would hit: `reach` ahead of him, the nearest first
	int within(const SmsPlayer& m, float reach, SmsObject* out, int most)
	{
		const V at(m.position), way = facing(m);
		SmsObject seen[48];
		const SmsVec3 c = (at + V(0, 70, 0)).s();
		int n           = api()->actor->near(&c, reach + 350.0f, SMS_ACTOR_FLAG_SMALL_ENEMY, seen, 48), found = 0;
		n               = n < 48 ? n : 48;
		for (int i = 0; i < n && found < most; i++) {
			if ((api()->actor->flags(seen[i]) & (SMS_ACTOR_FLAG_DEAD | SMS_ACTOR_FLAG_HIDDEN)) || saw->isCut(seen[i]))
				continue;
			SmsVec3 p;
			float r = 50, h = 80;
			if (!api()->game->object_position(seen[i], &p))
				continue;
			api()->actor->hit_size(seen[i], &r, &h);
			const float x = p.x - at.x, z = p.z - at.z, d = sqrtf(x * x + z * z);
			if (d - r > reach || p.y > at.y + 170.0f || p.y + h < at.y - 40.0f)
				continue;
			if (d > r * 0.5f + 30.0f && (x * way.x + z * way.z) / d < 0.5f) // 60 degrees either side
				continue;
			out[found++] = seen[i];
		}
		return found;
	}

	// B on the controller, before the game: taken when it is a punch
	void padRead(int pl, SmsPadStatus& s, bool playing, bool key)
	{
		Player& p    = ps[pl & 1];
		const bool b = (s.buttons & SMS_PAD_B) != 0, pressed = b && !p.wasB, keyed = key && !p.wasKey;
		p.wasB = b, p.wasKey = key;
		if (!b)
			p.eaten = false;
		if (on && playing && (pressed || keyed)) {
			SmsPlayer m;
			SmsObject one[1];
			if (mario(&m) && able(m) && !p.holds) {
				const bool busy = p.blow >= 0 || eng->time - p.ended < 0.25;
				if (m.on_ground)
					p.jumpKicked = false;
				// in the air, slower than a run (the game's own bound for a dive from one): a jump kick, not a dive
				const bool jumpKick = like64 && !m.on_ground && !p.jumpKicked && !(s.buttons & SMS_PAD_L) && m.forward_speed < kRun;
				if (keyed || (byButton && ((busy && (m.on_ground || p.blow >= 0)) || jumpKick || within(m, 130.0f, one, 1) > 0))) {
					if (pressed)
						p.eaten = true;
					if (p.blow >= 0)
						p.again = true;
					else
						start(pl, m);
				}
			}
		}
		if (p.eaten)
			s.buttons &= (uint16_t)~SMS_PAD_B;
	}

	// Mario asks for a status (player 1's): his reach for something in front of him, B on the ground, is a punch too
	void statusAsked(uint32_t to, bool playing)
	{
		Player& p = ps[0];
		if (to == kTake)
			p.holds = true;
		else if (to == kPitch || to == kPut || to == kJumpThrow || (to & 0x20000u))
			p.holds = false;
		SmsPlayer m;
		if (to != kTakePose || !on || !byButton || !like64 || !playing || p.holds || p.blow >= 0 || !mario(&m) || !able(m))
			return;
		start(0, m);
	}

	void start(int pl, const SmsPlayer& m)
	{
		Player& p = ps[pl & 1];
		p.air     = !m.on_ground;
		p.blow    = p.air ? 2 : (p.last < 0 || p.last >= 2 || eng->time - p.ended > 0.7) ? 0 : p.last + 1;
		p.began = eng->time, p.landed = p.again = false;
		if (p.air && !p.jumpKicked) { // up a little with it, as there
			p.jumpKicked = true;
			SmsVec3 v = m.velocity;
			if (like64 && v.y < 10.0f && v.y > -12.0f)
				v.y = 10.0f, api()->player->set_velocity(&v);
		}
		if (tools.anim) {
			if (p.blow < 2)
				tools.anim("fence_punch", 1.6f);
			else if (!tools.anim(p.air ? "jkick" : "door_kick", 1.5f))
				tools.anim("jkick", 1.5f);
		}
		const SmsVec3 at = (V(m.position) + V(0, 80, 0)).s();
		if (SHOTS_HAS(api()->audio, SmsAudioApi, play_sound_at))
			api()->audio->play_sound_at(kSwing, &at);
	}

	// each player's, each tick
	void tick(int pl)
	{
		Player& p = ps[pl & 1];
		if (p.blow < 0)
			return;
		SmsPlayer m;
		if (!mario(&m)) {
			p.blow = -1, p.again = false;
			return;
		}
		const float t = (float)(eng->time - p.began), when = p.blow == 2 ? 0.14f : 0.10f, lasts = p.blow == 2 ? 0.42f : 0.27f;
		if (!p.landed && t >= when) {
			p.landed = true;
			land(pl, p, m);
		}
		if (t >= lasts) {
			p.last = p.blow, p.ended = eng->time, p.blow = -1;
			if (p.again && able(m))
				start(pl, m);
			p.again = false;
		}
	}
	void land(int pl, Player& p, const SmsPlayer& m)
	{
		const bool kick = p.blow == 2;
		const V at(m.position), way = facing(m);
		SmsObject hit[6];
		const int n = within(m, kick ? 150.0f : 135.0f, hit, 6);
		for (int i = 0; i < n; i++)
			strike(pl, hit[i], at, way, kick);
		others->strike(*eng, pl, 11, at + way * 5.0f + V(0, 65, 0), at + way * 125.0f + V(0, 65, 0), 55.0f, 1.0f / (float)(toDefeat > 0 ? toDefeat : 1));
	}
	void strike(int pl, SmsObject o, const V& from, const V& ahead, bool kick)
	{
		if (eng->breakFrozen && eng->breakFrozen(eng->breakCtx, o))
			return;
		SmsVec3 p;
		if (!api()->game->object_position(o, &p))
			return;
		float r = 50, h = 80;
		api()->actor->hit_size(o, &r, &h);
		V way(p.x - from.x, 0, p.z - from.z);
		way = way.len() > 20.0f ? (way.unit() + ahead).unit() : ahead;
		HitAt e = HitAt();
		e.enemy = o, e.way = way.s(), e.kick = kick;
		e.at = V(p.x - way.x * r * 0.8f, fminf(fmaxf(from.y + (kick ? 60.0f : 85.0f), p.y + h * 0.25f), p.y + h * 0.8f), p.z - way.z * r * 0.8f).s();
		if (SHOTS_HAS(api()->game, SmsGameApi, particle))
			api()->game->particle(kStars, &e.at);
		if (SHOTS_HAS(api()->audio, SmsAudioApi, play_sound_at))
			api()->audio->play_sound_at(kick ? kKickHit : kPunchHit, &e.at);
		if (hitEvent)
			api()->core->emit(eng->mod, hitEvent, &e, sizeof e);
		if (e.corpse)
			return;
		for (size_t i = 0; i < flying.size(); i++)
			if (flying[i].o == o)
				return;
		Count* c = nullptr;
		for (int i = 0; i < 32; i++)
			if (counts[i].o == o || (!c && (!counts[i].o || eng->time - counts[i].last > 5.0)))
				if (c = &counts[i], counts[i].o == o)
					break;
		if (!c)
			c = &counts[0];
		if (c->o != o || eng->time - c->last > 5.0)
			*c = Count(), c->o = o;
		c->last = eng->time, c->hits++;
		const bool last  = c->hits >= toDefeat;
		// Brutal Mario with corpses on (its "Rolling corpses burst after..." setting): the last hit leaves a corpse it rolls
		// about and bursts after those seconds, as the Submachine gun's kills
		shots::Engine::ShotAt body;
		if (last && eng->brutal && eng->brutalCorpses && eng->corpseEvent && eng->shotAt(o, way.x, way.z, shots::SMG, body)) {
			c->o = 0, c->hits = 0;
			api()->core->log(eng->mod, SMS_LOG_INFO, "an enemy made a corpse by a %s (Brutal Mario)", kick ? "kick" : "punch");
			api()->core->emit(eng->mod, eng->corpseEvent, &body, sizeof body);
			return;
		}
		const bool walks = (api()->actor->flags(o) & SMS_ACTOR_FLAG_WALKS) != 0;
		shove(o, way, (last ? 36.0f : kick ? 24.0f : 13.0f) * push, last ? (kick ? 5.0f : 3.5f) : kick ? 2.0f : 0.0f, walks);
		if (!last)
			return;
		c->o = 0, c->hits = 0;
		api()->core->log(eng->mod, SMS_LOG_INFO, "an enemy defeated by a %s", kick ? "kick" : "punch");
		if (walks && push > 0.0f) {
			Flying f;
			f.o = o, f.at = eng->time + 0.3, f.player = pl;
			flying.push_back(f);
		} else
			defeat(o);
	}
	void shove(SmsObject o, const V& way, float speed, float lift, bool walks)
	{
		if (!walks)
			return;
		if (shots::Engine::Hit* h = eng->hitOf(o))
			h->vx = way.x * speed, h->vz = way.z * speed, h->last = eng->time;
		SmsVec3 v;
		if (lift > 0.0f && api()->actor->velocity(o, &v)) {
			v.y = lift * fminf(push, 1.5f);
			api()->actor->set_velocity(o, &v);
			api()->actor->set_flags(o, SMS_ACTOR_FLAG_AIRBORNE, 0);
		}
	}
	void defeat(SmsObject o)
	{
		const uint32_t f = api()->actor->flags(o);
		if (!f || (f & SMS_ACTOR_FLAG_DEAD))
			return; // (against a wall: the game's own defeat already)
		eng->tellDefeat(o);
		api()->actor->defeat(o);
	}
	void flyingTick()
	{
		for (size_t i = 0; i < flying.size();)
			if (eng->time >= flying[i].at) {
				const SmsObject o = flying[i].o;
				flying.erase(flying.begin() + i);
				defeat(o);
			} else
				i++;
	}
	void reset()
	{
		flying.clear();
		for (int i = 0; i < 2; i++)
			ps[i] = Player();
		for (int i = 0; i < 32; i++)
			counts[i] = Count();
	}
};

} // namespace melee
