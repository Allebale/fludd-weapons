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
static int corpses, animCalls, sounds, tellCut, tellMelee;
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
static int s_marioVel(const SmsVec3* v) { mario.velocity = *v; return 1; }
static int s_pos(SmsObject, SmsVec3* o) { *o = one.p; return 1; }
static int s_ground(const SmsVec3*, SmsGround* g) { g->floor = 0; return 1; }
static int s_part(uint32_t, const SmsVec3*) { return 1; }
static void s_sound(uint32_t, const SmsVec3*) { sounds++; }
static int s_clip(const int16_t*, int, int, float) { sounds++; return 1; }
static void s_log(SmsMod*, int, const char* f, ...) { va_list a; va_start(a, f); printf("  "); vprintf(f, a); puts(""); va_end(a); }
static int s_emit(SmsMod*, uint32_t e, void* d, uint32_t) { if (e == 1) tellCut |= 1 << ((saw::CutAt*)d)->stage; if (e == 2) tellMelee++; if (e == 3) corpses++; return 0; }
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
	((SmsPlayerApi*)ptable)->get = s_get, ((SmsPlayerApi*)ptable)->set_velocity = s_marioVel;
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
	SmsPadStatus pad = SmsPadStatus();
	for (int air = 0; air < 2; air++) {
		puts(air ? "a kick in the air" : "punches and a kick");
		one = Enemy(), mario.on_ground = !air, f.toDefeat = air ? 1 : 3, f.like64 = air, animCalls = 0;
		eng.time += 10;
		for (int i = 0; i < 60; i++) {
			eng.time += dt;
			pad         = SmsPadStatus();
			pad.buttons = SMS_PAD_B | ((i % 6) < 2 && i < 30 ? SMS_PAD_Y : 0);
			f.padRead(0, pad, true, false);
			assert(pad.buttons == SMS_PAD_B); // Y never the game's, B always
			f.tick(0), f.flyingTick();
		}
		printf("  anims %d, told %d, defeats %d\n", animCalls, tellMelee, one.defeats);
		assert(one.defeats == 1);
	}
	puts("nobody there: none without the Super Mario 64 setting, a punch, a punch and a kick with it");
	one.p.z = 900, one.flags &= ~SMS_ACTOR_FLAG_DEAD, mario.on_ground = 1, mario.forward_speed = 0;
	for (int with = 0; with < 2; with++) {
		f.like64 = with, f.toDefeat = 1, animCalls = 0, eng.time += 5;
		for (int i = 0; i < 40; i++) {
			eng.time += dt;
			pad         = SmsPadStatus();
			pad.buttons = (i % 6) < 2 && i < 18 ? SMS_PAD_Y : 0;
			f.padRead(0, pad, true, false);
			assert(!pad.buttons);
			f.tick(0);
		}
		printf("  anims %d\n", animCalls);
		assert(with ? animCalls >= 3 : !animCalls);
	}
	puts("paused in the middle of a punch: every button is the menu's; the setting off: Y the game's");
	one.p.z = 80, eng.time += 5;
	pad = SmsPadStatus(), pad.buttons = SMS_PAD_Y, f.padRead(0, pad, true, false);
	assert(f.ps[0].blow >= 0);
	for (int i = 0; i < 20; i++) {
		pad = SmsPadStatus(), pad.buttons = i % 2 ? SMS_PAD_B | SMS_PAD_Y | SMS_PAD_A : 0;
		const uint16_t was = pad.buttons;
		f.padRead(0, pad, false, false);
		assert(pad.buttons == was && !f.ps[0].again);
	}
	f.reset(), f.byButton = false, animCalls = 0;
	pad = SmsPadStatus(), f.padRead(0, pad, true, false);
	pad.buttons = SMS_PAD_B | SMS_PAD_Y, f.padRead(0, pad, true, false);
	assert(pad.buttons == (SMS_PAD_B | SMS_PAD_Y) && !animCalls);
	f.padRead(0, pad, true, true); // the key does it still
	assert(f.ps[0].blow == 0);
	f.reset(), f.byButton = true;
	puts("one punch, how high it goes (gravity 0.15 a tick)");
	one = Enemy(), one.p.z = 80, eng.time += 5;
	float top = 0, y = 0;
	for (int i = 0; i < 30; i++) {
		eng.time += dt;
		pad         = SmsPadStatus();
		pad.buttons = i < 2 ? SMS_PAD_Y : 0;
		f.padRead(0, pad, true, false);
		f.tick(0), f.flyingTick();
		if (!one.defeats && one.v.y > 0)
			y += one.v.y, one.v.y -= 0.15f, top = fmaxf(top, y);
	}
	printf("  %.0f units up, defeats %d\n", top, one.defeats);
	assert(one.defeats == 1 && top > 5 && top < 50);
	puts("with Brutal Mario's corpses: the last hit makes one, nothing bursts here; without: defeated");
	for (int on = 1; on >= 0; on--) {
		one = Enemy(), eng.time += 5, eng.brutal = true, eng.brutalCorpses = on, eng.corpseEvent = 3, corpses = 0;
		for (int i = 0; i < 30; i++) {
			eng.time += dt;
			pad         = SmsPadStatus();
			pad.buttons = i < 2 ? SMS_PAD_Y : 0;
			f.padRead(0, pad, true, false);
			f.tick(0), f.flyingTick();
		}
		printf("  corpses %d, defeats %d\n", corpses, one.defeats);
		assert(corpses == on && one.defeats == !on);
	}
	eng.brutal = false;
	puts("carrying something: none; a jump kick once a jump");
	one.p.z = 900, eng.time += 5;
	auto press = [&](bool ground) {
		eng.time += 2, f.tick(0), mario.on_ground = ground, mario.velocity = {0, 0, 0}, animCalls = 0;
		pad = SmsPadStatus(), f.padRead(0, pad, true, false);
		pad.buttons = SMS_PAD_Y, f.padRead(0, pad, true, false);
		return animCalls > 0;
	};
	assert(press(false) && mario.velocity.y == 10 && !press(false));
	assert(press(true) && press(false));
	press(true), f.statusAsked(melee::kTake);
	assert(!press(false) && !press(true));
	f.statusAsked(melee::kPut);
	assert(press(true));
	puts("ok");
}
