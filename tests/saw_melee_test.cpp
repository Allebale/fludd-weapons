// The Chainsaw and the punches and kicks against a made-up game: g++ -std=c++11 -Isdk/include tests/saw_melee_test.cpp
#include "../src/melee.h"
#include <assert.h>

struct Enemy {
	SmsVec3 p = {0, 0, 80};
	uint32_t flags = SMS_ACTOR_FLAG_SMALL_ENEMY | SMS_ACTOR_FLAG_WALKS;
	int still = 0, defeats = 0, cuts = 0, whole = 0;
	float scale = 1, alpha = 1;
	SmsVec3 v = {0, 0, 0};
};
static Enemy one;
static SmsPlayer mario;
static int animCalls, sounds, tellCut, tellMelee;
static void* table[64], *ptable[64], *gtable[256], *atable[16];

static int s_vel(SmsObject, SmsVec3* o) { *o = one.v; return 1; }
static int s_setvel(SmsObject, const SmsVec3* v) { one.v = *v; return 1; }
static uint32_t s_flags(SmsObject) { return one.flags; }
static int s_setflags(SmsObject, uint32_t on, uint32_t off) { one.flags = (one.flags | on) & ~off; return 1; }
static int s_defeat(SmsObject) { one.defeats++, one.flags |= SMS_ACTOR_FLAG_DEAD; return 1; }
static int s_near(const SmsVec3*, float, uint32_t kinds, SmsObject* o, int) { if (kinds && !(one.flags & kinds)) return 0; o[0] = &one; return 1; }
static int s_size(SmsObject, float* r, float* h) { *r = 50, *h = 100; return 1; }
static int s_scale(SmsObject, float k) { one.scale = k; return 1; }
static int s_still(SmsObject, int on) { one.still = on; return 1; }
static int s_turn(SmsObject, float, float, float) { return 1; }
static int s_alpha(SmsObject, float a) { one.alpha = a; return 1; }
static int s_cut(SmsObject, const saw::Cut* c) { c ? one.cuts++ : one.whole++; return 1; }
static int s_anim(const char* n, float) { animCalls++; printf("  anim %s\n", n); return 1; }
static int s_get(SmsPlayer* o) { *o = mario; return 1; }
static int s_pos(SmsObject, SmsVec3* o) { *o = one.p; return 1; }
static int s_ground(const SmsVec3*, SmsGround* g) { g->floor = 0; return 1; }
static int s_part(uint32_t, const SmsVec3*) { return 1; }
static void s_sound(uint32_t, const SmsVec3*) { sounds++; }
static int s_clip(const int16_t*, int, int, float) { sounds++; return 1; }
static void s_log(SmsMod*, int, const char* f, ...) { va_list a; va_start(a, f); printf("  "); vprintf(f, a); puts(""); va_end(a); }
static int s_emit(SmsMod*, uint32_t e, void* d, uint32_t) { if (e == 1) tellCut |= 1 << ((saw::CutAt*)d)->stage; if (e == 2) tellMelee++; return 0; }
static const char* s_dir(SmsMod*) { return "mod"; }

int main()
{
	static SmsApi api;
	static SmsCoreApi core;
	memset(&api, 0, sizeof api), memset(&core, 0, sizeof core);
	*(size_t*)table = 512, *(size_t*)ptable = 512, *(size_t*)gtable = 2048, *(size_t*)atable = 128;
	SmsActorApi* a = (SmsActorApi*)table;
	a->velocity = s_vel, a->set_velocity = s_setvel, a->flags = s_flags, a->set_flags = s_setflags, a->defeat = s_defeat, a->near = s_near, a->hit_size = s_size, a->set_model_scale = s_scale;
	table[saw::AT_STILL / 8] = (void*)s_still, table[saw::AT_TURN / 8] = (void*)s_turn, table[saw::AT_ALPHA / 8] = (void*)s_alpha, table[saw::AT_CUT / 8] = (void*)s_cut;
	ptable[saw::AT_ANIM / 8] = (void*)s_anim;
	((SmsPlayerApi*)ptable)->get = s_get;
	SmsGameApi* g = (SmsGameApi*)gtable;
	g->object_position = s_pos, g->ground = s_ground, g->particle = s_part;
	SmsAudioApi* au = (SmsAudioApi*)atable;
	au->play_sound_at = s_sound, au->play_clip = s_clip;
	core.size = sizeof core, core.log = (decltype(core.log))s_log, core.emit = (decltype(core.emit))s_emit, core.mod_dir = s_dir;
	api.size = sizeof api, api.core = &core, api.actor = a, api.player = (SmsPlayerApi*)ptable, api.game = g, api.audio = au;
	static shots::Engine eng;
	static others::Others oth;
	static saw::Chainsaw s;
	static melee::Fists f;
	eng.api = &api;
	s.eng = f.eng = &eng, s.others = f.others = &oth, f.saw = &s, s.cutEvent = 1, f.hitEvent = 2;
	s.tools.find(&api), f.tools = s.tools;
	assert(s.canCut());
	mario.valid = 1, mario.health = 8, mario.on_ground = 1;
	const float dt = 1 / 30.0f;
	puts("the saw");
	for (int i = 0; i < 30 * 12; i++) {
		eng.time += dt;
		s.halves(dt);
		s.tick(0, true, i < 60, dt);
		if (i == 5) assert(one.still == 1 && !one.cuts);
		if (i == 40) assert(one.cuts > 5 && s.isCut(&one) && !one.defeats);
	}
	assert(one.defeats == 1 && !s.isCut(&one) && one.still == 0 && one.scale == 1 && one.alpha == 1 && one.whole == 1 && tellCut == 7);
	puts("let go before it is through");
	one = Enemy();
	for (int i = 0; i < 40; i++)
		eng.time += dt, s.tick(0, true, i < 6, dt);
	assert(!one.defeats && !one.still && !one.cuts);
	for (int air = 0; air < 2; air++) {
		puts(air ? "a kick in the air" : "punches and a kick");
		one = Enemy(), mario.on_ground = !air, f.toDefeat = 3, animCalls = 0;
		eng.time += 10;
		int gotB = 0;
		for (int i = 0; i < 60; i++) {
			eng.time += dt;
			SmsPadStatus pad = SmsPadStatus();
			pad.buttons      = (i % 6) < 2 && i < 30 ? SMS_PAD_B : 0;
			f.padRead(0, pad, true, false);
			gotB += (pad.buttons & SMS_PAD_B) != 0;
			f.tick(0), f.flyingTick();
		}
		printf("  anims %d, B reached the game %d times, told %d, defeats %d\n", animCalls, gotB, tellMelee, one.defeats);
		assert(one.defeats == 1);
	}
	puts("nobody there: B is the game's");
	one.p.z = 900, one.flags &= ~SMS_ACTOR_FLAG_DEAD;
	eng.time += 5;
	SmsPadStatus pad = SmsPadStatus();
	pad.buttons      = SMS_PAD_B;
	f.padRead(0, pad, true, false);
	assert(pad.buttons & SMS_PAD_B);
	puts("ok");
}
