/* apoc_names.h -- APOCALYPSE_CITY's heroes and their abilities, by REDGARDEN's own names (arena_ai_bridge.c). Words only: every
 * number is PARENA (stdlib/shankpit/apoc_rules.prn), in the same order. */
#ifndef APOC_NAMES_H
#define APOC_NAMES_H
#define APOC_HEROES 8
static const struct { const char *name, *line, *ability[3]; } APOC_NAMES[APOC_HEROES] = {
    { "THE UNICORN", "CHARGES IN AND WALKS OUT", { "DIAGNOSTIC CHARGE", "SPAGHETTI VENT", "FULL DISCLOSURE" } },
    { "THE DUCK", "MOVES EVERYBODY ELSE", { "TELEKINETIC YANK", "SMOKE BOMB", "TOTAL TELEKINESIS" } },
    { "DOC WHEEL", "KEEPS THE HORDE STANDING", { "BEDSIDE MANNER", "HOUSE CALL", "NO COMBAT POWER" } },
    { "THE MORRIGAN", "FINISHES WHAT IS DYING", { "THE WASHER'S STRIKE", "THREE FORMS", "THE CROW CONFIRMS IT" } },
    { "GARY", "SECURITY, OFF DUTY", { "THE PROPERTY", "AIMED SHOT", "SLOW DOWN, TRACK MEET" } },
    { "BELETH", "THE DETONATION", { "EVERY LOVE TRIANGLE", "LEASHED WITH SONG", "THE DETONATION" } },
    { "MICHAEL", "THE RECAST VICTORY", { "FLAMING SWORD", "HEAVEN'S SHIELD", "RECAST VICTORY" } },
    { "GUNNR", "ARGUED WITH A RAVEN", { "ARGUED WITH A RAVEN", "CONSECRATION", "VALHALLA HAS YET TO ADMIT IT" } },
};
#endif
