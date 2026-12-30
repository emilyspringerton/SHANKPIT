/* bigo_clothes.c -- see bigo_clothes.h. */
#include "bigo_clothes.h"
#include "bigo_run.h"

int clothes_count(void); int clothes_staff(int); int clothes_change(int, int, int);   /* clothes_rules.c (PARENA) */

static int until(unsigned ms, unsigned now) { return ms && (int)(ms - now) > 0; }
int bigo_clothes_known(const BigoRun *r, int wears) { return wears >= 0 && wears < 32 && (r->clothes.known >> wears & 1u); }
int bigo_clothes_hunted(const BigoRun *r, unsigned now) { return (r->story.on && r->story.stars > 0) || (r->campus.on && until(r->campus.cross_ms, now)); }
int bigo_clothes_works_there(const BigoRun *r) { return clothes_staff(r->clothes.wears) && !bigo_clothes_known(r, r->clothes.wears); }
void bigo_clothes_remember(BigoRun *r) { r->clothes.known |= 1u << r->clothes.wears; }

/* ms since one of them had him in sight */
static int since(const BigoRun *r, unsigned now) {
    int a = 1 << 30; if (r->story.on && r->story.stars > 0) a = (int)(now - r->story.seen_ms);
    if (r->campus.on && r->campus.eyes_ms) { int b = (int)(now - r->campus.eyes_ms); if (b < a) a = b; }
    return a < 0 ? 0 : a;
}
int bigo_clothes_would(const BigoRun *r, int wears, unsigned now) { return wears == r->clothes.wears ? BIGO_CLOTHES_NOTHING : clothes_change(bigo_clothes_hunted(r, now), since(r, now), bigo_clothes_known(r, wears)); }

void bigo_clothes_tick(BigoRun *r, int wears, unsigned now) {
    BigoClothes *c = &r->clothes; BigoStory *t = &r->story;
    if (r->phase != BIGO_PHASE_PLAY || r->cozy.on) return;
    if (wears < 0 || wears >= clothes_count()) wears = 0;
    if (t->on && (c->day != t->day || c->deaths != t->deaths)) { c->known = 0; c->day = t->day; c->deaths = t->deaths; }
    if (!c->on) { c->on = 1; c->wears = wears; }
    int hunted = bigo_clothes_hunted(r, now);
    if (hunted && since(r, now) < 200) bigo_clothes_remember(r);      /* that is what they tell each other */
    if (wears == c->wears) return;
    int what = bigo_clothes_would(r, wears, now);
    if (hunted) { bigo_clothes_remember(r); c->changed++; }           /* the old ones they know, whoever told them */
    c->wears = wears;
    if (what == BIGO_CLOTHES_SEEN) { bigo_clothes_remember(r); bigo_run_toast(r, now, r->hounds.scent ? "THEIR DOGS HAVE YOUR SCENT" : "THEY SAW YOU CHANGE"); }
    else if (what == BIGO_CLOTHES_KNOWN) bigo_run_toast(r, now, "THEY KNOW THESE CLOTHES TOO");
    else if (what == BIGO_CLOTHES_LOSE) {
        c->lost++; r->campus.cross_ms = 0;
        if (t->on) { if (t->stars) { t->did |= BIGO_DID_LOST; t->star_ms = now; } t->heat = t->heat_c = t->stars = t->blind = 0; r->men_due = r->men_level = 0; }      /* (nobody sets out in this very frame either) */
        bigo_run_toast(r, now, "THEY ARE LOOKING FOR SOMEBODY ELSE");
    }
}
