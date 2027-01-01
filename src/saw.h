// The Chainsaw (Allebale): no water, R held revs it and saws what is right in front of Mario. A small enemy sawn
// through is cut in half: the game draws its model cut by a plane (actor->set_cut), and each half falls, topples
// and lies there a while before it fades and the game counts it defeated. On a game without set_cut the enemy is
// simply defeated. Its sounds are recordings of the Freedoom project's (mod/sounds/chainsaw-license.txt).
//
// Told to other mods: "fludd-weapons.cut" (CutAt), for Brutal Mario's blood.
#pragma once
#include "goop.h"
#include "others.h"
#include "shots.h"

#include <stdio.h>
#include <vector>

namespace saw {

using shots::V;
typedef std::vector<int16_t> Clip;

// The game's tools newer than the SDK this mod is built with (so it still loads on the stable game): looked up by
// their place in the table, only where the table reaches them
template <typename F> F tool(const void* table, uint32_t size, size_t at)
{
	F f = nullptr;
	if (table && size >= at + sizeof(void*))
		memcpy(&f, (const char*)table + at, sizeof f);
	return f;
}
struct Cut {
	SmsVec3 at, normal;
	float above[3][4], below[3][4];
	SmsColor inside;
};
typedef int (*SetStill)(SmsObject, int);
typedef int (*SetTurn)(SmsObject, float, float, float);
typedef int (*SetAlpha)(SmsObject, float);
typedef int (*Colors)(SmsObject, SmsColor*, int);
typedef int (*SetCut)(SmsObject, const Cut*);
typedef int (*PlayAnim)(const char*, float);
enum { AT_STILL = 184, AT_TURN = 192, AT_ALPHA = 200, AT_COLORS = 240, AT_CUT = 264, AT_ANIM = 152 };

struct Tools {
	SetStill still   = nullptr;
	SetTurn turn     = nullptr;
	SetAlpha alpha   = nullptr;
	Colors colors    = nullptr;
	SetCut cut       = nullptr;
	PlayAnim anim    = nullptr;
	void find(const SmsApi* api)
	{
		const SmsActorApi* a = api->actor;
		if (!a)
			return;
		still  = tool<SetStill>(a, a->size, AT_STILL);
		turn   = tool<SetTurn>(a, a->size, AT_TURN);
		alpha  = tool<SetAlpha>(a, a->size, AT_ALPHA);
		colors = tool<Colors>(a, a->size, AT_COLORS);
		cut    = tool<SetCut>(a, a->size, AT_CUT);
		anim   = api->player ? tool<PlayAnim>(api->player, api->player->size, AT_ANIM) : nullptr;
	}
};

struct CutAt {
	SmsObject enemy;
	SmsVec3 at, normal, way; // the cut's middle, the way out of it, the way the saw goes
	int stage;               // 0 being sawn, 1 cut in two, 2 a half bleeding
	int theirs;              // out: held still by the other mod already (Brutal Mario's corpses)
};

// ---------------------------------------------------------------- its model (x right, y ahead, z up; centimetres)

inline SmsCorner corner(const V& p, const uint8_t* c, float light)
{
	SmsCorner q = SmsCorner();
	q.x = p.x, q.y = p.y, q.z = p.z;
	const float l = light < 0.25f ? 0.25f : light > 1.15f ? 1.15f : light;
	q.r = (uint8_t)fminf(255.0f, c[0] * l), q.g = (uint8_t)fminf(255.0f, c[1] * l), q.b = (uint8_t)fminf(255.0f, c[2] * l), q.a = 255;
	return q;
}
inline V cross(const V& a, const V& b) { return V(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
inline float lightOf(const V& n) { return 0.72f + 0.33f * n.z + 0.12f * n.x - 0.05f * n.y; }
// a flat face, its corners in order round it, facing `out`'s way (whichever way they were listed)
inline void face(std::vector<SmsCorner>& m, const std::vector<V>& p, const V& out, const uint8_t* c)
{
	const float l = lightOf(out.unit());
	const bool flip = cross(p[1] - p[0], p[2] - p[0]).dot(out) < 0.0f;
	for (size_t i = 1; i + 1 < p.size(); i++) {
		m.push_back(corner(p[0], c, l));
		m.push_back(corner(p[flip ? i + 1 : i], c, l));
		m.push_back(corner(p[flip ? i : i + 1], c, l));
	}
}
// a shape cut out of the y z plane (convex, round it in order), from x0 to x1, its edges bevelled by `b`
inline void slab(std::vector<SmsCorner>& m, const std::vector<V>& s, float x0, float x1, float b, const uint8_t* c)
{
	V mid;
	for (size_t i = 0; i < s.size(); i++)
		mid = mid + s[i] * (1.0f / s.size());
	const size_t n = s.size();
	std::vector<V> in(n);
	for (size_t i = 0; i < n; i++) {
		const V d = s[i] - mid;
		in[i]     = mid + d * (1.0f - b / fmaxf(d.len(), b * 1.5f));
	}
	std::vector<V> left(n), right(n);
	for (size_t i = 0; i < n; i++)
		left[i] = V(x0, in[i].y, in[i].z), right[i] = V(x1, in[i].y, in[i].z);
	face(m, left, V(-1, 0, 0), c), face(m, right, V(1, 0, 0), c);
	for (size_t i = 0; i < n; i++) {
		const size_t j = (i + 1) % n;
		V out = V(0, s[j].z - s[i].z, -(s[j].y - s[i].y)).unit();
		if (out.dot((s[i] + s[j]) * 0.5f - mid) < 0)
			out = out * -1.0f;
		const V a(x0 + b, s[i].y, s[i].z), bb(x0 + b, s[j].y, s[j].z), a1(x1 - b, s[i].y, s[i].z), b1(x1 - b, s[j].y, s[j].z);
		face(m, {a, bb, b1, a1}, out, c);
		if (b > 0.0f) {
			face(m, {left[i], left[j], bb, a}, out + V(-1, 0, 0), c);
			face(m, {right[i], right[j], b1, a1}, out + V(1, 0, 0), c);
		}
	}
}
inline void box(std::vector<SmsCorner>& m, const V& a, const V& b, float bevel, const uint8_t* c)
{
	slab(m, {V(0, a.y, a.z), V(0, b.y, a.z), V(0, b.y, b.z), V(0, a.y, b.z)}, a.x, b.x, bevel, c);
}

const float kBar = 72.0f, kBarHigh = 6.5f; // the bar: how long, half how high
// round the bar's edge: `s` 0 to 1, where and which way out
inline V barEdge(float s, float grow, V* out)
{
	const float h = kBarHigh + grow, straight = kBar - kBarHigh, arc = 3.14159265f * kBarHigh, all = 2 * straight + arc;
	float d = (s - floorf(s)) * all;
	V o;
	V p;
	if (d < straight)
		o = V(0, 0, 1), p = V(0, d, h);
	else if (d < straight + arc) {
		const float a = (d - straight) / arc * 3.14159265f;
		o = V(0, sinf(a), cosf(a)), p = V(0, straight + sinf(a) * h, cosf(a) * h);
	} else
		o = V(0, 0, -1), p = V(0, straight - (d - straight - arc), -h);
	if (out)
		*out = o;
	return p;
}

inline std::vector<SmsCorner> bodyModel()
{
	static const uint8_t kRed[] = {214, 62, 34}, kDark[] = {46, 46, 52}, kGrip[] = {30, 30, 34}, kSteel[] = {176, 182, 192},
	                     kGrey[] = {104, 108, 118}, kYellow[] = {246, 196, 52};
	std::vector<SmsCorner> m;
	// the engine: a sloped red housing, a dark block under it, the recoil starter's round plate, the exhaust
	slab(m, {V(0, -34, -9), V(0, -1, -9), V(0, 1, -2), V(0, -2, 9), V(0, -12, 13), V(0, -30, 11), V(0, -36, 3)}, -8, 8, 2.0f, kRed);
	box(m, V(-6.5f, -33, -13), V(6.5f, -3, -8), 1.0f, kDark);
	std::vector<V> disc, hub;
	for (int i = 0; i < 12; i++) {
		const float a = i * 6.2831853f / 12.0f;
		disc.push_back(V(0, -18 + cosf(a) * 8.0f, 1 + sinf(a) * 8.0f)), hub.push_back(V(0, -18 + cosf(a) * 3.0f, 1 + sinf(a) * 3.0f));
	}
	slab(m, disc, -10.5f, -7.0f, 1.0f, kDark), slab(m, hub, -11.6f, -10.0f, 0.5f, kYellow);
	box(m, V(8, -30, -4), V(12, -18, 3), 1.0f, kGrey);
	box(m, V(12, -26, -2), V(14, -22, 1), 0.4f, kDark);
	box(m, V(-8.4f, -28, 7.0f), V(8.4f, -8, 8.4f), 0.3f, kYellow); // a stripe
	// the clutch cover the bar comes out of, two nuts
	slab(m, {V(0, -14, -8), V(0, 4, -7), V(0, 8, 0), V(0, 4, 7), V(0, -14, 8)}, 3, 9.5f, 1.2f, kDark);
	box(m, V(9, -4, -2), V(10.6f, -1, 1), 0.4f, kSteel), box(m, V(9, 1, -2), V(10.6f, 4, 1), 0.4f, kSteel);
	// the front handle, over the top, and the hand guard before it
	box(m, V(-12, -12, -6), V(-9, -8, 20), 0.8f, kGrip), box(m, V(9, -12, 6), V(12, -8, 20), 0.8f, kGrip);
	box(m, V(-12, -12, 18), V(12, -8, 22), 1.0f, kGrip);
	slab(m, {V(0, -3, 9), V(0, 0, 9), V(0, 4, 21), V(0, 2, 22)}, -10, 10, 0.4f, kDark);
	// the rear handle: a loop behind
	box(m, V(-3, -56, 4), V(3, -33, 9), 1.0f, kGrip), box(m, V(-3, -56, -12), V(3, -51, 6), 1.0f, kGrip);
	box(m, V(-3, -56, -13), V(3, -32, -9), 1.0f, kGrip), box(m, V(-1.2f, -44, 0), V(1.2f, -41, 5), 0.3f, kRed);
	// the bar
	static const uint8_t kBarCol[] = {204, 208, 216};
	std::vector<V> bar;
	bar.push_back(V(0, -4, -kBarHigh)), bar.push_back(V(0, -4, kBarHigh));
	for (int i = 0; i <= 8; i++) {
		const float a = i * 3.14159265f / 8.0f;
		bar.push_back(V(0, kBar - kBarHigh + sinf(a) * kBarHigh, cosf(a) * kBarHigh));
	}
	slab(m, bar, -1.1f, 1.1f, 0.6f, kBarCol);
	box(m, V(-1.4f, 14, -1.2f), V(1.4f, 50, 1.2f), 0.2f, kGrey); // the slot along it
	return m;
}
// the chain, `phase` 0 to 1 of a tooth further on
inline std::vector<SmsCorner> chainModel(float phase)
{
	static const uint8_t kLink[] = {74, 76, 84}, kTooth[] = {232, 234, 240};
	std::vector<SmsCorner> m;
	const int n = 22;
	for (int i = 0; i < n; i++) { // the links: a band round the bar, short pieces
		V o0, o1;
		const float s0 = (i + phase) / n, s1 = (i + phase + 0.86f) / n;
		if (s1 >= 1.0f && s0 < 1.0f)
			continue; // (inside the engine)
		const V a = barEdge(s0, 0.0f, &o0), b = barEdge(s1, 0.0f, &o1);
		slab(m, {a, b, b + o1 * 1.9f, a + o0 * 1.9f}, -1.7f, 1.7f, 0.2f, kLink);
		if (i % 2 == 0) { // a tooth, raked the way it runs
			V ot;
			const V c = barEdge((s0 * 0.35f + s1 * 0.65f), 0.0f, &ot);
			slab(m, {a + o0 * 1.8f, c + ot * 1.8f, b + o1 * 5.0f, c + ot * 5.2f}, -1.9f, 1.9f, 0.2f, kTooth);
		}
	}
	return m;
}
// a rod one long the y way, one across, to be stretched between two places
inline std::vector<SmsCorner> rodModel()
{
	static const uint8_t kRod[] = {128, 132, 142};
	std::vector<SmsCorner> m;
	box(m, V(-0.5f, 0, -0.5f), V(0.5f, 1, 0.5f), 0.12f, kRod);
	return m;
}

// ---------------------------------------------------------------- frames: rows of a 3x4

struct M {
	float m[3][4];
};
inline M mul(const M& a, const M& b)
{
	M r;
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 4; j++)
			r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j] + (j == 3 ? a.m[i][3] : 0.0f);
	return r;
}
inline V apply(const M& a, const V& p)
{
	return V(a.m[0][0] * p.x + a.m[0][1] * p.y + a.m[0][2] * p.z + a.m[0][3], a.m[1][0] * p.x + a.m[1][1] * p.y + a.m[1][2] * p.z + a.m[1][3],
	         a.m[2][0] * p.x + a.m[2][1] * p.y + a.m[2][2] * p.z + a.m[2][3]);
}
// turned by `a` about the unit axis `u`, then moved
inline M about(const V& u, float a, const V& to)
{
	const float c = cosf(a), s = sinf(a), t = 1 - c;
	const M r = {{{t * u.x * u.x + c, t * u.x * u.y - s * u.z, t * u.x * u.z + s * u.y, to.x},
	              {t * u.x * u.y + s * u.z, t * u.y * u.y + c, t * u.y * u.z - s * u.x, to.y},
	              {t * u.x * u.z - s * u.y, t * u.y * u.z + s * u.x, t * u.z * u.z + c, to.z}}};
	return r;
}
inline M scaled(float k)
{
	const M r = {{{k, 0, 0, 0}, {0, k, 0, 0}, {0, 0, k, 0}}};
	return r;
}

// ---------------------------------------------------------------- the halves of an enemy cut in two

struct Half {
	V pivot, off, vel, axis; // its own middle; how far it has gone; the way it topples
	float ang = 0, turn = 0, hold = 0; // radians so far, a second; seconds before it topples
	float tall = 0, wide = 0;          // half its height, half its width
	bool down = false;
	M place() const
	{
		M r         = about(axis, ang, V());
		const V at  = pivot + off - apply(r, pivot);
		r.m[0][3] = at.x, r.m[1][3] = at.y, r.m[2][3] = at.z;
		return r;
	}
};
struct Cutting {
	SmsObject o = 0;
	V at, normal, way;
	Half half[2]; // the one on the normal's side, the other
	SmsColor inside;
	float age = 0, life = 0, bled = 0;
	double lastFloor[2] = {0, 0};
};
const float kFade = 0.6f, kFall = 1900.0f; // seconds; units a second, each second

// one half on, `dt` seconds: falling, landing on `floor`, toppling till it lies
inline void fall(Half& h, float floor, float dt)
{
	h.vel.y -= kFall * dt;
	h.off = h.off + h.vel * dt;
	const float kFlat = 1.5707963f;
	if (h.hold > 0)
		h.hold -= dt;
	else if (h.ang < kFlat) {
		if (h.down || h.turn < 1.0f)
			h.turn += (2.0f + 9.0f * sinf(h.ang)) * dt;
		h.ang += h.turn * dt;
		if (h.ang >= kFlat)
			h.ang = kFlat, h.turn = 0;
	}
	const float low = floor + h.tall * fabsf(cosf(h.ang)) + h.wide * fabsf(sinf(h.ang)); // as low as its middle can be
	const float y   = h.pivot.y + h.off.y;
	if (y <= low) {
		h.off.y += low - y;
		const bool hard = h.vel.y < -320.0f;
		h.vel.y         = hard ? h.vel.y * -0.28f : 0.0f;
		const float keep = powf(0.02f, dt);
		h.vel.x *= keep, h.vel.z *= keep;
		h.down = true;
	}
}
// an enemy cut: where (p its feet, r and h its size), the saw's way (level, unit), top to bottom or across
inline Cutting cutUp(const V& p, float r, float h, const V& way, bool upright, float rnd)
{
	Cutting c;
	const V up(0, 1, 0), right = cross(way, up);
	c.way = way;
	const float side = rnd < 0.5f ? 1.0f : -1.0f;
	if (upright) {
		c.at     = p + up * (h * 0.5f);
		c.normal = right;
		for (int i = 0; i < 2; i++) {
			Half& f  = c.half[i];
			const V d = right * (i ? -1.0f : 1.0f);
			f.pivot = p + d * (r * 0.4f) + up * (h * 0.5f), f.tall = h * 0.5f, f.wide = r * 0.4f;
			f.axis = cross(up, d), f.turn = 0.6f, f.hold = 0.08f;
			f.vel = d * 60.0f;
		}
		return c;
	}
	c.normal = (up + right * (0.28f * side) + way * -0.08f).unit();
	c.at     = p + up * (h * 0.52f);
	Half& t = c.half[0];
	Half& b = c.half[1];
	t.pivot = p + up * (h * 0.76f), t.tall = h * 0.24f, t.wide = r * 0.7f;
	t.vel = way * (130.0f + 90.0f * rnd) + right * (-70.0f * side) + up * 330.0f; // off the low side of the cut
	t.axis = cross(up, (way + right * (-0.6f * side)).unit()), t.turn = 3.4f;
	b.pivot = p + up * (h * 0.26f), b.tall = h * 0.26f, b.wide = r * 0.7f;
	b.axis = cross(up, (way * -0.5f + right * side).unit()), b.turn = 0.35f, b.hold = 0.45f;
	return c;
}

// ---------------------------------------------------------------- the saw

struct Chainsaw {
	shots::Engine* eng  = nullptr;
	others::Others* others = nullptr;
	const goop::PartsLite* parts = nullptr;
	Tools tools;
	uint32_t cutEvent = 0;
	// the menu's
	float need = 0.4f, lies = 5.0f, volume = 1.0f;
	bool defeats = true;

