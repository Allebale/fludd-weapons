// Auto aim against a made-up game: the game's enemies and another mod's (the real weapon_hits.h of a level mod, given
// as argument to the compiler): g++ -std=c++11 -O1 -w -Isdk/include -DHITS='"<mod>/src/weapon_hits.h"' tests/auto_aim_test.cpp src/first_person_link.cpp -ldl
#define private public
#include "../src/fludd_weapons.cpp"
#include HITS
#undef NDEBUG
#include <assert.h>
#include <chrono>
#include <map>
struct Foe { SmsVec3 p; float r, h; };
static std::vector<Foe> foes;
static std::vector<SmsWaterDrop> drops;
static std::map<std::string, int> conf;
static SmsHeldFluddState hs;
static SmsPlayer mario;
static double now = 100;
static SmsVec3 look = {0, 0, 1};
static float wallZ = 0; // a wall across the whole stage there (0 none)
static WeaponHits hits;
static long asked;
static int h_state(SmsHeldFluddState* s) { *s = hs; return 1; }
static int p_get(SmsPlayer* p) { *p = mario; return 1; }
static int one() { return 1; }
static int nothing() { return 0; }
static int w_nozzle(int, SmsWaterDrop* d) { *d = SmsWaterDrop(); d->size = sizeof *d; d->position.y = 90; d->velocity.z = 20; d->alive = 60; d->drop_size = 1; d->hit_radius = d->hit_height = 20; d->attack = 1; return 1; }
static int w_emit(const SmsWaterDrop* d) { drops.push_back(*d); return (int)drops.size() - 1; }
static int w_count() { return (int)drops.size(); }
static int w_get(int i, SmsWaterDrop* d) { *d = drops[i]; return 1; }
static int w_set(int i, const SmsWaterDrop* d) { drops[i] = *d; return 1; }
static int h_aim(SmsVec3* e, SmsVec3* f) { *e = SmsVec3(); e->y = 110; *f = look; return 1; }
static int a_near(const SmsVec3* p, float r, uint32_t, SmsObject* o, int most)
{
	int n = 0;
	for (size_t i = 0; i < foes.size(); i++) {
		if ((shots::V(foes[i].p) - shots::V(*p)).len() > r)
			continue;
		if (n < most)
			o[n] = (SmsObject)(i + 1);
		n++;
	}
	return n;
}
static uint32_t a_flags(SmsObject) { return SMS_ACTOR_FLAG_SMALL_ENEMY; }
static int a_size(SmsObject o, float* r, float* h) { *r = foes[(size_t)o - 1].r, *h = foes[(size_t)o - 1].h; return 1; }
static int g_pos(SmsObject o, SmsVec3* p) { *p = foes[(size_t)o - 1].p; return 1; }
static int g_ray(const SmsVec3* a, const SmsVec3* b, SmsVec3* hit)
{
	if (wallZ <= 0 || (a->z < wallZ) == (b->z < wallZ))
		return 0;
	const float t = (wallZ - a->z) / (b->z - a->z);
	if (hit)
		hit->x = a->x + (b->x - a->x) * t, hit->y = a->y + (b->y - a->y) * t, hit->z = wallZ;
	return 1;
}
static int c_int(SmsMod*, const char* k, int d) { return conf.count(k) ? conf[k] : d; }
static void c_log(SmsMod*, int, const char*, ...) {}
static const char* c_dir(SmsMod*) { return "mod"; }
static double c_time() { return now; }
static int c_emit(SmsMod*, uint32_t id, void* d, uint32_t n) { if (id == 77 && n >= sizeof(WeaponHits::Shot)) asked++, hits.onShot(*(WeaponHits::Shot*)d, now); return 1; }

