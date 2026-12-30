/* phone_test.c -- real tests for phone.h (BIG_O engine merge, phase 6), a faithful, verbatim port
 * of BIG_O's own real bigo_phone_test.c. Build and run:
 *   gcc -Wall -Wextra -O2 -o /tmp/phone_test packages/common/phone_test.c && /tmp/phone_test
 */
#include <stdio.h>
#include "phone.h"
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
static void go(Phone *p, int app) { p->open = 1; p->app = -1; p->home_cursor = app; phone_input(p, BP_SELECT, 0); }
int main(void) {
    Phone p; phone_init(&p);
    CHECK(!p.open); CHECK(phone_input(&p, BP_SELECT, 9).kind == BP_FX_NONE);   /* closed phone ignores input */
    phone_toggle(&p); CHECK(p.open && p.app == -1);
    /* every app has a home-grid name (a NULL here crashed the client in draw_string) */
    for (int a = 0; a < BP_APP_COUNT; a++) CHECK(BP_APP_NAMES[a] != NULL && BP_APP_NAMES[a][0] != '\0');
    /* home grid navigation + every app reachable */
    for (int a = 0; a < BP_APP_COUNT; a++) { go(&p, a); CHECK(p.app == a); phone_input(&p, BP_BACK, 0); CHECK(p.app == -1); }
    phone_input(&p, BP_BACK, 0); CHECK(!p.open);
    /* anti-spam: 3rd message in 30s is queued, then released as a batched summary */
    phone_init(&p);
    phone_notify(&p, 1, 1000); phone_notify(&p, 1, 2000); phone_notify(&p, 1, 3000); phone_notify(&p, 1, 4000);
    CHECK(p.banner_id == 1 && p.queue_len == 2 && p.message_count == 4 && p.unread == 4);
    phone_tick(&p, 7500); CHECK(p.banner_id == 0);            /* banner expired, window still full */
    phone_tick(&p, 32500); CHECK(p.banner_id == 1 && p.banner_batched == 2 && p.queue_len == 0);
    /* messages app clears unread */
    go(&p, BP_APP_MESSAGES); CHECK(p.unread == 0);
    /* contacts: preset reply advances trust, capped at documented */
    phone_init(&p); go(&p, BP_APP_CONTACTS);
    for (int i = 0; i < 6; i++) phone_input(&p, BP_SELECT, 0);
    CHECK(p.trust[0] == 3 && p.replied[0] == 1);
    phone_input(&p, BP_RIGHT, 0); phone_input(&p, BP_SELECT, 0); CHECK(p.replied[0] == 2);
    /* ORB app: SELECT asks the host to open the Architect's Orb */
    phone_init(&p); go(&p, BP_APP_ORB); CHECK(phone_input(&p, BP_SELECT, 0).kind == BP_FX_OPEN_ORB);
    /* map pin toggles; camera counts photos and emits fx */
    go(&p, BP_APP_MAP); phone_input(&p, BP_DOWN, 0); phone_input(&p, BP_SELECT, 0); CHECK(p.zone_pinned == 1);
    phone_input(&p, BP_SELECT, 0); CHECK(p.zone_pinned == -1);
    go(&p, BP_APP_CAMERA); BpEffect fx = phone_input(&p, BP_SELECT, 0); CHECK(fx.kind == BP_FX_TAKE_PHOTO && p.photos == 1);
    /* skills: needs an unspent point, effect carries the ability row */
    go(&p, BP_APP_SKILLS); phone_input(&p, BP_DOWN, 1); phone_input(&p, BP_DOWN, 1);
    fx = phone_input(&p, BP_SELECT, 0); CHECK(fx.kind == BP_FX_NONE);
    fx = phone_input(&p, BP_SELECT, 1); CHECK(fx.kind == BP_FX_ALLOCATE_TALENT && fx.arg == 2);
    /* loadout: only owned weapons (knife always) */
    go(&p, BP_APP_LOADOUT); fx = phone_input(&p, BP_SELECT, 0); CHECK(fx.kind == BP_FX_WEAPON_SWITCH && fx.arg == 0);
    phone_input(&p, BP_DOWN, 0); fx = phone_input(&p, BP_SELECT, 0); CHECK(fx.kind == BP_FX_NONE);
    p.weapons_owned |= 2; fx = phone_input(&p, BP_SELECT, 0); CHECK(fx.kind == BP_FX_WEAPON_SWITCH && fx.arg == 1);
    /* wardrobe */
    go(&p, BP_APP_WARDROBE); phone_input(&p, BP_DOWN, 0); phone_input(&p, BP_SELECT, 0); CHECK(p.costume == 1);
    { Phone w; phone_init(&w); CHECK(w.costume == 0 && bp_costume_role(0) == 0 && bp_costume_role(1) == 0 && bp_costume_role(4) == 3 && bp_costume_role(99) == 0); go(&w, BP_APP_WARDROBE); CHECK(bp_rows(&w) == BP_COSTUMES);
      for (int i = 0; i < BP_COSTUMES; i++) CHECK(BP_COSTUME_NAMES[i] && BP_COSTUME_NAMES[i][0]); for (int i = 1; i < BP_COSTUMES; i++) phone_input(&w, BP_DOWN, 0); phone_input(&w, BP_SELECT, 0); CHECK(w.costume == BP_COSTUMES - 1); CHECK(phone_input(&w, BP_SELECT, 0).kind == BP_FX_NONE); }
    /* cargo: the BIG_O basic food system's own real "use" half -- eating removes the item, shifts
       the rest down, and hands back a real heal effect derived from food_items.h */
    phone_init(&p); CHECK(phone_cargo_add(&p, FOOD_CHERRY) && phone_cargo_add(&p, FOOD_KEY) && p.cargo_count == 2);
    go(&p, BP_APP_CARGO); fx = phone_input(&p, BP_SELECT, 0);
    CHECK(fx.kind == BP_FX_EAT_FOOD && fx.arg == food_item_heal(FOOD_CHERRY) && p.cargo_count == 1 && p.cargo[0] == FOOD_KEY);
    fx = phone_input(&p, BP_SELECT, 0);
    CHECK(fx.kind == BP_FX_EAT_FOOD && fx.arg == food_item_heal(FOOD_KEY) && p.cargo_count == 0);
    fx = phone_input(&p, BP_SELECT, 0); CHECK(fx.kind == BP_FX_NONE);   /* empty cargo, nothing to eat */
    { Phone full; phone_init(&full); for (int i = 0; i < BP_INV_SLOTS; i++) CHECK(phone_cargo_add(&full, FOOD_APPLE));
      CHECK(!phone_cargo_add(&full, FOOD_APPLE) && full.cargo_count == BP_INV_SLOTS); }   /* real, honest cap */
    /* what is not food (STORY's shell): first in the list, looked at and not eaten, and the food under it is still the food you point at */
    { Phone k; int item = BP_KEY_BLACK_SHELL; phone_init(&k); phone_cargo_add(&k, FOOD_CHERRY); phone_cargo_add(&k, FOOD_APPLE); phone_key_items(&k, &item, 1); go(&k, BP_APP_CARGO); CHECK(bp_rows(&k) == 3);
      fx = phone_input(&k, BP_SELECT, 0); CHECK(fx.kind == BP_FX_NONE && k.key_count == 1 && k.cargo_count == 2 && k.detail == 1);
      phone_input(&k, BP_DOWN, 0); CHECK(k.cursor == 1 && !k.detail); phone_input(&k, BP_DOWN, 0); fx = phone_input(&k, BP_SELECT, 0); CHECK(fx.kind == BP_FX_EAT_FOOD && k.cargo_count == 1 && k.cargo[0] == FOOD_CHERRY && k.cursor == 1);
      phone_key_items(&k, &item, 0); CHECK(!k.key_count && k.cursor == 0 && bp_rows(&k) == 1); item = 99; phone_key_items(&k, &item, 1); CHECK(!k.key_count); }
    /* lab: splice needs a sample; consumes exactly one; base/trait choice recorded */
    go(&p, BP_APP_LAB); phone_input(&p, BP_DOWN, 0); phone_input(&p, BP_DOWN, 0);
    phone_input(&p, BP_SELECT, 0); CHECK(p.clone_count == 0);
    p.samples[0] = 1; phone_input(&p, BP_SELECT, 0); CHECK(p.clone_count == 1 && p.samples[0] == 0 && p.clones[0] == 0);
    phone_input(&p, BP_SELECT, 0); CHECK(p.clone_count == 1);
    p.app = BP_APP_LAB; p.cursor = 0; phone_input(&p, BP_RIGHT, 0); CHECK(p.cursor2 == 1);
    p.cursor = 1; phone_input(&p, BP_RIGHT, 0); CHECK(p.lab_trait == 1);
    p.samples[1] = 1; p.cursor = 2; phone_input(&p, BP_SELECT, 0); CHECK(p.clone_count == 2 && p.clones[1] == 1 && p.clone_traits[1] == 1);
    /* world feed + Thorne unlock + message detail */
    phone_init(&p); CHECK(!p.wf_valid && p.contacts_met == 1);
    int zc[BP_ZONES] = { 12, 4, 0, 2, 0 }; phone_set_world(&p, 450, 1, 1, 2, zc, 75);
    CHECK(p.wf_valid && p.wf_minute == 450 && p.wf_zombies[0] == 12 && p.wf_weather == 2 && p.wf_sight == 75);
    phone_notify(&p, BP_MSG_THORNE_BRIEF, 5000); CHECK(p.contacts_met == 2 && p.unread == 1);
    go(&p, BP_APP_MESSAGES); CHECK(!p.detail);
    phone_input(&p, BP_SELECT, 0); CHECK(p.detail);
    phone_input(&p, BP_BACK, 0); CHECK(!p.detail && p.app == BP_APP_MESSAGES);   /* first back closes the detail */
    phone_input(&p, BP_BACK, 0); CHECK(p.app == -1);
    go(&p, BP_APP_CONTACTS); phone_input(&p, BP_DOWN, 0); phone_input(&p, BP_SELECT, 0); CHECK(p.trust[1] == 1);   /* Thorne replies work */
    /* merged BIG_O apps: GFD terminal, IDUNA device-auth, ARPANET archive, tech tree, costume fx */
    phone_init(&p); go(&p, BP_APP_GFD);
    fx = phone_input(&p, BP_SELECT, 0); CHECK(fx.kind == BP_FX_NONE);   /* nothing typed */
    { const char *t = "hi"; for (; *t; t++) phone_term_char(&p, *t); phone_term_char(&p, '\n'); }
    CHECK(p.term_input_len == 2);
    fx = phone_input(&p, BP_SELECT, 0); CHECK(fx.kind == BP_FX_CHAT_SEND && fx.arg == 2);
    { char buf[8]; int n = phone_term_take(&p, buf, 8); CHECK(n == 2 && buf[0] == 'h' && p.term_input_len == 0); }
    for (int i = 0; i < 20; i++) phone_term_line(&p, "line");
    CHECK(p.term_line_count == BP_TERM_LINES);
    go(&p, BP_APP_IDUNA);
    fx = phone_input(&p, BP_SELECT, 0); CHECK(fx.kind == BP_FX_IDUNA_START);
    phone_iduna_set_pending(&p, "ABCD-EFGH", "https://iam.okemily.com/device");
    fx = phone_input(&p, BP_SELECT, 0); CHECK(fx.kind == BP_FX_IDUNA_POLL);
    phone_iduna_set_linked(&p, "emily");
    fx = phone_input(&p, BP_SELECT, 0); CHECK(fx.kind == BP_FX_NONE && p.iduna_stage == BP_IDUNA_LINKED);
    go(&p, BP_APP_ARPANET); phone_input(&p, BP_SELECT, 0); CHECK(p.detail);
    phone_input(&p, BP_BACK, 0); CHECK(!p.detail && p.app == BP_APP_ARPANET);
    go(&p, BP_APP_TECHTREE);
    { const char *n[2] = { "WALLS", "TURRETS" }; int u[2] = { 1, 0 }; phone_set_tech(&p, n, u, 2); CHECK(p.tech_count == 2); phone_set_tech(&p, NULL, NULL, 5); CHECK(p.tech_count == 0); }

    /* ---- tech tree, spendable (founder 2026-10-31) ----
       Buying a level costs a point, stops at 5, and the pheromone line is worth +2 s per level --
       the exact number witness_ai's grace window reads, so the UI and the AI cannot disagree. ---- */
    {
        const char *n[1] = { "PHEROMONE IMMUNITY +2s" }; int u[1] = { 1 };
        phone_init(&p);
        phone_set_tech(&p, n, u, 1);
        phone_set_tech_points(&p, 3);
        phone_open_app(&p, BP_APP_TECHTREE);
        CHECK(phone_tech_bonus_ms(&p) == 0);
        CHECK(p.tech_max_level[BP_TECH_PHEROMONE] == BP_TECH_MAX_LEVEL);
        fx = phone_input(&p, BP_SELECT, 0);
        CHECK(fx.kind == BP_FX_TECH_UPGRADE && fx.arg == BP_TECH_PHEROMONE);
        CHECK(p.tech_level[BP_TECH_PHEROMONE] == 1 && p.tech_points == 2);
        CHECK(phone_tech_bonus_ms(&p) == BP_TECH_PHEROMONE_MS_PER_LEVEL);
        phone_set_tech_points(&p, 6);              /* the one above is already spent; 6 more in hand */
        for (int i = 0; i < 9; i++) phone_input(&p, BP_SELECT, 0);   /* more presses than levels left */
        CHECK(p.tech_level[BP_TECH_PHEROMONE] == BP_TECH_MAX_LEVEL);
        CHECK(p.tech_points == 2);                 /* stopped at the cap; the rest was NOT spent */
        CHECK(phone_tech_bonus_ms(&p) == BP_TECH_MAX_LEVEL * BP_TECH_PHEROMONE_MS_PER_LEVEL);
        fx = phone_input(&p, BP_SELECT, 0);        /* capped: a real no-op, and no point is taken */
        CHECK(fx.kind == BP_FX_NONE && p.tech_points == 2 &&
              p.tech_level[BP_TECH_PHEROMONE] == BP_TECH_MAX_LEVEL);
        phone_set_tech_points(&p, 0);
        fx = phone_input(&p, BP_SELECT, 0);        /* broke: also a no-op, not a free level */
        CHECK(fx.kind == BP_FX_NONE && p.tech_level[BP_TECH_PHEROMONE] == BP_TECH_MAX_LEVEL);
        phone_set_tech_points(&p, -5);             /* a negative balance clamps to none */
        CHECK(p.tech_points == 0);
    }

    /* ---- kit apps (2026-10-31): pick a prefab, remap the live kit, build into a draft ---- */
    {
        phone_init(&p);
        CHECK(p.kit.kit_count == 6);
        CHECK(kit_live_item(&p.kit, KIT_SLOT_C) == KIT_ITEM_PHEROMONE);   /* SCOUT is live */
        phone_open_app(&p, BP_APP_KITS);
        CHECK(bp_rows(&p) == p.kit.kit_count);
        phone_input(&p, BP_DOWN, 0);
        fx = phone_input(&p, BP_SELECT, 0);
        CHECK(fx.kind == BP_FX_KIT_SELECT && p.kit.selected == 1);
        CHECK(strcmp(p.kit.kits[1].name, "BREACHER") == 0);

        /* KIT MAP edits the live kit: BREACHER has PHEROMONE on `, so RIGHT gives ABILITY */
        phone_open_app(&p, BP_APP_KITMAP);
        CHECK(bp_rows(&p) == KIT_SLOTS);
        p.cursor = KIT_SLOT_BACKTICK;
        fx = phone_input(&p, BP_RIGHT, 0);
        CHECK(fx.kind == BP_FX_KIT_BIND && fx.arg == KIT_SLOT_BACKTICK);
        CHECK(kit_live_item(&p.kit, KIT_SLOT_BACKTICK) == KIT_ITEM_ABILITY);
        fx = phone_input(&p, BP_SELECT, 0);
        CHECK(fx.kind == BP_FX_KIT_CLEAR && kit_live_item(&p.kit, KIT_SLOT_BACKTICK) == KIT_ITEM_NONE);

        /* KIT BUILD edits a draft: the live kit only changes on SAVE */
        phone_open_app(&p, BP_APP_KITBUILD);
        p.cursor = KIT_SLOT_EQUALS;
        int live_eq = kit_live_item(&p.kit, KIT_SLOT_EQUALS);
        phone_input(&p, BP_LEFT, 0);
        CHECK(kit_live_item(&p.kit, KIT_SLOT_EQUALS) == live_eq);
        CHECK((int)p.kit.draft.slot[KIT_SLOT_EQUALS] != live_eq);
        fx = phone_input(&p, BP_SELECT, 0);
        CHECK(fx.kind == BP_FX_KIT_SAVE);
        CHECK(kit_live_item(&p.kit, KIT_SLOT_EQUALS) == (int)p.kit.draft.slot[KIT_SLOT_EQUALS]);
    }
    go(&p, BP_APP_MISSION); phone_input(&p, BP_DOWN, 0); phone_input(&p, BP_DOWN, 0);
    fx = phone_input(&p, BP_SELECT, 0); CHECK(fx.kind == BP_FX_MISSION_ACT && fx.arg == 2);
    go(&p, BP_APP_WARDROBE); phone_input(&p, BP_DOWN, 0); fx = phone_input(&p, BP_SELECT, 0);
    CHECK(fx.kind == BP_FX_COSTUME_SET && fx.arg == 1);
    printf(fails ? "PHONE TEST FAILED\n" : "PHONE TEST OK\n");
    return fails != 0;
}
