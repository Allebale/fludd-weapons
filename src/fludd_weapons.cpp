// FLUDD Weapons: FLUDD's spray nozzle fires a Rifle, a Submachine gun or a Bazooka.
//
// D-pad left and right choose the weapon (FLUDD's own spray, Rifle, Submachine gun, Bazooka);
// R fires it. In first person (the First Person mod, FLUDD held in view) the weapon's own model is
// held there; in third person (its option) FLUDD stays on Mario's back, or is drawn as the
// weapon's pack. The Rifle zooms on D-pad up, with a sniper scope; from third person that goes
// into first person and back. The Bazooka's burst throws enemies, and Mario too in first person
// (a rocket jump). Long range: enemies and characters drawn and moving further away, to hit there.
//
// How: all of it here, on the mod API's general tools (API 1.8): its own water drops (api->water),
// the game's actors (api->actor), its own models (api->models), FLUDD posed as the gun
// (held_fludd->pose). It and the First Person mod read each other through held_fludd's get_state.
#include <sms_mod.hpp>
#include "recommended_preset.h"
#include "export_settings.h"
#include "shots.h"
#include "models.h"
#include "sight.h"
#include "goop.h"
#include "others.h"
#include "autoaim.h"
#include "melee.h"
#include "coins.h"
#include "aim.h"
#include "rocket_aim.h"
#include "portals.h"
#include "cube.h"

// the weapons (the menu's): the mod's own numbers
// a "zoom" that only asks the First Person mod for first person: a field of view it takes as its own (1.3.3)
const float kNoZoom = 165.0f;
enum { W_NORMAL = 0, W_SHOTGUN = 1, W_RIFLE = 2, W_BAZOOKA = 3, W_SMG = 4, W_FIRE_GOOP = 5, W_ELECTRIC_GOOP = 6, W_BLACK_GOOP = 7,
       W_ICE_GOOP = 8, // ice: this mod's own (the game sprays black goop)
       W_PORTAL = 9,    // the Portal gun (portals.h)
       W_CHAINSAW = 10 }; // the Chainsaw (saw.h)

#include <math.h>
#include <string>
#include <stddef.h>

namespace {

// FLUDD held in view and posed as a gun: api->held_fludd with its pose (API 1.8), taken only if
// its table says so (its magic)
const SmsHeldFluddApi* heldFluddApi(const SmsApi& api)
{
	if (api.size < offsetof(SmsApi, held_fludd) + sizeof(void*) || !api.held_fludd) // SMS_API_HAS
		return nullptr;
	const SmsHeldFluddApi* h = api.held_fludd;
	return h->size >= offsetof(SmsHeldFluddApi, pose) + sizeof(void*) && h->magic == SMS_HELD_FLUDD_MAGIC && h->pose ? h
	                                                                                                              : nullptr;
}
bool has(const SmsHeldFluddApi* h, size_t end) { return h && h->size >= end; }
#define HELD_HAS(h, field) has(h, offsetof(SmsHeldFluddApi, field) + sizeof(void*))

const char* const kWeaponNames[] = {"FLUDD", "Rifle", "Submachine gun", "Bazooka", "Fire goop", "Electric goop", "Black goop", "Ice goop",
                                    "Portal gun", "Chainsaw", "Shotgun"};
const int kWeaponIds[]           = {W_NORMAL, W_RIFLE, W_SMG, W_BAZOOKA, W_FIRE_GOOP,
                                    W_ELECTRIC_GOOP, W_BLACK_GOOP, W_ICE_GOOP, W_PORTAL, W_CHAINSAW, W_SHOTGUN};
const int kWeaponCount           = 11;
const int kOrder[kWeaponCount]   = {0, 1, 2, 10, 3, 4, 5, 6, 7, 8, 9}; // D-pad right's order (their numbers are in the settings' names)
// the keyboard keys a weapon can be chosen with (the menu's choices after None)
const char* const kNumberKeys[]   = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-"};
const int kKeyDefaults[] = {1, 5, 4, 3, 7, 6, 8, 2, 9, 10, 11}; // each weapon's key (the menu's choice: 1..9, 10 for 0, 11 the key after it)
const char* const kKeyChoices[]   = {"None", "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "The key after 0"};
// the goop weapons: FLUDD's own stream, as fire or electric goop (R left to the game)
bool isGoop(int w) { return w == W_FIRE_GOOP || w == W_ELECTRIC_GOOP || w == W_BLACK_GOOP || w == W_ICE_GOOP; }

// long range: how much further than the game's own distance enemies and characters are drawn and
// move (the "long_range" setting)
const char* const kRanges[] = {"Off", "Low", "Medium", "High", "Very high", "Insane"};
const float kRangeScale[]   = {1.0f, 1.5f, 2.0f, 3.0f, 5.0f, 10.0f};
const int kRangeCount       = 6;

// Shadow Mario: how much of his water meter each weapon hit takes, times the game's own (the
// "shadow_mario" setting)
const char* const kShadowLevels[] = {"Very easy", "Easy", "Normal", "Hard", "Very hard", "Extreme"};
const float kShadowDamage[]       = {2.0f, 1.4f, 1.0f, 0.6f, 0.35f, 0.2f};
const int kShadowCount            = 6;
// Rocket jumps: never, always, or only while the rocket jump key is held (as Team Fortress 2's
// crouch), so shots at enemies close by do not throw Mario
const char* const kRocketModes[] = {"Off", "Always", "While the key is held"};
const int kRocketModeCount       = 3;
const char* const kRocketKeys[]  = {"Left Ctrl", "Left Shift"}; // SDL key names: the keys themselves, whatever they do in the game
// the controller's rocket jump button (each player's own): A, R or Z. The
// game's own use of it stays (the mod only reads it)
const char* const kRocketPads[] = {"A button", "R trigger", "Z button"};
const uint16_t kRocketPadBits[] = {SMS_PAD_A, SMS_PAD_R, SMS_PAD_Z};
const int kRocketPadCount       = 3;
const float kClimbHigh          = 2000.0f; // how far above where the stage started him Mario stands for the Rifle
const int kRocketKeyCount        = 2;
const char* const kProjectiles[] = {"Water", "Green water balloon", "Big green water balloon"}; // the bazooka's shot seen flying
const int kProjectileCount       = 3;

// Split-screen co-op (held_fludd's select_player, First Person beta 2026.11.10): two players
bool hasPlayers(const SmsHeldFluddApi* h)
{
	return HELD_HAS(h, player_view) && h->players && h->player && h->select_player && h->player_view;
}

} // namespace

// A service for other mods (api->core->require("fludd-weapons.goop", 1)): black goop as ice. The Christmas
// Additions mod asks for it; any mod may. Version 1.
struct FluddWeaponsGoop {
	uint32_t size;
	void (*set_ice)(int on); // 1: black goop is ice (white-blue, slippery, freezes enemies); 0: black goop again
	int (*ice)(void);        // 1 while it is ice
};
static goop::Goop* s_goop = nullptr;
static int s_iceAsked     = 0;
static void goopSetIce(int on)
{
	s_iceAsked = on ? 1 : 0;
	if (s_goop)
		s_goop->set.ice = s_iceAsked != 0;
}
static int goopIce(void) { return s_goop && s_goop->set.ice ? 1 : 0; }
static const FluddWeaponsGoop s_goopService = {sizeof(FluddWeaponsGoop), goopSetIce, goopIce};

struct FluddWeapons : sms::Mod {
	float bumpYaw = 0, bumpSpeed = 0; // Mario's facing and speed last tick ("no_wall_bump")
	double gunsSaid = -1; // when Brutal Mario last said its bullets and rockets are on (brutal-mario.guns)
	double brutalSaid = -1; // when Brutal Mario last said it is loaded (brutal-mario.here)
	using sms::Mod::Mod;
	~FluddWeapons() { s_goop = nullptr; }
	// a weapon's name, black goop's as ice when it is
	const char* weaponName(int w) const { return kWeaponNames[w]; }

	RecommendedPreset preset{*this}; // the "Settings preset" row: Recommended (the defaults) or Custom
	shots::Engine eng; // the shots, hits and bursts (the mod API's water drops and actors)
	goop::Goop gp;     // the goop weapons (the mod API's tagged drops, landings, pictures)
	saw::Chainsaw chainsaw;
	melee::Fists fists; // punches and kicks
	others::Others others; // other mods' own enemies in the way of the shots, the bursts and the goop
	SmsMesh held[wmodels::GUNS] = {}, pack[wmodels::GUNS] = {}, packGun[wmodels::GUNS] = {}; // the weapons' models (api->models)
	SmsMesh sightMesh = 0, sightBare = 0, smgNoHandle = 0; // the Submachine gun's red dot sight (sight.h), and the gun without its handle (the sight on it)
	// blood on them as on Mario (Brutal Mario's brutal-mario.blood_on_mario: its colour and how much): copies of
	// the models with it, made again when it changes enough
	uint32_t bloodWant = 0, bloodMade = 0;
	SmsMesh bloodyHeld[wmodels::GUNS] = {}, bloodyPack[wmodels::GUNS] = {}, bloodyPackGun[wmodels::GUNS] = {}, bloodySmg = 0;
	SmsMesh pump[2] = {}, bloodyPump[2] = {}, shell = 0; // the Shotgun's pump (held, the pack's) and its spent shell
	SmsMesh bloody(SmsMesh plain, SmsMesh bloodyOne) { return bloodMade && bloodyOne ? bloodyOne : plain; }
	void makeBloody()
	{
		// (made again only when its colour or amount moved enough: 16 steps of each)
		const uint32_t want = bloodWant & 0xF0F0F0F0u;
		if (want == bloodMade)
			return;
		const SmsApi& a = api();
		std::vector<SmsMesh*> all;
		for (int i = 0; i < wmodels::GUNS; i++)
			all.push_back(&bloodyHeld[i]), all.push_back(&bloodyPack[i]), all.push_back(&bloodyPackGun[i]);
		all.push_back(&bloodySmg), all.push_back(&bloodyPump[0]), all.push_back(&bloodyPump[1]);
		for (size_t i = 0; i < all.size(); i++)
			if (*all[i])
				a.models->destroy(handle(), *all[i]), *all[i] = 0;
		bloodMade = want;
		if (!(want & 0xFF))
			return;
		const uint32_t c = bloodWant;
		for (int i = 0; i < 2; i++) {
			const std::vector<SmsCorner> v = wmodels::bloodied(wmodels::cornersOf(wmodels::kPump[i]), c);
			bloodyPump[i] = a.models->create(handle(), v.data(), (int)v.size());
		}
		for (int i = 0; i < wmodels::GUNS; i++) {
			std::vector<SmsCorner> v = wmodels::bloodied(wmodels::cornersOf(wmodels::kHeld[i]), c);
			bloodyHeld[i] = a.models->create(handle(), v.data(), (int)v.size());
			v = wmodels::bloodied(wmodels::cornersOf(wmodels::kPack[i]), c);
			bloodyPack[i] = a.models->create(handle(), v.data(), (int)v.size());
			v = wmodels::bloodied(wmodels::cornersOf(wmodels::kPackGun[i]), c);
			bloodyPackGun[i] = a.models->create(handle(), v.data(), (int)v.size());
		}
		const std::vector<SmsCorner> v = wmodels::bloodied(wmodels::smgNoHandleCorners(), c);
		bloodySmg = a.models->create(handle(), v.data(), (int)v.size());
	}
	// each view as it was last drawn (SMS_EV_DRAW_SCENE): where from, and its right, up and ahead
	struct View {
		bool known = false;
		float eye[3], right[3], up[3], ahead[3];
	};
	View views[2];
	bool modelsMade = false;
	coins::Magnet magnet;       // the Rifle's Coin Magnet
	aim::Shoulder shoulder;     // the shoulder aim (a third-person shooter's)
	rocket_aim::Aim rocketAim;  // carried rockets fired to the middle of the screen ("rocket_aim")
	portals::Gun pg;            // the Portal gun
	cube::Cube box;          // the test cube (Mods menu: Spawn a test cube)
	bool boxAsked = false;
	int aimKey = -1;            // its key (key.aim; none by default: L is the controller's)
	int mouseLeft = -1, mouseRight = -1; // the mouse's buttons (a game with them as keys): the Portal gun's blue and orange
	double lastCamera = 0;
	float muzzleOf[2][3] = {};  // each player's pack's gun's muzzle, as last placed (third person)
	SmsVec3 muzzleMario[2] = {}; // where Mario was then
	double muzzleAt[2]     = {-10.0, -10.0};
	float downT[2]         = {};          // each player's pack's gun turned down (third person rocket jump), 0 to 1
	double downTime[2]     = {-1.0, -1.0}; // when it was last turned
	double underAt  = -10.0; // the last SMS_EV_DRAW_UNDER_HUD (the game draws mods under its HUD)
	float viewFar = 1.0f; // the long range given the game (game->set_view_distance)
	bool playing = true; // the stage's opening is over (SMS_EV_STAGE_START): the player has the controls
	                     // (true as the mod loads: loaded in play)
	// shots only while the player plays: not in a stage's opening, a cutscene or a talk
	bool canFire() const
	{
		if (!playing)
			return false;
		const SmsWorldApi* wd = api().size >= offsetof(SmsApi, world) + sizeof(void*) ? api().world : nullptr;
		return !(wd && wd->cutscene_playing && wd->cutscene_playing());
	}
	// the pause menu, the map or a save screen is up, or another mod's menu has the controllers
	bool menuUp() const
	{
		if (api().input->captured_by && api().input->captured_by())
			return true;
		SmsGameState s = SmsGameState();
		s.size         = sizeof s;
		api().game->state(&s);
		return s.paused != 0;
	}
	// the shots this mod fires itself (a game with api->water and api->actor); else the game's own
	bool ownShots() const { return eng.ready(); }
	static bool shotWeapon(int w) { return w == W_RIFLE || w == W_SMG || w == W_SHOTGUN || w == W_BAZOOKA; }
	static bool zoomWeapon(int w) { return w == W_RIFLE || w == W_SMG || w == W_SHOTGUN; }

	// Each player's (co-op: two, each with their own controller; alone, the first)
	struct Player {
		int weapon    = 0;     // the weapon chosen (kWeaponNames)
		bool numberWasDown[kWeaponCount] = {};
		bool rHeld    = false; // R, as the controller has it (kept from the game while a weapon fires)
		bool zoomed   = false; // the Rifle's zoom
		bool zoomFromThird = false; // zoomed from third person (into first person for it)
		bool sawFirst = false;      // ...and first person has come on for it
		bool bazookaView = false;   // the Bazooka: in first person while the right mouse button is held (from third)
	double zoomedAt  = 0;       // when the zoom came on (the scope comes in with it)
		bool upWasDown = false, rightWasDown = false, leftWasDown = false;
		bool aimWasDown = false, zoomByAim = false; // the right mouse button held: zoomed while it is
		bool rWas = false; // R last tick (the Portal gun fires once a press)
		bool lHeld = false, lWas = false; // L (LT) with the Portal gun out: its orange portal
	};
	Player ps[2];
	int cur = 0; // the player being worked on
	Player& P() { return ps[cur]; }
	const Player& P() const { return ps[cur]; }
	bool told      = false, toldNone = false;
	double toastUntil = 0;
	const char* toastText = "";
	int toastPlayer = 0;
	bool toastAll   = false; // for both players (a nozzle's weapons picked up), no player's name
	// "Weapons come from nozzles": the weapons picked up in this stage (bits by kWeaponNames' index)
	uint32_t unlocked = 0;
	float startY    = 0.0f;  // where player 1 started the stage, up and down (climbing high gives the Rifle)
	bool haveStart  = false;
	uint32_t luck   = 2463534242u; // a 1-Up's random weapon

	// co-op: the players, and the game's api acting on one (-1: the one the game runs as)
	int players() const
	{
		const SmsHeldFluddApi* h = heldFluddApi(api());
		return hasPlayers(h) && h->players() == 2 ? 2 : 1;
	}
	int playerNow() const
	{
		const SmsHeldFluddApi* h = heldFluddApi(api());
		return hasPlayers(h) && h->player() == 1 ? 1 : 0;
	}
	void select(int player) const
	{
		const SmsHeldFluddApi* h = heldFluddApi(api());
		if (hasPlayers(h))
			h->select_player(player);
	}
	struct For {
		FluddWeapons& m;
		int saved;
		For(FluddWeapons& mod, int p) : m(mod), saved(mod.cur)
		{
			m.cur = p;
			m.select(p);
			m.eng.selected = p;
		}
		~For()
		{
			m.cur = saved;
			m.select(-1);
			m.eng.selected = -1;
		}
	};

	// what the First Person mod has set (first person on, FLUDD held in view)
	SmsHeldFluddState state() const
	{
		SmsHeldFluddState s = SmsHeldFluddState();
		s.size              = sizeof s;
		const SmsHeldFluddApi* h = heldFluddApi(api());
		if (!HELD_HAS(h, get_state) || !h->get_state || !h->get_state(&s))
			s = SmsHeldFluddState();
		return s;
	}