static float turned = 999, camYaw = 0;
static int p_aim(int on, float yaw, float) { turned = on ? yaw : 999; return 1; }
static int cam_get(SmsCamera* c) { c->valid = 1, c->position = SmsVec3(), c->target = {sinf(camYaw / 57.3f), 0, cosf(camYaw / 57.3f)}; return 1; }
static FluddWeapons* mod;
static shots::V shoot(int w, bool view, int strength)
{
	hs = SmsHeldFluddState(), hs.size = sizeof hs, hs.first_person = view, hs.held = view;
	mod->autoAim.strength = strength;
	const shots::Settings s = mod->shotSettings(w);
	mod->eng.setStats(w, s);
	now += 2, mod->eng.time = now;
	for (size_t i = 0; i < hits.targets.size(); i++)
		hits.targets[i].seen = now;
	drops.clear(), turned = 999;
	mod->autoAim.turnMario = mod->marioTurns();
	mod->faceLock(0, w, true);
	assert(mod->eng.fire(0, w, mod->eng.cur(w), s, view) && !drops.empty());
	shots::V sum;
	for (size_t i = 0; i < drops.size(); i++)
		sum = sum + shots::V(drops[i].velocity).unit();
	return sum.unit();
}
static float off(const shots::V& way, const shots::V& at) { return acosf(fminf(1.0f, way.dot((at - shots::V(0, 90, 0)).unit()))) * 57.3f; }
static void other(uint32_t id, float x, float y, float z) { hits.take(id, x, y, z, 45, 0, 160, 0, now, 1e9f); }

