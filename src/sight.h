// The Submachine gun's red dot sight: a 3D model of its own (made here from shapes, its light baked into
// its colours as the weapons' models are, in their blue), sitting on the gun's top in first person and,
// zoomed, held up in the middle of the view to look through. Its own units are the held gun's (x right,
// y forward to the muzzle, z up); its origin the middle of its foot, where it sits on the gun.
#pragma once
#include "sms_mod.h"

#include <cmath>
#include <vector>

namespace sight {

struct P3 {
	float x, y, z;
};
inline P3 p3(float x, float y, float z) { return {x, y, z}; }
inline P3 sub3(P3 a, P3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline P3 cross3(P3 a, P3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline P3 norm3(P3 a)
{
	const float l = std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z);
	return l > 1e-9f ? P3{a.x / l, a.y / l, a.z / l} : P3{0, 0, 1};
}

struct Col {
	float r, g, b;
};
// the weapons' blues (as the Submachine gun's model has them), its dark metal and the knob's brass
const Col kBlue = {82, 122, 186}, kBlueDark = {44, 68, 110}, kMetal = {70, 74, 82}, kBrass = {196, 158, 82};

// the frame's middle (the dot) above the foot, and how far forward
const float kDotZ = 0.175f, kDotY = 0.072f;

struct Builder {
	std::vector<SmsCorner> c;
	// the middle of the part being made: each face lit by its side turned away from it (`inward`: toward
	// it, a hole's inside), both sides drawn in that one colour (however the game culls them)
	P3 mid = {0, 0, 0};
	bool inward = false;
	// lit from above and in front a little to the right, and from the eye's side (the view looks
	// along +y: the faces turned back to it are not left dark)
	void tri(P3 a, P3 b, P3 d, Col col, bool lit = true)
	{
		P3 n = norm3(cross3(sub3(b, a), sub3(d, a)));
		const P3 at = p3((a.x + b.x + d.x) / 3, (a.y + b.y + d.y) / 3, (a.z + b.z + d.z) / 3);
		const P3 away = sub3(at, mid);
		const float side = n.x * away.x + n.y * away.y + n.z * away.z;
		if ((side < 0) != inward)
			n = p3(-n.x, -n.y, -n.z);
		const P3 L  = norm3(p3(0.35f, -0.45f, 0.82f));
		const float k = lit ? 0.5f + 0.55f * std::fmax(0.0f, n.x * L.x + n.y * L.y + n.z * L.z) +
		                          0.08f * std::fmax(0.0f, n.z)
		                    : 1.0f;
		SmsCorner q;
		q.r = (uint8_t)std::fmin(255.0f, col.r * k), q.g = (uint8_t)std::fmin(255.0f, col.g * k),
		q.b = (uint8_t)std::fmin(255.0f, col.b * k), q.a = 255;
		const P3 v[6] = {a, b, d, a, d, b};
		for (int i = 0; i < 6; i++) {
			q.x = v[i].x, q.y = v[i].y, q.z = v[i].z;
			c.push_back(q);
		}
	}
	void quad(P3 a, P3 b, P3 d, P3 e, Col col, bool lit = true)
	{
		tri(a, b, d, col, lit);
		tri(a, d, e, col, lit);
	}
	// a shape across x and z (a loop, either way round, convex for its ends), stretched from y0 to y1
	void prism(const std::vector<P3>& loop, float y0, float y1, Col col, Col ends)
	{
		const size_t n = loop.size();
		P3 m = {0, (y0 + y1) * 0.5f, 0};
		for (size_t i = 0; i < n; i++)
			m.x += loop[i].x / n, m.z += loop[i].z / n;
		mid = m, inward = false;
		for (size_t i = 0; i < n; i++) {
			const P3 a = loop[i], b = loop[(i + 1) % n];
			quad(p3(a.x, y0, a.z), p3(b.x, y0, b.z), p3(b.x, y1, b.z), p3(a.x, y1, a.z), col);
		}
		for (size_t i = 1; i + 1 < n; i++) {
			tri(p3(loop[0].x, y0, loop[0].z), p3(loop[i].x, y0, loop[i].z), p3(loop[i + 1].x, y0, loop[i + 1].z), ends);
			tri(p3(loop[0].x, y1, loop[0].z), p3(loop[i].x, y1, loop[i].z), p3(loop[i + 1].x, y1, loop[i + 1].z), ends);
		}
	}
	// a box with its long edges (along y) cut at `bev`
	void bevelBox(float x0, float x1, float y0, float y1, float z0, float z1, float bev, Col col, Col ends)
	{
		std::vector<P3> l = {p3(x0 + bev, 0, z0), p3(x1 - bev, 0, z0), p3(x1, 0, z0 + bev), p3(x1, 0, z1 - bev),
		                     p3(x1 - bev, 0, z1), p3(x0 + bev, 0, z1), p3(x0, 0, z1 - bev), p3(x0, 0, z0 + bev)};
		prism(l, y0, y1, col, ends);
	}
	// a ring between two loops of the same count (outer, inner) across x and z, from y0 to y1
	void ring(const std::vector<P3>& out, const std::vector<P3>& in, float y0, float y1, Col col, Col inside)
	{
		const size_t n = out.size();
		P3 m = {0, (y0 + y1) * 0.5f, 0};
		for (size_t i = 0; i < n; i++)
			m.x += in[i].x / n, m.z += in[i].z / n;
		for (size_t i = 0; i < n; i++) {
			const size_t j = (i + 1) % n;
			mid = m, inward = false; // its outside
			quad(p3(out[i].x, y0, out[i].z), p3(out[j].x, y0, out[j].z), p3(out[j].x, y1, out[j].z), p3(out[i].x, y1, out[i].z), col);
			inward = true; // its inside, facing the hole
			quad(p3(in[i].x, y0, in[i].z), p3(in[j].x, y0, in[j].z), p3(in[j].x, y1, in[j].z), p3(in[i].x, y1, in[i].z), inside);
			// its back and front faces: lit as facing back and front
			inward = false, mid = p3(m.x, y1 + 1.0f, m.z);
			quad(p3(out[i].x, y0, out[i].z), p3(out[j].x, y0, out[j].z), p3(in[j].x, y0, in[j].z), p3(in[i].x, y0, in[i].z), col);
			mid = p3(m.x, y0 - 1.0f, m.z);
			quad(p3(out[i].x, y1, out[i].z), p3(out[j].x, y1, out[j].z), p3(in[j].x, y1, in[j].z), p3(in[i].x, y1, in[i].z), col);
		}
	}
	// a cylinder along z (ribbed: every other side out by `rib`)
	void cylZ(float cx, float cy, float z0, float z1, float r, int sides, float rib, Col col, Col top)
	{
		mid = p3(cx, cy, (z0 + z1) * 0.5f), inward = false;
		for (int i = 0; i < sides; i++) {
			const float a0 = 6.2831853f * i / sides, a1 = 6.2831853f * (i + 1) / sides;
			const float r0 = r + (i % 2 ? rib : 0.0f);
			const P3 b0 = p3(cx + std::cos(a0) * r0, cy + std::sin(a0) * r0, z0), b1 = p3(cx + std::cos(a1) * r0, cy + std::sin(a1) * r0, z0);
			const P3 t0 = p3(b0.x, b0.y, z1), t1 = p3(b1.x, b1.y, z1);
			quad(b0, b1, t1, t0, col);
			tri(p3(cx, cy, z1), t0, t1, top);
		}
	}
	// a cylinder along x
	void cylX(float x0, float x1, float cy, float cz, float r, int sides, Col col, Col cap)
	{
		mid = p3((x0 + x1) * 0.5f, cy, cz), inward = false;
		for (int i = 0; i < sides; i++) {
			const float a0 = 6.2831853f * i / sides, a1 = 6.2831853f * (i + 1) / sides;
			const P3 b0 = p3(x0, cy + std::cos(a0) * r, cz + std::sin(a0) * r), b1 = p3(x0, cy + std::cos(a1) * r, cz + std::sin(a1) * r);
			const P3 t0 = p3(x1, b0.y, b0.z), t1 = p3(x1, b1.y, b1.z);
			quad(b0, b1, t1, t0, col);
			tri(p3(x1, cy, cz), t0, t1, cap);
		}
	}
	// a flat disc facing y (the dot), unlit
	void discY(float cx, float y, float cz, float r, int sides, Col col)
	{
		mid = p3(cx, y + 1.0f, cz), inward = false;
		for (int i = 0; i < sides; i++) {
			const float a0 = 6.2831853f * i / sides, a1 = 6.2831853f * (i + 1) / sides;
			tri(p3(cx, y, cz), p3(cx + std::cos(a0) * r, y, cz + std::sin(a0) * r), p3(cx + std::cos(a1) * r, y, cz + std::sin(a1) * r), col, false);
		}
	}
};

// the frame's loop across x and z: straight sides and bottom, its top corners rounded
inline std::vector<P3> frameLoop(float halfW, float zBottom, float zTop, float rad, int arc)
{
	std::vector<P3> l;
	l.push_back(p3(-halfW, 0, zBottom));
	l.push_back(p3(halfW, 0, zBottom));
	for (int i = 0; i <= arc; i++) { // the right top corner, up and over
		const float a = 1.5707963f * i / arc;
		l.push_back(p3(halfW - rad + std::cos(a) * rad, 0, zTop - rad + std::sin(a) * rad));
	}
	for (int i = 0; i <= arc; i++) { // the left one
		const float a = 1.5707963f + 1.5707963f * i / arc;
		l.push_back(p3(-halfW + rad + std::cos(a) * rad, 0, zTop - rad + std::sin(a) * rad));
	}
	return l;
}

// `reticle`: the First Person mod's crosshair (a ring of dashes round a dot) in the glass, for the
// sight on the gun; looking through it (zoomed) the mod's own on the screen is that, so none
inline std::vector<SmsCorner> make(bool reticle)
{
	Builder b;
	// the foot: a clamp along the gun's top, its sides grooved, its screw on the right
	b.bevelBox(-0.06f, 0.06f, -0.13f, 0.11f, 0.0f, 0.028f, 0.008f, kBlueDark, kBlueDark);
	for (int i = 0; i < 6; i++) { // the clamp's teeth along each side
		const float y = -0.11f + 0.04f * i;
		b.bevelBox(-0.072f, -0.06f, y, y + 0.022f, 0.002f, 0.024f, 0.003f, kMetal, kMetal);
		b.bevelBox(0.06f, 0.072f, y, y + 0.022f, 0.002f, 0.024f, 0.003f, kMetal, kMetal);
	}
	b.cylX(0.072f, 0.088f, -0.02f, 0.014f, 0.013f, 10, kMetal, kBrass); // the clamp's screw
	// the body: the housing with the lamp, bevelled, a step up at its back
	b.bevelBox(-0.07f, 0.07f, -0.14f, 0.10f, 0.026f, 0.085f, 0.016f, kBlue, kBlue);
	b.bevelBox(-0.055f, 0.055f, -0.15f, -0.05f, 0.08f, 0.112f, 0.014f, kBlue, kBlueDark);
	b.bevelBox(-0.035f, 0.035f, -0.152f, -0.12f, 0.084f, 0.106f, 0.006f, kBlueDark, Col{30, 34, 44}); // its back window
	// the knobs: brightness on top (ribbed, brass), and a button each side
	b.cylZ(0.0f, -0.09f, 0.112f, 0.13f, 0.02f, 16, 0.003f, kMetal, kMetal);
	b.cylZ(0.0f, -0.09f, 0.13f, 0.136f, 0.016f, 16, 0.0f, kBrass, kBrass);
	b.cylX(0.07f, 0.082f, -0.06f, 0.058f, 0.012f, 10, kMetal, kMetal);
	b.cylX(-0.082f, -0.07f, -0.06f, 0.058f, 0.012f, 10, kMetal, kMetal);
	// the frame (the hood round the glass): a ring with its top corners rounded, standing on the body's front
	const float halfW = 0.105f, zB = 0.07f, zT = 0.285f, t = 0.017f, rad = 0.055f;
	const std::vector<P3> out = frameLoop(halfW, zB, zT, rad, 8), in = frameLoop(halfW - t, zB + t, zT - t, rad - t, 8);
	b.ring(out, in, 0.035f, 0.098f, kBlue, kBlueDark);
	// its bar along the bottom, wider, grooved on top (the teeth in the picture)
	b.bevelBox(-0.112f, 0.112f, 0.03f, 0.104f, 0.06f, 0.092f, 0.008f, kBlueDark, kBlueDark);
	for (int i = 0; i < 9; i++) {
		const float x = -0.09f + 0.0225f * i;
		b.bevelBox(x - 0.005f, x + 0.005f, 0.04f, 0.094f, 0.092f, 0.1f, 0.002f, kMetal, kMetal);
	}
	// a thin lighter lip inside the frame, at its front
	const std::vector<P3> lip = frameLoop(halfW - t - 0.004f, zB + t + 0.004f, zT - t - 0.004f, rad - t - 0.004f, 8);
	b.ring(in, lip, 0.09f, 0.098f, Col{120, 156, 212}, Col{120, 156, 212});
	if (reticle) { // the crosshair: grey dashes in a ring, dark edged, a dot in the middle
		const Col dash = {205, 205, 205}, edgeC = {40, 40, 40};
		const float rr = 0.024f;
		for (int i = 0; i < 12; i++) {
			const float a = 6.2831853f * i / 12, ca = std::cos(a), sa = std::sin(a);
			const float tx = -sa, tz = ca, l = 0.0045f, w = 0.0016f; // along the ring, and across it
			for (int pass = 0; pass < 2; pass++) { // its dark edge behind, then the grey
				const float e = pass ? 0.0f : 0.0012f, y = kDotY + (pass ? -0.0004f : 0.0f);
				const Col cc = pass ? dash : edgeC;
				const float cx = ca * rr, cz = kDotZ + sa * rr;
				b.mid = p3(cx, y + 1.0f, cz), b.inward = false;
				b.quad(p3(cx - tx * (l + e) - ca * (w + e), y, cz - tz * (l + e) - sa * (w + e)),
				       p3(cx + tx * (l + e) - ca * (w + e), y, cz + tz * (l + e) - sa * (w + e)),
				       p3(cx + tx * (l + e) + ca * (w + e), y, cz + tz * (l + e) + sa * (w + e)),
				       p3(cx - tx * (l + e) + ca * (w + e), y, cz - tz * (l + e) + sa * (w + e)), cc, false);
			}
		}
		b.discY(0.0f, kDotY, kDotZ, 0.0042f, 12, edgeC);
		b.discY(0.0f, kDotY - 0.0004f, kDotZ, 0.0028f, 12, dash);
	}
	return b.c;
}

} // namespace sight
