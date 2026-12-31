// The "Hit effect" setting against a made-up game: g++ -std=c++11 -Isdk/include tests/hit_effect_test.cpp
#define private public
#include "../src/fludd_weapons.cpp"
#include <assert.h>
static int bursts; static SmsVec3 dropAt; static SmsWaterDrop drop;
static int particle(uint32_t id, const SmsVec3* p) { bursts += id == shots::kParticleHit && p->x < 100000; return 1; }
static int pos(SmsObject, SmsVec3* p) { *p = dropAt; return 1; }
static int setpos(SmsObject, const SmsVec3* p) { dropAt = *p; return 1; }
static int dropOf(SmsObject) { return 0; }
static int get(int, SmsWaterDrop* d) { *d = drop; return 1; }
static int noVel(SmsObject, SmsVec3*) { return 0; }
static uint32_t flags(SmsObject) { return SMS_ACTOR_FLAG_SMALL_ENEMY; }
int main()
{
	static uint64_t mem[5][400]; SmsApi a; memset(&a, 0, sizeof a); a.size = sizeof a;
	SmsGameApi* g = (SmsGameApi*)mem[0]; SmsWaterApi* w = (SmsWaterApi*)mem[1]; SmsActorApi* ac = (SmsActorApi*)mem[2];
	g->size = sizeof *g, w->size = sizeof *w, ac->size = 40;
	g->particle = particle, g->object_position = pos, g->object_set_position = setpos, w->drop_of = dropOf, w->get = get, ac->flags = flags, ac->velocity = noVel;
	a.game = g, a.water = w, a.actor = ac;
	static shots::Engine e; e.api = &a;
	for (int look = 0; look < 4; look++) {
		e.hitEffect = look, bursts = 0;
		int sparks = 0; for (int i = 0; i < 160; i++) e.puffs[i].life = 0;
		for (int shot = 0; shot < 2; shot++)
			for (int pellet = 0; pellet < 7; pellet++) { // on one of Sunshine's
				memset(&drop, 0, sizeof drop), drop.size = sizeof drop, drop.tag = shots::tagOf(0, shots::SHOTGUN, 40 + look * 10 + shot), dropAt = {5, 6, 7}, drop.position = dropAt;
				SmsEvHit h = {(SmsObject)8, (SmsObject)16, shots::kSprayed};
				assert(!e.onHit(h)); particle(shots::kParticleHit, &dropAt); assert(dropAt.y == 6); // (the game's, where the drop is)
				if (e.movedDrop) { assert(e.movedDrop == h.sender); e.api->game->object_set_position(e.movedDrop, &e.movedFrom); e.movedDrop = 0; }
				assert(dropAt.x == 5);
			}
		const int own = bursts; bursts = 0;
		for (int pellet = 0; pellet < 7; pellet++) e.hitMark(shots::V(1, 2, 3), 900 + look); // on another mod's
		for (int i = 0; i < 160; i++) sparks += e.puffs[i].life > 0;
		printf("setting %d: 2 shots of 7 on Sunshine's: %d bursts; 1 on another mod's: %d; sparks %d\n", look, own, bursts, sparks);
		assert(own == (look == 3 ? 14 : look == 2 ? 2 : 0) && bursts == (look == 3 ? 7 : look == 2 ? 1 : 0) && sparks == (look == 1 ? 12 : 0));
	}
	puts("ok");
}