	struct Player {
		bool out = false, revving = false;
		float rev = 0, bite = 0; // 0 to 1: how far it is revved up, and in something
		SmsObject in = 0;        // what it is sawing
		float sawn = 0;
		bool held = false; // (held still while it is sawn)
		double tell = 0, bosses = 0, reach = 0;
		double nextSound = 0;
		size_t at = 0;
		const Clip* playing = nullptr;
	};
	Player ps[2];
	std::vector<Cutting> cuts;
	struct Gone {
		SmsObject o;
		double until;
	};
	std::vector<Gone> gone; // defeated out of sight: their size put back after
	Clip start, idle, revs, cutting, slice;
	bool clipsRead = false;

	SmsMesh body = 0, bodyBlood = 0, chain[4] = {0, 0, 0, 0}, rod = 0;
	uint32_t bloodMade = 0;
	bool made = false;

	const SmsApi* api() const { return eng->api; }
	bool canCut() const { return tools.cut && tools.still; }

	void readClips()
	{
		clipsRead = true;
		const std::string dir = std::string(api()->core->mod_dir(eng->mod)) + "/sounds/";
		const char* const names[4] = {"saw_start.raw", "saw_idle.raw", "saw_rev.raw", "saw_cut.raw"};
		Clip* const into[4]        = {&start, &idle, &revs, &cutting};
		for (int i = 0; i < 4; i++)
			if (FILE* f = fopen((dir + names[i]).c_str(), "rb")) {
				fseek(f, 0, SEEK_END);
				const long n = ftell(f);
				fseek(f, 0, SEEK_SET);
				into[i]->resize((size_t)(n > 0 ? n / 2 : 0));
				if (!into[i]->empty() && fread(&(*into[i])[0], 2, into[i]->size(), f) != into[i]->size())
					into[i]->clear();
				fclose(f);
			}
	}
	// its running sound: pieces of a loop laid over each other's ends, so it goes on without a gap
	void sound(Player& p)
	{
		if (!clipsRead)
			readClips();
		if (volume <= 0.0f || eng->time < p.nextSound || !SHOTS_HAS(api()->audio, SmsAudioApi, play_clip))
			return;
		const Clip& c = p.bite > 0.4f ? cutting : p.revving ? revs : idle;
		if (c.empty())
			return;
		if (p.playing != &c)
			p.playing = &c, p.at = 0;
		const size_t step = 32000 * 18 / 100, over = 32000 * 9 / 100, n = step + over;
		slice.resize(n);
		for (size_t i = 0; i < n; i++) {
			const float k = i < over ? (float)i / over : i >= step ? (float)(n - i) / over : 1.0f;
			slice[i]      = (int16_t)(c[(p.at + i) % c.size()] * sinf(k * 1.5707963f));
		}
		p.at        = (p.at + step) % c.size();
		p.nextSound = (eng->time - p.nextSound < 0.1 ? p.nextSound : eng->time) + 0.18;
		api()->audio->play_clip(&slice[0], (int)n, 32000, volume * (p.revving ? 0.55f : 0.28f));
	}

