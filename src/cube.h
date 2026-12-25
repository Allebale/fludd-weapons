// The test cube (the Portal gun's): made in front of Mario from the Mods menu's "Spawn a test cube". It
// falls, lands, is pushed by Mario walking into it, slides to a stop, and goes through the portals with its
// speed turned as Mario's is. Solid to stand on where the game has api->bodies (Allebale's game; found by
// its magic after `models`), drawn with models->draw_triangles. One cube: spawning again moves it.
#pragma once
#include "portals.h"

namespace cube {

using shots::V;

const float kHalf    = 50.0f;   // half its size (100 a side: up to Mario's waist)
const float kGravity = 3000.0f; // units a second each second (about the game's own fall)
const float kMostFall = 4500.0f;

// the bodies table (sms_mod.h of Allebale's game: "BODS" after `models`)
const uint32_t kBodiesMagic = 0x53444F42u;
typedef uint32_t Body;
struct BodiesApi {
	uint32_t size;
	uint32_t magic;
	Body (*create)(SmsMod* mod, const SmsVec3* corners, int triangles, uint32_t ground);
	int (*place)(Body body, const float place[3][4]);
	int (*hide)(Body body);
	int (*destroy)(SmsMod* mod, Body body);
	int (*standing)(Body body, int player);
};

struct Cube {
	const SmsApi* api = nullptr;
	SmsMod* mod = nullptr;
	const BodiesApi* bodies = nullptr;
	bool on = false, ground = false;
	V pos, vel; // its bottom's middle; units a second
	float yaw = 0;
	Body body = 0;
	double warpedAt = -10;
	SmsCorner tris[1400];
	int count = 0;

	void init(const SmsApi* a, SmsMod* m)
	{
		api = a, mod = m;
		if (api->size < offsetof(SmsApi, models) + sizeof(void*))
			return;
		const size_t at = offsetof(SmsApi, models) + sizeof(void*);
		for (int k = 0; k < 6 && !bodies; k++) {
			const size_t off = at + k * sizeof(void*);
			if (api->size < off + sizeof(void*))
				break;
			const BodiesApi* t = *(const BodiesApi* const*)((const char*)api + off);
			if (t && t->magic == kBodiesMagic && t->size >= sizeof(BodiesApi))
				bodies = t;
		}
	}

	// a new stage: the cube gone (its body went with the old stage)
	void reset() { on = false, body = 0; }

	bool mario(SmsPlayer* m) const
	{
		*m      = SmsPlayer();
		m->size = sizeof *m;
		return api->player->get(m) && m->valid;
	}

	void spawn()
	{
		SmsPlayer m;
		if (!mario(&m))
			return;
		const float a = m.yaw * (3.14159265f / 180.0f);
		pos = V(m.position.x + sinf(a) * 220.0f, m.position.y + 120.0f, m.position.z + cosf(a) * 220.0f);
		vel = V(0, 0, 0);
		yaw = a;
		on = true, ground = false;
		api->core->log(mod, SMS_LOG_INFO, "test cube made at %.0f %.0f %.0f", pos.x, pos.y, pos.z);
	}

	bool ray(const V& a, const V& b, V* hit) const
	{
		if (!SHOTS_HAS(api->game, SmsGameApi, ray))
			return false;
		SmsVec3 sa = a.s(), sb = b.s(), h;
		if (!api->game->ray(&sa, &sb, &h))
			return false;
		*hit = V(h);
		return true;
	}