	int chosen() const { return P().weapon >= 0 && P().weapon < kWeaponCount && allowed(P().weapon) ? kWeaponIds[P().weapon] : W_NORMAL; }
	// A level whose weapons are to be found (its mod emits "fludd-weapons.only" each tick: size, and a bit for each weapon
	// there is, by its number in kWeaponNames): only those can be chosen while it says so. One newly there is taken up.
	uint32_t onlyMask = 0;
	double onlyAt     = -10;
	void only(uint32_t mask)
	{
		const uint32_t fresh = eng.time - onlyAt < 0.5 ? mask & ~onlyMask : 0;
		onlyMask = mask, onlyAt = eng.time;
		for (int w = 1; w < kWeaponCount; w++)
			if (fresh & (1u << w))
				ps[0].weapon = w;
	}
	// a weapon turned off in the menu: not chosen at all (FLUDD always can be)
	bool allowed(int w) const
	{
		if (w <= 0 || w >= kWeaponCount)
			return true;
		if (eng.time - onlyAt < 0.5) // a level's mod says which there are ("fludd-weapons.only"), whatever the menu does
			return (onlyMask & (1u << w)) != 0;
		char key[32];
		snprintf(key, sizeof key, "weapon_on_%d", w);
		if (setting("weapons_from_nozzles", 0) && !(unlocked & (1u << w))) // not picked up in this stage yet
			return false;
		return setting(key, 1) != 0;
	}

	// Holding on to something (a fence, a ladder, a bar, a wire, a ceiling's net): no weapon.
	bool holding() const
	{
		SmsPlayer m = SmsPlayer();
		m.size      = sizeof m;
		if (!api().player->get(&m))
			return false;
		return (m.status & 0x30000000u) != 0 || (m.status & 0x200000u) != 0;
	}

	// first person: FLUDD held in view (the First Person mod); third person: its option
	bool firstPerson() const { return state().first_person != 0; }
	bool thirdPersonWeapons() const { return !firstPerson() && setting("third_person_weapons", 1); }
	bool weaponsHere() const
	{
		if (!setting("weapons", 1))
			return false;
		const SmsHeldFluddState s = state();
		if (!s.first_person)
			return setting("third_person_weapons", 1) != 0;
		if (s.held)
			return true;
		// under the sea with plain FLUDD (its jet pack) it is on his back, not held: the weapons to
		// choose from all the same
		SmsPlayer m = SmsPlayer();
		m.size      = sizeof m;
		return api().player->get(&m) && m.has_fludd && !m.on_yoshi && m.current_nozzle == 2;
	}

	// the weapon that fires now: with FLUDD held (or the third person option) and its spray nozzle out
	bool onCoaster = false; // Pinna Park's roller coaster (Mecha-Bowser's: area 0x3A, stage 0 or 1)

	int weaponNow() const
	{
		if (!weaponsHere() || chosen() == W_NORMAL || holding() || onCoaster)
			return 0; // (on Pinna Park's roller coaster: its own rockets, FLUDD's as ever)
		SmsPlayer m = SmsPlayer();
		m.size      = sizeof m;
		if (!api().player->get(&m) || !m.has_fludd || m.on_yoshi || m.current_nozzle != 0)
			return 0;
		return chosen();
	}

	// "Export all settings": every setting of the mod's menu, changed or not
	char exportText[200] = "";
	double exportUntil  = -1.0;
	void exportSettings()
	{
		int changed            = 0;
		const std::string list = preset.listed(&changed);
		const char* version    = core().mod_info ? core().mod_info(handle(), "version") : nullptr;
		const std::string text = std::string("FLUDD Weapons ") + (version ? version : "") + ", all settings\r\n" + std::to_string(preset.count()) + " settings, "
		                         + std::to_string(changed) + " changed from the recommended\r\n\r\n" + list;
		bool desktop           = false;
		const std::string name = exporting::write(text, core().data_dir(handle()), &desktop);
		if (name.empty())
			snprintf(exportText, sizeof exportText, "The settings could not be exported");
		else
			snprintf(exportText, sizeof exportText, desktop ? "Exported to the desktop: %s" : "Exported to the mod's data folder: %s", name.c_str());
		if (name.empty() || desktop)
			info("%s", exportText);
		else
			info("settings exported: %s/%s", core().data_dir(handle()), name.c_str());
		exportUntil = core().time() + 8.0;
		audio().play_system_sound(name.empty() ? SMS_SOUND_CANCEL : SMS_SOUND_NEWS);
	}

	// "Import settings": the newest exported file's, set again
	void importSettings()
	{
		std::string text;
		const std::string name = exporting::read(&text, core().data_dir(handle()));
		int changed            = 0;
		const int had          = name.empty() ? 0 : preset.take(text, &changed);
		if (name.empty())
			snprintf(exportText, sizeof exportText, "No exported settings found on the desktop");
		else if (!had)
			snprintf(exportText, sizeof exportText, "No settings in %.100s", name.c_str());
		else
			snprintf(exportText, sizeof exportText, "Imported %.100s: %d settings, %d changed", name.c_str(), had, changed);
		info("%s", exportText);
		exportUntil = core().time() + 8.0;
		audio().play_system_sound(had ? SMS_SOUND_NEWS : SMS_SOUND_CANCEL);
	}

	void toast(const char* text)
	{
		toastText   = text;
		toastUntil  = core().time() + 1.5;
		toastPlayer = cur;
		toastAll    = false;
	}

	// a nozzle picked up with "Weapons come from nozzles" on: its weapons for the rest of the stage
	// (the rocket the Bazooka, the turbo the goop weapons, the hover the Submachine gun)
	void nozzlePicked(int nozzle)
	{
		uint32_t bits = 0;
		const char* text = nullptr;
		if (nozzle == 1)
			bits = 1u << 3, text = "Bazooka picked up";
		else if (nozzle == 5)
			bits = (1u << 4) | (1u << 5) | (1u << 6) | (1u << 7), text = "Goop weapons picked up";
		else if (nozzle == 4)
			bits = 1u << 2, text = "Submachine gun picked up";
		unlockWeapons(bits, text);
	}

	// weapons got for the rest of the stage ("Weapons come from nozzles"), with a notice
	void unlockWeapons(uint32_t bits, const char* text)
	{
		if (!bits || (unlocked & bits) == bits)
			return;
		unlocked |= bits;
		toastText  = text;
		toastUntil = core().time() + 3.0;
		toastAll   = true;
		info("%s", text);
	}

	// D-pad left and right: the weapon (each player's own controller; the number keys player 1's)
	void switchWeapon(const SmsPad& p)
	{
		Player& pl = P();
		int& weapon = pl.weapon;
		const bool right = (p.held & SMS_PAD_RIGHT) != 0, left = (p.held & SMS_PAD_LEFT) != 0;
		const bool newRight = right && !pl.rightWasDown, newLeft = left && !pl.leftWasDown;
		pl.rightWasDown = right;
		pl.leftWasDown  = left;
		bool* numberWasDown = pl.numberWasDown;
		// or a number key: each weapon's own (the menu's), as it goes down
		int byKey = -1;
		for (int w = 0; w < kWeaponCount && cur == 0; w++) {
			char key[32];
			snprintf(key, sizeof key, "weapon_key_%d", w);
			const int k  = setting(key, kKeyDefaults[w]); // 0 none, 1..9 the keys 1 to 9, 10 the key 0
			const int sc = k > 0 && k <= 11 ? input().key_from_name(kNumberKeys[k - 1]) : 0;
			const bool down = sc > 0 && input().key_down(sc);
			if (down && !numberWasDown[w] && allowed(w))
				byKey = w;
			numberWasDown[w] = down;
		}
		if (!weaponsHere() || (!newRight && !newLeft && byKey < 0))
			return;
		if (byKey >= 0)
			weapon = byKey;
		else
			for (int n = 0; n < kWeaponCount; n++) { // the next one on (those turned off skipped)
				int at = 0;
				while (at < kWeaponCount - 1 && kOrder[at] != weapon)
					at++;
				weapon = kOrder[(at + (newRight ? 1 : kWeaponCount - 1)) % kWeaponCount];
				if (allowed(weapon))
					break;
			}
		if (pl.zoomed && !pl.zoomFromThird)
			pl.zoomed = false;
		toast(weaponName(weapon));
		info("%sweapon: %s", cur ? "player 2's " : "", weaponName(weapon));
	}

	// D-pad up: the Rifle's zoom on and off in first person (FLUDD in view); in third person with
	// its weapons, into first person zoomed (the First Person mod switches) and back out again
	bool canZoom() const
	{
		const SmsHeldFluddState s = state();
		return setting("weapons", 1) && zoomWeapon(chosen()) && s.first_person && s.held;
	}
	// the right mouse button (player 1's) zooms the Rifle and the Submachine gun while it is held
	bool aimHeld() const
	{
		return cur == 0 && mouseRight > 0 && api().input && api().input->key_down(mouseRight) &&
		       zoomWeapon(chosen()) && setting("mouse_zoom", 1);
	}
	// the right mouse button held with the Bazooka (in third person): first person while it is held
	void bazookaFirstPerson()
	{
		Player& pl = P();
		const bool held = cur == 0 && mouseRight > 0 && api().input && api().input->key_down(mouseRight) &&
		                  chosen() == W_BAZOOKA && setting("bazooka_first_person", 1);
		if (held && !pl.bazookaView && !pl.aimWasDown && !firstPerson() && thirdPersonWeapons() && weaponNow() == chosen()) {
			pl.bazookaView = true;
			info("bazooka: first person while the right mouse button is held");
		} else if (!held && pl.bazookaView)
			pl.bazookaView = false;
	}
	void toggleZoom(const SmsPad& p)
	{
		Player& pl = P();
		bool& zoomed = pl.zoomed;
		bool& zoomFromThird = pl.zoomFromThird;
		bool& sawFirst = pl.sawFirst;
		double& zoomedAt = pl.zoomedAt;
		bool& upWasDown = pl.upWasDown;
		const bool fp = firstPerson();
		if (zoomFromThird && fp)
			sawFirst = true;
		if (zoomFromThird && sawFirst && !fp) // left first person some other way
			zoomed = zoomFromThird = sawFirst = false;
		if (zoomed && !zoomFromThird && !canZoom())
			zoomed = false;
		// the right mouse button: zoomed while held (in, then out again as it is let go)
		const bool aim = aimHeld();
		const bool aimFresh = aim && !pl.aimWasDown, aimGone = !aim && pl.aimWasDown;
		pl.aimWasDown = aim;
		if (aimGone && pl.zoomByAim) {
			pl.zoomByAim = false;
			if (zoomed) {
				zoomed = zoomFromThird = sawFirst = false;
				info("zoom off (right mouse button let go)");
			}
			return;
		}
		if (aimFresh && zoomed)
			return; // (already zoomed by D-pad up)
		const bool down  = (p.held & SMS_PAD_UP) != 0;
		const bool fresh = (down && !upWasDown) || aimFresh; // once a press
		upWasDown        = down;
		if (!fresh)
			return;
		if (aimFresh)
			pl.zoomByAim = true;
		if (zoomFromThird) { // back to third person
			zoomed = zoomFromThird = sawFirst = false;
			info("rifle zoom off, back to third person");
			return;
		}
		if (!fp && zoomWeapon(chosen()) && thirdPersonWeapons() && weaponNow() == chosen()) {
			zoomed = zoomFromThird = true; // into first person for it
			sawFirst = false;
			zoomedAt = core().time();
			info("rifle zoom on, from third person");
			return;
		}
		if (!canZoom())
			return;
		zoomed   = !zoomed;
		zoomedAt = core().time();
		info("rifle zoom %s", zoomed ? "on" : "off");
	}

	// Rocket jumps now: the setting, and with "While the key is held" the key (Left Ctrl or Left Shift)
	// Left Ctrl, Left Shift or the controller's rocket jump button held: Mario's own voice muted (his rocket jump's cries alone)
	bool muteKeysHeld() const
	{
		const SmsPad p = pad(cur);
		if (padRocketHeld(p))
			return true;
		for (int k = 0; k < kRocketKeyCount && cur == 0; k++) { // (the keyboard: player 1's)
			const int sc = input().key_from_name(kRocketKeys[k]);
			if (sc > 0 && input().key_down(sc))
				return true;
		}
		return false;
	}

	// The bazooka's shots on walking enemies: in the air they defeat them at once (2, the
	// "rocket_air_pop" setting), and while the rocket jump key is held those on the ground are thrown
	// up (1, "rocket_key_launch"). The keyboard's key is player 1's; the controller's button anyone's.
	int keyLaunchNow() const
	{
		const int pop = setting("rocket_air_pop", 0) ? 2 : 0;
		if (!setting("rocket_key_launch", 1))
			return pop;
		const SmsPad p = pad(cur);
		if (padRocketHeld(p))
			return pop | 1;
		if (cur != 0)
			return pop;
		const int k  = setting("rocket_jump_key", 1);
		const int sc = input().key_from_name(kRocketKeys[k >= 0 && k < kRocketKeyCount ? k : 0]);
		return sc > 0 && input().key_down(sc) ? pop | 1 : pop;
	}

	// The chosen weapon's own models (api->models): held in FLUDD's place in first person (FLUDD left
	// out), and in third person (the setting) FLUDD drawn as the weapon's pack with the weapon on it,
	// kicking back as it fires. Hidden while Mario climbs (his hands busy; FLUDD as itself on his
	// back) and held in view once he is dead.
	// How far back the pack's gun goes, turned down, to sit right against the pack's back with no gap:
	// the level frame (y ahead, z up) cut into thin slices up and down; in each the gun's front
	// (turned down, its top side faces Mario) is kept behind the pack's back where they are side by
	// side, from the pack's triangles as it sits now. The least that keeps them apart in every slice.
	float downShift(int which, const float B[3][4], const float L[3][4], const float off[3]) const
	{
		const float py = wmodels::kPivotY, pz = wmodels::kPivotZ;
		const wmodels::Source& g = wmodels::kPackGun[which];
		// the gun turned down (about the pivot, no slide): y = off1 + (z - pz), z = off2 - (y - py)
		float zLo = 1e30f, zHi = -1e30f, half = 0.0f;
		for (int i = 0; i < g.corners; i++) {
			const float* c = g.pos + 3 * i;
			const float z  = off[2] - (c[1] - py);
			zLo  = z < zLo ? z : zLo;
			zHi  = z > zHi ? z : zHi;
			half = fabsf(c[0]) > half ? fabsf(c[0]) : half;
		}
		const int kSlices  = 96;
		const float step   = (zHi - zLo) / (float)kSlices + 1e-3f;
		float gunFront[kSlices], packBack[kSlices];
		for (int k = 0; k < kSlices; k++)
			gunFront[k] = -1e30f, packBack[k] = 1e30f;
		for (int i = 0; i < g.corners; i++) {
			const float* c = g.pos + 3 * i;
			const int k    = (int)((off[2] - (c[1] - py) - zLo) / step);
			const float y  = off[1] + (c[2] - pz);
			if (k >= 0 && k < kSlices && y > gunFront[k])
				gunFront[k] = y;
		}
		// the pack in the level frame (its corners, and points along its triangles' edges)
		const wmodels::Source& pk = wmodels::kPack[which];
		float lv[3][3];
		for (int t = 0; t + 2 < pk.corners; t += 3) {
			for (int v = 0; v < 3; v++) {
				const float* p = pk.pos + 3 * (t + v);
				float w[3];
				for (int r = 0; r < 3; r++)
					w[r] = B[r][0] * p[0] + B[r][1] * p[1] + B[r][2] * p[2];
				for (int c = 0; c < 3; c++)
					lv[v][c] = L[0][c] * w[0] + L[1][c] * w[1] + L[2][c] * w[2];
			}
			for (int e = 0; e < 3; e++) {
				const float* a = lv[e];
				const float* b = lv[(e + 1) % 3];
				for (int n = 0; n <= 4; n++) {
					const float f = (float)n / 4.0f;
					const float x = a[0] + (b[0] - a[0]) * f, y = a[1] + (b[1] - a[1]) * f, z = a[2] + (b[2] - a[2]) * f;
					if (fabsf(x - off[0]) > half + 1.0f) // not beside the gun
						continue;
					const int k = (int)((z - zLo) / step);
					if (k >= 0 && k < kSlices && y < packBack[k])
						packBack[k] = y;
				}
			}
		}
		// (negative: a gap to close, forward)
		float shift = -1e30f;
		for (int k = 0; k < kSlices; k++)
			if (gunFront[k] > -1e29f && packBack[k] < 1e29f && gunFront[k] - packBack[k] + 0.3f > shift)
				shift = gunFront[k] - packBack[k] + 0.3f;
		return shift > -1e29f ? shift : 0.0f;
	}

