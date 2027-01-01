/* mixlist_tracks.h -- ExtendRR: a made-up record bag for host_mixlist_test.c and its pictures.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static const struct track { const char *title, *artist, *key; uint32_t bpm; } TRACKS[] = {
    { "Paper Lanterns", "Ilse Morrow", "8A", 12400 }, { "Glasshouse", "Kestrel & Vane", "8A", 12400 }, { "Midnight Ferry (Extended Mix)", "Tomas Areli", "8A", 12500 },
    { "Hollow Sun", "Nadia Reyes", "8B", 12400 }, { "Copper Wire", "Low Orbit", "9A", 12400 }, { "The Long Way Round", "Marlowe Park", "7A", 12300 },
    { "Night Bus Home", "Sable Coast", "10A", 12500 }, { "Sirens in the Harbour (Dub)", "Dockyard Collective", "8A", 12600 }, { "Velvet Static", "Orrin Hale", "8B", 12200 },
    { "Amber Room", "Juno Castellan", "9A", 12700 }, { "Salt Flats", "Pale Horizon", "7A", 12000 }, { "Kinetic", "R. Okafor", "3A", 12400 },
    { "Low Tide", "Mira Solange", "8A", 6200 }, { "Afterimage", "Theo Lindqvist", "8B", 12800 }, { "Concrete Garden", "Hana Ito", "9A", 12550 },
    { "Slow Machines (Original Mix)", "Fathom Five", "7A", 12800 }, { "Ether", "Caro Wilde", "8A", 11900 }, { "Red Line District", "Block & Tackle", "2A", 12400 },
    { "Overpass", "Yuki Brandt", "5B", 12600 }, { "Chrome Hearts Club", "Dela Cruz", "11A", 12400 }, { "Untagged Demo 7", "", "", 12450 },
    { "Rework (unmastered)", "Unknown", "", 12200 }, { "Field Recording", "Ada Moss", "8A", 0 }, { "White Label B2", "", "", 0 },
    { "Northern Lights Out", "Sund", "10A", 12300 }, { "Pressure Drop In", "Kilo Watt", "8B", 12650 }, { "Tin Roof Rain", "Ines Falk", "9A", 6250 },
    { "Caf\xc3\xa9 Obscura", "\xc3\x89lodie Marchand", "7A", 12450 }, { "Ghost Notes", "Parallax View", "3A", 12200 }, { "Undertow", "Bram de Wit", "8A", 13100 },
    { "Second Skin", "Lena Kowalczyk", "9A", 11800 }, { "Warehouse 9", "MCR Unit", "1B", 13000 }, { "Terminal Velocity", "Arc Flash", "4A", 17400 },
    { "Rolling Thunder VIP", "Subframe", "8A", 17400 }, { "Dust & Diesel", "Harlan Quill", "12B", 12800 }, { "Blue Monday Morning", "Office Hours", "6A", 12200 },
};
#define NTRACKS (sizeof TRACKS / sizeof *TRACKS)