	bool tell(SmsObject o, const V& at, const V& normal, const V& way, int stage)
	{
		if (!cutEvent)
			return false;
		CutAt e = CutAt();
		e.enemy = o, e.at = at.s(), e.normal = normal.s(), e.way = way.s(), e.stage = stage;
		api()->core->emit(eng->mod, cutEvent, &e, sizeof e);
		return e.theirs != 0;
	}
	bool isCut(SmsObject o) const
	{
		for (size_t i = 0; i < cuts.size(); i++)
			if (cuts[i].o == o)
				return true;
		return false;
	}
	void letGo(Player& p)
	{
		if (p.in && p.held) {
			if (tools.turn)
				tools.turn(p.in, 0, 0, 0);
			if (tools.still)
				tools.still(p.in, 0);
		}
		p.in = 0, p.sawn = 0, p.held = false;
	}

	// the nearest right in front of Mario: a small enemy; with Brutal Mario a character too
	SmsObject infront(const V& m, const V& way, uint32_t kinds, V* feet, float* r, float* h)
	{
		SmsObject seen[48];
		const SmsVec3 c = (m + way * 70.0f + V(0, 70, 0)).s();
		int n           = api()->actor->near(&c, 420.0f, kinds, seen, 48);
		n               = n < 48 ? n : 48;
		SmsObject best = 0;
		float nearest  = 1e9f;
		for (int i = 0; i < n; i++) {
			if (isCut(seen[i]) || (api()->actor->flags(seen[i]) & (SMS_ACTOR_FLAG_DEAD | SMS_ACTOR_FLAG_HIDDEN)))
				continue;
			SmsVec3 p;
			float er = 50, eh = 80;
			if (!api()->game->object_position(seen[i], &p))
				continue;
			api()->actor->hit_size(seen[i], &er, &eh);
			const float x = p.x - m.x, z = p.z - m.z, ahead = x * way.x + z * way.z, side = fabsf(x * way.z - z * way.x);
			if (ahead < -20.0f || ahead - er > 125.0f || side > 45.0f + er || p.y > m.y + 175.0f || p.y + eh < m.y - 30.0f)
				continue;
			const float d = ahead + side * 0.6f - er;
			if (d < nearest)
				nearest = d, best = seen[i], *feet = V(p), *r = er, *h = eh;
		}
		return best;
	}