	// Zoomed with the Submachine gun: its sight held up in the middle of the view, the dot on the view's
	// middle, coming up into it as the zoom comes on. Drawn in the held frame (it moves with the view at
	// once), put where the last drawn view had its middle. The tracers then start under it.
	static constexpr float kSightOnY = -0.02f, kSightOnZ = 0.16f; // where the sight sits on the gun (its units)
	bool sightUp(int pl)
	{
		const SmsApi& a = api();
		const View& v = views[pl & 1];
		float H[3][4];
		if (!v.known || !a.models->frame(SMS_FRAME_HELD, pl, H))
			return false;
		float in = (float)((core().time() - P().zoomedAt) / 0.18);
		in       = in < 0.0f ? 0.0f : in > 1.0f ? 1.0f : in;
		const float ease = in * in * (3.0f - 2.0f * in);
		const float d = 48.0f, k = 40.0f; // how far ahead the frame is, and the gun's size (its units to the game's): all of it in view
		const float drop = (1.0f - ease) * 30.0f; // (below, rising)
		float O[3], D[3][3];
		for (int r = 0; r < 3; r++) {
			O[r] = v.eye[r] + v.ahead[r] * (d - sight::kDotY * k) - v.up[r] * (sight::kDotZ * k + drop);
			D[r][0] = v.right[r] * k, D[r][1] = v.ahead[r] * k, D[r][2] = v.up[r] * k;
		}
		// the held frame's axes inverted: world into its own
		const float a00 = H[0][0], a01 = H[0][1], a02 = H[0][2], a10 = H[1][0], a11 = H[1][1], a12 = H[1][2], a20 = H[2][0],
		            a21 = H[2][1], a22 = H[2][2];
		const float det = a00 * (a11 * a22 - a12 * a21) - a01 * (a10 * a22 - a12 * a20) + a02 * (a10 * a21 - a11 * a20);
		if (fabsf(det) < 1e-9f)
			return false;
		const float inv[3][3] = {{(a11 * a22 - a12 * a21) / det, (a02 * a21 - a01 * a22) / det, (a01 * a12 - a02 * a11) / det},
		                         {(a12 * a20 - a10 * a22) / det, (a00 * a22 - a02 * a20) / det, (a02 * a10 - a00 * a12) / det},
		                         {(a10 * a21 - a11 * a20) / det, (a01 * a20 - a00 * a21) / det, (a00 * a11 - a01 * a10) / det}};
		float place[3][4];
		const float rel[3] = {O[0] - H[0][3], O[1] - H[1][3], O[2] - H[2][3]};
		for (int r = 0; r < 3; r++) {
			for (int c = 0; c < 3; c++)
				place[r][c] = inv[r][0] * D[0][c] + inv[r][1] * D[1][c] + inv[r][2] * D[2][c];
			place[r][3] = inv[r][0] * rel[0] + inv[r][1] * rel[1] + inv[r][2] * rel[2];
		}
		// the whole gun under it (the sight on its top, kSightOnY/Z of the gun's own), and the sight (no
		// crosshair: the First Person mod's is on the screen's middle, where its glass is)
		float gun[3][4];
		for (int r = 0; r < 3; r++) {
			for (int c = 0; c < 3; c++)
				gun[r][c] = place[r][c];
			gun[r][3] = place[r][3] - (place[r][1] * kSightOnY + place[r][2] * kSightOnZ);
		}
		if (smgNoHandle)
			a.models->draw(smgNoHandle, SMS_FRAME_HELD, pl, gun);
		a.models->draw(sightBare ? sightBare : sightMesh, SMS_FRAME_HELD, pl, place);
		// the tracers and the flash from its muzzle as it is seen here
		shots::Engine::Player& ep = eng.players[pl & 1];
		ep.sightAim = true;
		const float my = wmodels::kHeldMuzzle[2] - kSightOnY, mz = 0.04f - kSightOnZ; // the muzzle from the sight's foot
		for (int r = 0; r < 3; r++)
			(&ep.sightFrom.x)[r] = O[r] + D[r][1] * my + D[r][2] * mz;
		return true;
	}

	// the Chainsaw: in FLUDD's place in view, or on an arm over his shoulder from a pack on his back
	void drawChainsaw(int pl, const SmsHeldFluddState& s)
	{
		const SmsApi& a = api();
		makeBloody();
		if (!canFire())
			return;
		SmsPlayer m = SmsPlayer();
		m.size      = sizeof m;
		if (!a.player->get(&m) || !m.valid)
			return;
		if (!chainsaw.made)
			chainsaw.make();
		if (chainsaw.bloodMade != bloodMade)
			chainsaw.setBlood((bloodMade & 0xFF) ? wmodels::bloodied(saw::bodyModel(), bloodWant) : std::vector<SmsCorner>(), bloodMade);
		int hide = 0;
		if (s.first_person && s.held) {
			hide |= 1 << SMS_FRAME_HELD;
			if (m.health > 0)
				chainsaw.drawHeld(pl);
		}
		if (setting("third_person_models", 1)) {
			hide |= 1 << SMS_FRAME_BACK;
			const float id[3][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}};
			a.models->draw(bloody(pack[0], bloodyPack[0]), SMS_FRAME_BACK, pl, id);
			float B[3][4], L[3][4];
			if (a.models->frame(SMS_FRAME_BACK, pl, B) && a.models->frame(SMS_FRAME_BACK_LEVEL, pl, L)) {
				const float py = wmodels::kPivotY, pz = wmodels::kPivotZ;
				const float pw[3] = {B[0][1] * py + B[0][2] * pz, B[1][1] * py + B[1][2] * pz, B[2][1] * py + B[2][2] * pz};
				float off[3];
				for (int c = 0; c < 3; c++)
					off[c] = L[0][c] * pw[0] + L[1][c] * pw[1] + L[2][c] * pw[2];
				chainsaw.drawBack(pl, shots::V(off[0], off[1], off[2]));
			}
		}
		if (hide)
			a.models->hide_fludd(pl, hide);
	}

	// ---- the Shotgun: after each shot its pump goes back (the spent shell out of its right side) and forward again
	static void times(const float a[3][4], const float b[3][4], float out[3][4])
	{
		for (int r = 0; r < 3; r++)
			for (int c = 0; c < 4; c++)
				out[r][c] = a[r][0] * b[0][c] + a[r][1] * b[1][c] + a[r][2] * b[2][c] + (c == 3 ? a[r][3] : 0.0f);
	}
	// seconds since this player's last Shotgun shot (-1 none), and how quick its pumping is (a quick fire rate's quicker)
	float sinceShotgun(int pl, float* quick) const
	{
		const shots::Engine::Player& ep = eng.players[pl & 1];
		const float every = eng.cur(shots::SHOTGUN).every;
		*quick = every < 0.9f ? (every > 0.1f ? every : 0.1f) / 0.9f : 1.0f;
		return ep.shotWeapon == shots::SHOTGUN && ep.shotAt > 0 ? (float)(eng.time - ep.shotAt) : -1.0f;
	}
	static float smooth(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }
	// how far back the pump is: 0 forward, 1 back (its recording's clicks: back at 0.61 s, forward at 0.78 s)
	float pumped(int pl) const
	{
		float q;
		const float t = sinceShotgun(pl, &q);
		return t < 0 || t > 0.85f * q ? 0.0f : smooth((t / q - 0.47f) / 0.14f) - smooth((t / q - 0.66f) / 0.13f);
	}
	void drawShell(int pl, int frame, const float gun[3][4])
	{
		float q;
		const float t = sinceShotgun(pl, &q) - 0.60f * q;
		if (t < 0 || t > 0.7f || !shell)
			return;
		const float a = t * 14.0f, c = cosf(a), s = sinf(a); // out to the right and up, turning over, falling
		const float at[3][4] = {{c, -s, 0, 0.13f + 2.0f * t}, {s, c, 0, -0.22f - 0.6f * t}, {0, 0, 1, 0.06f + 1.5f * t - 4.5f * t * t}};
		float m[3][4];
		times(gun, at, m);
		api().models->draw(shell, frame, pl, m);
	}
	void drawHeldShotgun(int pl, const float place[3][4])
	{
		float q;
		const float t = sinceShotgun(pl, &q), p = pumped(pl);
		const float ph   = t >= 0 && t < 0.3f ? t / 0.3f : 1.0f;
		const float kick = (1 - ph) * (1 - ph);
		// thrown back and up by the shot; the muzzle lifted and the gun rolled a little as it is pumped
		const float up = 0.07f * kick + 0.10f * p, roll = -0.10f * p, py = -0.4f; // (turned about its receiver)
		const float c = cosf(up), s = sinf(up), cr = cosf(roll), sr = sinf(roll);
		const float tilt[3][4] = {{1, 0, 0, 0}, {0, c, -s, py - c * py - 0.28f * kick - 0.05f * p}, {0, s, c, -s * py - 0.03f * p}};
		const float turn[3][4] = {{cr, 0, sr, 0}, {0, 1, 0, 0}, {-sr, 0, cr, 0}};
		const float slid[3][4] = {{1, 0, 0, 0}, {0, 1, 0, -wmodels::kPumpBack * p}, {0, 0, 1, 0}};
		float a[3][4], gun[3][4], pm[3][4];
		times(place, tilt, a), times(a, turn, gun), times(gun, slid, pm);
		const SmsModelApi* m = api().models;
		m->draw(bloody(held[3], bloodyHeld[3]), SMS_FRAME_HELD, pl, gun);
		m->draw(bloody(pump[0], bloodyPump[0]), SMS_FRAME_HELD, pl, pm);
		drawShell(pl, SMS_FRAME_HELD, gun);
	}