int main()
{
	setvbuf(stdout, nullptr, _IOLBF, 0);
	static uint64_t mem[12][512];
	for (int i = 0; i < 12; i++) for (int k = 0; k < 512; k++) mem[i][k] = (uint64_t)(size_t)nothing;
	static SmsApi api;
	api.size = sizeof api;
	SmsCoreApi* c = (SmsCoreApi*)mem[0]; SmsModelApi* m = (SmsModelApi*)mem[1]; SmsHeldFluddApi* h = (SmsHeldFluddApi*)mem[2]; SmsPlayerApi* p = (SmsPlayerApi*)mem[3];
	SmsWaterApi* w = (SmsWaterApi*)mem[4]; SmsActorApi* a = (SmsActorApi*)mem[5]; SmsGameApi* g = (SmsGameApi*)mem[6]; SmsConfigApi* cf = (SmsConfigApi*)mem[7];
	c->size = sizeof *c, m->size = sizeof *m, h->size = sizeof *h, p->size = sizeof *p, w->size = sizeof *w, a->size = offsetof(SmsActorApi, kind), g->size = sizeof *g, cf->size = sizeof *cf;
	c->mod_dir = (decltype(c->mod_dir))c_dir, c->log = (decltype(c->log))c_log, c->time = c_time, c->emit = (decltype(c->emit))c_emit, cf->get_int = (decltype(cf->get_int))c_int;
	h->magic = SMS_HELD_FLUDD_MAGIC, h->get_state = (decltype(h->get_state))h_state, h->aim = (decltype(h->aim))h_aim;
	p->get = (decltype(p->get))p_get, p->set_aim = p_aim;
	mem[10][0] = sizeof(SmsCameraApi), ((SmsCameraApi*)mem[10])->get = cam_get, api.camera = (const SmsCameraApi*)mem[10];
	w->nozzle_drop = (decltype(w->nozzle_drop))w_nozzle, w->emit = (decltype(w->emit))w_emit, w->count = (decltype(w->count))w_count, w->get = (decltype(w->get))w_get, w->set = (decltype(w->set))w_set, w->use = (decltype(w->use))one;
	a->near = (decltype(a->near))a_near, a->flags = (decltype(a->flags))a_flags, a->hit_size = (decltype(a->hit_size))a_size;
	g->ray = (decltype(g->ray))g_ray, g->object_position = (decltype(g->object_position))g_pos;
	api.core = c, api.models = m, api.held_fludd = h, api.player = p, api.water = w, api.actor = a, api.game = g, api.config = cf;
	mem[9][0] = 2000, api.input = (const SmsInputApi*)mem[9];
	mod = new FluddWeapons(nullptr, &api);
	mod->eng.api = &api, mario.valid = 1, mario.health = 8;
	mod->load();
	mod->eng.api = &api, mod->others.shotEvent = 77;
	conf["shotgun_spread"] = 0, conf["auto_turning"] = 4;
	static const int guns[4] = {shots::SHOTGUN, shots::RIFLE, shots::BAZOOKA, shots::SMG};
	static const float half[6] = {0, 1, 2, 3, 7, 13};
	for (int q = 0; q < 2; q++) // the game's enemy, another mod's
		for (int i = 0; i < 4; i++)
			for (int s = 0; s < 6; s++)
				for (int deg = 0; deg <= 20; deg += 5) {
					const float x = 1000 * tanf(deg / 57.3f);
					foes.clear(), hits.clear();
					if (q == 0)
						foes.push_back({{x, 30, 1000}, 40, 160});
					else
						other(1, x, 30, 1000);
					const shots::V way = shoot(guns[i], true, s);
					const float o = off(way, shots::V(x, 110, 1000));
					const float edge = deg - atan2f(q ? 45 : 40, 1000) * 57.3f;
					if (s && deg && edge < half[s] - 0.3f)
						o < 1.2f ? 0 : printf("MISS  mod %d gun %d strength %d, %d degrees off: %.1f from it\n", q, guns[i], s, deg, o), assert(o < 1.2f);
					if (!s || edge > half[s] + 2.5f) // left as it was aimed (the Rifle has its own small help)
						assert(way.z > 0.998f || (guns[i] == shots::RIFLE && deg < 6));
				}
	puts("first person ok");
	// third person, no crosshair: 30 degrees to the side, higher up
	for (int q = 0; q < 2; q++)
		for (int i = 0; i < 4; i++) {
			foes.clear(), hits.clear();
			if (q == 0)
				foes.push_back({{577, 230, 1000}, 40, 160});
			else
				other(1, 577, 230, 1000);
			const shots::V at(577, 310, 1000);
			const float normal = off(shoot(guns[i], false, 4), at);
			printf("third person, mod %d gun %d: %.1f off\n", q, guns[i], normal);
			assert(normal < 2.0f);
			if (q)
				assert(off(shoot(guns[i], false, 0), at) > 20);
		}
	// all round him, he facing and the camera looking other ways: as far round as the strength has it; he turns to it
	static const float wide[6] = {0, 15, 30, 45, 90, 180};
	for (int q = 0; q < 2; q++)
		for (int i = 0; i < 4; i++)
			for (int s = 0; s < 6; s++)
				for (int cam = 0; cam <= 180; cam += 180)
					for (int deg = -180; deg < 180; deg += 30)
						for (float dist = 400; dist < 2500; dist += 900) {
							const float x = dist * sinf(deg / 57.29578f), z = dist * cosf(deg / 57.29578f);
							if (guns[i] == shots::BAZOOKA && dist < 1000)
								continue; // (bursts at once: more than this made-up game has)
							camYaw = cam, foes.clear(), hits.clear(), now += 1;
							if (q) other(1, x, 30, z); else foes.push_back({{x, 30, z}, 40, 160});
							const float o = off(shoot(guns[i], false, s), shots::V(x, 110, z));
							const float a = s < 3 ? abs(deg) : fminf(abs(deg), fabsf(remainderf(deg - cam, 360)));
							if (s && a <= wide[s])
								(o < 2.5f && (deg == -180 ? fabsf(turned) == 40 : fabsf(remainderf(turned - (deg < -40 ? -40 : deg > 40 ? 40 : deg), 360)) < 3)) ? 0 : (printf("MISS mod %d gun %d strength %d cam %d deg %d dist %.0f: %.1f off, turned %.0f\n", q, guns[i], s, cam, deg, dist, o, turned), abort(), 0);
							if ((!s || a > wide[s] + 15) && abs(deg) > 40)
								o > 15 && turned == 999 ? 0 : printf("TAKEN mod %d gun %d strength %d cam %d deg %d dist %.0f: %.1f off, turned %.0f\n", q, guns[i], s, cam, deg, dist, o, turned), assert(o > 15 && turned == 999);
							if (s) mod->eng.time = now += 1, mod->faceLock(0, guns[i], false), assert(turned == 999);
						}
	camYaw = 0;
	// one running past him is followed, another a little nearer does not take its place
	for (int q = 0; q < 2; q++) {
		foes.clear(), hits.clear(), now += 2, mod->autoAim.strength = 4;
		for (int t = 0; t < 60; t++) {
			now += 1 / 30.0, mod->eng.time = now;
			const float x = -900 + 30 * t;
			hits.clear(), foes.clear();
			if (q) other(1, x, 30, 900), t > 20 ? other(2, 0, 30, -700) : (void)0; else { foes.push_back({{x, 30, 900}, 40, 160}); if (t > 20) foes.push_back({{0, 30, -700}, 40, 160}); }
			mod->faceLock(0, shots::SMG, true);
			if (t > 2)
				assert(fabsf(remainderf(turned - atan2f(x, 900) * 57.3f, 360)) < 3);
		}
		mod->faceLock(0, shots::SMG, false), assert(turned == 999);
	}
	puts("third person ok");
	// behind a wall: left alone; a body on the ground and a wall's button too; the nearer to the aim of two
	foes.clear(), hits.clear(), other(1, 100, 30, 1000), wallZ = 500;
	assert(shoot(shots::SMG, true, 5).x < 0.01f);
	wallZ = 0, hits.clear(), other(0x400001, 100, 30, 1000), other(0x600002, -100, 30, 1000);
	assert(fabsf(shoot(shots::SMG, true, 5).x) < 0.01f);
	hits.clear(), other(1, 180, 30, 1000), other(2, -100, 30, 1000);
	assert(off(shoot(shots::SMG, true, 5), shots::V(-100, 110, 1000)) < 1.5f);
	foes.push_back({{70, 30, 1000}, 20, 160});
	assert(off(shoot(shots::SMG, true, 5), shots::V(70, 110, 1000)) < 1.5f);
	// one he is on already, aimed at its head: his own aim kept
	foes.clear(), hits.clear(), other(1, 10, 30, 1000), look = shots::V(0, 0.06f, 1).unit().s();
	assert(shoot(shots::SMG, true, 5).y > 0.06f);
	look = shots::V(0, 0, 1).s();
	// a dead one rolling about: left alone
	foes.push_back({{100, 30, 1000}, 40, 160}), hits.clear(), mod->autoAim.died((SmsObject)1);
	assert(shoot(shots::SMG, true, 5).x < 0.01f);
	now += 20;
	// the rocket jump at his feet: left alone
	look = shots::V(0, -0.9f, 0.4f).unit().s(), foes[0] = {{0, -200, 300}, 40, 160};
	assert(shoot(shots::BAZOOKA, true, 5).y < -0.85f);
	look = shots::V(0, 0, 1).s();
	// the Chainsaw: to the one beside him
	for (int q = 0; q < 2; q++) {
		foes.clear(), hits.clear();
		if (q) other(1, 120, 0, 160); else foes.push_back({{120, 0, 160}, 40, 100});
		shots::V way(0, 0, 1);
		mod->autoAim.strength = 4;
		const bool got = mod->autoAim.beside(0, shots::V(0, 0, 0), &way);
		printf("chainsaw, mod %d: %d, %.2f\n", q, got, way.x);
		assert(got && way.x > 0.4f && way.x < 0.8f);
		mod->autoAim.strength = 0, way = shots::V(0, 0, 1);
		assert(!mod->autoAim.beside(0, shots::V(0, 0, 0), &way) && way.x == 0);
	}
	// a goop weapon's stream: the drops just out of the nozzle bent to it, those on their way not
	for (int q = 0; q < 2; q++) {
		foes.clear(), hits.clear(), drops.clear();
		now += 2, mod->eng.time = now;
		if (q) other(1, 60, 0, 600); else foes.push_back({{60, 0, 600}, 40, 160});
		for (int i = 0; i < 2; i++) {
			SmsWaterDrop d;
			w_nozzle(0, &d), d.position.z = i ? 300 : 20, d.tag = goop::tagOf(0, 5);
			drops.push_back(d);
		}
		mod->autoAim.strength = 4, hs.first_person = hs.held = 1;
		printf("goop of its own: %d\n", (int)mod->ownGoop());
		mod->steerGoop(0, 5, hs);
		const shots::V v(drops[0].velocity);
		printf("goop, mod %d: %.2f %.2f %.2f\n", q, v.x, v.y, v.z);
		assert(v.x > 1 && v.x < 3.5f && fabsf(v.len() - 20) < 0.1f && drops[1].velocity.x == 0);
	}
	// what it costs with 60 of another mod's about, none within the cone
	hits.clear(), foes.clear();
	for (int i = 0; i < 60; i++) other(1 + i, 100.0f * i, 30, -1000);
	asked = 0;
	const std::chrono::steady_clock::time_point t = std::chrono::steady_clock::now();
	shoot(shots::SMG, true, 5);
	const long a1 = asked;
	shoot(shots::SMG, false, 5);
	printf("asked %ld and %ld times, %.2f ms both\n", a1, asked - a1, std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count() * 1000);
	// every auto turning with every auto aim: the shot goes to an enemy ahead; who turns is the turning's alone
	for (int turn = 0; turn < 7; turn++)
		for (int s = 0; s < 6; s++) {
			const bool gun = turn && turn != 4;
			conf["auto_turning"] = turn, foes.clear(), hits.clear(), mario.yaw = 0;
			now += 2, mod->camWay[0] = shots::V(0.2f, -0.5f, 1).unit(), mod->camAt[0] = now + 2;
			mod->P().rHeld = false, mod->turnGun(0, shots::SMG);
			assert(mod->eng.gunWay[0].on == (gun && turn != 2));
			mod->P().rHeld = true, mod->turnGun(0, shots::SMG);
			assert(mod->eng.gunWay[0].on == gun && (!gun || (turn == 1 ? mod->eng.gunWay[0].way.y == 0 : mod->eng.gunWay[0].way.y < -0.2f)));
			mod->camWay[0] = shots::V(0.2f, -0.1f, 1).unit(), mod->turnGun(0, shots::SMG);
			other(1, 100, 30, 1000);
			const float o = off(shoot(shots::SMG, false, s), shots::V(100, 110, 1000));
			assert(!s || o < 2.5f);
			const float want = turn < 4 || (!s && turn < 6) ? 999 : s ? 5.7f : 11.3f;
			if (fabsf(turned - want) >= 2)
				printf("turning %d, auto aim %d: %.1f off, Mario %.0f\n", turn, s, o, turned), abort();
			mod->faceLock(0, shots::SMG, false), assert(turned == 999);
			// one behind him: never with neither turning
			hits.clear(), other(1, 0, 30, -1000), mod->turnGun(0, shots::SMG);
			const float b = off(shoot(shots::SMG, false, s), shots::V(0, 110, -1000));
			if (!(s == 5 && turn ? b < 2.5f : b > 90))
				printf("behind: turning %d, auto aim %d: %.1f off\n", turn, s, b), abort();
			mod->faceLock(0, shots::SMG, false);
		}
	puts("auto turning ok");
	// the export: every setting, changed or not
	int changed = 0;
	const std::string all = mod->preset.listed(&changed);
	size_t rows = 0;
	for (size_t i = 0; i < all.size(); i++) rows += all[i] == '\n';
	printf("%d settings, %d changed\n%s\n", (int)rows, changed, all.substr(0, 400).c_str());
	assert(rows == mod->preset.count() && rows > 120 && all.find("?") == std::string::npos && all.find("Auto turning (third person): Weapon and Mario to the camera   [auto_turning = 6]   (changed, recommended: Off)") != std::string::npos);
	// the import: an export set again, out of place values kept within the menu's, what is no setting left alone
	cf->set_int = [](SmsMod*, const char* k, int v) { conf[k] = v; };
	const std::map<std::string, int> was = conf;
	conf.clear();
	assert(mod->preset.take(all, &changed) == (int)rows && changed == 2 && conf["auto_turning"] == 6);
	int again = 0;
	assert(mod->preset.listed(&again) == all && mod->preset.take(all, &changed) == (int)rows && changed == 0);
	assert(mod->preset.take("\xEF\xBB\xBFx [auto_aim = 99]\n[smg_range = -4]\n[nothing = 3]\n[rifle_on = ]\n[melee = 7x]", &changed) == 2 && conf["auto_aim"] == 5 && conf["smg_range"] == 5 && !conf.count("nothing"));
	assert(mod->preset.take("hello", &changed) == 0 && changed == 0);
	conf = was;
	puts("import ok");
	FILE* ef = fopen("/tmp/fw-export.txt", "wb"); fwrite(all.data(), 1, all.size(), ef); fclose(ef);
	conf["auto_turning"] = 3;
	// the pack's gun turned to where the camera looks: shots go there, whichever way Mario faces, and its model too
	foes.clear(), hits.clear(), mario.yaw = 0;
	for (int yaw = -180; yaw < 180; yaw += 30)
		for (int up = -70; up <= 40; up += 10) {
			const shots::V cam(sinf(yaw / 57.29578f) * cosf(up / 57.29578f), sinf(up / 57.29578f), cosf(yaw / 57.29578f) * cosf(up / 57.29578f));
			now += 2, mod->camWay[0] = cam, mod->camAt[0] = now;
			hs = SmsHeldFluddState(), hs.size = sizeof hs;
			mod->turnGun(0, shots::SMG);
			assert(mod->eng.gunWay[0].on);
			const shots::V want = mod->eng.gunWay[0].way;
			assert(fabsf(remainderf(atan2f(want.x, want.z) * 57.29578f - yaw, 360)) < 0.1f && (up > -12 && up < -2 ? want.y == 0 : up <= -50 ? want.dot(cam) > 0.9999f : want.dot(cam) > 0.97f));
			assert(shoot(shots::SMG, false, 0).dot(want) > 0.999f);
			mod->P().rHeld = false;
			for (int i = 0; i < 40; i++)
				mod->showGun(0, shots::SMG, 1 / 30.0f);
			const float face = 0.7f, L[3][4] = {{-cosf(face), sinf(face), 0, 0}, {0, 0, 1, 0}, {sinf(face), cosf(face), 0, 0}}; // (Mario turned 40 degrees: right, ahead, up)
			float round, tilt;
			mod->gunTurn(0, L, &round, &tilt);
			const float q[3] = {-sinf(round) * cosf(tilt), cosf(round) * cosf(tilt), sinf(tilt)}; // place's second column: the barrel
			const shots::V shown(L[0][0] * q[0] + L[0][1] * q[1] + L[0][2] * q[2], L[1][0] * q[0] + L[1][1] * q[1] + L[1][2] * q[2], L[2][0] * q[0] + L[2][1] * q[1] + L[2][2] * q[2]);
			assert(shown.dot(want) > 0.999f);
		}
	// an enemy near where it points is shot, one Mario faces is not (auto aim off)
	now += 2, mod->camWay[0] = shots::V(1, -0.1f, 0).unit(), mod->camAt[0] = now, mod->turnGun(0, shots::SMG);
	foes.push_back({{0, 30, 1000}, 40, 160}), foes.push_back({{1000, 30, 200}, 40, 160});
	assert(off(shoot(shots::SMG, false, 0), shots::V(1000, 110, 200)) < 1.5f);
	conf["auto_turning"] = 0, mod->turnGun(0, shots::SMG);
	assert(!mod->eng.gunWay[0].on && off(shoot(shots::SMG, false, 0), shots::V(0, 110, 1000)) < 1.5f);
	puts("ok");
}