	// each tick, seconds: `out` it is his weapon now, `r` R held
	void tick(int pl, bool out, bool r, float dt)
	{
		Player& p = ps[pl & 1];
		SmsPlayer m = SmsPlayer();
		m.size      = sizeof m;
		if (!out || !api()->player->get(&m) || !m.valid || m.health <= 0) {
			letGo(p);
			p.out = p.revving = false, p.rev = p.bite = 0, p.playing = nullptr;
			return;
		}
		if (!p.out) { // taken out: started up
			p.out = true;
			if (!clipsRead)
				readClips();
			if (!start.empty() && volume > 0.0f && SHOTS_HAS(api()->audio, SmsAudioApi, play_clip))
				api()->audio->play_clip(&start[0], (int)start.size(), 32000, volume * 0.4f);
			p.nextSound = eng->time + 0.55;
		}
		p.revving = r;
		p.rev += ((r ? 1.0f : 0.0f) - p.rev) * fminf(1.0f, dt * 10.0f);
		const bool biting = r && work(pl, p, m, dt);
		if (!biting)
			letGo(p);
		p.bite += ((biting ? 1.0f : 0.0f) - p.bite) * fminf(1.0f, dt * 14.0f);
		sound(p);
	}

	void (*steer)(void* ctx, int player, const V& at, V* way) = nullptr;
	void* steerCtx = nullptr;
	bool work(int pl, Player& p, const SmsPlayer& m, float dt)
	{
		const float a = m.yaw / 57.29578f;
		V way(sinf(a), 0, cosf(a));
		const V at(m.position);
		if (steer) // auto aim: to the enemy beside him
			steer(steerCtx, pl, at, &way);
		reachOthers(pl, p, at, way);
		reachBosses(pl, p, at, way);
		V feet;
		float r = 0, h = 0;
		SmsObject o  = infront(at, way, SMS_ACTOR_FLAG_SMALL_ENEMY, &feet, &r, &h);
		bool person = false;
		if (!o && eng->brutal && eng->npcEvent && (o = infront(at, way, SMS_ACTOR_FLAG_CHARACTER, &feet, &r, &h)))
			person = true;
		if (!o)
			return false;
		if (o != p.in) {
			letGo(p);
			if (!person && eng->breakFrozen && eng->breakFrozen(eng->breakCtx, o))
				return true; // (frozen by ice goop: broken to pieces)
			p.in = o;
			if (!person && defeats && tools.still && !tell(o, feet + V(0, h * 0.5f, 0), way * -1.0f, way, 0))
				p.held = tools.still(o, 1) != 0; // (it can't hurt him while it is sawn)
		}
		// chips and sparks where it bites
		const float high = fminf(fmaxf(at.y + 75.0f, feet.y + h * 0.3f), feet.y + h * 0.75f);
		const V bite(feet.x - way.x * r * 0.7f, high, feet.z - way.z * r * 0.7f), right = cross(way, V(0, 1, 0));
		if (!eng->brutal || eng->random01() < 0.3f)
			eng->puff(shots::Engine::PUFF_SPARK, bite, (way * -1.0f + right * (eng->random01() * 2 - 1) + V(0, eng->random01() * 1.4f, 0)).unit() * (260.0f + 300.0f * eng->random01()),
			          1.6f + 1.4f * eng->random01(), 0.18f + 0.2f * eng->random01());
		if (eng->time >= p.tell) {
			p.tell = eng->time + 0.06;
			tell(o, bite, way * -1.0f, way, 0);
		}
		if (p.held && tools.turn) // it shakes
			tools.turn(o, 5.0f * (eng->random01() * 2 - 1), 0, 5.0f * (eng->random01() * 2 - 1));
		p.sawn += dt;
		if (p.sawn < need || (!defeats && !person))
			return true;
		if (person) {
			shots::Engine::ShotAt s;
			if (eng->shotAt(o, way.x, way.z, shots::RIFLE, s)) // (one is enough, as a Rifle shot)
				api()->core->emit(eng->mod, eng->npcEvent, &s, sizeof s);
			p.in = 0, p.sawn = -1.0f;
			return true;
		}
		if (tools.turn)
			tools.turn(o, 0, 0, 0);
		const bool held = p.held;
		p.in = 0, p.sawn = 0, p.held = false;
		cut(o, held, feet, r, h, way, !m.on_ground);
		return true;
	}