	void drawModels(int pl, int w, const SmsHeldFluddState& s)
	{
		const SmsApi& a = api();
		if (a.size < offsetof(SmsApi, models) + sizeof(void*) || !a.models)
			return;
		if (!modelsMade) {
			modelsMade = true;
			for (int i = 0; i < 2; i++)
				pump[i] = wmodels::make(a.models, handle(), wmodels::kPump[i]);
			shell = wmodels::make(a.models, handle(), wmodels::kShell);
			for (int i = 0; i < wmodels::GUNS; i++) {
				held[i]    = wmodels::make(a.models, handle(), wmodels::kHeld[i]);
				pack[i]    = wmodels::make(a.models, handle(), wmodels::kPack[i]);
				packGun[i] = wmodels::make(a.models, handle(), wmodels::kPackGun[i]);
			}
			const std::vector<SmsCorner> sc = sight::make(true), sz = sight::make(false);
			sightMesh = a.models->create(handle(), sc.data(), (int)sc.size());
			sightBare = a.models->create(handle(), sz.data(), (int)sz.size());
			smgNoHandle = wmodels::makeSmgNoHandle(a.models, handle());
		}
		if (w == W_CHAINSAW) {
			drawChainsaw(pl, s);
			return;
		}
		const int which = w == W_RIFLE ? 0 : w == W_BAZOOKA ? 1 : w == W_SMG ? 2 : w == W_SHOTGUN ? 3 : -1;
		if (which < 0)
			return;
		makeBloody();
		if (!canFire()) // a stage's opening or a cutscene: the game's own FLUDD, as it poses him there
			return;
		SmsPlayer m = SmsPlayer();
		m.size      = sizeof m;
		if (!a.player->get(&m) || !m.valid)
			return;
		const uint32_t st   = m.status;
		const uint32_t i    = st & 0x3F;
		const bool climbing = (st & 0x1C0) == 0x140 && (i <= 0x1C || (i >= 0x28 && i <= 0x2F)); // MARIO_STATUS_TYPE_SPECIAL
		const bool dead     = m.health <= 0;
		int hide            = 0;
		eng.players[pl & 1].sightAim = false;
		if (s.first_person && s.held) { // held in view: the weapon in FLUDD's place
			hide |= 1 << SMS_FRAME_HELD;
			if (!climbing && !dead) {
				const float k = wmodels::kHeldScale[which];
				float place[3][4] = {{k, 0, 0, 0}, {0, k, 0, wmodels::kHeldAhead[which] - wmodels::kHeldMuzzle[which] * k}, {0, 0, k, 0}};
				if (which == 3)
					drawHeldShotgun(pl, place);
				else {
				const bool sighted = which == 2 && P().zoomed && setting("smg_sight", 1) && sightMesh;
				const bool withSight = which == 2 && setting("smg_sight", 1) && sightMesh && smgNoHandle;
				if (!(sighted && sightUp(pl))) // zoomed through the sight: the gun out of sight, the sight in the middle
					a.models->draw(withSight ? bloody(smgNoHandle, bloodySmg) : bloody(held[which], bloodyHeld[which]), SMS_FRAME_HELD, pl, place);
				if (which == 2 && setting("smg_sight", 1) && sightMesh && !sighted) { // the sight on the gun's top
					float on[3][4];
					const float my = kSightOnY, mz = kSightOnZ; // on its top, where its handle was
					for (int r = 0; r < 3; r++) {
						for (int c2 = 0; c2 < 3; c2++)
							on[r][c2] = place[r][c2];
						on[r][3] = place[r][1] * my + place[r][2] * mz + place[r][3];
					}
					a.models->draw(sightMesh, SMS_FRAME_HELD, pl, on);
				}
				}
			}
		}
		if (setting("third_person_models", 1) && !climbing) { // on his back (co-op: the other's view of one held too)
			hide |= 1 << SMS_FRAME_BACK;
			const float id[3][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}};
			a.models->draw(bloody(pack[which], bloodyPack[which]), SMS_FRAME_BACK, pl, id);
			// its gun level on top, turned about where it sits on the neck, kicking back and up as it fires
			float B[3][4], L[3][4];
			if (a.models->frame(SMS_FRAME_BACK, pl, B) && a.models->frame(SMS_FRAME_BACK_LEVEL, pl, L)) {
				const float py = wmodels::kPivotY, pz = wmodels::kPivotZ;
				float off[3]; // the pivot (the pack's 0, py, pz) in the level frame's units
				const float pw[3] = {B[0][1] * py + B[0][2] * pz, B[1][1] * py + B[1][2] * pz, B[2][1] * py + B[2][2] * pz};
				for (int c = 0; c < 3; c++)
					off[c] = L[0][c] * pw[0] + L[1][c] * pw[1] + L[2][c] * pw[2];
				const shots::Engine::Player& ep = eng.players[pl & 1];
				const float len  = ep.shotWeapon == shots::BAZOOKA ? 0.5f : ep.shotWeapon == shots::SHOTGUN ? 0.4f : ep.shotWeapon == shots::SMG ? 0.12f : 0.35f;
				const float t    = (float)(eng.time - ep.shotAt);
				const float ph   = t >= 0.0f && t < len ? t / len : -1.0f;
				const float kick = ph >= 0.0f ? (1.0f - ph) * (1.0f - ph) : 0.0f;
				// third person rocket jump: turned down behind him, bending back from where it sits (its
				// barrel swung over behind the pack, the muzzle down at his heels), and back again
				const bool wantDown = which == 1 && !(s.first_person && s.held) && thirdRocketDown();
				const double now    = eng.time;
				const float dt      = downTime[pl & 1] >= 0.0 && now > downTime[pl & 1] ? (float)(now - downTime[pl & 1]) : 0.0f;
				downTime[pl & 1]    = now;
				float& dn           = downT[pl & 1];
				dn += (wantDown ? 1.0f : -1.0f) * dt * 7.0f; // about 0.15 s either way
				dn = dn < 0.0f ? 0.0f : dn > 1.0f ? 1.0f : dn;
				const float ease  = dn * dn * (3.0f - 2.0f * dn);
				const float early = dn < 0.5f ? dn * 2.0f : 1.0f; // back first, so it turns behind the pack
				const float slide = dn > 0.0f ? early * early * (3.0f - 2.0f * early) * downShift(which, B, L, off) : 0.0f;
				const float back  = kick * wmodels::kKickBack[which] + slide,
				            tiltDown = kick * wmodels::kKickTilt[which] - ease * 1.5707963f;
				float round, up; // turned to where the camera looks
				gunTurn(pl, L, &round, &up);
				round *= 1.0f - ease, up *= 1.0f - ease;
				const float tilt = tiltDown + up;
				const float c = cosf(tilt), sn = sinf(tilt);
				const float cr = cosf(round), sr = sinf(round);
				const float ahead = -(c * py - sn * pz) - back; // (from the pivot, before it is turned round)
				const float place[3][4] = {{cr, -sr * c, sr * sn, off[0] - sr * ahead},
				                           {sr, cr * c, -cr * sn, off[1] + cr * ahead},
				                           {0, sn, c, off[2] - (sn * py + c * pz)}};
				a.models->draw(bloody(packGun[which], bloodyPackGun[which]), SMS_FRAME_BACK_LEVEL, pl, place);
				if (which == 3) { // its pump sliding, and the spent shell thrown out
					const float k = wmodels::kPackK;
					const float slid[3][4] = {{1, 0, 0, 0}, {0, 1, 0, -wmodels::kPumpBack * k * pumped(pl)}, {0, 0, 1, 0}};
					const float gun[3][4]  = {{k, 0, 0, 0}, {0, k, 0, wmodels::kPackY}, {0, 0, k, wmodels::kPackZ}};
					float at[3][4];
					times(place, slid, at);
					a.models->draw(bloody(pump[1], bloodyPump[1]), SMS_FRAME_BACK_LEVEL, pl, at);
					times(place, gun, at);
					drawShell(pl, SMS_FRAME_BACK_LEVEL, at);
				}
				// its muzzle in the world (the shots start there), and where Mario was then
				const float* mz = wmodels::kPackGunMuzzleAt[which];
				float g[3];
				for (int r = 0; r < 3; r++)
					g[r] = place[r][0] * mz[0] + place[r][1] * mz[1] + place[r][2] * mz[2] + place[r][3];
				for (int r = 0; r < 3; r++)
					muzzleOf[pl & 1][r] = L[r][0] * g[0] + L[r][1] * g[1] + L[r][2] * g[2] + L[r][3];
				muzzleMario[pl & 1] = m.position;
				muzzleAt[pl & 1]    = eng.time;
			}
		}
		if (hide)
			a.models->hide_fludd(pl, hide);
	}

	// the goop weapons the mod's own (this game's API has their tools): FLUDD's stream made goop here
	bool ownGoop() const
	{
		const SmsApi& a = api();
		const SmsHeldFluddApi* h = a.held_fludd;
		return ownShots() && gp.hasPictures() && h && h->size >= offsetof(SmsHeldFluddApi, dress) + sizeof(void*) && h->dress;
	}

	// the goop weapons' numbers (the menu)
	void goopSettings()
	{
		static const int kDefeat[3] = {5, 12, 12}, kLife[3] = {20, 20, 90}, kSize[3] = {130, 130, 160};
		static const int kHits[3] = {3, 1, 1}, kWater[3] = {2000, 1900, 200};
		for (int g = 0; g < 3; g++) {
			const std::string key(g == 2 ? "black_goop" : g ? "electric_goop" : "fire_goop");
			goop::Stats& st = gp.set.kinds[g];
			st.defeat       = (float)setting((key + "_defeat").c_str(), kDefeat[g]) / 10.0f;
			st.life         = (float)setting((key + "_life").c_str(), kLife[g]);
			st.size         = (float)setting((key + "_size").c_str(), kSize[g]) / 100.0f;
			st.hits         = setting((key + "_hits").c_str(), kHits[g]);
			st.water        = (float)setting((key + "_water").c_str(), kWater[g]) / 100.0f;
		}
		gp.set.iceSlow    = setting("ice_goop_fast", 1) == 0;
		gp.set.blackSpeed = (float)setting("black_goop_speed", 500) / 100.0f;
		gp.set.airTurn    = (float)setting("black_goop_air_turn", 30) / 100.0f;
		gp.set.wallLife   = (float)setting("goop_wall_life", 15);
		gp.set.walls      = setting("goop_walls", 1) != 0;
		gp.set.npcs       = setting("goop_characters", 1) != 0;
		gp.set.defeat     = setting("weapons_defeat", 1) != 0;
		gp.set.quality    = setting("goop_quality", 1);
		// ice: chosen here, or asked for by another mod (the Christmas Additions mod, through the service)
		gp.set.ice        = s_iceAsked != 0;
		gp.set.grassPress = setting("goop_grass_press", 0) != 0;
		gp.set.grassBurn  = setting("goop_grass_burn", 0) != 0;
	}

	// long range: how many times further than the game's own enemies are seen and move
	float farNow() const
	{
		const int r = setting("long_range", 5);
		return kRangeScale[r >= 0 && r < kRangeCount ? r : 0];
	}

	// the controller's rocket jump button held (the setting's; R also its trigger half way)
	bool padRocketHeld(const SmsPad& p) const
	{
		const int b = setting("rocket_jump_pad", 0);
		const int i = b >= 0 && b < kRocketPadCount ? b : 0;
		if (i == 1) // the trigger pressed half way counts too
			return (p.held & SMS_PAD_R) || p.trigger_r >= 0.5f;
		return (p.held & kRocketPadBits[i]) != 0;
	}

	// the rocket jump key held now (the keyboard's: player 1's) or the controller's rocket jump button
	bool rocketKeyHeld() const
	{
		const SmsPad p = pad(cur);
		if (padRocketHeld(p))
			return true;
		if (cur != 0)
			return false;
		const int k  = setting("rocket_jump_key", 1);
		const int sc = input().key_from_name(kRocketKeys[k >= 0 && k < kRocketKeyCount ? k : 0]);
		return sc > 0 && input().key_down(sc);
	}

	// third person: rocket jumps on there and the rocket jump key (or the controller's button) held, the
	// bazooka on his back turned down behind him
	bool thirdRocketDown() const
	{
		return setting("rocket_jump_third", 1) && setting("rocket_jump", 2) != 0 && rocketKeyHeld();
	}

	bool rocketJumpOn() const
	{
		const int mode = setting("rocket_jump", 2);
		if (mode != 2)
			return mode == 1;
		return rocketKeyHeld(); // the key, or the controller's button
	}

	// A weapon's numbers from the menu for this mod's shots
	shots::Settings shotSettings(int w) const
	{
		shots::Settings s = shots::Settings();
		const SmsHeldFluddState seen = state();
		const bool inView = seen.first_person && seen.held;
		s.defeat = eng.brutal || setting("weapons_defeat", 1) != 0; // (Brutal Mario: shots always defeat)
		s.third  = setting("third_person_weapons", 1) != 0;
		s.inView = inView;
		const char* goopKey = w == W_RIFLE ? "rifle_goop" : w == W_SMG ? "smg_goop" : w == W_SHOTGUN ? "shotgun_goop" : "bazooka_goop";
		s.goop     = (float)setting(goopKey, w == W_BAZOOKA ? 900 : 100) / 100.0f;
		s.goopArea = w == W_BAZOOKA ? (float)setting("bazooka_goop_area", 400) / 100.0f : 0.0f;
		s.noClean  = w == W_BAZOOKA && muteKeysHeld();
		s.hitSize = 1.0f;
		s.dropSize = 1.0f;
		s.range = 1.0f;
		s.lift = 0.0f;
		s.burst = 1.0f;
		if (w == W_RIFLE) {
			s.every    = (float)setting("rifle_rate", 10) / 10.0f;
			s.push     = (float)setting("rifle_push", 300) / 100.0f;
			s.toDefeat = eng.brutal ? 1 : setting("rifle_defeat", 2); // (Brutal Mario: one hit)
			s.water    = setting("rifle_water", 16);
			s.hitSize  = (float)setting("rifle_hit", 100) / 100.0f;
			s.dropSize = (float)setting(P().zoomed && inView ? "rifle_blob_scope" : inView ? "rifle_blob" : "rifle_blob_third", P().zoomed && inView ? 20 : 80) / 100.0f;
		} else if (w == W_SMG) {
			s.every    = (float)setting("smg_rate", 13) / 100.0f;
			s.range    = (float)setting("smg_range", 60) / 30.0f; // (metres: its 3000 units at 30)
			s.push     = (float)setting("smg_push", 90) / 100.0f;
			s.toDefeat = eng.brutal ? 2 : setting("smg_defeat", 6); // (Brutal Mario: two hits)
			s.water    = setting("smg_water", 16);
			s.hitSize  = (float)setting("smg_hit", 110) / 100.0f;
			s.dropSize = (float)setting("smg_blob", 20) / 100.0f;
		} else if (w == W_SHOTGUN) {
			s.every    = (float)setting("shotgun_rate", 10) / 10.0f;
			s.range    = (float)setting("shotgun_range", 40) / 30.0f; // (metres, as the Submachine gun's)
			s.push     = (float)setting("shotgun_push", 300) / 100.0f;
			s.toDefeat = eng.brutal ? 1 : setting("shotgun_defeat", 1);
			s.water    = setting("shotgun_water", 24);
			s.hitSize  = (float)setting("shotgun_hit", 100) / 100.0f;
			s.dropSize = (float)setting("shotgun_blob", 40) / 100.0f;
			s.pellets  = setting("shotgun_pellets", 7);
			s.spread   = (float)setting("shotgun_spread", 100) / 100.0f;
		} else if (w == W_BAZOOKA) {
			const bool down = !inView && thirdRocketDown();
			const bool jump = inView ? rocketJumpOn() : down;
			s.every    = (float)setting("bazooka_rate", 12) / 10.0f;
			s.range    = (float)setting("bazooka_range", 100) / 100.0f;
			s.toDefeat = eng.brutal ? 1 : setting("bazooka_defeat", 3);
			s.water    = setting("bazooka_water", 60);
			s.burst    = (float)setting(jump ? "bazooka_burst_jump" : inView ? "bazooka_burst" : "bazooka_burst_third", inView || jump ? 130 : 100) / 100.0f;
			s.aimDown  = down;
			s.push     = (float)setting(inView ? "bazooka_push" : "bazooka_push_third", inView ? 200 : 800) / 100.0f;
			s.lift     = (float)setting("bazooka_lift", 40) / 100.0f;
			s.selfJump    = jump ? (float)setting(down ? "rocket_jump_power_third" : "rocket_jump_power", down ? 150 : 130) / 100.0f : 0.0f;
			s.feetForward = (float)setting(down ? "rocket_jump_feet_third" : "rocket_jump_feet", down ? 30 : 50) / 100.0f;
			s.hurt        = setting("rocket_jump_hurt", 0) != 0;
			s.cry         = setting("rocket_jump_ouch", 1) != 0;
			s.cryVolume   = (float)setting("rocket_jump_cry_volume", 40) / 100.0f;
			s.keyLaunch   = keyLaunchNow();
			s.enemySafe   = setting("rocket_jump_enemy_safe", 1) && rocketKeyHeld();
			s.keepPictures = setting("bazooka_keeps_symbols", 1) != 0 && !inView; // third person only
			s.keyLift     = 30.0f * (float)setting("rocket_key_launch_height", 80) / 100.0f;
			s.airForward  = setting("bazooka_air_forward", 1) != 0;
		}
		s.viewRange = farNow();
		s.look   = setting("bazooka_projectile_look", 2);
		s.hearts = setting("rocket_jump", 2) != 0 && setting("enemy_hearts", 0) != 0;
		s.bosses = setting("boss_balance", 1) != 0;
		const int sh   = setting("shadow_mario", 5);
		s.shadowDamage = kShadowDamage[sh >= 0 && sh < kShadowCount ? sh : 2];
		return s;
	}

	// Each frame: FLUDD's pose for the weapon (or none), and the zoom for the First Person mod.
	void update()
	{
		const SmsHeldFluddApi* h = heldFluddApi(api());
		if (!h) {
			if (setting("weapons", 1) && !toldNone) {
				warn("this game cannot fire FLUDD weapons (it needs the mod API 1.8 tools: a newer game)");
				toldNone = true;
			}
			return;
		}
		if (!told) {
			info("D-pad left and right choose the weapon%s", HELD_HAS(h, get_state) ? "" : " (this game is too old for the First Person mod's view)");
			told = true;
		}
		const SmsHeldFluddState s = state();
		const int w               = weaponNow();
		// FLUDD posed as the chosen gun (each tick): held still in view, its nozzle out on his back
		// while it fires (and under the pack), one pump as each shot goes
		int flags = 0;
		float pump = -1.0f, hold = 0.0f;
		if (shotWeapon(w)) {
			const bool inView = s.first_person && s.held;
			if (inView) {
				flags = SMS_POSE_STILL;
				hold  = (float)setting(w == W_RIFLE ? "rifle_distance" : w == W_SMG ? "smg_distance" : w == W_SHOTGUN ? "shotgun_distance" : "bazooka_distance",
				                       w == W_RIFLE || w == W_SHOTGUN ? 50 : w == W_SMG ? 45 : 55);
			} else if (P().rHeld || setting("third_person_models", 1))
				flags = SMS_POSE_NOZZLE_OUT;
			const shots::Engine::Player& ep = eng.players[cur & 1];
			const float len = ep.shotWeapon == shots::BAZOOKA ? 0.5f : ep.shotWeapon == shots::SHOTGUN ? 0.4f : ep.shotWeapon == shots::SMG ? 0.12f : 0.35f;
			const float t   = (float)(eng.time - ep.shotAt);
			if (t >= 0.0f && t < len && !(!inView && setting("third_person_models", 1)))
				pump = t / len;
		}
		h->pose(cur, flags, pump, hold);
		if (HELD_HAS(h, set_zoom) && h->set_zoom && P().bazookaView && !P().zoomed)
			h->set_zoom(kNoZoom, SMS_ZOOM_FIRST_PERSON); // (into first person, its view as wide as ever)
		else if (HELD_HAS(h, set_zoom) && h->set_zoom)
			h->set_zoom(P().zoomed ? (float)(chosen() == W_SMG ? setting("smg_zoom", 50) : chosen() == W_SHOTGUN ? setting("shotgun_zoom", 55) : setting("rifle_zoom", 25)) : 0.0f,
			            P().zoomed ? (P().zoomFromThird ? SMS_ZOOM_FIRST_PERSON : 0) | (scopeShown() ? SMS_ZOOM_SCOPE : 0) : 0);
	}

	bool scopeShown() const
	{
		const SmsHeldFluddState s = state();
		return P().zoomed && setting("rifle_scope", 1) && s.first_person && s.held && chosen() == W_RIFLE;
	}

	// The Rifle's sniper scope while it is zoomed: black round a round sight, thin cross hairs with
	// marks along them and a red dot in the middle, coming in with the zoom
	// the scope of every player zoomed in, each in their part of the screen (co-op) (an older game's
	// SMS_EV_DRAW, over the HUD; this game's own draws it itself, under its HUD)
	void drawScope()
	{
		if (state().game_scope || core().time() - underAt < 0.5)
			return; // drawn under the HUD (SMS_EV_DRAW_UNDER_HUD) or by the game itself
		float cw = 0, ch = 0;
		draw().canvas(&cw, &ch);
		for (int pl = 0; pl < players(); pl++) {
			float vx = 0, vy = 0, vw = 1, vh = 1;
			const SmsHeldFluddApi* hf = api().held_fludd;
			if (players() > 1 && hf && hf->size >= offsetof(SmsHeldFluddApi, player_view) + sizeof(void*) && hf->player_view)
				hf->player_view(pl, &vx, &vy, &vw, &vh);
			draw().clip_push(cw * vx, ch * vy, cw * vw, ch * vh);
			scopeIn(pl, cw * vx, ch * vy, cw * vw, ch * vh);
			draw().clip_pop();
		}
	}

	// a player's scope in a part of the canvas: black round a round sight, thin cross hairs with
	// marks along them, a red dot in the middle, coming in with the zoom
	void scopeIn(int pl, float vx, float vy, float w, float h)
	{
		For f(*this, pl);
		if (!scopeShown())
			return;
		float in = (float)((core().time() - P().zoomedAt) / 0.3);
		in       = in < 0.0f ? 0.0f : in > 1.0f ? 1.0f : in;
		if (in < 0.05f)
			return;
		const float x = vx + w * 0.5f, y = vy + h * 0.5f, rad = h * 0.46f;
		const uint8_t a = (uint8_t)(255.0f * in);
		const float out = sqrtf(w * w + h * h) * 0.5f + 4.0f; // past the corners
		draw().circle_outline(x, y, (rad + out) * 0.5f, out - rad, SMS_RGBA(0, 0, 0, a)); // all round the sight
		draw().circle_outline(x, y, rad, h * 0.012f, SMS_RGBA(20, 20, 20, a));          // its rim
		const SmsColor hair = SMS_RGBA(0, 0, 0, (uint8_t)(230.0f * in));
		const float t = h * 0.0025f, gap = h * 0.02f;
		draw().line(x - rad, y, x - gap, y, t, hair); // the cross hairs, open in the middle
		draw().line(x + gap, y, x + rad, y, t, hair);
		draw().line(x, y - rad, x, y - gap, t, hair);
		draw().line(x, y + gap, x, y + rad, t, hair);
		draw().line(x - rad, y, x - rad * 0.55f, y, t * 3.0f, hair); // thicker at the edge
		draw().line(x + rad * 0.55f, y, x + rad, y, t * 3.0f, hair);
		draw().line(x, y + rad * 0.55f, x, y + rad, t * 3.0f, hair);
		for (int i = 1; i <= 4; i++) { // the marks
			const float d = rad * 0.1f * (float)i, mk = h * 0.008f;
			draw().line(x - d, y - mk, x - d, y + mk, t, hair);
			draw().line(x + d, y - mk, x + d, y + mk, t, hair);
			draw().line(x - mk, y + d, x + mk, y + d, t, hair);
		}
		draw().circle(x, y, h * 0.003f, SMS_RGBA(230, 30, 30, a));
	}

	int load() override
	{
		// a game older than mod API 1.8 has none of the tools the weapons are made with (and its table of them ends before
		// where they would be): left out, and the game goes on without the mod
		if (!SMS_API_HAS(&api(), water) || !SMS_API_HAS(&api(), actor) || !SMS_API_HAS(&api(), models)) {
			core().log(handle(), SMS_LOG_WARN, "this game is too old for this FLUDD Weapons: it needs mod API 1.8. Update the game, or use FLUDD Weapons 1.0.3");
			return 1;
		}
		{ // a button, first of all: every setting as it is now, in a text file
			SmsOption o = SmsOption();
			o.size      = sizeof o;
			o.key       = "export_settings";
			o.label     = "Export all settings (a text file on the desktop)";
			o.type      = SMS_OPTION_ACTION;
			o.on_change = [](SmsMod*, const char*, void* user) { static_cast<FluddWeapons*>(user)->exportSettings(); };
			o.user      = this;
			config().add_option(handle(), &o);
			o.key       = "import_settings";
			o.label     = "Import settings (the newest exported file on the desktop)";
			o.on_change = [](SmsMod*, const char*, void* user) { static_cast<FluddWeapons*>(user)->importSettings(); };
			config().add_option(handle(), &o);
		}
		preset.addRow();
		preset.optionBool("weapons", "FLUDD weapons, D-pad left and right", true);
		preset.optionBool("weapons_from_nozzles", "Weapons picked up in each level (nozzles, coins, fire, shocks and more)", false);
		preset.optionBool("weapon_on_1", "Rifle on", true);
		preset.optionBool("weapon_on_2", "Submachine gun on", true);
		preset.optionBool("weapon_on_3", "Bazooka on", true);
		preset.optionBool("weapon_on_4", "Fire goop on", true);
		preset.optionBool("weapon_on_5", "Electric goop on", true);
		preset.optionBool("weapon_on_6", "Black goop on", true);
		preset.optionBool("weapon_on_7", "Ice goop on", true);
		preset.optionBool("weapon_on_8", "Portal gun on", true);
		preset.optionBool("weapon_on_9", "Chainsaw on", true);
		preset.optionBool("weapon_on_10", "Shotgun on", true);
		preset.optionChoice("weapon_key_0", "Keyboard key for FLUDD", std::vector<const char*>(kKeyChoices, kKeyChoices + 12), 1);
		preset.optionChoice("weapon_key_1", "Keyboard key for the Rifle", std::vector<const char*>(kKeyChoices, kKeyChoices + 12), 5);
		preset.optionChoice("weapon_key_2", "Keyboard key for the Submachine gun", std::vector<const char*>(kKeyChoices, kKeyChoices + 12), 4);
		preset.optionChoice("weapon_key_3", "Keyboard key for the Bazooka", std::vector<const char*>(kKeyChoices, kKeyChoices + 12), 3);
		preset.optionChoice("weapon_key_4", "Keyboard key for Fire goop", std::vector<const char*>(kKeyChoices, kKeyChoices + 12), 7);
		preset.optionChoice("weapon_key_5", "Keyboard key for Electric goop", std::vector<const char*>(kKeyChoices, kKeyChoices + 12), 6);
		preset.optionChoice("weapon_key_6", "Keyboard key for Black goop", std::vector<const char*>(kKeyChoices, kKeyChoices + 12), 8);
		preset.optionChoice("weapon_key_7", "Keyboard key for Ice goop", std::vector<const char*>(kKeyChoices, kKeyChoices + 12), 2);
		preset.optionChoice("weapon_key_8", "Keyboard key for the Portal gun", std::vector<const char*>(kKeyChoices, kKeyChoices + 12), 9);
		preset.optionChoice("weapon_key_9", "Keyboard key for the Chainsaw", std::vector<const char*>(kKeyChoices, kKeyChoices + 12), 10);
		preset.optionChoice("weapon_key_10", "Keyboard key for the Shotgun", std::vector<const char*>(kKeyChoices, kKeyChoices + 12), 11);
		preset.optionChoice("hit_effect", "Hit effect (the burst where a shot hits an enemy)", std::vector<const char*>{"Off", "Small sparks", "One burst a shot", "Full (a burst for every pellet)"}, 3);
		preset.optionChoice("auto_aim", "Auto aim (shots and goop go to the enemy nearest your aim)", std::vector<const char*>{"Off", "Lowest", "Very light", "Light", "Normal", "Strong"}, 0);
		preset.optionChoice("auto_turning", "Auto turning (third person)",
		                    std::vector<const char*>{"Off", "Weapon left and right", "Weapon while shooting", "Weapon every direction", "Mario to enemies", "Weapon, and Mario to enemies", "Weapon and Mario to the camera"}, 0);
		preset.optionBool("weapons_defeat", "FLUDD weapons can defeat enemies", true);
		preset.optionNumber("chainsaw_time", "Chainsaw time to cut an enemy in half (tenths of a second)", 4, 1, 50, 1);
		preset.optionNumber("chainsaw_halves", "Chainsaw halves lie there (seconds, 0 no halves)", 5, 0, 60, 1);
		preset.optionNumber("chainsaw_volume", "Chainsaw volume (percent)", 100, 0, 200, 10);
		preset.optionBool("melee", "Mario can punch and kick enemies", true);
		preset.optionBool("melee_y", "Y punches and kicks (Off - Y looks around and aims)", true);
		preset.optionBool("melee_64", "Punches and kicks as in Super Mario 64, with no enemy there too", true);
		preset.optionNumber("melee_defeat", "Punches and kicks to defeat an enemy", 1, 1, 10, 1);
		preset.optionNumber("melee_push", "Punch and kick push (percent)", 100, 0, 400, 10);
		preset.optionBool("third_person_weapons", "FLUDD weapons in third person too", true);
		preset.optionBool("third_person_models", "Weapon packs in place of FLUDD in third person", true);
		preset.optionBool("boss_balance", "Weapons made for bosses, not Shadow Mario", true);
		preset.optionBool("normal_defeat", "FLUDD can defeat enemies", false);
		preset.optionNumber("normal_defeat_time", "FLUDD time to defeat (tenths of a second)", 4, 1, 100, 1);
		preset.optionChoice("long_range", "Long range (enemies and characters seen and hit further away)",
		             std::vector<const char*>(kRanges, kRanges + kRangeCount), 5);
		preset.optionChoice("shadow_mario", "Shadow Mario difficulty (how many hits to take him down)",
		             std::vector<const char*>(kShadowLevels, kShadowLevels + kShadowCount), 5);
		preset.optionNumber("rifle_distance", "Rifle distance from the camera", 50, 30, 120, 5);
		preset.optionNumber("smg_distance", "Submachine gun distance from the camera", 45, 30, 120, 5);
		preset.optionNumber("shotgun_distance", "Shotgun distance from the camera", 50, 30, 120, 5);
		preset.optionNumber("bazooka_distance", "Bazooka distance from the camera", 55, 30, 120, 5);
		preset.optionNumber("rifle_rate", "Rifle fire rate (tenths of a second)", 10, 1, 100, 1);
		preset.optionNumber("rifle_push", "Rifle push (percent)", 300, 0, 400, 10);
		preset.optionNumber("rifle_defeat", "Rifle shots to defeat", 2, 1, 10, 1);
		preset.optionNumber("rifle_water", "Rifle water per shot", 16, 0, 200, 2);
		preset.optionNumber("rifle_zoom", "Rifle zoom, D-pad up (field of view)", 25, 5, 60, 5);
		preset.optionBool("rifle_scope", "Rifle sniper scope while zoomed", true);
		preset.optionBool("mouse_zoom", "Right mouse button held zooms the Rifle, Submachine gun and Shotgun", true);
		preset.optionBool("bazooka_first_person", "Right mouse button held with the Bazooka switches to first person", true);
		preset.optionNumber("smg_zoom", "Submachine gun zoom (field of view)", 50, 10, 70, 5);
		preset.optionBool("smg_sight", "Submachine gun red dot sight while zoomed", true);
		preset.optionNumber("shotgun_zoom", "Shotgun zoom (field of view)", 55, 10, 70, 5);
		preset.optionNumber("rifle_hit", "Rifle hit size (percent, how near it must pass an enemy)", 100, 20, 500, 10);
		preset.optionNumber("rifle_blob", "Rifle blob size in first person (percent)", 80, 20, 400, 10);
		preset.optionNumber("rifle_blob_scope", "Rifle blob size while zoomed (percent)", 20, 20, 400, 10);
		preset.optionNumber("rifle_blob_third", "Rifle blob size in third person (percent)", 80, 20, 400, 10);
		preset.optionNumber("smg_rate", "Submachine gun fire rate (hundredths of a second)", 13, 1, 100, 1);
		preset.optionNumber("smg_range", "Submachine gun range (metres)", 60, 5, 600, 5);
		preset.optionNumber("smg_push", "Submachine gun push (percent, under 100 weaker than FLUDD)", 90, 0, 400, 10);
		preset.optionNumber("smg_defeat", "Submachine gun shots to defeat", 6, 1, 10, 1);
		preset.optionNumber("smg_water", "Submachine gun water per shot", 16, 0, 200, 2);
		preset.optionNumber("smg_hit", "Submachine gun hit size (percent)", 110, 20, 500, 10);
		preset.optionNumber("smg_blob", "Submachine gun blob size (percent)", 20, 20, 400, 10);
		preset.optionNumber("shotgun_rate", "Shotgun fire rate (tenths of a second)", 10, 1, 100, 1);
		preset.optionNumber("shotgun_pellets", "Shotgun pellets per shot", 7, 1, 8, 1);
		preset.optionNumber("shotgun_spread", "Shotgun spread (percent)", 100, 0, 400, 10);
		preset.optionNumber("shotgun_range", "Shotgun range (metres)", 40, 5, 600, 5);
		preset.optionNumber("shotgun_push", "Shotgun push (percent)", 300, 0, 400, 10);
		preset.optionNumber("shotgun_defeat", "Shotgun shots to defeat", 1, 1, 10, 1);
		preset.optionNumber("shotgun_water", "Shotgun water per shot", 24, 0, 200, 2);
		preset.optionNumber("shotgun_hit", "Shotgun hit size (percent)", 100, 20, 500, 10);
		preset.optionNumber("shotgun_blob", "Shotgun blob size (percent)", 40, 20, 400, 10);
		preset.optionNumber("bazooka_rate", "Bazooka fire rate (tenths of a second)", 12, 1, 200, 1);
		preset.optionNumber("bazooka_push", "Bazooka push in first person (percent)", 200, 0, 400, 10);
		preset.optionNumber("bazooka_push_third", "Bazooka push in third person (percent)", 800, 0, 1000, 10);
		preset.optionNumber("bazooka_range", "Bazooka range (percent)", 100, 10, 100, 10);
		preset.optionNumber("bazooka_defeat", "Bazooka shots to defeat", 3, 1, 10, 1);
		preset.optionNumber("bazooka_water", "Bazooka water per shot", 60, 0, 300, 5);
		preset.optionNumber("bazooka_burst", "Bazooka burst size in first person (percent)", 130, 20, 400, 10);
		preset.optionNumber("bazooka_burst_third", "Bazooka burst size in third person (percent)", 100, 20, 1000, 10);
		preset.optionNumber("bazooka_burst_jump", "Bazooka burst size while rocket jumping (percent)", 130, 20, 400, 10);
		preset.optionNumber("bazooka_lift", "Bazooka air height (percent)", 40, 0, 400, 10);
		preset.optionChoice("bazooka_projectile_look", "Bazooka projectile",
		             std::vector<const char*>(kProjectiles, kProjectiles + kProjectileCount), 2);
		preset.optionNumber("rifle_goop", "Goop the Rifle cleans (percent)", 100, 100, 1000, 10);
		preset.optionNumber("smg_goop", "Goop the Submachine gun cleans (percent)", 100, 100, 1000, 10);
		preset.optionNumber("shotgun_goop", "Goop the Shotgun cleans (percent)", 100, 100, 1000, 10);
		preset.optionNumber("bazooka_goop", "Goop the Bazooka cleans (percent)", 900, 100, 1000, 10);
		preset.optionNumber("bazooka_goop_area", "Bazooka goop area (percent)", 400, 10, 1000, 10);
		preset.optionBool("bazooka_keeps_symbols", "Bazooka leaves graffiti symbols for FLUDD in third person", true);
		preset.optionBool("bazooka_air_forward", "Bazooka pushes enemies in the air forward, not up", true);
		preset.optionChoice("rocket_jump", "Bazooka rocket jumps in first person (shoot near your feet)",
		             std::vector<const char*>(kRocketModes, kRocketModes + kRocketModeCount), 2);
		preset.optionChoice("rocket_jump_pad", "Rocket jump controller button",
		             std::vector<const char*>(kRocketPads, kRocketPads + kRocketPadCount), 0);
		preset.optionBool("rocket_jump_third", "Bazooka rocket jumps in third person (hold the rocket jump key)", true);
		preset.optionChoice("rocket_jump_key", "Rocket jump key",
		             std::vector<const char*>(kRocketKeys, kRocketKeys + kRocketKeyCount), 1);
		preset.optionBool("rocket_jump_hurt", "Rocket jumps cost Mario 1 health", false);
		preset.optionBool("rocket_jump_enemy_safe", "No rocket jump damage when a key shot hits an enemy", true);
		preset.optionBool("rocket_jump_ouch", "Mario cries out when a rocket jump hurts", true);
		preset.optionNumber("rocket_jump_cry_volume", "Mario's cry volume (percent)", 40, 1, 100, 1);
		preset.optionBool("enemy_hearts", "Bazooka defeats drop a heart with rocket jumps on", false);
		preset.optionNumber("rocket_jump_power", "Bazooka rocket jump strength (percent)", 130, 10, 300, 10);
		preset.optionBool("no_wall_bump", "Mario never bumps off walls in the air (he slides along them)", true);
		preset.optionBool("rocket_aim", "Carried rockets fly to the middle of the screen", true);
		preset.optionNumber("rocket_jump_power_third", "Bazooka rocket jump height in third person (percent)", 150, 10, 300, 10);
		preset.optionBool("rifle_coin_magnet", "Enemies defeated with the Rifle's scope send their coins to you", true);
		preset.optionBool("shoulder_aim", "Shooter aim in third person (hold L, aim with the mouse)", true);
		preset.optionNumber("shoulder_aim_speed", "Shooter aim mouse speed (percent)", 100, 20, 300, 10);
		preset.optionNumber("shoulder_aim_fov", "Shooter aim field of view (degrees)", 50, 30, 100, 1);
		preset.optionChoice("shoulder_aim_invert", "Shooter aim inverted",
		                    std::vector<const char*>(aim::kInvertNames, aim::kInvertNames + 4), 3);
		preset.optionNumber("shoulder_aim_crosshair_x", "Shooter aim crosshair left or right (percent, right is more)", -3, -50, 50, 1);
		preset.optionChoice("shoulder_aim_crosshair_color", "Shooter aim crosshair color",
		                    std::vector<const char*>(aim::kCrossNames, aim::kCrossNames + aim::kCrossCount), 8);
		preset.optionBool("rocket_key_launch", "Bazooka rocket jump key shots launch enemies up", true);
		preset.optionBool("rocket_air_pop", "Bazooka shots defeat enemies in the air at once", false);
		preset.optionNumber("rocket_key_launch_height", "Bazooka rocket jump key launch height (percent)", 80, 10, 300, 10);
		preset.optionNumber("rocket_jump_feet", "Rocket jump forward boost off your feet (percent)", 50, 0, 300, 10);
		preset.optionNumber("rocket_jump_feet_third", "Rocket jump forward boost off your feet in third person (percent)", 30, 0, 300, 10);
		preset.optionNumber("fire_goop_defeat", "Fire goop burning time before an enemy is defeated (tenths of a second)", 5, 1, 100, 1);
		preset.optionNumber("fire_goop_hits", "Fire goop burns before an enemy is defeated", 3, 1, 20, 1);
		preset.optionNumber("fire_goop_water", "Fire goop water use (percent of FLUDD's)", 2000, 10, 2000, 10);
		preset.optionNumber("fire_goop_life", "Fire goop lasts (seconds)", 20, 5, 600, 5);
		preset.optionNumber("fire_goop_size", "Fire goop puddle size (percent)", 130, 20, 300, 10);
		preset.optionNumber("electric_goop_defeat", "Electric goop shock time before an enemy is defeated (tenths of a second)", 12, 1, 100, 1);
		preset.optionNumber("electric_goop_hits", "Electric goop shocks before an enemy is defeated", 1, 1, 20, 1);
		preset.optionNumber("electric_goop_water", "Electric goop water use (percent of FLUDD's)", 1900, 10, 2000, 10);
		preset.optionNumber("electric_goop_life", "Electric goop lasts (seconds)", 20, 5, 600, 5);
		preset.optionNumber("electric_goop_size", "Electric goop puddle size (percent)", 130, 20, 300, 10);
		preset.optionBool("ice_goop_fast", "Ice goop makes you move fast", true);
		preset.optionNumber("black_goop_speed", "Black goop speed (percent)", 500, 50, 1000, 10);
		preset.optionBool("portal_npcs", "Characters and enemies go through portals too", true);
		preset.optionBool("portal_items", "Thrown fruit and other moving things go through portals too", true);
		preset.optionBool("portal_gun_look", "Portal gun in a white shell look", true);
		preset.optionNumber("portal_entry", "Portal entry size, easier to go in when fast (percent)", 200, 100, 400, 10);
		{ // a button: the test cube in front of Mario
			SmsOption o    = SmsOption();
			o.size         = sizeof o;
			o.key          = "spawn_test_cube";
			o.label        = "Spawn a test cube (for the Portal gun)";
			o.type         = SMS_OPTION_ACTION;
			o.on_change    = [](SmsMod*, const char*, void* user) { static_cast<FluddWeapons*>(user)->boxAsked = true; };
			o.user         = this;
			config().add_option(handle(), &o);
		}
		preset.optionNumber("black_goop_air_turn", "Turning in the air after a black goop jump (percent, 100 at once)", 30, 0, 100, 1);
		preset.optionNumber("black_goop_water", "Black goop water use (percent of FLUDD's)", 200, 10, 1000, 10);
		preset.optionNumber("black_goop_life", "Black goop lasts (seconds)", 90, 5, 600, 5);
		preset.optionNumber("black_goop_size", "Black goop puddle size (percent)", 160, 20, 300, 10);
		preset.optionBool("goop_characters", "Goop shocks and burns friendly characters (never defeats them)", true);
		preset.optionBool("goop_walls", "Goop sticks to walls and drips down", true);
		preset.optionNumber("goop_wall_life", "Goop on walls lasts (seconds)", 15, 5, 300, 5);
		preset.optionBool("goop_grass_press", "Electric and black goop press the grass down (Remastered builds)", false);
		preset.optionBool("goop_grass_burn", "Fire goop burns the grass and sets it alight (Remastered builds)", false);
		static const char* const kQualities[] = {"Very low", "Low", "Medium", "High", "Very high"};
		preset.optionChoice("goop_quality", "Goop quality (lower for slower PCs)", std::vector<const char*>(kQualities, kQualities + 5), 1);
		preset.check();

		// the D-pad, once a frame
		on<SmsEvFrame>(SMS_EV_FRAME, [this](SmsEvFrame& f) {
			if (f.mode != SMS_MODE_STAGE)
				return;
			for (int pl = 0; pl < players(); pl++) { // each player's own controller (co-op)
				For w(*this, pl);
				switchWeapon(pad(pl));
				toggleZoom(pad(pl));
				bazookaFirstPerson();
				if (weaponNow() == W_PORTAL) // D-pad up: the other colour next; held: both closed
					pg.upButton(pl, (pad(pl).held & SMS_PAD_UP) != 0, eng.time);
			}
		});

		// R: the weapon's while one can fire (no stream, pump or its sound from the game); the game
		// fires it each time it is ready while R is held
		on<SmsEvStage>(SMS_EV_STAGE_LOADED, [this](SmsEvStage& e) {
			onCoaster = e.area == 0x3A && (e.episode == 0 || e.episode == 1);
			if (onCoaster)
				info("on the roller coaster: the weapons off (its own rockets)");
		});
		on<SmsEvPadRead>(SMS_EV_PAD_READ, [this](SmsEvPadRead& r) {
			if (!r.pads)
				return;
			bool portalOut = false; // (L is the Portal gun's orange portal then, not the shoulder aim)
			{
				For f(*this, 0);
				portalOut = weaponNow() == W_PORTAL;
			}
			if (players() == 1 && setting("shoulder_aim", 1) && !portalOut) // the shoulder aim's button, and while aiming the stick
				shoulder.padRead(r.pads[0], aimKey > 0 && api().input->key_down(aimKey));
			else
				shoulder.held = false;
			for (int pl = 0; pl < players(); pl++) { // each player's own controller (co-op)
				For w(*this, pl);
				padRead(r.pads[pl]);
				fists.padRead(pl, r.pads[pl], canFire() && !onCoaster && ownShots() && !menuUp());
			}
		});

		// this mod's own shots (a game with the mod API's water drops and actors)
		eng.api = &api();
		eng.mod = handle();
		pg.api  = &api();
		pg.mod  = handle();
		box.init(&api(), handle());
		gp.api  = &api();
		gp.mod  = handle();
		s_goop  = &gp;
		gp.set.ice = s_iceAsked != 0;
		// the game's api->parts (Allebale's snowman-enemy game): frozen enemies' animations held still
		if (SMS_API_HAS(&api(), models)) {
			const size_t at0 = offsetof(SmsApi, models) + sizeof(void*);
			for (int k = 0; k < 3 && !gp.parts; k++) {
				const size_t off = at0 + k * sizeof(void*);
				if (api().size < off + sizeof(void*))
					break;
				const goop::PartsLite* t = *(const goop::PartsLite* const*)((const char*)&api() + off);
				if (t && t->magic == goop::kPartsMagic)
					gp.parts = t;
			}
		}
		info(gp.canFreeze() ? "ice goop freezes enemies' animations (the game's api->parts)" : "ice goop: this game can't hold enemies' animations still");
		chainsaw.eng = fists.eng = &eng, chainsaw.others = fists.others = &others;
		chainsaw.parts = gp.parts, fists.saw = &chainsaw;
		chainsaw.tools.find(&api()), fists.tools = chainsaw.tools;
		chainsaw.cutEvent = core().event_id ? core().event_id("fludd-weapons.cut") : 0;
		fists.hitEvent    = core().event_id ? core().event_id("fludd-weapons.melee") : 0;
		info("the Chainsaw: this game %s; punches and kicks: %s", chainsaw.canCut() ? "draws enemies cut in half" : "can't draw enemies cut in half (they are defeated whole)",
		     fists.tools.anim ? "Mario's own animations" : "this game can't play his animations for them");
		eng.leaveCtx    = &chainsaw;
		eng.leaveBe     = [](void* ctx, SmsObject e) -> bool { return static_cast<saw::Chainsaw*>(ctx)->isCut(e); };
		autoAim.eng = &eng, autoAim.theirs = &others;
		eng.autoCtx  = this;
		eng.autoAim  = [](void* ctx, int pl, int weapon, const shots::V& eye, const shots::V& f, bool crosshair, SmsObject* enemy, shots::V* at) -> bool {
			return static_cast<FluddWeapons*>(ctx)->autoAimAt(pl, weapon, eye, f, crosshair, 60000.0f, enemy, at);
		};
		eng.autoDied      = [](void* ctx, SmsObject e) { static_cast<FluddWeapons*>(ctx)->autoAim.died(e); };
		chainsaw.steerCtx = this;
		chainsaw.steer    = [](void* ctx, int pl, const shots::V& at, shots::V* way) {
			FluddWeapons* self = static_cast<FluddWeapons*>(ctx);
			if (!self->autoAim.beside(pl, at, way) || !self->autoAim.turnMario || self->firstPerson() || !SHOTS_HAS(self->api().player, SmsPlayerApi, set_yaw))
				return;
			SmsPlayer m = SmsPlayer(); // he turns to it
			m.size      = sizeof m;
			if (self->api().player->get(&m) && m.valid) {
				const float d = remainderf(atan2f(way->x, way->z) * 57.29578f - m.yaw, 360.0f);
				self->api().player->set_yaw(m.yaw + fmaxf(-12.0f, fminf(12.0f, d)));
			}
		};
		eng.breakCtx    = &gp;
		eng.breakFrozen = [](void* ctx, SmsObject e) -> bool { return static_cast<goop::Goop*>(ctx)->shatter(e); };
		api().core->provide(handle(), "fludd-weapons.goop", 1, &s_goopService);
		eng.portalCtx = &pg;
		eng.portalAt  = [](void* ctx, const shots::V& p) -> bool { return static_cast<portals::Gun*>(ctx)->onPortal(p); };
		eng.muzzleCtx = this;
		eng.muzzle    = [](void* ctx, int pl, float* out) -> bool {
			FluddWeapons* self = static_cast<FluddWeapons*>(ctx);
			pl &= 1;
			if (self->eng.time - self->muzzleAt[pl] > 0.2 || !self->setting("third_person_models", 1))
				return false;
			SmsPlayer m = SmsPlayer(); // moved on with him since it was placed
			m.size      = sizeof m;
			if (!self->api().player->get(&m) || !m.valid)
				return false;
			out[0] = self->muzzleOf[pl][0] + m.position.x - self->muzzleMario[pl].x;
			out[1] = self->muzzleOf[pl][1] + m.position.y - self->muzzleMario[pl].y;
			out[2] = self->muzzleOf[pl][2] + m.position.z - self->muzzleMario[pl].z;
			return true;
		};
		magnet.api   = &api();
		eng.rifleCtx = this;
		eng.rifleShot = [](void* ctx, int pl, const shots::V& from, const shots::V& way, float len) {
			FluddWeapons* self = static_cast<FluddWeapons*>(ctx);
			(void)from, (void)way, (void)len;
			if (self->ps[pl & 1].zoomed)  // through the scope
				self->magnet.scopedShot(pl & 1, self->eng.time);
		};
		magnet.mod    = handle();
		shoulder.api  = &api();
		aimKey        = api().input->bind_key(handle(), "aim", "");
		mouseLeft     = api().input->key_from_name("MOUSE_LEFT"); // -1 on a game without the mouse's buttons as keys
		mouseRight    = api().input->key_from_name("MOUSE_RIGHT");
		on<SmsEvActor>(SMS_EV_ACTOR_SPAWN, [this](SmsEvActor& e) { magnet.spawned(e.object, e.actor_type, eng.time); });
		eng.defeatCtx = this;
		eng.onDefeat  = [](void* ctx, int pl, int weapon, const shots::V& at) {
			FluddWeapons* self = static_cast<FluddWeapons*>(ctx);
			if (weapon == shots::RIFLE && self->setting("rifle_coin_magnet", 1))
				self->magnet.defeated(pl, at, self->ps[pl & 1].zoomed, self->eng.time);
		};
		eng.onBody = [](void* ctx, int pl, SmsObject enemy) {
			FluddWeapons* self = static_cast<FluddWeapons*>(ctx);
			if (self->setting("rifle_coin_magnet", 1))
				self->magnet.body(pl, enemy, self->ps[pl & 1].zoomed, self->eng.time);
		};
		eng.washCtx  = &gp;
		eng.washGoop = [](void* g, float x, float y, float z, float r) { static_cast<goop::Goop*>(g)->washBurst(x, y, z, r); };
		if (ownShots())
			info("the weapons' shots made by this mod (the game's water drops and actors)");
		on(SMS_EV_STAGE_LOADED, [this](SmsEvent& ev) {
			const SmsEvStage* st = ev.data && ev.size >= offsetof(SmsEvStage, reason) + sizeof(int) ? (const SmsEvStage*)ev.data : nullptr;
			playing = st && st->reason == SMS_LEAVE_STATE_LOAD; // (a save state's load: straight into play)
			if (!playing) {
				unlocked  = 0; // a new stage: the nozzles' weapons to pick up again (a save state's load keeps them)
				haveStart = false;
			}
			autoAim.newStage();
			chainsaw.reset(playing);
			fists.reset();
			eng.stageReset();
			gp.stageReset();
			pg.reset();
			box.reset();
			magnet.stageLoaded();
		});
		on(SMS_EV_STAGE_START, [this](SmsEvent&) { playing = true; });
		// "no_wall_bump": flying into a wall fast in the air (a rocket jump's, say), the game knocks Mario back
		// off it, dazed (MARIO_STATUS_JUMP_SHORT_BACK_DOWN, from a jump). With it on that's refused: he keeps
		// his jump, and his speed goes on along the wall, the part of it that went into the wall dropped.
		// (The wall slide he can wall jump from, MARIO_STATUS_WALL_SLIDE, stays the game's.)
		on<SmsEvTick>(SMS_EV_TICK, [this](SmsEvTick&) {
			SmsPlayer p = SmsPlayer();
			p.size      = sizeof p;
			if (api().player && api().player->get && api().player->get(&p))
				bumpYaw = p.yaw, bumpSpeed = p.forward_speed;
		});
		// out of a portal (5 s): no fall damage. A landing from high up is the stun (MARIO_STATUS_BROAD_JUMP_SLIP,
		// turned down here, so he lands as from a low jump) and a point of health from the ground (below)
		on<SmsEvPlayerStatus>(SMS_EV_PLAYER_STATUS, [this](SmsEvPlayerStatus& e) -> int {
			return e.to == 0x479u && (e.from & 0x800u) && pg.noFall(eng.time) ? SMS_CANCEL : SMS_CONTINUE;
		});
		on<SmsEvDamage>(SMS_EV_PLAYER_DAMAGE, [this](SmsEvDamage& d) -> int {
			return !d.underwater && !d.source && d.amount > 0 && pg.noFall(eng.time) ? SMS_CANCEL : SMS_CONTINUE;
		});
		on<SmsEvPlayerStatus>(SMS_EV_PLAYER_STATUS, [this](SmsEvPlayerStatus& e) -> int {
			if (e.to != 0x208B0u || !(e.from & 0x800u) || !setting("no_wall_bump", 1))
				return SMS_CONTINUE;
			const SmsPlayerApi* pl = api().player;
			SmsPlayer p = SmsPlayer();
			p.size      = sizeof p;
			if (!pl || !pl->get || !pl->get(&p))
				return SMS_CONTINUE;
			const float a = bumpYaw / 57.29578f;
			float dx = sinf(a), dz = cosf(a), speed = 0;
			SmsVec3 n = {0, 0, 0}, waist = {p.position.x, p.position.y + 60.0f, p.position.z};
			if (SHOTS_HAS(api().game, SmsGameApi, wall_at) && api().game->wall_at(&waist, 90.0f, &n)) {
				const float nl = sqrtf(n.x * n.x + n.z * n.z);
				if (nl > 0.01f) {
					const float nx = n.x / nl, nz = n.z / nl, into = dx * nx + dz * nz;
					if (into < 0) { // (heading into it: that part off)
						dx -= into * nx, dz -= into * nz;
						const float tl = sqrtf(dx * dx + dz * dz);
						speed = bumpSpeed * tl;
						if (tl > 0.01f)
							dx /= tl, dz /= tl;
					} else
						speed = bumpSpeed;
				}
			}
			if (SHOTS_HAS(pl, SmsPlayerApi, set_yaw))
				pl->set_yaw(atan2f(dx, dz) * 57.29578f);
			if (pl->set_forward_speed)
				pl->set_forward_speed(speed);
			return SMS_CANCEL;
		});
		// a nozzle picked up (out of its box or lying in the stage), not getting off Yoshi (his juice
		// to the hover) nor a nozzle the stage or a cutscene gives
		on<SmsEvPlayerNozzle>(SMS_EV_PLAYER_NOZZLE, [this](SmsEvPlayerNozzle& e) -> int {
			if (setting("weapons_from_nozzles", 0) && e.reason == SMS_NOZZLE_SWITCH && e.from != 3 && e.from != -1 && playing)
				nozzlePicked(e.to);
			return SMS_CONTINUE;
		});
		// the bazooka with the rocket jump keys held: Mario's own voice (MSD_SE_MA_VO_* to MSD_SE_MV_*)
		// left out, so his rocket jump's cries play alone
		on<SmsEvSound>(SMS_EV_SOUND, [this](SmsEvSound& e) -> int {
			if (setting("rocket_aim", 1)) // a carried rocket fired (Pinna Park's coaster, Eclipse's missiles)
				rocketAim.api = &api(), rocketAim.onSound(e);
			if (!ownShots() || e.id < 0x7800u || e.id > 0x792Fu)
				return SMS_CONTINUE;
			For f(*this, 0);
			return weaponNow() == W_BAZOOKA && muteKeysHeld() ? SMS_CANCEL : SMS_CONTINUE;
		});
		// with "Weapons come from nozzles": burned (fire, fire goop) gives the Fire goop, shocked
		// (electric goop, an electric enemy) the Electric goop, for the rest of the stage
		// Brutal Mario's "bullets and rockets" (it says so each tick while it is on): the guns fire no water
		if (core().event_id) {
			const uint32_t gunsEvent = core().event_id("brutal-mario.guns");
			if (gunsEvent)
				on(gunsEvent, [this](SmsEvent&) { gunsSaid = eng.time; });
			const uint32_t onlyEvent = core().event_id("fludd-weapons.only");
			if (onlyEvent)
				on(onlyEvent, [this](SmsEvent& e) {
					if (e.data && e.size >= 2 * sizeof(uint32_t))
						only(((const uint32_t*)e.data)[1]);
				});
			const uint32_t hereEvent = core().event_id("brutal-mario.here");
			if (hereEvent)
				on(hereEvent, [this](SmsEvent& e) {
					brutalSaid = eng.time;
					if (e.data && e.size >= sizeof(int))
						eng.brutalVolume = *(const int*)e.data; // its sound volume, percent
					eng.brutalCorpses = e.data && e.size >= 2 * sizeof(int) && ((const int*)e.data)[1] != 0;
				});
			const uint32_t burstEvent = core().event_id("brutal-mario.corpse_bursts"); // (just before its coins come)
			if (burstEvent)
				on(burstEvent, [this](SmsEvent& e) {
					struct Bursts {
						SmsObject enemy;
						SmsVec3 at;
					};
					if (e.data && e.size >= sizeof(Bursts))
						magnet.bodyBursts(((const Bursts*)e.data)->enemy, shots::V(((const Bursts*)e.data)->at), eng.time);
				});
			// Brutal Mario's blood on Mario (0xRRGGBBAA, the alpha how much): the weapons have it too
			const uint32_t bloodEvent = core().event_id("brutal-mario.blood_on_mario");
			if (bloodEvent)
				on(bloodEvent, [this](SmsEvent& e) {
					if (e.data && e.size >= sizeof(uint32_t))
						bloodWant = *(const uint32_t*)e.data;
				});
			// Brutal Mario asks where goop's top is, to lay its blood and gibs on it: {at, top, found}
			const uint32_t topEvent = core().event_id("fludd-weapons.goop_top");
			if (topEvent)
				on(topEvent, [this](SmsEvent& e) {
					struct Top {
						SmsVec3 at;
						float top;
						int found;
					};
					if (!e.data || e.size < sizeof(Top))
						return;
					Top& q  = *(Top*)e.data;
					q.found = gp.topAt(q.at.x, q.at.y, q.at.z, &q.top);
				});
			eng.wallDefeatEvent = core().event_id("fludd-weapons.wall_defeat");
			eng.defeatEvent     = core().event_id("fludd-weapons.defeat");
			eng.hitEvent        = core().event_id("fludd-weapons.hit");
			eng.corpseEvent     = core().event_id("fludd-weapons.corpse");
			eng.npcEvent        = core().event_id("fludd-weapons.npc_hit");
			// other mods' own enemies (others.h)
			others.shotEvent = core().event_id("fludd-weapons.shot");
			eng.blastEvent   = core().event_id("fludd-weapons.blast");
			others.goopEvent = core().event_id("fludd-weapons.goop_at");
			if (others.goopEvent)
				on(others.goopEvent, [this](SmsEvent& e) {
					if (e.data && e.size >= sizeof(others::GoopAt))
						others.goopAt(gp, *(others::GoopAt*)e.data);
				});
			// Colour Help's colours for burning and electric goop (0xRRGGBBAA each, 0 its own)
			const uint32_t colourEvent = core().event_id("colour-help.goop");
			if (colourEvent)
				on(colourEvent, [this](SmsEvent& e) {
					if (e.data && e.size >= 2 * sizeof(uint32_t))
						gp.recolour(((const uint32_t*)e.data)[0], ((const uint32_t*)e.data)[1]);
				});
		}
		on<SmsEvTick>(SMS_EV_TICK, [this](SmsEvTick& t) {
			eng.guns   = gunsSaid >= 0 && eng.time - gunsSaid < 0.5;
			eng.brutal = brutalSaid >= 0 && eng.time - brutalSaid < 0.5;
			if (rocketAim.wait > 0) { // the rocket just fired, given its speed: to the middle of the screen
				SmsPlayer m = SmsPlayer();
				m.size      = sizeof m;
				if (api().player->get(&m) && m.valid)
					rocketAim.tick(m.position);
			}
			if (!setting("weapons_from_nozzles", 0) || !playing)
				return;
			const int coins = api().game->coins ? api().game->coins() : 0;
			if (coins >= 75) // 75 coins: every weapon
				unlockWeapons(0x7FEu, "Every weapon picked up");
			else if (coins >= 20) // 20 coins: the Black and Ice goop
				unlockWeapons((1u << 6) | (1u << 7), "Black and ice goop picked up");
			if (coins >= 50) // 50 coins: the Shotgun
				unlockWeapons(1u << 10, "Shotgun picked up");
			for (int pl = 0; pl < players(); pl++) {
				For f(*this, pl);
				SmsPlayer m = SmsPlayer();
				m.size      = sizeof m;
				if (!api().player->get(&m) || !m.valid)
					continue;
				const uint32_t st = m.status;
				if (pl == 0 && !haveStart && m.on_ground) // where the stage starts him
					startY = m.position.y, haveStart = true;
				// up a tower, a windmill, a cliff: the Rifle
				if (haveStart && m.on_ground && m.position.y - startY >= kClimbHigh)
					unlockWeapons(1u << 1, "Rifle picked up");
				if (m.on_yoshi) // Yoshi's juice, quick as it comes: the Submachine gun
					unlockWeapons(1u << 2, "Submachine gun picked up");
				if (st == 0x208B4u || st == 0x20449u || st == 0x208B7u) // MARIO_STATUS_FIRE_JUMP, _FIRE_DASH, _FIRE_DOWN
					unlockWeapons(1u << 4, "Fire goop picked up");
				else if (st == 0x20338u || st == 0x21313u) // MARIO_STATUS_ELECTRIC_DAMAGE, _ELEC_DOWN
					unlockWeapons(1u << 5, "Electric goop picked up");
			}
		});
		// hurt by toxic water (the stage's damaging water: hurt by the ground, not by something, while
		// in water) gives the Electric goop too
		on(SMS_EV_PLAYER_DAMAGE, [this](SmsEvent& ev) {
			if (!setting("weapons_from_nozzles", 0) || !playing || !ev.data
			    || ev.size < offsetof(SmsEvDamage, source) + sizeof(SmsObject))
				return;
			const SmsEvDamage& d = *(const SmsEvDamage*)ev.data;
			if (d.underwater || d.source || d.amount <= 0)
				return;
			SmsPlayer m = SmsPlayer();
			m.size      = sizeof m;
			if (api().player->get(&m) && m.valid && m.in_water)
				unlockWeapons(1u << 5, "Electric goop picked up");
		});
		// Yoshi eats a fruit: the Black and Ice goop
		on(SMS_EV_YOSHI_EAT, [this](SmsEvent&) {
			if (setting("weapons_from_nozzles", 0) && playing)
				unlockWeapons((1u << 6) | (1u << 7), "Black and ice goop picked up");
		});
		// a 1-Up gives a weapon not had yet
		on<SmsEvItem>(SMS_EV_ITEM_COLLECTED, [this](SmsEvItem& e) {
			if (!setting("weapons_from_nozzles", 0) || !playing)
				return;
			if (e.kind == SMS_ITEM_BLUE_COIN) // a blue coin: the Portal gun
				unlockWeapons(1u << 8, "Portal gun picked up");
			if (e.kind == SMS_ITEM_ONE_UP) { // a 1-Up: one weapon not had yet, by chance
				int left[kWeaponCount], n = 0;
				for (int w = 1; w < kWeaponCount; w++)
					if (!(unlocked & (1u << w)))
						left[n++] = w;
				if (!n)
					return;
				luck ^= luck << 13, luck ^= luck >> 17, luck ^= luck << 5;
				luck += (uint32_t)(core().time() * 1000.0);
				const int w = left[luck % (uint32_t)n];
				static char text[48];
				snprintf(text, sizeof text, "%s picked up", kWeaponNames[w]);
				unlockWeapons(1u << w, text);
			}
		});
		on<SmsEvTick>(SMS_EV_TICK, [this](SmsEvTick& t) {
			if (!ownShots())
				return;
			const bool fireNow = canFire();
			const float dt = t.dt * 30.0f; // 30ths of a second
			eng.time += t.dt;
			magnet.tick(eng.time, t.dt, [this](int pl, shots::V* at) -> bool {
				For f(*this, pl);
				SmsPlayer m = SmsPlayer();
				m.size      = sizeof m;
				if (!api().player->get(&m) || !m.valid)
					return false;
				*at = shots::V(m.position);
				return true;
			});
			for (int w = 1; w < shots::WEAPONS; w++)
				eng.setStats(w, shotSettings(w));
			eng.followStraight(dt);
			others.tick(eng, gp); // other mods' own enemies in the shots' way
			// the water through the portals: FLUDD's, the goop's, the guns' shots and the bazooka's
			if (setting("portal_npcs", 1) || setting("portal_items", 1)) // characters, walking enemies, items too
				pg.passActors(eng.time, setting("portal_npcs", 1) != 0, setting("portal_items", 1) != 0);
			pg.passDrops([this](uint32_t tag, const shots::V& at, const shots::V& v) { eng.portalWarped(tag, at, v); });
			eng.followShoves(dt);
			eng.popTick();
			chainsaw.defeats = eng.brutal || setting("weapons_defeat", 1) != 0;
			chainsaw.need    = (float)setting("chainsaw_time", 4) / 10.0f;
			chainsaw.lies    = (float)setting("chainsaw_halves", 5);
			chainsaw.volume  = (float)setting("chainsaw_volume", 100) / 100.0f;
			fists.on         = setting("melee", 1) != 0;
			fists.byButton   = setting("melee_y", 1) != 0;
			fists.like64     = setting("melee_64", 1) != 0;
			fists.toDefeat   = setting("melee_defeat", 1);
			fists.push       = (float)setting("melee_push", 100) / 100.0f;
			chainsaw.halves(t.dt);
			fists.flyingTick();
			eng.chompTick();
			{
				For f(*this, 0); // (rocket jumps: player 1's)
				eng.rocketTick(dt, weaponNow() == W_BAZOOKA && muteKeysHeld());
			}
			const float distance = farNow();
			if (distance != viewFar && SHOTS_HAS(api().game, SmsGameApi, set_view_distance)) {
				api().game->set_view_distance(distance);
				viewFar = distance;
			}
			for (int pl = 0; pl < players(); pl++) {
				For f(*this, pl);
				const int w = weaponNow();
				const SmsHeldFluddState s = state();
				if (shotWeapon(w))
					eng.setStats(w, shotSettings(w)); // (this player's view: first or third person's numbers)
				turnGun(pl, w);
				faceLock(pl, w, P().rHeld && fireNow);
				eng.playerTurn(pl, shotWeapon(w) ? w : 0, P().rHeld && fireNow, s.first_person && s.held,
				               eng.cur(w), eng.curSettings(w));
				chainsaw.tick(pl, w == W_CHAINSAW && fireNow, w == W_CHAINSAW && P().rHeld && fireNow, t.dt);
				fists.tick(pl);
				showGun(pl, w, t.dt);
				drawModels(pl, w, s);
				if (isGoop(w) && P().rHeld && fireNow && autoAim.strength)
					steerGoop(pl, w, s);
				if (w == W_PORTAL && P().rHeld && !P().rWas && fireNow) // the Portal gun: R (RT) blue, L (LT) orange
					firePortal(pl, s, 0);
				else if (w == W_PORTAL && P().lHeld && !P().lWas && fireNow)
					firePortal(pl, s, 1);
				P().lWas = P().lHeld && w == W_PORTAL;
				if (w == W_PORTAL && pl == 0 && fireNow) { // left click blue, right click orange
					if (mouseLeft > 0 && api().input->key_pressed(mouseLeft))
						firePortal(pl, s, 0);
					else if (mouseRight > 0 && api().input->key_pressed(mouseRight))
						firePortal(pl, s, 1);
				}
				P().rWas = P().rHeld && w == W_PORTAL;
				{ // black goop's speed through the portals too
					goop::Goop::Player& gl = gp.players[pl];
					pg.haveGlide = gl.gliding;
					pg.firstPerson = firstPerson();
					pg.entry = (float)setting("portal_entry", 200) / 100.0f;
					pg.glideVX = gl.glideX / gp.lastDt, pg.glideVZ = gl.glideZ / gp.lastDt;
					pg.warp(pl, eng.time);
					pg.haveGlide = false;
					if (pg.warped && pl == 0)
						eng.rocketPortal(pg.outVel); // a rocket jump's flight on out of it
					if (pg.warped && gl.gliding) { // glides on out of the other one
						gl.glideX = pg.outVel.x * gp.lastDt, gl.glideZ = pg.outVel.z * gp.lastDt;
						gl.prevX = pg.outPos.x, gl.prevZ = pg.outPos.z, gl.havePrev = true;
						if (pg.outVel.x * pg.outVel.x + pg.outVel.z * pg.outVel.z < 25.0f)
							gl.gliding = false; // straight up out of a floor: the game's own jump
					}
				}
			}
			autoAim.strength = setting("auto_aim", 0), autoAim.turnMario = marioTurns();
			eng.hitEffect    = setting("hit_effect", 3);
			eng.normalDefeat = setting("normal_defeat", 0) ? (float)setting("normal_defeat_time", 4) / 10.0f : 0.0f;
			eng.looksTick(dt);
			eng.looksDraw();
			pg.tick(eng.time, t.dt);
			pg.draw(eng.time);
			if (boxAsked) {
				boxAsked = false;
				box.spawn();
			}
			box.tick(t.dt, eng.time, pg);
			box.draw();
			if (ownGoop()) {
				goopSettings();
				int kinds[2]  = {0, 0};
				bool held[2]  = {false, false};
				for (int pl = 0; pl < players() && pl < 2; pl++) {
					For f(*this, pl);
					const int w = weaponNow();
					kinds[pl]   = isGoop(w) ? w : 0;
					gp.portalGun[pl] = w == W_PORTAL && setting("portal_gun_look", 1);
					held[pl]    = state().first_person && state().held;
				}
				gp.tick(dt, kinds, held);
			}
		});
		on<SmsEvPlayerStatus>(SMS_EV_PLAYER_STATUS, [this](SmsEvPlayerStatus& e) {
			fists.statusAsked(e.to);
		}, SMS_PRIORITY_MONITOR);
		// a player's FLUDD about to spray while a weapon of this mod's fires: none of its own stream
		on<SmsEvWaterEmit>(SMS_EV_WATER_EMIT, [this](SmsEvWaterEmit& e) -> int {
			if (!ownShots() || e.player < 0 || e.player >= players())
				return SMS_CONTINUE;
			For f(*this, e.player);
			const int w = weaponNow();
			if (ownGoop()) // a goop weapon: FLUDD's own stream made goop (none: its water)
				gp.onEmit(e, isGoop(w) && !shotWeapon(w) ? w : 0);
			return shotWeapon(w) || w == W_PORTAL || w == W_CHAINSAW ? SMS_CANCEL : SMS_CONTINUE;
		});
		// a drop landing: goop leaves goop, water washes it (the SMG's shot a good splash, the
		// bazooka's none with the rocket jump keys held)
		on<SmsEvWaterLand>(SMS_EV_WATER_LAND, [this](SmsEvWaterLand& e) -> int {
			if (!ownGoop())
				return SMS_CONTINUE;
			int wash = 1;
			if ((e.tag & 0xFF000000u) == 0x5A000000u) {
				const int weapon = (int)((e.tag >> 20) & 7);
				if (weapon == shots::SMG)
					wash = 2;
				if (weapon == shots::BAZOOKA && muteKeysHeld())
					wash = 0;
				if (weapon == shots::PIECES)
					wash = 0;
			}
			return gp.onLand(e, wash);
		});
		// each view as its scene is drawn: the goop there
		on<SmsEvDrawScene>(SMS_EV_DRAW_SCENE, [this](SmsEvDrawScene& e) {
			if (e.view >= 0 && e.view < 2) { // the view as drawn (the zoomed sight is put in its middle)
				View& v = views[e.view];
				v.eye[0] = e.eye.x, v.eye[1] = e.eye.y, v.eye[2] = e.eye.z;
				for (int c = 0; c < 3; c++)
					v.right[c] = e.view_mtx[0][c], v.up[c] = e.view_mtx[1][c], v.ahead[c] = -e.view_mtx[2][c];
				v.known = true;
			}
			if (ownGoop())
				gp.draw(e);
			eng.drawGunsScene(e); // Brutal Mario's bullets and rockets: their tracers, fire and smoke
		});
		on<SmsEvHit>(SMS_EV_OBJECT_HIT, [this](SmsEvHit& e) -> int {
			if (ownGoop() && gp.onHit(e) == SMS_CANCEL)
				return SMS_CANCEL;
			return ownShots() ? eng.onHit(e) : SMS_CONTINUE;
		});
		on<SmsEvHitDone>(SMS_EV_OBJECT_HIT_DONE, [this](SmsEvHitDone& e) {
			if (ownShots())
				eng.onHitDone(e);
			if (ownGoop())
				gp.onHitDone(e);
		});

		on<SmsEvCamera>(SMS_EV_CAMERA, [this](SmsEvCamera& c) {
			cur = playerNow(); // each player's camera (co-op: the game runs as them)
			camWay[cur & 1] = (shots::V(c.target) - shots::V(c.position)).unit();
			camAt[cur & 1]  = core().time();
			update();
			cur = 0;
			// the shoulder aim: single player, third person, while playing
			const double now = core().time();
			float dt = (float)(now - lastCamera);
			lastCamera = now;
			dt = dt > 0.1f ? 0.1f : dt < 0.0f ? 0.0f : dt;
			const bool can = setting("shoulder_aim", 1) && players() == 1 && !firstPerson() && playing && canFire() && !holding();
			shoulder.invert = setting("shoulder_aim_invert", 3);
			shoulder.fov    = (float)setting("shoulder_aim_fov", 50);
			shoulder.straight = shotWeapon(chosen());
			shoulder.crossX = setting("shoulder_aim_crosshair_x", -3) / 100.0f;
			shoulder.camera(c, can, setting("shoulder_aim_speed", 100) / 100.0f, dt);
			eng.aimOn    = shoulder.active;
			eng.aimPoint = shoulder.point;
			eng.aimWay   = shoulder.ray;
		});

		// each view as the game draws it, before its HUD: that player's scope there (under the HUD)
		on<SmsEvDrawUnder>(SMS_EV_DRAW_UNDER_HUD, [this](SmsEvDrawUnder& d) {
			underAt = core().time();
			if (d.player >= 0 && d.player < players()) {
				scopeIn(d.player, 0.0f, 0.0f, d.canvas_w, d.canvas_h);
			}
		});
		on<SmsEvDraw>(SMS_EV_DRAW, [this](SmsEvDraw& d) {
			if (core().time() < exportUntil) { // anywhere: the title screen too
				const float ew = draw().text_width(14, exportText) + 20;
				SmsRect er;
				if (draw().hud_slot(handle(), SMS_ANCHOR_TOP, ew, 26, &er)) {
					draw().rect(er.x, er.y, er.w, er.h, SMS_RGBA(0, 0, 0, 200));
					draw().text(er.x + 10, er.y + 6, 14, SMS_RGB(255, 255, 255), SMS_TEXT_SHADOW, exportText);
				}
			}
			if (d.mode != SMS_MODE_STAGE)
				return;
			drawScope(); // (co-op: each player's in their half)
			drawPortalSign(d);
			shoulder.drawCrosshair(draw(), setting("shoulder_aim_crosshair_color", 8));
			if (core().time() > toastUntil)
				return;
			char text[64];
			snprintf(text, sizeof text, "%s%s", players() < 2 || toastAll ? "" : toastPlayer ? "Player 2 " : "Player 1 ", toastText);
			const float w = draw().text_width(14, text) + 20;
			SmsRect r;
			if (!draw().hud_slot(handle(), SMS_ANCHOR_TOP, w, 26, &r))
				return;
			draw().rect(r.x, r.y, r.w, r.h, SMS_RGBA(0, 0, 0, 170));
			draw().text(r.x + 10, r.y + 6, 14, SMS_RGB(255, 255, 255), SMS_TEXT_SHADOW, text);
		});

#ifdef FW_TEST_BUILD
		info("loaded (test build " __DATE__ " " __TIME__ ")");
#else
		info("loaded");
#endif
		return 0;
	}

	// Auto aim ("auto_aim") for the selected player: the enemy near where he aims, and where to shoot at it
	autoaim::AutoAim autoAim;
	bool autoAimAt(int pl, int weapon, const shots::V& eye, shots::V f, bool crosshair, float reach, SmsObject* enemy, shots::V* at)
	{
		if (!autoAim.strength)
			return false;
		float zoom = 1.0f;
		if (crosshair && ps[pl & 1].zoomed) { // zoomed in: as far on the screen, so less far round
			const SmsHeldFluddState s = state();
			if (s.zoom_fovy > 1.0f)
				zoom = fminf(1.0f, fmaxf(0.25f, s.zoom_fovy / 60.0f));
		}
		if (!crosshair) { // no crosshair: the one he is turned to (faceLock, just before)
			const autoaim::AutoAim::Lock& k = autoAim.locks[pl & 1];
			*enemy = k.enemy, *at = k.at;
			return k.any;
		}
		const autoaim::Found a = autoAim.find(pl, weapon, eye, f, reach, crosshair, zoom);
		if (!a.any || a.on)
			return false;
		*enemy = a.enemy, *at = a.at;
		return true;
	}

	// The pack's gun (third person, the packs on): turned to where the camera looks, every way round, up and down. The
	// camera looks a little down at Mario as it follows him: that is level for the gun, and further down or up is as the
	// camera has it. An enemy auto aim is on, or a shot just went to, comes before it.
	shots::V camWay[2];
	double camAt[2] = {-10, -10}, gunHeld[2] = {-10, -10};
	struct Gun {
		bool on = false; // shown turned
		shots::V way;    // shown now (the world)
	};
	Gun guns[2];
	static shots::V gunWayOf(const shots::V& cam)
	{
		const float k = 57.29578f, flat = sqrtf(cam.x * cam.x + cam.z * cam.z);
		const float down = -atan2f(cam.y, fmaxf(flat, 1e-4f)) * k; // degrees
		const float p    = down > 45.0f ? -down : down > 12.0f ? -(down - 12.0f) * (45.0f / 33.0f) : down < 2.0f ? 2.0f - down : 0.0f;
		const float yaw  = atan2f(cam.x, cam.z), c = cosf(p / k);
		return shots::V(sinf(yaw) * c, sinf(p / k), cosf(yaw) * c);
	}
	// "auto_turning": what turns by itself in third person
	enum { TURN_OFF = 0, TURN_LEVEL, TURN_SHOOTING, TURN_WEAPON, TURN_MARIO, TURN_WEAPON_MARIO, TURN_ALL_CAMERA };
	int turning() const { return setting("auto_turning", TURN_OFF); }
	bool marioTurns() const { return turning() >= TURN_MARIO; }
	void turnGun(int pl, int w)
	{
		pl &= 1;
		const int how = turning();
		if (P().rHeld)
			gunHeld[pl] = core().time();
		const bool turns = how != TURN_OFF && how != TURN_MARIO && (how != TURN_SHOOTING || core().time() - gunHeld[pl] < 0.6);
		eng.gunWay[pl].on = shotWeapon(w) && !firstPerson() && turns && setting("third_person_models", 1)
		                    && camWay[pl].len() > 0.5f && core().time() - camAt[pl] < 0.5;
		if (eng.gunWay[pl].on)
			eng.gunWay[pl].way = gunWayOf(how == TURN_LEVEL ? shots::V(camWay[pl].x, -0.1f * sqrtf(camWay[pl].x * camWay[pl].x + camWay[pl].z * camWay[pl].z), camWay[pl].z).unit() : camWay[pl]); // (left and right: always level)
	}
	void showGun(int pl, int w, float dt) // after this tick's shot
	{
		pl &= 1;
		Gun& g = guns[pl];
		if (!eng.gunWay[pl].on) {
			g.on = false;
			return;
		}
		shots::V want = eng.gunWay[pl].way;
		const shots::Engine::Player& ep = eng.players[pl];
		const autoaim::AutoAim::Lock& k = autoAim.locks[pl];
		if (pl == 0 && eng.aimOn) // the shoulder aim: to its crosshair
			want = eng.aimWay.unit();
		else if (P().rHeld && ep.shotWeapon == w && eng.time - ep.shotAt < eng.cur(w).every + 0.15 && (k.any || ep.shotWay.dot(want) > 0.7f))
			want = ep.shotWay;
		if (!g.on)
			g.on = true, g.way = want;
		// turned round level and up or down apart, so it never goes over the top
		const float s    = 1.0f - expf(-20.0f * dt);
		const float yaw  = atan2f(g.way.x, g.way.z), up = asinf(fmaxf(-1.0f, fminf(1.0f, g.way.y)));
		const float yaw2 = yaw + remainderf(atan2f(want.x, want.z) - yaw, 6.2831853f) * s, up2 = up + (asinf(fmaxf(-1.0f, fminf(1.0f, want.y))) - up) * s;
		g.way = shots::V(sinf(yaw2) * cosf(up2), sinf(up2), cosf(yaw2) * cosf(up2));
	}
	// that way in the pack's level frame (x right, y ahead, z up): how far round and up (radians)
	void gunTurn(int pl, const float L[3][4], float* round, float* up) const
	{
		*round = *up = 0.0f;
		const Gun& g = guns[pl & 1];
		if (!g.on)
			return;
		const float x = L[0][0] * g.way.x + L[1][0] * g.way.y + L[2][0] * g.way.z, y = L[0][1] * g.way.x + L[1][1] * g.way.y + L[2][1] * g.way.z,
		            z = L[0][2] * g.way.x + L[1][2] * g.way.y + L[2][2] * g.way.z;
		*round = atan2f(-x, y), *up = atan2f(z, sqrtf(x * x + y * y));
	}

	// Third person without the shoulder aim, R held: the enemy to shoot at round him, and he is turned to it (he still walks
	// where the stick says)
	struct Turned {
		bool on = false;
		float yaw = 0, start = 0; // start: the way he faced as he was first turned
		double last = -10;
	};
	Turned turned[2];
	void faceLock(int pl, int w, bool firing)
	{
		Turned& t = turned[pl & 1];
		autoaim::AutoAim::Lock& k = autoAim.locks[pl & 1];
		const bool canTurn  = SHOTS_HAS(api().player, SmsPlayerApi, set_aim);
		const bool shoulder_ = pl == 0 && eng.aimOn;
		SmsPlayer m = SmsPlayer();
		m.size      = sizeof m;
		// Mario too to where the camera looks, while he shoots (an enemy auto aim is on comes first)
		const bool toCamera = turning() == TURN_ALL_CAMERA && camWay[pl & 1].len() > 0.5f && core().time() - camAt[pl & 1] < 0.5;
		if (firing && (autoAim.strength || toCamera) && !firstPerson() && !shoulder_ && (isGoop(w) || shotWeapon(w)) && !(w == W_BAZOOKA && thirdRocketDown())
		    && api().player->get(&m) && m.valid) {
			autoaim::AutoAim::Ways ways;
			ways.face = t.on ? (autoAim.ahead() ? t.start : t.yaw) : m.yaw, ways.cam = 0, ways.haveCam = false;
			SmsCamera c = SmsCamera();
			c.size = sizeof c;
			if (eng.gunWay[pl & 1].on) { // (his gun points where the camera looks)
				ways.cam = autoaim::AutoAim::yawOf(eng.gunWay[pl & 1].way), ways.haveCam = true;
				if (autoAim.ahead())
					ways.face = ways.cam;
			} else if (players() == 1 && !autoAim.ahead() && api().camera && api().camera->get && api().camera->get(&c) && c.valid)
				ways.cam = autoaim::AutoAim::yawOf(shots::V(c.target) - shots::V(c.position)), ways.haveCam = true;
			if (toCamera && autoAim.ahead())
				ways.face = autoaim::AutoAim::yawOf(camWay[pl & 1]);
			autoAim.limited   = !(autoAim.turnMario && canTurn) && !eng.gunWay[pl & 1].on;
			autoAim.limitFace = m.yaw;
			const shots::V eye(m.position.x, m.position.y + 100.0f, m.position.z);
			float reach = w == W_RIFLE ? 4000.0f : isGoop(w) ? 1300.0f : 3000.0f;
			if (w == W_SMG || w == W_SHOTGUN)
				reach = fminf(reach, shots::kSmgReach * fmaxf(0.05f, eng.curSettings(w).range));
			if (autoAim.around(pl, w, eye, ways, reach).any || toCamera)
				t.last = eng.time;
			// (diving and sliding on his belly: his own way, as the shoulder aim has it)
			if ((k.any || toCamera) && canTurn && autoAim.turnMario && !(m.status & 0x800000u) && m.status != 0x891u) {
				const shots::V to = k.any ? k.at - eye : gunWayOf(camWay[pl & 1]) * 1000.0f;
				const float flat  = sqrtf(to.x * to.x + to.z * to.z), want = autoaim::AutoAim::yawOf(to);
				if (!t.on)
					t.yaw = t.start = m.yaw;
				t.yaw += fmaxf(-40.0f, fminf(40.0f, remainderf(want - t.yaw, 360.0f))); // (quickly, not in one jump)
				const bool back = m.status == 0x444u || m.status == 0x4000445u || m.status == 0x887u || m.status == 0x4000473u; // (aim.h)
				const float tilt = fmaxf(-50.0f, fminf(60.0f, atan2f(to.y, fmaxf(flat, 30.0f)) * 57.29578f));
				api().player->set_aim(1, t.yaw + (back ? 180.0f : 0.0f), tilt);
				t.on = true;
				return;
			}
		} else
			k = autoaim::AutoAim::Lock();
		if (t.on && ((!k.any && !toCamera) || !autoAim.turnMario || !firing || eng.time - t.last > 0.3)) {
			if (canTurn && !shoulder_) // (the shoulder aim turns him now)
				api().player->set_aim(0, 0.0f, 0.0f);
			t.on = false;
		}
	}

	// A goop weapon's stream: its drops as they leave the nozzle sent to that enemy (found 10 times a second)
	struct GoopAim {
		bool any = false;
		shots::V at;
		double next = 0;
	};
	GoopAim goopAim[2];
	void steerGoop(int pl, int w, const SmsHeldFluddState& s)
	{
		GoopAim& g = goopAim[pl & 1];
		SmsWaterDrop nozzle = SmsWaterDrop();
		nozzle.size         = sizeof nozzle;
		if (!ownGoop() || !api().water->nozzle_drop(pl, &nozzle))
			return;
		if (eng.time >= g.next || g.next > eng.time + 1.0) {
			g.next = eng.time + 0.1;
			const SmsHeldFluddApi* h = heldFluddApi(api());
			shots::V eye, f;
			SmsVec3 se, sf;
			SmsObject o;
			const bool inView = s.first_person && s.held && HELD_HAS(h, aim) && h->aim && h->aim(&se, &sf);
			if (inView)
				eye = shots::V(se), f = shots::V(sf).unit();
			g.any = (inView || eng.thirdView(shots::SMG, &eye, &f)) && autoAimAt(pl, w, eye, f, inView || (eng.aimOn && pl == 0), 1300.0f, &o, &g.at);
		}
		if (!g.any)
			return;
		const shots::V from(nozzle.position);
		const int n = api().water->count();
		for (int i = 0; i < n; i++) {
			SmsWaterDrop d = SmsWaterDrop();
			d.size         = sizeof d;
			if (!api().water->get(i, &d) || d.landed || goop::kindOfTag(d.tag) != w || (int)((d.tag >> 23) & 1) != (pl & 1))
				continue;
			const shots::V p(d.position);
			const float fast = shots::V(d.velocity).len();
			if (fast < 1.0f || (p - from).len() > fast * 2.2f + 60.0f)
				continue; // (on its way already)
			const shots::V to = g.at - p;
			const float flat  = sqrtf(to.x * to.x + to.z * to.z);
			if (to.len() < 40.0f)
				continue;
			// a little higher the further it is, as water drops on the way (as the shoulder aim has it)
			const float up = atan2f(to.y, fmaxf(flat, 1.0f)) + fminf(9.0f, flat < 250.0f ? 0.0f : (flat - 250.0f) * 0.006f) * (3.14159265f / 180.0f);
			const float k  = flat > 1.0f ? cosf(up) / flat : 0.0f;
			d.velocity = (shots::V(to.x * k + 0.03f * (eng.random01() - 0.5f), sinf(up) + 0.03f * (eng.random01() - 0.5f), to.z * k + 0.03f * (eng.random01() - 0.5f)).unit() * fast).s();
			api().water->set(i, &d);
		}
	}

	// The Portal gun's shot for the selected player: from FLUDD's nozzle, aimed where the view's aim is
	// (first person), the shoulder aim's crosshair, or the middle of the screen (third person)
	void firePortal(int pl, const SmsHeldFluddState& s, int color)
	{
		SmsPlayer m = SmsPlayer();
		m.size      = sizeof m;
		if (!api().player->get(&m) || !m.valid)
			return;
		shots::V eye(m.position.x, m.position.y + 100.0f, m.position.z), f;
		const float a = m.yaw * (3.14159265f / 180.0f);
		f = shots::V(sinf(a), 0.0f, cosf(a));
		const SmsHeldFluddApi* h = heldFluddApi(api());
		SmsVec3 se, sf;
		SmsCamera c = SmsCamera();
		c.size = sizeof c;
		if (s.first_person && s.held && HELD_HAS(h, aim) && h->aim && h->aim(&se, &sf))
			eye = shots::V(se), f = shots::V(sf).unit();
		else if (pl == 0 && eng.aimOn) { // the shoulder aim
			eye = shots::V(m.position.x, m.position.y + 110.0f, m.position.z);
			const shots::V to = eng.aimPoint - eye;
			f = to.len() > 200.0f ? to.unit() : eng.aimWay;
		} else if (pl == 0 && api().camera && api().camera->get && api().camera->get(&c) && c.valid) {
			// the middle of the screen: what the camera's middle line meets beyond him
			const shots::V cp(c.position), d = (shots::V(c.target) - cp).unit();
			if (d.len() > 0.5f) {
				const float past = (shots::V(m.position) - cp).dot(d) + 60.0f;
				shots::V hit;
				const shots::V start = cp + d * (past > 0.0f ? past : 0.0f);
				if (pg.ray(start, start + d * portals::kReach, &hit))
					f = (hit - eye).unit();
				else
					f = d;
			}
		}
		SmsWaterDrop dr = SmsWaterDrop();
		dr.size = sizeof dr;
		const shots::V muzzle = api().water && api().water->nozzle_drop(pl, &dr) ? shots::V(dr.position) : eye;
		pg.fire(pl, muzzle, eye, f, eng.time, color);
	}

	// The Portal gun's sign in the middle of the screen: blue on the left, orange on the right, full when
	// that portal is open, the next one's brighter
	void drawPortalSign(const SmsEvDraw& d)
	{
		bool any = false;
		int nextOf = 0;
		for (int pl = 0; pl < players() && !any; pl++) {
			For f(*this, pl);
			if (weaponNow() == W_PORTAL)
				any = true, nextOf = pg.nextColor[pl];
		}
		if (!any || !canFire())
			return;
		const float cx = d.canvas_w * 0.5f, cy = d.canvas_h * 0.5f, r = 15.0f;
		for (int i = 0; i < 2; i++) {
			const int* rgb = portals::kRim[i];
			const int alpha = nextOf == i ? 255 : 150;
			const SmsColor col = SMS_RGBA(rgb[0], rgb[1], rgb[2], alpha);
			const float th = pg.portal[i].on ? 4.0f : 2.0f;
			for (int k = 0; k < 8; k++) { // a half ring: the left one blue, the right one orange
				const float a0 = (i ? -1.2f : 1.94f) + k * 0.3f, a1 = a0 + 0.3f;
				draw().line(cx + cosf(a0) * r, cy - sinf(a0) * r, cx + cosf(a1) * r, cy - sinf(a1) * r, th, col);
			}
		}
	}

	// A player's controller as read (`s`): R the weapon's while one can fire (kept from the game)
	void padRead(SmsPadStatus& s)
	{
		bool& rHeld = P().rHeld;
		// the Portal gun's L (LT): its orange portal, not the game's L (R, RT, its blue one)
		P().lHeld = false;
		if (weaponNow() == W_PORTAL && canFire()) {
			P().lHeld = (s.buttons & SMS_PAD_L) || s.trigger_l >= 60;
			s.buttons &= (uint16_t)~SMS_PAD_L;
			s.trigger_l = 0;
		}
		// the Portal gun's clicks (player 1's: the keyboard and mouse): not a jump (A) or a dive (B) as well
		if (cur == 0 && weaponNow() == W_PORTAL && canFire()) {
			if (mouseLeft > 0 && api().input->key_down(mouseLeft))
				s.buttons &= (uint16_t)~SMS_PAD_A;
			if (mouseRight > 0 && api().input->key_down(mouseRight))
				s.buttons &= (uint16_t)~SMS_PAD_B;
		}
		// the right mouse button zooming the Rifle or the Submachine gun: not a dive (B) as well
		if (aimHeld())
			s.buttons &= (uint16_t)~SMS_PAD_B;
		{
			rHeld           = (s.buttons & SMS_PAD_R) || s.trigger_r >= 60;
			if (onCoaster && s.trigger_r >= 60)
				s.buttons |= SMS_PAD_R; // on the roller coaster, R pressed part way (a soft R, a mouse button) fires its rocket too
			if (weaponNow() == 0 || isGoop(weaponNow()))
				return; // (a goop weapon: FLUDD's own stream, R the game's)
			// R left to the game as FLUDD's own: with the tank empty (its click), and in water with
			// it not full (it fills up as R is held, as ever); the weapon does not fire then
			SmsPlayer pl = SmsPlayer();
			pl.size = sizeof pl;
			if (weaponNow() != W_PORTAL && weaponNow() != W_CHAINSAW && player().get(&pl) && pl.has_fludd && !pl.on_yoshi // (the Portal gun and the Chainsaw need no water)
			    && (pl.water <= 0 || (pl.in_water && pl.water < pl.max_water))) {
				rHeld = false;
				return;
			}
			s.buttons &= (uint16_t)~SMS_PAD_R;
			s.trigger_r = 0;
		}
	}
};

SMS_MOD_CLASS(FluddWeapons)
