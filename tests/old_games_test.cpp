// A made-up game of any mod API version: every table is exactly as long as that game's (from spec.txt), at the end of a
// page with nothing after it, and what has no stand-in here is a function returning 0. Loads the built mod and plays.
// g++ -std=c++17 -w -fpermissive -rdynamic tests/old_games_test.cpp -ldl; ./a.out <spec.txt> <built mod folder> <library>, a spec.txt
// for each SDK version made by old_games_spec.py (folders of sms_mod.h). Linux only.
#include "../sdk/include/sms_mod.h"
#include <sys/mman.h>
#include <dlfcn.h>
#include <signal.h>
#include <execinfo.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdarg.h>
#include <string>
#include <map>
#include <vector>
typedef std::map<std::string, void*> Fns;
static Fns fns; static std::map<std::string,long> calls;
extern "C" void stub0(); asm(".globl stub0\nstub0: xor %eax,%eax\nxorps %xmm0,%xmm0\nret\n");
static std::string dir, now = "start"; static double tnow = 10; static int minorV;
static char* guarded(size_t n) { size_t p = 4096, a = (n + p - 1) / p * p; char* m = (char*)mmap(0, a + p, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); mprotect(m + a, p, PROT_NONE); return m + a - n; }
static void boom(int s, siginfo_t* i, void*) { printf("CRASH signal %d at %p during %s\n", s, i->si_addr, now.c_str()); fflush(stdout); void* b[30]; int n = backtrace(b, 30); backtrace_symbols_fd(b, n, 1); _exit(3); }
struct Sub { uint32_t type; SmsEventFn fn; void* user; int pr; };
static std::vector<Sub> subs; static std::map<std::string, uint32_t> ids; static std::map<std::string,int> conf; static SmsMod* MOD = (SmsMod*)0x1234;
static int send(uint32_t t, void* d, uint32_t n) { char* g = 0; if (d) { g = guarded((n + 7) & ~7u); memcpy(g, d, n); } SmsEvent e = {t, n, g, 0, 0}; int c = 0; std::vector<Sub> s = subs; for (auto& x : s) if (x.type == t) c |= x.fn(MOD, &e, x.user); if (d) { memcpy(d, g, n); size_t a = (((n + 7) & ~7u) + 4095) / 4096 * 4096; munmap(g + ((n + 7) & ~7u) - a, a + 4096); } return c; }
static uint32_t rs = 7; static int rnd(int n) { rs = rs * 1103515245 + 12345; return (int)((rs >> 16) % n); }
static bool noisy; static void c_log(SmsMod*, int, const char* f, ...) { if (!noisy) return; va_list a; va_start(a, f); printf("   log: "); vprintf(f, a); puts(""); va_end(a); }
static int c_sub(SmsMod*, uint32_t t, SmsEventFn f, void* u, int p) { subs.push_back({t, f, u, p}); return (int)subs.size(); }
static uint32_t c_id(const char* n) { if (!ids.count(n)) { uint32_t k = 0x10000 + ids.size(); ids[n] = k; } return ids[n]; }
static int c_emit(SmsMod*, uint32_t t, void* d, uint32_t n) { return send(t, d, n); }
static const char* c_dir(SmsMod*) { return dir.c_str(); } static const char* c_str() { return "x"; } static double c_time() { return tnow; } static int eight() { return 8; }
static int one() { return 1; }
static const char* c_info(SmsMod*, const char*) { return "1"; }
static int cf_int(SmsMod*, const char* k, int d) { return conf.count(k) ? conf[k] : d; } static float cf_f(SmsMod*, const char*, float d) { return d; } static const char* cf_s(SmsMod*, const char*, const char* d) { return d; }
static void cf_set(SmsMod*, const char* k, int v) { conf[k] = v; }
static int cf_opt(SmsMod*, const SmsOption* o) { if (o->key && !conf.count(o->key)) conf[o->key] = (int)o->def; return 1; }
static SmsPlayer mario; static SmsVec3 foe[4]; static SmsVec3 foeV[4]; static std::map<int, SmsWaterDrop> drops; static int nextSlot; static SmsHeldFluddState hs; static float foeScale;
static int p_get(SmsPlayer* p) { uint32_t n = p->size; if (n > sizeof mario || n < 64) n = 64; mario.size = n; memcpy(p, &mario, n); return 1; }
static int p_pos(const SmsVec3* v) { mario.position = *v; return 1; } static int p_vel(const SmsVec3* v) { mario.velocity = *v; return 1; }
static int w_noz(int pl, SmsWaterDrop* d) { uint32_t n = d->size; SmsWaterDrop x; memset(&x, 0, sizeof x); x.size = n; x.position = mario.position; x.position.y += 90; x.velocity = {0, 1, 30}; x.alive = 60; x.drop_size = 1; x.hit_radius = x.hit_height = 20; x.attack = 1; x.clean = 10; x.player = pl; x.rate = 1; memcpy(d, &x, n < sizeof x ? n : sizeof x); return 1; }
static int w_emit(const SmsWaterDrop* d) { for (int i = 0; i < 200; i++) { int s = nextSlot++ % 200; if (!drops.count(s)) { SmsWaterDrop x; memset(&x, 0, sizeof x); memcpy(&x, d, d->size < sizeof x ? d->size : sizeof x); drops[s] = x; return s; } } return -1; }
static int w_count() { return 200; }
static int w_get(int s, SmsWaterDrop* d) { if (!drops.count(s)) return 0; uint32_t n = d->size; memcpy(d, &drops[s], n < sizeof *d ? n : sizeof *d); d->size = n; return 1; }
static int w_set(int s, const SmsWaterDrop* d) { if (!drops.count(s)) return 0; if (d->alive <= 0) drops.erase(s); else memcpy(&drops[s], d, sizeof *d); return 1; }
static int w_of(SmsObject o) { uintptr_t k = (uintptr_t)o; return k >= 0x9000 && k < 0x9100 ? (int)(k - 0x9000) : -1; }
static int isFoe(SmsObject o) { uintptr_t k = (uintptr_t)o; return k >= 0x100 && k < 0x104 ? (int)(k - 0x100) : -1; }
static int a_vel(SmsObject o, SmsVec3* v) { int i = isFoe(o); if (i < 0) return 0; *v = foeV[i]; return 1; } static int a_setv(SmsObject o, const SmsVec3* v) { int i = isFoe(o); if (i < 0) return 0; foeV[i] = *v; return 1; }
static uint32_t a_flags(SmsObject o) { int i = isFoe(o); return i < 0 ? 0 : (i & 1 ? SMS_ACTOR_FLAG_SMALL_ENEMY : 0) | (rnd(4) ? 0 : 0x80); }
static int a_near(const SmsVec3*, float, uint32_t, SmsObject* out, int most) { int n = 0; for (int i = 0; i < 4 && n < most; i++) out[n++] = (SmsObject)(uintptr_t)(0x100 + i); return n; }
static int a_size(SmsObject, float* r, float* h) { *r = 60; *h = 120; return 1; } static int a_kind(SmsObject o) { return isFoe(o) < 0 ? 0 : (isFoe(o) & 1) ? 1 : 2 + (int)(tnow * 0.5) % 10; } static SmsObject a_own(SmsObject o) { return o; }
static int a_send(SmsObject, SmsObject, uint32_t) { return rnd(2); }
static int g_opos(SmsObject o, SmsVec3* v) { int i = isFoe(o), s = w_of(o); if (i >= 0) *v = foe[i]; else if (s >= 0 && drops.count(s)) *v = drops[s].position; else return 0; return 1; }
static int g_oset(SmsObject o, const SmsVec3* v) { int i = isFoe(o), s = w_of(o); if (i >= 0) foe[i] = *v; else if (s >= 0 && drops.count(s)) drops[s].position = *v; else return 0; return 1; }
static int g_ray(const SmsVec3* a, const SmsVec3* b, SmsVec3* h) { if (rnd(3)) return 0; if (h) { h->x = (a->x + b->x) / 2; h->y = (a->y + b->y) / 2; h->z = (a->z + b->z) / 2; } return 1; }
static int g_ground(const SmsVec3*, SmsGround* g) { uint32_t n = g->size; if (n > sizeof *g || n < 8) n = 8; memset((char*)g + 4, 0, n - 4); g->floor = 0, g->roof = 1e6f; return 1; }
static int g_wall(const SmsVec3*, float, SmsVec3* n) { if (rnd(2)) return 0; if (n) *n = {1, 0, 0}; return 1; } static int g_out(const SmsVec3* a, float, SmsVec3* o, SmsVec3* n) { *o = *a; if (n) *n = {1, 0, 0}; return 1; }
static void g_state(SmsGameState* s) { uint32_t n = s->size; if (n > sizeof *s) n = sizeof *s; SmsGameState x; memset(&x, 0, sizeof x); x.size = n; x.mode = SMS_MODE_STAGE; x.area = 2; x.stage_ready = 1; x.ticks_per_second = 120; memcpy(s, &x, n); }
static const char* g_name(SmsObject) { return "foe"; } static const char* g_area(int) { return "Bianco Hills"; }
static int h_state(SmsHeldFluddState* s) { uint32_t n = s->size; hs.size = n; memcpy(s, &hs, n < sizeof hs ? n : sizeof hs); return 1; } static int h_aim(SmsVec3* e, SmsVec3* f) { *e = mario.position; e->y += 120; *f = {0, 0, 1}; return 1; }
static int h_view(int, float* x, float* y, float* w, float* h) { *x = *y = 0; *w = 640; *h = 480; return 1; } static int h_mouse(float* x, float* y) { *x = *y = 1; return 1; }
static int m_id; static SmsMesh m_create(SmsMod*, const SmsCorner*, int) { return (SmsMesh)(uintptr_t)++m_id; } static SmsTexture m_tex(SmsMod*, const uint8_t*, int, int) { return ++m_id; }
static int m_frame(int, int, float f[3][4]) { memset(f, 0, 48); f[0][0] = f[1][1] = f[2][2] = 1; return 1; }
static int cam_get(SmsCamera* c) { uint32_t n = c->size; if (n > sizeof *c || n < 16) n = sizeof *c; SmsCamera x; memset(&x, 0, sizeof x); x.size = n; x.position = {0, 200, -500}; x.target = mario.position; x.fovy = 50; x.aspect = 1.7f; memcpy(c, &x, n); return 1; }
static int cam_w2c(const SmsVec3*, float* x, float* y, float* d) { *x = 300; *y = 200; if (d) *d = 500; return 1; }
static SmsPad padNow; static int i_pad(int, SmsPad* p) { *p = padNow; return 1; } static int i_down(int) { return !rnd(6); } static int i_key(const char* n) { return minorV < 9 && !strncmp(n, "MOUSE", 5) ? -1 : 30; }
static void d_canvas(float* w, float* h) { *w = 853; *h = 480; } static float d_tw(float s, const char* t) { return s * strlen(t) / 2; } static int d_isz(SmsImage, int* w, int* h) { *w = *h = 64; return 1; } static int d_slot(SmsMod*, int, float w, float h, SmsRect* r) { r->x = r->y = 10; r->w = w; r->h = h; return 1; }
static int a_meter(SmsObject, SmsWaterMeter* m) { uint32_t n = m->size; memset(m, 0, n < sizeof *m ? n : sizeof *m); m->size = n; return 1; }
#define F(t, f, g) fns[t "." f] = (void*)g
int main(int c, char** v)
{
	signal(SIGALRM, [](int) { puts("HANG"); _exit(4); }); alarm(120);
	stack_t st; st.ss_sp = malloc(1 << 16); st.ss_size = 1 << 16; st.ss_flags = 0; sigaltstack(&st, 0);
	struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_sigaction = boom; sa.sa_flags = SA_SIGINFO | SA_ONSTACK; for (int s : {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT}) sigaction(s, &sa, 0);
	dir = v[2]; noisy = c > 4;
	F("SmsCoreApi","log",c_log);F("SmsCoreApi","subscribe",c_sub);F("SmsCoreApi","event_id",c_id);F("SmsCoreApi","emit",c_emit);F("SmsCoreApi","mod_dir",c_dir);F("SmsCoreApi","data_dir",c_dir);F("SmsCoreApi","mod_id",c_info);F("SmsCoreApi","mod_info",c_info);F("SmsCoreApi","time",c_time);F("SmsCoreApi","pointer_size",eight);F("SmsCoreApi","game_build",c_str);F("SmsCoreApi","provide",one);
	F("SmsConfigApi","get_int",cf_int);F("SmsConfigApi","get_float",cf_f);F("SmsConfigApi","get_string",cf_s);F("SmsConfigApi","set_int",cf_set);F("SmsConfigApi","add_option",cf_opt);
	F("SmsPlayerApi","get",p_get);F("SmsPlayerApi","set_position",p_pos);F("SmsPlayerApi","set_velocity",p_vel);for(const char*f:{"set_forward_speed","set_health","set_water","set_status","set_yaw","set_aim","set_hidden_parts","set_fall_start","burn","hurt"})F("SmsPlayerApi"," ",one),fns[std::string("SmsPlayerApi.")+f]=(void*)one;
	F("SmsWaterApi","nozzle_drop",w_noz);F("SmsWaterApi","emit",w_emit);F("SmsWaterApi","count",w_count);F("SmsWaterApi","get",w_get);F("SmsWaterApi","set",w_set);F("SmsWaterApi","drop_of",w_of);F("SmsWaterApi","use",one);F("SmsWaterApi","seen_at",one);
	F("SmsActorApi","velocity",a_vel);F("SmsActorApi","set_velocity",a_setv);F("SmsActorApi","flags",a_flags);F("SmsActorApi","near",a_near);F("SmsActorApi","hit_size",a_size);F("SmsActorApi","kind",a_kind);F("SmsActorApi","owner",a_own);F("SmsActorApi","send",a_send);F("SmsActorApi","water_meter",a_meter);
	for(const char*f:{"set_flags","defeat","push","wall_defeat","set_model_scale","set_water_meter","set_water_wait","knock","set_position","set_yaw","effect","set_still","set_model_turn","set_model_alpha","set_cut"})fns[std::string("SmsActorApi.")+f]=(void*)one;
	F("SmsGameApi","object_position",g_opos);F("SmsGameApi","object_set_position",g_oset);F("SmsGameApi","ray",g_ray);F("SmsGameApi","ground",g_ground);F("SmsGameApi","wall_at",g_wall);F("SmsGameApi","out_of_walls",g_out);F("SmsGameApi","state",g_state);F("SmsGameApi","object_name",g_name);F("SmsGameApi","area_name",g_area);F("SmsGameApi","particle",one);F("SmsGameApi","splash",one);F("SmsGameApi","clean_goop",one);
	F("SmsHeldFluddApi","get_state",h_state);F("SmsHeldFluddApi","aim",h_aim);F("SmsHeldFluddApi","players",one);F("SmsHeldFluddApi","player_view",h_view);F("SmsHeldFluddApi","take_mouse",h_mouse);F("SmsHeldFluddApi","pose",one);F("SmsHeldFluddApi","dress",one);F("SmsHeldFluddApi","set",one);
	F("SmsModelApi","create",m_create);F("SmsModelApi","draw",one);F("SmsModelApi","draw_triangles",one);F("SmsModelApi","draw_textured",one);F("SmsModelApi","texture_create",m_tex);F("SmsModelApi","texture_update",one);F("SmsModelApi","frame",m_frame);
	F("SmsCameraApi","get",cam_get);F("SmsCameraApi","world_to_canvas",cam_w2c);F("SmsAudioApi","play_clip",one);F("SmsAudioApi","play_music",one);F("SmsInputApi","pad",i_pad);F("SmsInputApi","key_down",i_down);F("SmsInputApi","key_pressed",i_down);F("SmsInputApi","key_from_name",i_key);F("SmsInputApi","bind_key",one);F("SmsInputApi","key_name",c_info);
	F("SmsDrawApi","canvas",d_canvas);F("SmsDrawApi","text_width",d_tw);F("SmsDrawApi","image_size",d_isz);F("SmsDrawApi","hud_slot",d_slot);F("SmsDrawApi","image_load",one);F("SmsDrawApi","image_create",one);
	// the tables as that game has them
	FILE* f = fopen(v[1], "r"); char w[16], a[64], b[64]; unsigned n, x; std::map<std::string, char*> tab; std::map<std::string, unsigned> sz, magic; char* api = 0; std::vector<std::string> lines; char line[300];
	while (fgets(line, sizeof line, f)) lines.push_back(line);
	for (auto& l : lines) { if (sscanf(l.c_str(), "TAB %63s %u", a, &n) == 2) { char* t = guarded(n); for (unsigned i = 8; i + 8 <= n; i += 8) *(void**)(t + i) = (void*)stub0; *(uint32_t*)t = n; tab[a] = t; sz[a] = n; } if (sscanf(l.c_str(), "MV %63s %u", a, &n) == 2) magic[a] = n; if (sscanf(l.c_str(), "API %u %u %u", &n, &x, (unsigned*)&minorV) == 3) { api = guarded(n); *(uint32_t*)api = n; *(uint16_t*)(api + 4) = 1; *(uint16_t*)(api + 6) = minorV; } }
	for (auto& l : lines) if (sscanf(l.c_str(), "FN %63s %63s %u", a, b, &n) == 3) { auto it = fns.find(std::string(a) + "." + b); if (it != fns.end()) *(void**)(tab[a] + n) = it->second; }
	for (auto& l : lines) { if (sscanf(l.c_str(), "MAG %63s %u", a, &n) == 2) { const char* k = strstr(a, "Held") ? "SMS_HELD_FLUDD_MAGIC" : strstr(a, "Parts") ? "SMS_PARTS_MAGIC" : strstr(a, "Levels") ? "SMS_LEVELS_MAGIC" : strstr(a, "Bodies") ? "SMS_BODIES_MAGIC" : strstr(a, "Grass") ? "SMS_GRASS_MAGIC" : "SMS_REFLECTIONS_MAGIC"; *(uint32_t*)(tab[a] + n) = magic.count(k) ? magic[k] : 0; } if (sscanf(l.c_str(), "PTR %63s %63s %u", a, b, &n) == 3) *(char**)(api + n) = tab[a]; }
	void* h = dlopen((dir + "/bin/linux-x86_64/" + v[3] + ".so").c_str(), RTLD_NOW); if (!h) { puts(dlerror()); return 2; }
	now = "loading"; int (*load)(SmsMod*, const SmsApi*) = (int (*)(SmsMod*, const SmsApi*))dlsym(h, "sms_mod_load"); int r = load(MOD, (const SmsApi*)api);
	if (r) { printf("API 1.%d: refuses to load (%d)\n", minorV, r); return 0; }
	const int kEv = minorV >= 8 ? 76 : minorV == 7 ? 70 : minorV == 6 ? 70 : minorV == 5 ? 67 : 60;
	auto ev = [&](uint32_t t, void* d, uint32_t n, const char* what) { if ((int)t > kEv && t < 0x10000) return 0; now = what; return send(t, d, n); };
	long shots = 0, hits = 0, ticks = 0;
	const int weapons = 11, looks = 4;
	for (int wp = 0; wp < weapons; wp++) for (int look = 0; look < looks; look++) for (int view = 0; view < 2; view++) {
		static uint32_t only[2]; memset(&mario, 0, sizeof mario); mario.valid = 1; mario.health = mario.max_health = 8; mario.water = mario.max_water = 10000; mario.has_fludd = 1; mario.on_ground = 1; mario.status = 0x0C400201; mario.object = (SmsObject)0x50;
		hs.first_person = hs.held = view; hs.zoom_fovy = 50; conf["hit_effect"] = look; conf["weapons_from_nozzles"] = 0; conf["goop_grass_press"] = conf["goop_grass_burn"] = look & 1; drops.clear();
		for (int i = 0; i < 4; i++) foe[i] = {i * 60.0f - 90, 0, 200.0f + 150 * i}, foeV[i] = {0, 0, 0};
		char wn[80]; SmsEvStage sg = {2, look, 0, -1}; snprintf(wn, 80, "stage loaded, weapon %d, look %d, view %d", wp, look, view); ev(SMS_EV_STAGE_LOADED, &sg, sizeof sg, wn); ev(SMS_EV_STAGE_START, &sg, sizeof sg, wn);
		for (int t = 0; t < 400; t++) {
			auto W = [&](const char* s) { static char q[120]; snprintf(q, 120, "%s (weapon %d, look %d, view %d, tick %d)", s, wp, look, view, t); return (const char*)q; };
			tnow += 1 / 120.0; ticks++;
			if (ids.count("fludd-weapons.only")) { only[0] = 8; only[1] = t < 3 ? 0 : 1u << wp; ev(ids["fludd-weapons.only"], only, 8, W("only")); } // the weapon taken up
			else if (t == 0) for (int k = 0; k < wp; k++) { memset(&padNow, 0, sizeof padNow); padNow.pressed = padNow.held = SMS_PAD_RIGHT; SmsEvFrame e = {(uint32_t)t, SMS_MODE_STAGE}; ev(SMS_EV_FRAME, &e, sizeof e, W("frame")); }
			SmsPadStatus ps[4]; memset(ps, 0, sizeof ps); ps[0].buttons = (rnd(3) ? SMS_PAD_R : 0) | (rnd(12) ? 0 : SMS_PAD_Y) | (rnd(30) ? 0 : SMS_PAD_L) | (rnd(40) ? 0 : SMS_PAD_UP) | (rnd(20) ? 0 : SMS_PAD_B); ps[0].trigger_r = ps[0].buttons & SMS_PAD_R ? 200 : 0; ps[0].stick_y = 60;
			char* pg = guarded(sizeof ps); memcpy(pg, ps, sizeof ps); SmsEvPadRead pr = {(SmsPadStatus*)pg}; ev(SMS_EV_PAD_READ, &pr, sizeof pr, W("pad read")); munmap((void*)((uintptr_t)pg & ~4095ul), 8192);
			memset(&padNow, 0, sizeof padNow); padNow.held = ps[0].buttons; padNow.pressed = rnd(6) ? 0 : ps[0].buttons;
			SmsEvFrame fe = {(uint32_t)t, SMS_MODE_STAGE}; ev(SMS_EV_FRAME, &fe, sizeof fe, W("frame")); SmsEvTick te = {(uint32_t)t, 1 / 120.0f, 120}; ev(SMS_EV_TICK, &te, sizeof te, W("tick"));
			size_t had = drops.size(); shots += had;
			std::vector<int> ks; for (auto& d : drops) ks.push_back(d.first);
			for (int k : ks) if (drops.count(k)) { SmsWaterDrop& d = drops[k]; d.position.x += d.velocity.x, d.position.y += d.velocity.y, d.position.z += d.velocity.z;
				if (--d.alive <= 0) { drops.erase(k); continue; }
				if (!rnd(6)) { SmsEvHit he = {(SmsObject)(uintptr_t)(0x100 + rnd(4)), (SmsObject)(uintptr_t)(0x9000 + k), 15}; hits++; if (!ev(SMS_EV_OBJECT_HIT, &he, sizeof he, W("hit"))) { SmsEvHitDone dn = {he.object, he.sender, 15, rnd(2)}; ev(SMS_EV_OBJECT_HIT_DONE, &dn, sizeof dn, W("hit done")); } }
				else if (!rnd(8)) { SmsEvWaterLand l; memset(&l, 0, sizeof l); l.slot = k; if (ev(SMS_EV_WATER_LAND, &l, sizeof l, W("landed"))) drops.erase(k); } }
			if (!rnd(10)) { SmsEvWaterEmit e; memset(&e, 0, sizeof e); e.count = 1; e.drop.size = sizeof e.drop; ev(SMS_EV_WATER_EMIT, &e, sizeof e, W("stream")); }
			if (!rnd(25)) { int k = rnd(4); SmsEvHit he = {(SmsObject)(uintptr_t)(0x100 + k), mario.object, 1}; ev(SMS_EV_OBJECT_HIT, &he, sizeof he, W("stomp")); SmsEvActorDamage ad; memset(&ad, 0, sizeof ad); ad.object = he.object; ad.attacker = mario.object; ad.actor_type = k & 1 ? 0x10000005 : 0x08000003; ad.health_before = 2; ad.health = 1; ad.max_health = 3; ad.position = foe[k]; ev(SMS_EV_ACTOR_DAMAGE, &ad, sizeof ad, W("enemy hurt"));
				if (ids.count("fludd-weapons.shot")) { struct { uint32_t size; SmsObject o; float f[16]; } sh; memset(&sh, 0, sizeof sh); sh.size = sizeof sh; sh.o = he.object; } SmsEvActor de; memset(&de, 0, sizeof de); de.object = he.object; de.actor_type = ad.actor_type; de.position = foe[k]; de.other = mario.object; ev(SMS_EV_ACTOR_DEATH, &de, sizeof de, W("enemy dies")); hits++; SmsEvPlayerJump pj; memset(&pj, 0, sizeof pj); ev(SMS_EV_PLAYER_JUMP, &pj, sizeof pj, W("jump")); SmsEvPlayerLand pn; memset(&pn, 0, sizeof pn); ev(SMS_EV_PLAYER_LAND, &pn, sizeof pn, W("land")); }
			if (!rnd(15)) { SmsEvPlayerStatus e; memset(&e, 0, sizeof e); e.from = 0x880; e.to = rnd(2) ? 0x208B0 : 0x479; ev(SMS_EV_PLAYER_STATUS, &e, sizeof e, W("status")); SmsEvDamage d; memset(&d, 0, sizeof d); d.amount = 1; ev(SMS_EV_PLAYER_DAMAGE, &d, sizeof d, W("damage")); SmsEvSound s; memset(&s, 0, sizeof s); s.id = 0x7801; ev(SMS_EV_SOUND, &s, sizeof s, W("sound")); SmsEvActor ac; memset(&ac, 0, sizeof ac); ac.object = (SmsObject)0x101; ac.actor_type = 0x2000000E; ev(SMS_EV_ACTOR_SPAWN, &ac, sizeof ac, W("spawn")); SmsEvItem im; memset(&im, 0, sizeof im); im.kind = 1; ev(SMS_EV_ITEM_COLLECTED, &im, sizeof im, W("item")); SmsEvPlayerNozzle nz; memset(&nz, 0, sizeof nz); ev(SMS_EV_PLAYER_NOZZLE, &nz, sizeof nz, W("nozzle")); ev(SMS_EV_YOSHI_EAT, 0, 0, W("yoshi")); }
			if (t % 2) { SmsEvCamera cm; memset(&cm, 0, sizeof cm); cm.fovy = 50; cm.aspect = 1.7f; cm.position = {0, 200, -500}; cm.target = mario.position; ev(SMS_EV_CAMERA, &cm, sizeof cm, W("camera")); SmsEvDrawScene sc; memset(&sc, 0, sizeof sc); sc.view_mtx[0][0] = sc.view_mtx[1][1] = sc.view_mtx[2][2] = 1; sc.eye = cm.position; ev(SMS_EV_DRAW_SCENE, &sc, sizeof sc, W("draw scene")); SmsEvDrawUnder du = {853, 480, 0, (uint32_t)t}; ev(SMS_EV_DRAW_UNDER_HUD, &du, sizeof du, W("draw under")); SmsEvDraw dr = {853, 480, (uint32_t)t, SMS_MODE_STAGE}; ev(SMS_EV_DRAW, &dr, sizeof dr, W("draw")); }
		}
	}
	now = "unloading"; void (*un)(SmsMod*) = (void (*)(SmsMod*))dlsym(h, "sms_mod_unload"); if (un) un(MOD);
	printf("API 1.%d: ok, %ld ticks, %ld drop ticks, %ld hits, %zu subscriptions\n", minorV, ticks, shots, hits, subs.size());
	return 0;
}
