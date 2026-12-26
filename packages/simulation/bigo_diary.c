/* bigo_diary.c -- see bigo_diary.h. */
#include "bigo_diary.h"
int rp_busy(int, int, int, int, int, int); int story_good_price(int);

int bigo_diary_look(BigoDiary *d, const BigoRun *r, BigoMark *out, int max) {
    int n = 0; const BigoStory *t = &r->story; const BigoJob *j = &t->job;
    int rig = bigo_rig_fighting(&r->rig), duck = bigo_duck_fighting(&r->duck), fresh = !d->seen;
    #define NEWS(K, A) do { if (n < max) { out[n].ms = 0; out[n].kind = (K); out[n].arg = (A); n++; } } while (0)
    if (fresh) {      /* what was so before it began is not news */
        d->seen = 1; d->story = t->on;
        d->kills = r->kills; d->level = r->level; d->scrap = r->rig.killed; d->beaten = r->duck.killed; d->sword = r->legend;
        d->fares = t->fares; d->money = t->money; d->owns = (int)t->owns; d->stage = t->counsel.stage; d->dug = r->isles.dug_n; d->day = t->day;
        d->end_ms = j->end_ms; if (t->on && j->end && j->end_ms && r->now_ms - j->end_ms < 3000u) { d->end_ms = 0u; d->earned += j->end_pay; }      /* but this is: you went to bed on it */
    }
    if (r->level > d->level && !t->on) NEWS(BIGO_MARK_LEVEL, r->level + 1);
    if (rig && !d->rig) NEWS(BIGO_MARK_RIG, 0);
    if (r->rig.killed > d->scrap) { NEWS(BIGO_MARK_RIG_DOWN, 0); if (!d->down) d->down = 2; }
    if (duck && !d->duck) NEWS(BIGO_MARK_DUCK, 0);
    if (r->duck.killed > d->beaten) { NEWS(BIGO_MARK_DUCK_DOWN, 0); d->down = 1; }
    if (r->legend && r->legend != d->sword) NEWS(BIGO_MARK_SWORD, r->legend);
    if (r->phase == BIGO_PHASE_DEAD && !d->dead) { NEWS(BIGO_MARK_END, r->hp_men != 0); d->died++; }
    if (t->on) {
        int gain = t->money - d->money;
        if (t->stars > d->stars) NEWS(BIGO_MARK_STARS, t->stars);
        if (!t->stars && d->stars && r->phase != BIGO_PHASE_DEAD && !d->dead) NEWS(BIGO_MARK_LOST, 0);
        if (t->stars > d->most) d->most = t->stars;
        if (t->fares > d->fares) { NEWS(BIGO_MARK_FARE, gain > 0 ? gain : t->money_plus); d->paid += t->fares - d->fares; }
        if (gain > 0) d->earned += gain;
        if (gain < 0 && r->phase == BIGO_PHASE_SHOP) {
            int what = -1; unsigned new_ = t->owns & ~(unsigned)d->owns;
            for (int w = 0; w < MAX_WEAPONS && what < 0; w++) if (new_ >> w & 1u) what = BIGO_GOOD_GUN + w;
            for (int g = BIGO_GOOD_FOOD; g <= BIGO_GOOD_PAINT && what < 0; g++) if (story_good_price(g) == -gain) what = g;
            NEWS(BIGO_MARK_BOUGHT, what); if (what >= BIGO_GOOD_GUN || !d->bought) d->bought = 1 + (what > 0 ? what : 0);
        }
        if (j->on && !d->job_on) NEWS(BIGO_MARK_JOB, j->next);
        if (j->end && j->end_ms && j->end_ms != d->end_ms) { NEWS(BIGO_MARK_JOB_END, j->end_job * 8 + (j->end & 7)); if (j->end == BIGO_JOB_PAID || j->end == BIGO_JOB_SLEPT) d->done = 1 + j->end_job; }
        if (t->counsel.open && t->counsel.stage > d->stage) switch (t->counsel.stage) { case BIGO_GUNN_OUT: case BIGO_GUNN_RIDES: case BIGO_GUNN_EATS: case BIGO_GUNN_SHELL: case BIGO_GUNN_NO: NEWS(BIGO_MARK_GUNN, t->counsel.stage); break; default: break; }
        if (r->isles.dug_n > d->dug) { NEWS(BIGO_MARK_DUG, 0); d->digs += r->isles.dug_n - d->dug; }
        if (r->isles.at && !d->isle) { NEWS(BIGO_MARK_ISLE, r->isles.kind); d->isles = 1 + r->isles.kind; }
        if (t->day > d->day) NEWS(BIGO_MARK_MIDNIGHT, t->day);
    }
    #undef NEWS
    d->kills = r->kills; d->level = r->level; d->rig = rig; d->scrap = r->rig.killed; d->duck = duck; d->beaten = r->duck.killed; d->sword = r->legend; d->dead = r->phase == BIGO_PHASE_DEAD;
    d->stars = t->stars; d->fares = t->fares; d->money = t->money; d->owns = (int)t->owns; d->job_on = j->on; d->stage = t->counsel.stage; d->dug = r->isles.dug_n; d->isle = r->isles.at; d->day = t->day; d->end_ms = j->end_ms;
    return n;
}
int bigo_diary_busy(const BigoDiary *was, const BigoRun *r, const PlayerState *h) {
    const BigoStory *t = &r->story;
    int kills = was->seen ? r->kills - was->kills : 0, boss = bigo_rig_fighting(&r->rig) || bigo_duck_fighting(&r->duck);
    int hands = h->is_shooting > 0 || (was->hp > 0 && h->health < was->hp), gunn = t->counsel.open && t->counsel.shown;
    int doing = t->job.say_n > 0 || r->taxi.riding || r->phase == BIGO_PHASE_SHOP || t->job.on || gunn || r->isles.at;
    return rp_busy(kills > 0 ? kills : 0, t->stars, t->blind, boss, hands, doing);
}