	void cut(SmsObject o, bool held, const V& feet, float r, float h, const V& way, bool upright)
	{
		if (!canCut() || lies <= 0.0f) { // (this game can't draw it in two)
			if (held)
				tools.still(o, 0);
			api()->core->log(eng->mod, SMS_LOG_INFO, "an enemy defeated by the chainsaw");
			eng->tellDefeat(o);
			api()->actor->defeat(o);
			return;
		}
		if (cuts.size() >= 16) {
			finish(cuts[0]);
			cuts.erase(cuts.begin());
		}
		Cutting c = cutUp(feet, r, h, way, upright, eng->random01());
		c.o = o, c.life = lies;
		c.inside = 0x960E0CFFu;
		SmsColor own[4];
		if (!eng->brutal) { // without the gore mod: its own colour, lighter
			c.inside = 0xECD6B4FFu;
			if (tools.colors && tools.colors(o, own, 4) > 0) {
				c.inside = 0xFFu;
				for (int k = 8; k < 32; k += 8) {
					const float v = (float)((own[0] >> k) & 255);
					c.inside |= (uint32_t)(v + (255 - v) * 0.45f) << k;
				}
			}
		}
		tools.still(o, 1);
		if (parts && parts->size >= offsetof(goop::PartsLite, freeze_anim) + sizeof(void*) && parts->freeze_anim)
			parts->freeze_anim(o, 1);
		tell(o, c.at, c.normal, way, 1);
		for (int i = 0; i < 10 && !eng->brutal; i++) {
			const V d = V(eng->random01() * 2 - 1, eng->random01(), eng->random01() * 2 - 1).unit();
			eng->puff(shots::Engine::PUFF_SPARK, c.at, d * (300.0f + 350.0f * eng->random01()), 2.2f, 0.35f);
		}
		cuts.push_back(c);
		show(cuts.back());
		api()->core->log(eng->mod, SMS_LOG_INFO, "an enemy cut in half by the chainsaw (%s)", upright ? "top to bottom" : "across");
	}
	void show(const Cutting& c)
	{
		Cut k = Cut();
		k.at = c.at.s(), k.normal = c.normal.s(), k.inside = c.inside;
		const M a = c.half[0].place(), b = c.half[1].place();
		memcpy(k.above, a.m, sizeof k.above), memcpy(k.below, b.m, sizeof k.below);
		tools.cut(c.o, &k);
	}
	// whole again, but too small to see, and defeated the game's way (its coin and all)
	void finish(const Cutting& c)
	{
		if (!c.o || !api()->actor->flags(c.o))
			return;
		const bool dead = (api()->actor->flags(c.o) & SMS_ACTOR_FLAG_DEAD) != 0;
		if (!dead && SHOTS_HAS(api()->actor, SmsActorApi, set_model_scale)) {
			api()->actor->set_model_scale(c.o, 0.001f);
			Gone g;
			g.o = c.o, g.until = eng->time + 5.0;
			gone.push_back(g);
		}
		loose(c);
		if (!dead)
			api()->actor->defeat(c.o);
	}
	void loose(const Cutting& c)
	{
		tools.cut(c.o, nullptr);
		if (tools.alpha)
			tools.alpha(c.o, 1.0f);
		if (parts && parts->size >= offsetof(goop::PartsLite, freeze_anim) + sizeof(void*) && parts->freeze_anim)
			parts->freeze_anim(c.o, 0);
		tools.still(c.o, 0);
	}
	void halves(float dt)
	{
		for (size_t i = 0; i < gone.size();)
			if (eng->time >= gone[i].until || // (or back already, brought out again)
			    (eng->time > gone[i].until - 4.0 && !(api()->actor->flags(gone[i].o) & SMS_ACTOR_FLAG_DEAD))) {
				api()->actor->set_model_scale(gone[i].o, 1.0f);
				gone.erase(gone.begin() + i);
			} else
				i++;
		dt = dt < 0.1f ? dt : 0.1f;
		for (size_t i = 0; i < cuts.size();) {
			Cutting& c = cuts[i];
			const uint32_t f = api()->actor->flags(c.o);
			c.age += dt;
			if (!f || (f & SMS_ACTOR_FLAG_DEAD) || c.age >= c.life + kFade) {
				finish(c);
				cuts.erase(cuts.begin() + i);
				continue;
			}
			for (int k = 0; k < 2; k++) {
				Half& h = c.half[k];
				SmsGround g = SmsGround();
				g.size      = sizeof g;
				const V now = h.pivot + h.off;
				const SmsVec3 q = (now + V(0, 20, 0)).s();
				const bool over = SHOTS_HAS(api()->game, SmsGameApi, ground) && api()->game->ground(&q, &g);
				fall(h, over ? g.floor : c.at.y - 20000.0f, dt);
			}
			if (c.age < 1.8f && c.age - c.bled > 0.1f) { // still bleeding
				c.bled = c.age;
				const M a = c.half[0].place(), b = c.half[1].place();
				M ra = a, rb = b;
				for (int r = 0; r < 3; r++)
					ra.m[r][3] = rb.m[r][3] = 0;
				tell(c.o, apply(a, c.at), apply(ra, c.normal * -1.0f), c.way, 2);
				tell(c.o, apply(b, c.at), apply(rb, c.normal), c.way, 2);
			}
			if (c.age > c.life && tools.alpha)
				tools.alpha(c.o, fmaxf(0.0f, 1.0f - (c.age - c.life) / kFade));
			show(c);
			i++;
		}
	}
	// a new stage: the game let go of everything itself; a save state loaded: the enemies are as they were saved
	void reset(bool state)
	{
		for (size_t i = 0; i < cuts.size() && state; i++)
			if (api()->actor->flags(cuts[i].o))
				loose(cuts[i]);
		for (size_t i = 0; i < gone.size() && state; i++)
			api()->actor->set_model_scale(gone[i].o, 1.0f);
		cuts.clear(), gone.clear();
		for (int i = 0; i < 2; i++) {
			if (state)
				letGo(ps[i]);
			ps[i] = Player();
		}
	}