	void tick(float dt, double now, const portals::Gun& pg)
	{
		if (!on || dt <= 0.0f)
			return;
		if (dt > 0.1f)
			dt = 0.1f;
		SmsPlayer m;
		const bool haveMario = mario(&m);
		const V mid = pos + V(0, kHalf, 0);
		// Mario walking into it pushes it along (not standing on it)
		if (haveMario) {
			const float dx = mid.x - m.position.x, dz = mid.z - m.position.z;
			const float d  = sqrtf(dx * dx + dz * dz);
			const bool level = m.position.y < pos.y + kHalf * 2.0f - 25.0f && m.position.y + 150.0f > pos.y;
			if (level && d < kHalf + 75.0f && d > 1.0f) {
				const float ux = dx / d, uz = dz / d;
				const float a  = m.yaw * (3.14159265f / 180.0f);
				float along = (sinf(a) * ux + cosf(a) * uz) * m.forward_speed * 30.0f; // his speed into it
				// held against it (a solid cube stops him): the stick toward it pushes it at a walk
				if (m.size >= offsetof(SmsPlayer, intended_speed) + sizeof(float) && m.intended_speed > 0.1f) {
					const float ia = m.intended_yaw * (3.14159265f / 180.0f);
					const float toward = sinf(ia) * ux + cosf(ia) * uz;
					if (toward > 0.5f && 450.0f * m.intended_speed * toward > along)
						along = 450.0f * m.intended_speed * toward;
				}
				if (along > 30.0f) {
					const float now2 = vel.x * ux + vel.z * uz;
					if (now2 < along)
						vel.x += ux * (along - now2), vel.z += uz * (along - now2);
				}
				if (!bodies && d < kHalf + 45.0f) { // not solid: kept out of him
					pos.x += ux * (kHalf + 45.0f - d), pos.z += uz * (kHalf + 45.0f - d);
				}
			}
		}
		// through a portal (its middle into one), its speed turned with it
		if (now - warpedAt > 0.2) {
			V np, nv;
			if (pg.pass(mid, vel * dt, 1.5f, 0.0f, kHalf + 30.0f, &np, &nv) >= 0) {
				pos = np - V(0, kHalf, 0);
				vel = nv * (1.0f / dt);
				ground   = false;
				warpedAt = now;
				place();
				return;
			}
		}
		// falling, sliding to a stop on the ground
		vel.y -= kGravity * dt;
		if (vel.y < -kMostFall)
			vel.y = -kMostFall;
		if (ground) {
			const float keep = powf(0.04f, dt);
			vel.x *= keep, vel.z *= keep;
		}
		V next = pos + vel * dt;
		// walls: what it would go into across the ground stops that way (not a portal's wall)
		const float hs = sqrtf(vel.x * vel.x + vel.z * vel.z);
		if (hs > 1.0f) {
			const V way(vel.x / hs, 0, vel.z / hs);
			V hit;
			const V from = V(pos.x, pos.y + kHalf, pos.z);
			const V to   = V(next.x, next.y + kHalf, next.z) + way * kHalf;
			if (ray(from, to, &hit) && !pg.onPortal(hit)) {
				const float room = (hit - from).dot(way) - kHalf - 1.0f;
				next.x = pos.x + way.x * (room > 0.0f ? room : 0.0f);
				next.z = pos.z + way.z * (room > 0.0f ? room : 0.0f);
				vel.x = vel.z = 0.0f;
			}
		}
		// the ground under it (a portal on the floor under it lets it fall in)
		V floorAt;
		ground = false;
		if (ray(V(next.x, next.y + kHalf + 20.0f, next.z), V(next.x, next.y - 60.0f, next.z), &floorAt) && vel.y <= 0.0f
		    && !pg.onPortal(floorAt)) {
			next.y = floorAt.y, vel.y = 0.0f, ground = true;
		}
		if (next.y < -30000.0f) { // fell out of the stage
			on = false;
			if (body && bodies)
				bodies->hide(body);
			return;
		}
		pos = next;
		place();
	}

	// its body where it is (made the first time)
	void place()
	{
		if (!bodies)
			return;
		if (!body) {
			// 12 triangles, a box of its size round its bottom's middle, faces out
			const float h = kHalf;
			const V c[8] = {V(-h, 0, -h), V(h, 0, -h), V(h, 0, h), V(-h, 0, h), V(-h, 2 * h, -h), V(h, 2 * h, -h), V(h, 2 * h, h), V(-h, 2 * h, h)};
			const int f[12][3] = {{0, 1, 2}, {0, 2, 3}, {4, 7, 6}, {4, 6, 5}, {0, 4, 5}, {0, 5, 1}, {1, 5, 6}, {1, 6, 2}, {2, 6, 7}, {2, 7, 3}, {3, 7, 4}, {3, 4, 0}};
			SmsVec3 corners[36];
			for (int t = 0; t < 12; t++)
				for (int k = 0; k < 3; k++)
					corners[t * 3 + k] = c[f[t][k]].s();
			body = bodies->create(mod, corners, 12, 0);
			if (!body)
				return;
		}
		const float cy = cosf(yaw), sy = sinf(yaw);
		const float m[3][4] = {{cy, 0, sy, pos.x}, {0, 1, 0, pos.y}, {-sy, 0, cy, pos.z}};
		bodies->place(body, m);
	}

