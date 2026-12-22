/* Better Controls - compare.c: what you wear or hold, beside an item's description.
 * Exanima opens and closes its description cards itself; nothing here changes that. When a new card shows a
 * weapon, shield or piece of clothing, the same kind of card opens beside it for the one you have on
 * ("Equipped: ..."). It moves along with the first card and closes with it. Close ours (right click) and it
 * stays closed until you open another description. */
#include "bcint.h"
#include "gear.h"

#define NCARDS 16

static int same_card(const GcCard *a, const GcCard *b) { return a->form == b->form && a->type == b->type && a->stamp == b->stamp; }
static const GcCard *find(const GcCard *c, int n, const GcCard *want)
{
    for (int i = 0; i < n; i++) if (same_card(&c[i], want)) return &c[i];
    return NULL;
}

static void place(void *form, const GcCard *beside)
{
    int W, H, w, h;
    if (!gc_game_card_size(form, &w, &h) || !gc_game_card_screen(&W, &H)) return;
    GcBox a = { beside->x, beside->y, beside->w, beside->h }, b = { 0, 0, w, h };
    gc_card_beside(&a, &b, W, H, H / 100);
    gc_game_card_move(form, b.x, b.y);
}

/* B with descriptions open: they go first, then the window behind them */
int cards_close(void)
{
    GcCard c[NCARDS]; int n = gc_game_cards(c, NCARDS), closed = 0;
    for (int i = 0; i < n; i++) if (!c[i].closing) { gc_game_card_close(c[i].form); closed++; }
    return closed;
}

void compare_frame(void)
{
    static GcCard was[NCARDS], shown; static int nwas, on, lines;
    GcCard all[NCARDS], c[NCARDS], seen[NCARDS]; void *mine = NULL;
    int nall = gc_game_cards(all, NCARDS), n = 0, nseen = 0;
    const GcCard *fresh = NULL;
    for (int i = 0; i < nall; i++) {
        if (all[i].ours) { if (!all[i].closing) mine = all[i].form; continue; }
        seen[nseen++] = all[i];                          /* closing ones too: a card gets a new stamp when it starts to
                                                            fade, and looks open again for its very last frame */
        if (all[i].closing) continue;
        c[n] = all[i];
        if (!fresh && !find(was, nwas, &c[n])) fresh = &c[n];
        n++;
    }
    memcpy(was, seen, sizeof was[0] * (size_t)nseen); nwas = nseen;
    if (fresh) {                                         /* a new description: compare that one */
        if (mine) gc_game_card_close(mine);
        shown = *fresh; on = 1; mine = NULL;
        int type, flags, replaces;
        const char *why = gc_game_equipped_like(shown.type, &type, &flags, &replaces);
        for (int i = 0; type && i < n; i++) if (c[i].type == type) { type = 0; why = "its description is open already"; }
        if (type) {
            mine = gc_game_card_open(type, flags, replaces ? "Equipped: " : "Also worn: ");
            if (mine) place(mine, &shown); else why = "the game has no description for it";
        }
        if (g_log && lines++ < 200) g_log(L"[BetterControls] compare: description of item %d, beside it %hs %d (%hs)", shown.type, mine ? "item" : "nothing", type, why);
        return;
    }
    if (!on) return;
    const GcCard *now = find(c, n, &shown);
    if (!now) { if (mine) gc_game_card_close(mine); on = 0; return; }
    if (mine && (now->x != shown.x || now->y != shown.y || now->w != shown.w || now->h != shown.h)) place(mine, now);
    shown = *now;
}