	// other mods' own enemies (others.h): the bar a short shot, over and over
	void reachOthers(int pl, Player& p, const V& at, const V& way)
	{
		if (!others->shotEvent || eng->time < p.reach)
			return;
		p.reach = eng->time + 0.1;
		others->strike(*eng, pl, 10, at + way * 10.0f + V(0, 65, 0), at + way * 135.0f + V(0, 65, 0), 45.0f,
		               defeats ? fminf(1.0f, 0.1f / fmaxf(need, 0.05f)) : 0.0f);
	}
	// Shadow Mario and Proto Piranha: a Rifle hit's worth every now and then
	void reachBosses(int pl, Player& p, const V& at, const V& way)
	{
		if (!eng->hasKinds() || eng->time < p.bosses)
			return;
		p.bosses = eng->time + 0.4;
		SmsObject seen[48];
		const SmsVec3 c = (at + way * 90.0f + V(0, 70, 0)).s();
		int n           = api()->actor->near(&c, 260.0f, 0, seen, 48);
		n               = n < 48 ? n : 48;
		for (int i = 0; i < n; i++) {
			const int kd = api()->actor->kind(seen[i]);
			if (kd == SMS_KIND_SHADOW_MARIO || kd == SMS_KIND_PROTO_PIRANHA)
				eng->hitTarget(seen[i], pl, shots::RIFLE, eng->nextShot++);
		}
	}

