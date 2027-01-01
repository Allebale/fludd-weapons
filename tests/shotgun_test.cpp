// The Shotgun against a made-up game: what one shot sends out, and its models (their corners and places written to
// /tmp/sg-draw.bin at moments of its pumping): g++ -std=c++11 -Isdk/include tests/shotgun_test.cpp
#define private public
#include "../src/fludd_weapons.cpp"
#include <assert.h>
#include <map>
static FILE* out;
static int moment, made, near0;
static std::map<int, std::vector<SmsCorner>> meshes;
static std::vector<SmsWaterDrop> drops;
static SmsHeldFluddState hs;
static SmsPlayer mario;
static std::map<std::string, int> conf;
static SmsMesh m_create(SmsMod*, const SmsCorner* c, int n) { meshes[++made].assign(c, c + n); return (SmsMesh)(size_t)made; }
static void m_draw(SmsMesh h, int frame, int, const float p[3][4])
{
	const std::vector<SmsCorner>& c = meshes[(int)(size_t)h];
	const int head[3] = {moment, frame, (int)c.size()};
	if (out) fwrite(head, 4, 3, out), fwrite(p, 4, 12, out), fwrite(&c[0], sizeof(SmsCorner), c.size(), out);
}
static int m_frame(int, int, float f[3][4]) { memset(f, 0, 48); f[0][0] = f[1][1] = f[2][2] = 1; return 1; }
static void m_hide(int, int) {}
static int h_state(SmsHeldFluddState* s) { *s = hs; return 1; }
static int p_get(SmsPlayer* p) { *p = mario; return 1; }
static int p_vel(const SmsVec3* v) { mario.velocity = *v; return 1; }
static int w_nozzle(int, SmsWaterDrop* d) { *d = SmsWaterDrop(); d->size = sizeof *d; d->velocity.z = 20; d->alive = 60; d->drop_size = 1; d->hit_radius = d->hit_height = 20; d->attack = 1; d->clean = 10; return 1; }
static int w_emit(const SmsWaterDrop* d) { drops.push_back(*d); return (int)drops.size() - 1; }
static int w_use(int, int n) { near0 = n; return 1; }
static int h_aim(SmsVec3* e, SmsVec3* f) { *e = SmsVec3(), *f = SmsVec3(); f->z = 1; return 1; }
static int a_near(const SmsVec3*, float, uint32_t, SmsObject*, int) { return 0; }
static int g_ray(const SmsVec3*, const SmsVec3*, SmsVec3*) { return 0; }
static int c_int(SmsMod*, const char* k, int d) { return conf.count(k) ? conf[k] : d; }
static void c_log(SmsMod*, int, const char*, ...) {}
static int clips, clipLength;
static int au_clip(const int16_t*, int n, int, float) { clips++, clipLength = n; return 1; }
static const char* c_dir(SmsMod*) { return "mod"; }
static double c_time() { return 100; }
int main()
{
	static uint64_t mem[12][512];
	static SmsApi api;
	api.size = sizeof api;
	SmsCoreApi* c = (SmsCoreApi*)mem[0]; SmsModelApi* m = (SmsModelApi*)mem[1]; SmsHeldFluddApi* h = (SmsHeldFluddApi*)mem[2]; SmsPlayerApi* p = (SmsPlayerApi*)mem[3];
	SmsWaterApi* w = (SmsWaterApi*)mem[4]; SmsActorApi* a = (SmsActorApi*)mem[5]; SmsGameApi* g = (SmsGameApi*)mem[6]; SmsConfigApi* cf = (SmsConfigApi*)mem[7]; SmsAudioApi* au = (SmsAudioApi*)mem[8];
	c->size = sizeof *c, m->size = sizeof *m, h->size = sizeof *h, p->size = sizeof *p, w->size = sizeof *w, a->size = 64, g->size = sizeof *g, cf->size = sizeof *cf, au->size = sizeof *au;
	au->play_clip = (decltype(au->play_clip))au_clip, c->mod_dir = (decltype(c->mod_dir))c_dir;
	c->log = (decltype(c->log))c_log, c->time = c_time, cf->get_int = (decltype(cf->get_int))c_int;
	m->create = (decltype(m->create))m_create, m->draw = (decltype(m->draw))m_draw, m->frame = (decltype(m->frame))m_frame, m->hide_fludd = (decltype(m->hide_fludd))m_hide;
	h->magic = SMS_HELD_FLUDD_MAGIC, h->pose = (decltype(h->pose))m_hide, h->get_state = (decltype(h->get_state))h_state, h->aim = (decltype(h->aim))h_aim;
	p->get = (decltype(p->get))p_get, p->set_velocity = (decltype(p->set_velocity))p_vel;
	w->nozzle_drop = (decltype(w->nozzle_drop))w_nozzle, w->emit = (decltype(w->emit))w_emit, w->use = (decltype(w->use))w_use;
	a->near = (decltype(a->near))a_near, g->ray = (decltype(g->ray))g_ray;
	api.core = c, api.models = m, api.held_fludd = h, api.player = p, api.water = w, api.actor = a, api.game = g, api.config = cf, api.audio = au;
	FluddWeapons* mod = new FluddWeapons(nullptr, &api);
	mod->eng.api = &api, mario.valid = 1, mario.health = 8;
	conf["shotgun_pellets"] = 7, conf["shotgun_spread"] = 100;
	// chosen: the D-pad's order, Shotgun after the Submachine gun
	assert(kWeaponIds[10] == W_SHOTGUN && kOrder[3] == 10 && !strcmp(kWeaponNames[10], "Shotgun"));
	for (int view = 0; view < 2; view++) {
		hs = SmsHeldFluddState(), hs.size = sizeof hs, hs.first_person = view, hs.held = view;
		mod->P().weapon = 10;
		assert(mod->chosen() == W_SHOTGUN);
		const shots::Settings s = mod->shotSettings(W_SHOTGUN);
		mod->eng.setStats(shots::SHOTGUN, s);
		drops.clear(), mod->eng.time = 10 + view;
		assert(mod->eng.fire(0, shots::SHOTGUN, mod->eng.cur(shots::SHOTGUN), s, view));
		float wide = 0;
		for (size_t i = 0; i < drops.size(); i++) {
			const shots::V v(drops[i].velocity);
			wide = fmaxf(wide, acosf(v.unit().z));
			assert(shots::mine(drops[i].tag) && shots::tagWeapon(drops[i].tag) == shots::SHOTGUN);
		}
		printf("%s: %d drops, up to %.1f degrees out, %d water, every %.1f s\n", view ? "first person" : "third person", (int)drops.size(), wide * 57.3f, near0, mod->eng.cur(shots::SHOTGUN).every);
		assert(drops.size() == 7 && wide > 0.01f && wide < 0.12f && near0 == 24);
		out = fopen(view ? "/tmp/sg-draw1.bin" : "/tmp/sg-draw0.bin", "wb");
		const float at[6] = {5.0f, 0.03f, 0.54f, 0.62f, 0.72f, 0.84f};
		for (moment = 0; moment < 6; moment++)
			mod->eng.time = mod->eng.players[0].shotAt + at[moment], mod->drawModels(0, W_SHOTGUN, hs);
		fclose(out);
	}
	// its sound: the gun's only with Brutal Mario loaded, its bullets on and its volume over 0; else the water's
	for (int i = 0; i < 5; i++) {
		static const int how[5][3] = {{0, 0, 100}, {1, 0, 100}, {1, 1, 0}, {1, 1, 40}, {0, 1, 40}};
		shots::Engine& e = mod->eng;
		e.brutal = how[i][0] != 0, e.guns = how[i][1] != 0, e.brutalVolume = how[i][2], e.time += 5, clips = 0;
		assert(e.fire(0, shots::SHOTGUN, e.cur(shots::SHOTGUN), mod->shotSettings(W_SHOTGUN), false));
		const bool water = e.players[0].soundUntil > e.time;
		printf("Brutal Mario %d, bullets %d, volume %d: %s\n", how[i][0], how[i][1], how[i][2], water ? "water" : "shotgun");
		assert(clips == (i == 3) && water == (i != 3) && (i != 3 || clipLength > 30000));
	}
	mod->eng.brutal = mod->eng.guns = false;
	conf["shotgun_pellets"] = 3, conf["shotgun_spread"] = 0;
	mod->eng.setStats(shots::SHOTGUN, mod->shotSettings(W_SHOTGUN));
	assert(mod->eng.cur(shots::SHOTGUN).drops == 3 && mod->eng.cur(shots::SHOTGUN).spread == 0);
	mod->bloodWant = 0x800000FF, mod->makeBloody();
	assert(mod->bloodyPump[0] && mod->bloodyHeld[3] && mod->bloodyPackGun[3]);
	puts("ok");
}
