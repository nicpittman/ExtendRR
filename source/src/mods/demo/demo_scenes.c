/* demo_scenes.c -- ExtendRR: demo mode, the tour: what comes when, and what is said about it (see demo_int.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A new view, picture or page gets a line here. The pages of the MODS menu show whatever stands in settings.c.
 */
#include "../../core/xrr.h"
#include "../../ask/tree.h"
#include "../../ask/visual_draw.h"
#include "demo_int.h"

#define CDJ(layout, extra, how, s, bar, key, val, name, says) { DM_CDJ, layout, extra, how, s, bar, "cdjview", key, val, "CDJ View: " name, says }
#define VJ(p, s, bar, name, says) { DM_VJ, p, 0, 0, s, bar, "visualiser", NULL, NULL, "VJ View: " name, says }
#define GAME(i, bar, name, says) { DM_GAME, i, 0, 0, 11, bar, "arcade", NULL, NULL, "RR Arcade: " name, says }
#define PAGE(p, module, says) { DM_CARD, p, 0, 0, 20, 0, module, NULL, NULL, NULL, says }
#define SEC CDJV_X_SECTIONS
#define BAR CDJV_X_BARS
#define KEY CDJV_X_KEY
#define AIR CDJV_X_AIR
#define MET CDJV_X_METER

const struct dm_scene DM_SCENE[] = {
    { DM_TITLE, 0, 0, 0, 7, 28, NULL, NULL, NULL, XRR_PRODUCT, "" },
    CDJ(CDJV_STACKED, MET, 0, 9, 12, NULL, NULL, "Stacked", "Both decks in full width, one above the other"),
    CDJ(CDJV_STACKED, SEC, 0, 8, 0, "cdjview_phrase", "on", "Sections", "Names the parts of the song and shows where the bass stops and returns"),
    CDJ(CDJV_STACKED, SEC | BAR, 0, 7, 0, "cdjview_bars", "on", "Bar numbers", "The number of each bar on the waveform"),
    CDJ(CDJV_STACKED, SEC | BAR | KEY, 0, 7, 0, "cdjview_key", "on", "Key match", "The key turns green when it fits the key of the other deck"),
    CDJ(CDJV_STACKED, SEC | BAR | KEY | AIR, DM_FADES, 9, 0, "cdjview_air", "on", "On air", "The channel fader, and ON AIR when the room hears the deck"),
    CDJ(CDJV_STACKED, SEC | BAR | KEY | AIR, DM_ZOOMS, 9, 0, NULL, NULL, "Zoom", "TURN: zoom in or out"),
    CDJ(CDJV_DOUBLE, KEY | MET, 0, 8, 28, NULL, NULL, "Double", "A CDJ screen for each deck, side by side"),
    CDJ(CDJV_SINGLE, KEY | MET | CDJV_X_OTHER, 0, 8, 0, NULL, NULL, "Single", "One deck large, the other small. DECK 1/2 swaps the decks"),
    CDJ(CDJV_VERTICAL, KEY | MET, 0, 8, 0, NULL, NULL, "Vertical", "The waveforms side by side, from top to bottom"),
    { DM_CDJ, CDJV_DOUBLE, MET, DM_EARS, 8, 20, "practice", NULL, NULL, "Beatmatching", "Practise by ear without tempo numbers, with points for each round" },

    { DM_FX, 0, 0, 0, 14, 24, "fx_page", NULL, NULL, "FX page", "Hold BEAT < and BEAT > together: all effects on one page, up to 3 at once" },

    VJ(VIS_AURORA, 8, 26, "Aurora", "The whole screen moves with the song. TURN: the next picture"),
    VJ(VIS_LASERS, 6, 0, "Lasers", "Follows the faders and the EQ: the picture shows what the room hears"),
    VJ(VIS_PULSAR, 6, 0, "Pulsar", "The song as a range of hills. SHIFT + a pad: one of eight pictures"),
    VJ(VIS_KALEIDO, 6, 0, "Kaleido", "Each kick opens the petals. AUTO: the picture follows the music"),
    { DM_VJ, VIS_TUNNEL, 0, DM_PADS, 9, 0, "visualiser", NULL, NULL, "VJ View: Tunnel", "The pads of a playing deck: mirror, colours, freeze, burst" },
    VJ(VIS_TERRAIN, 6, 0, "Terrain", "The hills show the next part of the song"),
    VJ(VIS_SWARM, 6, 0, "Swarm", "Each kick sends a wave through the swarm"),
    VJ(VIS_RING, 6, 0, "Ring", "Four beats as a dial. The spokes meet when the decks are in time"),
    VJ(VIS_VORTEX, 7, 0, "Vortex", "Bass turns the vortex, highs are the stars. Hold SHIFT + a pad: save this picture there"),
    VJ(VIS_WORMHOLE, 7, 0, "Wormhole", "A flight along the song: each ring is a beat ahead"),
    VJ(VIS_PRISM, 6, 0, "Prism", "The movement of the music, mirrored on all sides"),
    VJ(VIS_NEBULA, 6, 0, "Nebula", "Smoke that follows the loudness, in slow whirls"),
    VJ(VIS_RIPPLE, 6, 0, "Ripple", "Each kick is a stone in the water, highs are rain"),
    VJ(VIS_HYPER, 6, 0, "Hyper", "Louder is faster, a drop starts the jump"),
    VJ(VIS_HIVE, 6, 0, "Hive", "The last beats move outwards, ring by ring"),
    VJ(VIS_JULIA, 6, 0, "Fractal", "A fractal flower that moves to the music"),
    VJ(VIS_CRYSTAL, 6, 0, "Crystal", "Bass opens the crystal. In a mix there are two"),

    GAME(0, 20, "Pong", "First to 11 points. The jog wheel moves your bat"),
    GAME(1, 24, "TAPRR", "Hit the pads in time with the playing song"),
    GAME(2, 22, "Invaders", "The invaders march to the beat. One player, two together or against each other"),
    GAME(3, 26, "RACERR", "Steer with the jog wheel, throw items with the pads"),
    GAME(4, 18, "FISHRR", "The fish bite on the beat. Reel them in with the jog wheel"),
    GAME(5, 20, "BlockRR", "The blocks sink on the beat. Fill rows, drop on the beat for double points"),

    PAGE(PG_MAIN, NULL, "MENU opens the menu, or SHIFT + MENU"),
    PAGE(PG_SONGS, NULL, "In the menu: Songs"),
    PAGE(PG_DECKS, NULL, "In the menu: Decks"),
    PAGE(PG_PADS, NULL, "In the menu: Pads and cues"),
    PAGE(PG_FX, NULL, "In the menu: FX and EQ"),
    PAGE(PG_RADIO, "radio", "In the menu: Radio and Automix"),
    PAGE(PG_SAFE, NULL, "In the menu: Safety"),
    PAGE(PG_PLAYER, NULL, "The stock settings. The player keeps them after power off"),
    PAGE(PG_DISPLAY, NULL, "In the menu: Screen"),
    PAGE(PG_INFO, NULL, "In the menu: Setup and help"),
    { DM_END, 0, 0, 0, 12, 28, NULL, NULL, NULL, "How to get there", "" },
};
const int DM_SCENES = sizeof DM_SCENE / sizeof *DM_SCENE;

uint32_t dm_scene_ms(int i)
{
    const struct dm_scene *c = &DM_SCENE[i]; int on;
    if (c->module && xrr_module_switch(c->module, &on) < 0) return 0;      /* it is not in this build, or it could not start on this player */
    return c->kind == DM_CARD ? (uint32_t)(dm_card_rows(c->what) * c->s * 100) : c->s * 1000u;
}