	// ---------------------------------------------------------------- drawn

	void make()
	{
		made = true;
		const SmsModelApi* ma = api()->models;
		const std::vector<SmsCorner> b = bodyModel(), r = rodModel();
		body = ma->create(eng->mod, &b[0], (int)b.size());
		rod  = ma->create(eng->mod, &r[0], (int)r.size());
		for (int i = 0; i < 4; i++) {
			const std::vector<SmsCorner> c = chainModel(i / 2.0f); // (a tooth is every other link)
			chain[i] = ma->create(eng->mod, &c[0], (int)c.size());
		}
	}
	void setBlood(const std::vector<SmsCorner>& corners, uint32_t now)
	{
		if (bodyBlood)
			api()->models->destroy(eng->mod, bodyBlood), bodyBlood = 0;
		bloodMade = now;
		if (!corners.empty())
			bodyBlood = api()->models->create(eng->mod, &corners[0], (int)corners.size());
	}
	// the saw in a player's frame, at `place` in it
	void drawAt(int frame, int pl, const M& place)
	{
		const Player& p = ps[pl & 1];
		const int phase = p.revving ? (int)(eng->time * 60.0) & 3 : 0;
		api()->models->draw(bodyBlood ? bodyBlood : body, frame, pl, place.m);
		if (chain[phase])
			api()->models->draw(chain[phase], frame, pl, place.m);
	}
	// how it shakes: hard while it bites
	V shake(int pl) const
	{
		const Player& p = ps[pl & 1];
		const float t = (float)fmod(eng->time, 100.0), k = 0.25f + 0.6f * p.rev + 1.0f * p.bite;
		return V(sinf(t * 91.0f) * k, sinf(t * 73.0f + 1.0f) * k, sinf(t * 113.0f + 2.0f) * k);
	}
	// held in view in first person: FLUDD's frame, its nozzle's tip the middle
	void drawHeld(int pl)
	{
		const Player& p = ps[pl & 1];
		const float t   = (float)fmod(eng->time, 100.0);
		M m = about(V(0, 1, 0), 0.15f + 1.15f * p.bite, V(-4.0f * p.bite, -26.0f + 9.0f * p.rev + 6.0f * p.bite, -3.0f) + shake(pl) * 0.5f);
		m   = mul(m, about(V(0, 0, 1), sinf(t * 7.0f) * 0.22f * p.bite, V()));
		drawAt(SMS_FRAME_HELD, pl, mul(m, scaled(0.55f)));
	}
	// on an arm over his shoulder in third person: `from` where the arm sits on the pack
	void drawBack(int pl, const V& from)
	{
		const Player& p = ps[pl & 1];
		const float t = (float)fmod(eng->time, 100.0), e = p.rev * p.rev * (3 - 2 * p.rev);
		const V rest(26, 16, 34), work(30, 58, 0);
		const V at = rest * (1 - e) + work * e + shake(pl);
		M m = about(V(1, 0, 0), 0.35f * (1 - e), at);                                           // its tip up a little at rest
		m   = mul(m, about(V(0, 0, 1), 0.18f * e + sinf(t * 7.0f) * 0.25f * p.bite, V()));      // in toward the middle, sweeping
		m   = mul(m, about(V(0, 1, 0), 1.2f * p.bite, V()));                                    // on its side as it cuts
		drawAt(SMS_FRAME_BACK_LEVEL, pl, m);
		const V grip = apply(m, V(0, -30, -8)), elbow = (from + grip) * 0.5f + V(16, -6, 10);
		drawRod(pl, from, elbow, 5.0f), drawRod(pl, elbow, grip, 4.0f);
	}
	void drawRod(int pl, const V& a, const V& b, float thick)
	{
		const V y = b - a, u = y.unit(), x = cross(u, fabsf(u.z) < 0.9f ? V(0, 0, 1) : V(1, 0, 0)).unit(), z = cross(x, u);
		const float place[3][4] = {{x.x * thick, y.x, z.x * thick, a.x}, {x.y * thick, y.y, z.y * thick, a.y}, {x.z * thick, y.z, z.z * thick, a.z}};
		if (rod)
			api()->models->draw(rod, SMS_FRAME_BACK_LEVEL, pl, place);
	}
};

} // namespace saw