	// ---------------------------------------------------------------- its look: grey panels, dark edges, a light in each face

	void corner(const V& p, int r, int g, int b)
	{
		if (count >= (int)(sizeof tris / sizeof tris[0]))
			return;
		SmsCorner& c = tris[count++];
		c.x = p.x, c.y = p.y, c.z = p.z;
		c.r = (uint8_t)r, c.g = (uint8_t)g, c.b = (uint8_t)b, c.a = 255;
	}
	void quad(const V& a, const V& b, const V& c, const V& d, int r, int g, int bl)
	{
		corner(a, r, g, bl), corner(b, r, g, bl), corner(c, r, g, bl);
		corner(a, r, g, bl), corner(c, r, g, bl), corner(d, r, g, bl);
	}

	void draw()
	{
		if (!on || !api->models || api->models->size < offsetof(SmsModelApi, draw_triangles) + sizeof(void*) || !api->models->draw_triangles)
			return;
		count = 0;
		const float cy = cosf(yaw), sy = sinf(yaw);
		const V ax(cy, 0, -sy), ay(0, 1, 0), az(sy, 0, cy);
		const V mid = pos + V(0, kHalf, 0);
		// each face: its way out, and two ways across it
		const V outs[6][3] = {{ax, az, ay}, {ax * -1.0f, az * -1.0f, ay}, {az, ax * -1.0f, ay}, {az * -1.0f, ax, ay}, {ay, ax, az * -1.0f}, {ay * -1.0f, ax, az}};
		const float light[6] = {0.92f, 0.62f, 0.8f, 0.7f, 1.0f, 0.5f};
		for (int f = 0; f < 6; f++) {
			const V n = outs[f][0], u = outs[f][1], v = outs[f][2];
			const V c = mid + n * kHalf;
			const float L = light[f];
			auto at = [&](float a, float b, float lift) { return c + u * (a * kHalf) + v * (b * kHalf) + n * lift; };
			const int edge = (int)(70 * L), panel = (int)(205 * L);
			// the dark frame round the edges, and the light panel inside
			quad(at(-1, -1, 0), at(1, -1, 0), at(1, 1, 0), at(-1, 1, 0), edge, edge, (int)(edge * 1.05f));
			quad(at(-0.78f, -0.78f, 0.6f), at(0.78f, -0.78f, 0.6f), at(0.78f, 0.78f, 0.6f), at(-0.78f, 0.78f, 0.6f), panel, panel, (int)(panel * 1.03f));
			// a glowing blue ring in its middle (round a darker hole)
			const int kSeg = 10;
			for (int k = 0; k < kSeg; k++) {
				const float a0 = 6.2831853f * k / kSeg, a1 = 6.2831853f * (k + 1) / kSeg;
				const V o0 = at(cosf(a0) * 0.3f, sinf(a0) * 0.3f, 1.2f), o1 = at(cosf(a1) * 0.3f, sinf(a1) * 0.3f, 1.2f);
				const V i0 = at(cosf(a0) * 0.18f, sinf(a0) * 0.18f, 1.2f), i1 = at(cosf(a1) * 0.18f, sinf(a1) * 0.18f, 1.2f);
				quad(i0, o0, o1, i1, 90, 200, 255);
				corner(at(0, 0, 1.2f), 30, 50, 70), corner(i0, 30, 50, 70), corner(i1, 30, 50, 70);
			}
		}
		// both sides of every triangle (the order of corners differs by face)
		const int n = count;
		for (int i = 0; i + 2 < n && count + 3 <= (int)(sizeof tris / sizeof tris[0]); i += 3) {
			tris[count++] = tris[i];
			tris[count++] = tris[i + 2];
			tris[count++] = tris[i + 1];
		}
		api->models->draw_triangles(tris, count);
	}
};

} // namespace cube
