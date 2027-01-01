/* guide_text.c -- ExtendRR: every word of the guide on the player (see guide.h). ExtendRR Studio makes its page of the guide from this file.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * TO CHANGE A TEXT change it here and nowhere else. The lines are broken on the screen by themselves. Only strings in quotes, no macros:
 * Studio reads this file. tests/host_guide_test.c finds what is wrong or missing.
 *   chapter  a name from the first table. A chapter without a text is not shown
 *   title    short: one line of the small menu
 *   feature  its name in core/features.c, "" = the core. Left out of a build: this is not in the guide. "a|b": it needs both
 *   rows     the rows of the menu it is about, "Page/Row|Page/Row". The guide says by itself where they are, what they say now and what
 *            there is to choose, and INFO on such a row opens this text. When none of them is in the build, neither is this
 *   what     what it is, in one or two sentences
 *   use      how. "* BUTTON: what it does" is a line with a button in front
 *   out      how to switch it off, how to get out, what to do when it is stuck. "" = nothing to say
 * In what, use and out: \n is a new line; a line that begins with [vj view] is there only with that feature; {Page/Row} is written out as the
 * way to that row; {=Search} is written out as the button that does it, by its words in menu/buttons.c ({=this|or that}: the first that
 * works now). Use it where you can: a button that moves is right here too. For a DJ: short sentences, the names of the buttons as printed on the player, "stock" for what the player does without us.
 */
#include "guide.h"

const guide_chapter xrr_guide_chapters[] = {
    { "I want to ...",     "One job each: which buttons" },
    { "Start here",        "The menu, everything off" },
    { "The keys",          "What each button does" },
    { "CDJ View",          "The decks as on a CDJ" },
    { "Song list",         "Find, sort, load, Up Next" },
    { "Radio and Automix", "The next song, mixed in" },
    { "FX and EQ",         "Beat FX, Color FX, EQ" },
    { "Pads and loops",    "Hot cues, stems, samples" },
    { "VJ View",           "Pictures to the music" },
    { "Decks",             "Tempo, slip, stock settings" },
    { "Games and fun",     "Arcade, beatmatching" },
    { "Logs and tests",    "When something is wrong" },
    { 0 }
};

const guide_entry xrr_guide_text[] = {
    /* ---------------- I want to ... : one job each, the title completes the sentence. The first {=...} is its button in the list ---------------- */
    { "I want to ...", "Find a song", "song list", "",
      "All your songs from both sticks are in one list. The music plays on while you look.",
      "* {=The song list}: opens the list. TURN: up and down. PUSH: opens a folder.\n"
      "* PUSH on a song: choose the deck. With 2 decks it loads on the free one.\n"
      "* {=Search}: search. Type a few letters of the title or the artist.\n"
      "* BEST MATCHES: the songs that fit the one playing, best first. It is in the list of each stick.\n"
      "* {=Add to Up Next}: saves the song for later in Up Next.",
      "BACK: one step back. {=Close, again: stock decks}: closes the list." },
    { "I want to ...", "Mix two songs", "", "",
      "Song 1 plays. Song 2 is loaded on the other deck, with its fader down.",
      "* CUE of the channel: you hear song 2 in the headphones.\n"
      "* SYNC on the deck with song 2: it takes the tempo of song 1. Without SYNC: move its TEMPO slider until both BPM agree.\n"
      "* PLAY: press it on the first beat of a bar.\n"
      "* The jog wheel: nudge it if the beats drift apart.\n"
      "* Channel fader: raise it when you want the room to hear song 2. Lower the other one.\n"
      "[cdj view] To see both waveforms together, {=Switch screen}: choose CDJ VIEW and let go of SHIFT.",
      "" },
    { "I want to ...", "Put an effect on it", "", "",
      "All effects are on one page. You also have the stock BEAT FX and COLOR FX, as always.",
      "[fx page] * {=FX page}: opens the effects. Again: closes them.\n"
      "[fx page] * A pad: switches its effect on. Again: off. PUSH does the same.\n"
      "[fx page] * LEVEL/DEPTH: how strong. BEAT < and BEAT >: how fast.\n"
      "[color fx] * {=Another bank of effects}: four other effects on the COLOR FX buttons.\n"
      "[slip] * {=Reverse}: the song plays backwards. Again: forwards.",
      "FX ON/OFF: switches the effect off. HOT CUE: the pads play your hot cues again." },
    { "I want to ...", "Change the screen", "", "",
      "Choose the stock screen or a screen of ExtendRR. The music plays on.",
      "* {=Switch screen}: names each screen. Let go of SHIFT to open it.\n"
      "[cdj view] CDJ VIEW: both decks with large waveforms.\n"
      "[cdj view] * PUSH in CDJ VIEW: layout and other settings. TURN: zoom.\n"
      "[vj view] VJ VIEW: pictures that move to the music. TURN: another picture.",
      "{=Close, again: stock decks}: the stock screen." },
    { "I want to ...", "Play a third song", "deck 3", "",
      "Deck 3 is an extra deck on the left side. Try it at home first.",
      "* {=Load on Deck 3}: in the song list, loads the selected song on Deck 3.\n"
      "* VINYL on the left side: the left buttons now control Deck 3. Press again: deck 1.\n"
      "* CUE of channel 1: you hear Deck 3 in the headphones.\n"
      "* PLAY: starts it.\n"
      "* FADER 1: pull it all the way down once, then raise it. Now the room hears Deck 3.\n"
      "A fourth song: set {MODS/Number of decks} to 4.",
      "{MODS/Number of decks}: 2 switches the extra decks off." },
    { "I want to ...", "Do more with the pads", "", "",
      "The pad mode buttons do more than stock. HOT CUE always brings your hot cues back.",
      "[groovebox] * {=Groovebox}: your own drums and chords over the song.\n"
      "[sample pad] * {=Sample pads, again: CATCH}: your own sounds on the pads.\n"
      "[stems] * {=Stems page, its pads}: switches voice, melody or drums. Only for songs with stems on the stick.\n"
      "[beat jump] * {=Again: jumps of 16 to 128 beats}: press it again for longer jumps.\n"
      "No reaction? The feature is off. Switch it on in {MODS/Pads and cues}.",
      "" },
    { "I want to ...", "Take a break", "radio|automix", "",
      "The player picks the next song and can mix it in while you are away.",
      "* {=Automix, Radio}: starts it. Again: opens its window.\n"
      "* {Auto/Change}: choose MIX, and it mixes the songs for you.",
      "{=Automix, Radio off}: ends it. The song plays on." },
    { "I want to ...", "Get back to stock", "", "",
      "Lost, or does the screen look wrong? The music plays on in every step but the last.",
      "* {=Close, again: stock decks}: closes what is open. Again: the stock decks.\n"
      "* {=All mods off, again: on}: hold for half a second. All mods are off. Hold again: they are on.\n"
      "* Power off, and on again without the stick: a stock player.",
      "" },
    { "I want to ...", "Play a safe set", "", "",
      "Set these before you play.",
      "[keep songs] {Decks/Keep songs}: with ON a loaded song plays on when its stick is out.\n"
      "{More.../Lock settings}: with ON nobody can change a setting by accident.\n"
      "{More.../Warnings}: choose what the screen warns you about.\n"
      "[set preflight] {More.../Set Preflight}: finds missing and damaged songs on your stick.",
      "" },
    { "I want to ...", "See what I played", "song list", "",
      "HISTORY lists the songs you played, newest first.",
      "* {=The song list}: opens the list. Choose a stick, then HISTORY.\n"
      "[set list] Record your set: a text with all songs and their times is saved next to the recording.",
      "" },
    { "I want to ...", "Keep my settings", "", "",
      "A change in the menu lasts until power off.",
      "ExtendRR.txt on the stick has the settings for every start. Change them there on a computer, or in ExtendRR Studio.\n"
      "{More.../Profiles}: saves the settings you have now under a name. Choose it after the next start.\n"
      "* Hold MENU: the stock settings. These stay after power off.",
      "" },
    { "I want to ...", "Report a problem", "", "",
      "Do this before you switch the power off.",
      "{MODS/Save log}: saves a log on your ExtendRR stick, in the folder ExtendRR_LOG.\n"
      "Send that file, and say what you pressed and what happened.",
      "" },

    /* ---------------- Start here ---------------- */
    { "Start here", "What ExtendRR is", "", "",
      "ExtendRR adds screens and effects to this player. It starts from the USB stick and runs only in the player's memory.\n"
      "Power off and on without the stick, and the player is stock again. What you changed in Player settings, and files saved on the stick, stay.",
      "* 1: Switch the player on and wait until it is ready.\n"
      "* 2: Insert the stick with ExtendRR. After some seconds a card shows how many mods have loaded.\n"
      "* 3: Press MENU. All settings are in there.",
      "Power off without the stick is always the way back to stock." },
    { "Start here", "Six things to try first", "", "",
      "Load a song, press PLAY and try each line in turn.",
      "[song list] * BROWSE: the song list. PUSH on a song: choose the deck.\n"
      "[cdj view] * SHIFT + TURN: choose CDJ VIEW, then let go of SHIFT. PUSH: its settings.\n"
      "[fx page] * Hold BEAT < and BEAT > together: all effects on one page.\n"
      "[vj view] * SHIFT + TURN: choose VJ VIEW. TURN: another picture.\n"
      "* Hold SHIFT: a list of what SHIFT does with each button.\n"
      "* SHIFT + BACK: closes what is open. Again: the stock decks.",
      "Lost? SHIFT + BACK. Still lost? Hold both SHIFT buttons for half a second: all mods are off." },
    { "Start here", "Reading this guide", "", "More.../Guide",
      "I want to ... has the common jobs, with the buttons for each. Below it are all features and settings, in chapters. The guide opens again where you left it.",
      "* TURN: choose, or scroll the text.\n"
      "* PUSH: open. In a text: the next text.\n"
      "* BACK: one step back.\n"
      "* INFO on a row of the menu: opens the guide at that row. INFO or BACK: back to the row.",
      "SHIFT + BACK closes the menu from any page." },
    { "Start here", "The menu", "", "MODS/More...|MODS/This menu|Display/Menu|Display/See-through|Display/Menu style|Display/Menu opens|Display/Instant settings",
      "The first page has what you change during a set. Below it, under ALL SETTINGS, is every group.\n"
      "Green: it is on or playing now. White: your choice.\n"
      "The decks play on while the menu is open. Only the knob and BACK work the menu. All other controls work as usual.",
      "* MENU: opens and closes the menu.\n"
      "* TURN: up and down. SHIFT + TURN: the next heading.\n"
      "* PUSH: switch on or off, choose, or open a page.\n"
      "* BACK: one step back. A choice without PUSH is not set.\n"
      "[cdj view] * Layout, zoom and waveform: TURN shows each one. PUSH sets it.\n"
      "* INFO: opens this guide at the row you are on.\n"
      "* Hold MENU: opens Player settings, the stock settings of the player.\n"
      "* Close after a choice, with ON: you see a layout or picture while you TURN, and the menu closes after PUSH.",
      "MENU, SHIFT + BACK, or BACK on the first page closes the menu. BROWSE, TAG LIST, USB 1, USB 2 and USB STOP close it too. LOAD leaves it open. If the player has something "
      "to ask, the menu closes and returns afterwards." },
    { "Start here", "Which group is it in?", "", "MODS/Songs|MODS/Pads and cues|MODS/Fun|MODS/Safety|MODS/Help",
      "What you change during a set is at the top of the menu. All other settings are in the groups below.",
      "* Loading: does the next song start automatically, where does a song start, and may LOAD stop a playing one.\n"
      "* Screen: which screen is open, colours, names, brightness, screen off and sleep.\n"
      "* Songs: song list, tags, your notes, the check before a set.\n"
      "* Decks: a third and a fourth deck, tempo and practice, slip, brakes, jog wheel and beat grid.\n"
      "* Pads and cues: what the pads play, and the hot cues.\n"
      "* FX and EQ: all effects, the EQ and the mixer.\n"
      "* {>More.../Auto}: the player chooses the next song.\n"
      "* Safety: locks, songs kept in memory, warnings.\n"
      "* Setup and help: the stock settings, profiles, this menu, the guide, Save log.\n"
      "* Advanced: logs, tests, files. Not needed to play.",
      "Not found? INFO on any row opens its text, and {More.../Buttons} lists every button." },
    { "Start here", "What stays after power off", "", "",
      "Changes in the menu last until power off. After that the settings in ExtendRR.txt on the stick apply again.",
      "* To keep a setting: change it in ExtendRR.txt on a computer. ExtendRR Studio can do that for you.\n"
      "* Player settings: stock settings. The player keeps them after power off.",
      "" },
    { "Start here", "Everything off at once", "", "MODS/All mods|MODS/All screens",
      "If something looks wrong, or another DJ takes over, switch all mods off. Decks 1 and 2 play on. All else that ExtendRR plays stops.",
      "* Hold both SHIFT buttons: for half a second, on any screen, also in a game or a test. All mods are off.\n"
      "* Again: all your settings are back.\n"
      "* All mods: the same from the menu.\n"
      "* All screens: STOCK gives you the stock screens, song list and menu. The sound features stay on.",
      "Still stuck? Switch the power off and on without the stick." },
    { "Start here", "Lock settings", "", "More.../Lock settings",
      "Keeps settings from being changed by accident, for example when other DJs play on your player.",
      "With ON the menu shows all settings and changes none.\n"
      "These still work: screens, layouts, zoom, pictures, what mixes or plays beside your songs, Save log, All mods and every stock button.",
      "PUSH on the same row: OFF. This row is never locked." },
    { "Start here", "Changing the screen", "", "MODS/Screen|MODS/Style",
      "Choose the stock screen or a screen of ExtendRR. One is on at a time.\n"
      "[cdj view] CDJ View shows the decks together, as on a CDJ.\n"
      "[vj view] VJ View shows pictures that move to the music.",
      "* SHIFT + TURN: names each screen in turn. Let go of SHIFT to open it.\n"
      "* Layout: changes the look of the current screen.\n"
      "[vj view] In VJ View this row is called Picture.",
      "SHIFT + BACK, when no panel is open: the stock screen." },
    { "Start here", "ExtendRR or stock screens", "", "MODS/Screens|Display/Song info|Display/Menu screen",
      "Choose ExtendRR or stock for each screen: the decks, the song list, the tag list, the song info and the menu.",
      "* PUSH: on a row of that page changes that screen at once.\n"
      "* MENU, BROWSE, TAG LIST, INFO: open the screen you chose.\n"
      "* SHIFT: with the same button always opens the other one.",
      "All screens on STOCK changes all of them together. EXTENDRR brings your choices back." },
    { "Start here", "The page lights", "page-lights", "",
      "The lights of BROWSE, TAG LIST, INFO and MENU show which page is open. USB 1 or USB 2 lights in the song list of its stick.",
      "Stock lights instead: write pagelights = off in ExtendRR.txt.",
      "Both SHIFT buttons: all mods off. The stock lights are back." },
    { "Start here", "Player settings", "", "More.../Player settings|Player settings/UTILITY|Player settings/Stock song list",
      "Player settings has the settings of the stock UTILITY menu, each with a short explanation. The player keeps them after power off.\n"
      "Settings you rarely need are on the stock pages.",
      "* Hold MENU: opens Player settings.\n"
      "* UTILITY: opens the stock page, for MIDI, language and version.\n"
      "* Stock song list: opens the stock list, for MY SETTINGS, the colours of the stick and deleting.",
      "Leave the stock page with the same button and you are back in the menu. BACK works too, once no folder is above." },
    { "Start here", "Profiles", "", "More.../Profiles",
      "The page shows what will change. Safety settings come first.",
      "DEFAULT restores your settings from power-on. STOCK switches to the stock screens and buttons; the song library, FLAC, songs kept in memory and the logs stay on. CLUB switches the warnings on, protects the hot cues and locks the settings. MINIMAL shows both waveforms and little else.\n"
      "After STOCK, SHIFT + MENU opens this menu again.\n"
      "* Save current settings: makes your own profile, My own.\n"
      "* Save as new profile: makes another one, up to twelve. Write a name: TURN to a letter, PUSH enters it, SAVE is at the left end.\n"
      "* Edit a profile: overwrite it, rename it or delete it.\n"
      "* Undo last profile: undoes the last profile.\n"
      "If a deck plays or safety settings change, PUSH twice. BACK cancels. This also applies to Undo.\n"
      "Never in a profile: Player settings, tests, and what mixes or plays beside your songs.",
      "After power off the settings in ExtendRR.txt apply again. Your own profiles are saved on the stick, one file each, in the folder ExtendRR_PROFILES. Copy a file to share it." },
    { "Start here", "Version and credits", "", "MODS/Info|More.../Info|More.../Credits",
      "Info shows the version, which parts run, and how busy the player is. Credits says who made ExtendRR.\n"
      "If a part did not start, Info says so.",
      "* PUSH on Info: shows the splash screen again.", "" },
    { "Start here", "Splash screen", "", "MODS/Start picture|Display/Splash|Display/Splash length|Display/Splash in a set|Display/Splash with SHIFT",
      "The picture that shows when ExtendRR starts. Any button or pad ends it. Jogs, knobs and faders work while it runs.",
      "* Splash screen: EXPLODE breaks your screen into points that form the name. TRANSFORM folds it into the name. PAGE TURN: a beam of light crosses the screen and leaves the name. LOAD: a waveform in the dark becomes the name. SIMPLE: a small card. INSTANT: no picture.\n"
      "* Splash length: SHORT is 3 seconds, LONG is 5.\n"
      "* Splash in a set: the picture when a song is already playing.",
      "Both SHIFT buttons: mods on again shows a short picture, mods off a small box. Splash with both SHIFT: OFF leaves it out." },

    /* ---------------- The keys ---------------- */
    { "The keys", "The one rule", "", "Display/Keys for screens",
      "MENU, BROWSE, TAG LIST, INFO, TAG TRACK and TRACK MARK open ExtendRR. With SHIFT they are stock. This is the same on every screen.\n"
      "PLAY, CUE, LOAD, SYNC, loops, pads and effects are stock, unless you give one of them another job in the menu.",
      "* SHIFT + MENU: the stock menu.\n"
      "* SHIFT + BROWSE: the stock song list.\n"
      "* SHIFT + TAG LIST: the stock tag list.\n"
      "* SHIFT + INFO: the stock info page.\n"
      "* SHIFT + TRACK MARK: stock, it splits a recording.\n"
      "[instant sample] With Instant Sample on, SHIFT + INFO plays your sample.\n"
      "On a stock page all buttons are stock until you leave it.",
      "Set to STOCK, it is the reverse: the button alone is stock, SHIFT + the button opens ExtendRR." },
    { "The keys", "What does SHIFT do?", "", "Display/SHIFT help|Display/Tips",
      "Hold SHIFT and a list shows what it does now with each button. It lists only what is switched on. With Deck 3 on the screen the stock pages are left out: {More.../Buttons} has them all.\n"
      "SHIFT + a button at the top opens a screen. SHIFT + a button of a deck works on that deck.",
      "* Hold SHIFT: shows the list. Let go to close it.\n"
      "* SHIFT + another button: works at once, without the list.\n"
      "{Display/Tips}: with ON the list begins with the buttons of the current screen. When a screen opens, one line names its main buttons, twice after power on.",
      "" },
    { "The keys", "All buttons in one list", "", "More.../Buttons",
      "Every ExtendRR button, sorted by button, with its action and its screen. OFF, N/A or STOCK beside it: its setting is off now.\n"
      "A row of the menu also shows its button, always in the same place.",
      "* PUSH on a button: opens its setting. BACK returns to the list.",
      "" },
    { "The keys", "MENU", "", "",
      "Opens the menu with all settings.",
      "* MENU: opens and closes the menu.\n"
      "* Hold MENU: Player settings.\n"
      "[song list] * MENU in the song list: opens the list menu, with search and sort. Hold MENU: this menu.\n"
      "* SHIFT + MENU: the stock menu.",
      "" },
    { "The keys", "BROWSE, USB 1, USB 2", "song list", "",
      "They open the song list.",
      "* BROWSE: opens and closes the song list.\n"
      "* Hold BROWSE in the list: search.\n"
      "* USB 1, USB 2: opens the song list at that stick.\n"
      "* SHIFT + the same button: the stock list.",
      "BACK goes one level up, SHIFT + BACK closes the list." },
    { "The keys", "TAG LIST, TAG TRACK", "song list", "",
      "ExtendRR has two lists. The tag list is saved on the stick. Up Next is for the songs you play soon and is empty after power off. A tap is for the tag list, a hold is for Up Next.",
      "* TAG TRACK: tags the selected song, or on the decks the loaded song. Again removes the tag. Hold: Up Next.\n"
      "* TAG LIST: opens the tag list. Again closes it. Hold: Up Next.\n"
      "* SHIFT + TAG LIST: the stock tag list.\n"
      "* SHIFT + TAG TRACK in the stock list: the stock tag.",
      "" },
    { "The keys", "INFO", "", "",
      "Details about what is on the screen.",
      "[cdj view] * INFO in CDJ View: details of the loaded songs, over the stopped deck. INFO again closes them.\n"
      "[song list] * INFO in the song list: details of the selected song beside the list. Again: over the whole list. Third time: closes them.\n"
      "* INFO on a row of the menu: this guide at that row. Again: back to the row.\n"
      "[vj view] * INFO in VJ View: the settings of the picture.\n"
      "* SHIFT + INFO: the stock info page.",
      "" },
    { "The keys", "BACK and SHIFT + BACK", "", "",
      "Both close what is open.",
      "* BACK: one step back.\n"
      "[song list] * Hold BACK in the song list: back to the top.\n"
      "* SHIFT + BACK: closes the open menu, list, page or game. Again: the stock decks.\n"
      "* Hold both SHIFT buttons: all mods off.",
      "" },
    { "The keys", "The knob", "", "",
      "The large knob that you turn and push. Its action depends on the screen.",
      "* In a menu or list: turn to choose, push to open.\n"
      "[cdj view] * In CDJ View: turn to zoom, push for the settings. Hold: the stock page GRID ADJUST.\n"
      "[vj view] * In VJ View: turn for another picture.\n"
      "* SHIFT + TURN: another screen.",
      "" },
    { "The keys", "TRACK MARK", "cdj view", "",
      "In CDJ View it opens a line with the settings of the screen, at the foot. While a panel is open over the decks it hides the panel and shows it again.",
      "* TRACK MARK: opens and closes the line.\n"
      "[vj view] * In VJ View: shows the decks, or only the picture.\n"
      "* BEAT < and BEAT >: change the setting while the line is open. Otherwise they are stock.\n"
      "* SHIFT + TRACK MARK: stock, it splits a recording.\n"
      "[song list] In the song list it opens the filters, also while you record.",
      "The line stays open until a button closes it." },
    { "The keys", "TRACK > and TRACK <", "song list", "",
      "They load the next and the previous song of the list the song was loaded from, also from the ExtendRR list.",
      "* TRACK >: loads the next song.\n"
      "* TRACK <: returns to the start of the song. At the start: loads the previous song.\n"
      "* Press several times quickly: skips that many songs.",
      "[radio] While Radio is on it chooses the songs, and these buttons are stock.\n"
      "[automix] While Automix is on it chooses the songs, and these buttons are stock." },

    /* ---------------- CDJ View ---------------- */
    { "CDJ View", "What it shows", "cdj view", "MODS/CDJ View|More.../CDJ View|CDJ View/Layout",
      "The decks on the full screen, with large waveforms and large numbers: title, time, tempo, BPM, key, cues and loops.\n"
      "In the last 30 seconds the title and the time of a playing deck flash red.",
      "* PUSH, then TURN: another layout. PUSH again: the next setting. BACK: done.\n"
      "* STACKED: one deck above the other, with the beat lines in one column for matching by eye.\n"
      "* DOUBLE: side by side.\n"
      "* SINGLE: one deck, as large as possible. DECK 1/2 swaps it.\n"
      "* VERTICAL: side by side, with waveforms that run from top to bottom.\n"
      "The number with the white frame is the deck that DECK 1/2 has chosen.",
      "SHIFT + BACK, when no panel is open: the stock screen." },
    { "CDJ View", "Zoom", "cdj view", "CDJ View/Zoom",
      "How much of the song the waveforms show, from one bar to the whole song.",
      "* TURN right: zoom in.\n"
      "* TURN left: zoom out.\n"
      "With WHOLE SONG the waveform stays still and the playhead moves.",
      "NORMAL is the default." },
    { "CDJ View", "Smooth waveform", "cdj view", "CDJ View/Smooth waveform",
      "The waveforms scroll in finer steps, so they judder less. The beat lines, cues and loops move with them.",
      "The waveform looks a little softer while it moves.\n"
      "A paused deck and WHOLE SONG look the same.",
      "On at first. OFF: a little sharper, and less work for the player." },
    { "CDJ View", "Frame rate", "cdj view", "CDJ View/Frame rate",
      "Frames per second in CDJ View: 20, 30 or 40. Higher moves smoother but is more work for the player.",
      "[stems] While stems play it is 10 at most.\n"
      "[deck 3] With songs on Decks 3 and 4 and a busy player it is 10 at most.\n"
      "[vj view] VJ View uses it too, and lowers it when it is busy.",
      "20 is the default. If the picture stutters or the player says it is busy, go back to 20." },
    { "CDJ View", "Settings line: TRACK MARK", "cdj view", "",
      "Changes CDJ View without the menu. A line at the foot has six settings: phase meter, waveform, sections, layout, deck look and cue marks. The screen changes at once.",
      "* TRACK MARK or PUSH: opens the line. PUSH starts on Layout.\n"
      "* PUSH: the next setting. SHIFT + PUSH: the previous one.\n"
      "* TURN: changes its value. BEAT < and BEAT > do the same.\n"
      "While the line is open the knob does not zoom, and BEAT < and BEAT > do not change the Beat FX.",
      "TRACK MARK or BACK closes the line." },
    { "CDJ View", "Matching the beats", "cdj view", "CDJ View/Phase meter",
      "The phase meter shows the four beats of each deck, one row above the other. The decks are in time when the rows show the same beat.",
      "* Red line in the waveform: the first beat of a bar.\n"
      "* STACKED, VERTICAL: line up the first beats of the decks. Nudge the jog wheel until they form one line.\n"
      "* VERTICAL: the meter is between the waveforms and runs down with them. The deck with the lower light is ahead.\n"
      "* STEP: the meter moves beat by beat, as on a CDJ.\n"
      "* SLIDE: it also shows how far the decks are apart.\n"
      "* Three decks: a row for each, 1, 2, 3 from the top. The MASTER is amber, the deck you control is white. A red row: that deck is not in time.",
      "" },
    { "CDJ View", "Without waveforms: CLASSIC", "cdj view", "CDJ View/Deck look",
      "The look of a DJ player without waveforms: large digits that you can read from a distance, and the beats of each deck.",
      "* The beats: bright on the beat. The phase meter's STEP and SLIDE work here too.\n"
      "* The ring: turns with the song, once in 1.8 seconds. The orange mark is the cue point.\n"
      "* The bar: the whole song, with loops above and cues below. It flashes for the last 30 seconds.\n"
      "* Phase meter OFF: also hides the beats, so that you mix by ear alone.",
      "Set Deck look to WAVEFORMS to return. CLASSIC works in all four layouts." },
    { "CDJ View", "Sections of a song", "cdj view", "CDJ View/Sections|CDJ View/Section names",
      "Shows where each part of a song starts: intro, break, build, full, outro. You see the next part before you hear it.",
      "* KEY: ExtendRR names the parts by the sound of the bass.\n"
      "* REKORDBOX: the phrases from rekordbox, if the song was analysed for them.\n"
      "* SINGLE: also shows the parts of the next 64 bars.",
      "" },
    { "CDJ View", "More on the screen", "cdj view", "CDJ View/Other deck|CDJ View/Bar numbers|CDJ View/Key match|CDJ View/Hide|CDJ View/On air|CDJ View/Cue marks",
      "More details that CDJ View can show or hide. Each has its own row.",
      "* Other deck: the waveform of the other deck, for DOUBLE and SINGLE.\n"
      "* Bar numbers: the number of each bar on the waveform.\n"
      "* Key match: the key turns green when it fits the key of the other deck.\n"
      "* Hide BPM, key: hides one or both, so that you mix by ear. TEMPO and the phase meter stay.\n"
      "* Fader, ON AIR: the channel fader, and ON AIR in red when the room can hear the deck.\n"
      "* Cue marks: the cues on the small waveform. LARGE has letters, SMALL has small marks, OFF shows none.",
      "" },
    { "CDJ View", "Waveform colour", "waveform", "MODS/Waveform|CDJ View/3-BAND colours",
      "3-BAND shows bass, mids and highs in three colours, so you see where the kick is.\n"
      "BASS shows the kick and the bass, with the rest as a shadow. This is the easiest one for lining up two songs in the dark.\n"
      "LOUDNESS uses one colour, brighter where the song is louder. You see breaks and drops from a distance.\n"
      "STOCK is the stock waveform, blue or in colours, as set for your stick.\n"
      "REKORDBOX takes the colour that is set in rekordbox for the stick: 3Band, RGB or blue. If the stick has none: 3-BAND.",
      "{CDJ View/3-BAND colours}: other colours for 3-BAND, the same on all decks.\n"
      "This also changes the stock screen.",
      "" },
    { "CDJ View", "Colours of the decks", "", "MODS/Waveforms and colours|Display/Deck colours|Display/Deck 1 colour|Display/Deck 2 colour|Display/Deck 3 colour|Display/Deck 4 colour",
      "NEUTRAL looks like stock: white, grey and slate, and the playing deck is the light one. Or give each deck a colour, the same on every ExtendRR screen.",
      "{Display/Deck 1 colour}: with CUSTOM each deck has its own row. Red and amber are not offered: they are the beat lines and the MASTER.", "NEUTRAL is the default." },

    /* ---------------- Song list ---------------- */
    { "Song list", "Our song list", "song list", "MODS/Song list|MODS/List columns|Display/Song list foot|Display/Song list waveforms|Display/Headphones sign|Display/Show contents|Display/Song list middle|Display/Song list last|Display/Read USB library",
      "All songs from both sticks with title, artist, BPM, key and time. ExtendRR never changes the library on the stick.",
      "* BROWSE: opens the list.\n"
      "* TURN: up and down. PUSH: opens a folder. Each folder shows its number of playlists and songs.\n"
      "* USB 1, USB 2: opens that stick.\n"
      "* BACK: one level up. Hold BACK: back to the top.\n"
      "{Display/Song list foot}: shows both loaded songs below the list, with waveform, time left, key and BPM. A green triangle: it plays. The bar: how far its fader is open, red while the room hears it. STOCK is the stock strip.\n"
      "{Display/Song list waveforms}: COLOUR as in rekordbox, STOCK blue, or WHITE.\n"
      "{Display/Show contents}: the playlists on the left, and the songs inside the selected one on the right.\n"
      "{Display/Headphones sign}: a small sign on each deck that you hear in the headphones.\n"
      "{Display/Song list middle}, {Display/Song list last}: what the list shows besides title, BPM and key.\n"
      "A green key fits the playing song. A grey row with a small tick: you have played this song tonight.",
      "BROWSE or SHIFT + BACK closes it. SHIFT + BROWSE opens the stock list. With Song list on STOCK, BROWSE opens the stock list." },
    { "Song list", "Loading a song", "song list", "",
      "",
      "* PUSH: loads the song on the stopped deck. The list stays open.\n"
      "* With 3 or 4 decks PUSH asks which deck: TURN, then PUSH.\n"
      "* SHIFT + PUSH: loads the song and returns to the decks.\n"
      "* LOAD 1, LOAD 2: loads on that deck.\n"
      "If it is not clear which deck is free, a box asks: PUSH for deck 1, or TURN first for deck 2.",
      "BACK closes the box without loading." },
    { "Song list", "Search", "song list", "",
      "Searches title, artist, album, label and comment. Any words, in any order.",
      "* Hold BROWSE: opens the search.\n"
      "* TURN: to a letter. A dark letter is in no song.\n"
      "* PUSH: enters the letter. The matching songs show at once.\n"
      "* BACK: deletes a letter.\n"
      "* HOLD BROWSE in a list: searches only that list. ALL USB1, left of SONGS, is the whole stick.\n"
      "* SONGS, left of the A: moves down to the songs found.",
      "SHIFT + BACK closes the search and the list." },
    { "Song list", "Jump and sort", "song list", "",
      "Moves quickly through a long list, or sorts it.",
      "* HOLD PUSH and turn: jumps to the next letter. In a list sorted by BPM: to the next BPM.\n"
      "* Hold SHIFT and turn: changes the order. Title, artist, BPM, key, time, rating, genre, date added.\n"
      "* MENU: both are in the list menu too.",
      "Hold SHIFT and turn all the way left: the original order of the list." },
    { "Song list", "Filters", "song list", "",
      "A row above the songs. It shows only songs that fit the playing song, by key, BPM or genre, or only songs you have not played.",
      "* TRACK MARK: moves to the filters, and back to the songs. With the song map on: HOLD TRACK MARK.\n"
      "* TURN: to a filter. A dim filter would leave no song.\n"
      "* PUSH: on or off. A filled box is on.",
      "BACK in the songs: shows all of them again." },
    { "Song list", "The list menu", "song list", "",
      "All actions for the list and the selected song.",
      "* MENU in the list: opens it.\n"
      "* Sort by: PUSH for all orders. BEAT < and BEAT > on this row change the order at once.\n"
      "* Search, Jump: as above.\n"
      "* More like it: songs that fit this one, best first, or all with the same artist, genre, key or tempo. BACK returns to the list.\n"
      "* Fewer songs: keeps only songs like this one. BACK shows all of them again.\n"
      "* Matches for: only in BEST MATCHES. See the text Best matches.\n"
      "* Whole list to Up Next: adds all songs of the list. Clear Up Next empties it.\n"
      "* Stock list: opens the stock TAG LIST and HOT CUE BANK.\n"
      "* Add to playlist, Make a playlist of it: see the text Your own playlists.\n"
      "* Favourite: puts the playlist or folder on the first page of the song list.",
      "MENU or BACK closes it." },
    { "Song list", "About a song", "song list", "",
      "Cover, album, genre, rating, comment, a small waveform, and the playlists the song is in.",
      "* INFO in the list: shows the details beside the list. They follow the selected song.",
      "INFO again shows them over the whole list. The third time closes them." },
    { "Song list", "Best matches", "song list", "",
      "The songs on the stick that fit the playing song, best first. Key and tempo count most, then the songs you have put together in playlists.",
      "* Where: BROWSE, a stick, then BEST MATCHES.\n"
      "* KEY in a solid block: the same key. With an outline: a key that fits.\n"
      "* TEMPO: how far you have to move the slider.\n"
      "* WHY: the best reason, like SAME GENRE or CLOSE IN A SET.\n"
      "The top of the list says which deck the matches are for. To choose the other deck:\n"
      "* Another deck: at the first song turn up once more, to DECK, then push. Decks 1 to 4 that have a song take turns.",
      "MENU, then the same row again: returns to the first deck." },
    { "Song list", "Song map", "song list", "Display/Song map|Display/Map knob",
      "All songs of a stick, a folder or a playlist on one page, in rows. Left is slower, right is faster, and the slowest rows are at the top. White names fit the playing song in key and tempo, green numbers are the best next songs.",
      "* TRACK MARK: from the list to the map, and back.\n"
      "* BROWSE: by folder. TAG LIST: by key. INFO: by playlist. MENU: by genre. The same button again does what it always does.\n"
      "* TURN: left and right. SHIFT + TURN: up and down. Slowly it goes to the song beside it, spun quickly it goes far.\n"
      "* PUSH: closer, only the row of this song. As soon as every song has its name, PUSH loads it.\n"
      "* BACK: wider again. The line at the top says what PUSH and BACK do now.\n"
      "* BEAT >: the best next song, then the next best. BEAT <: one back.\n"
      "* LOAD: loads at once.\n"
      "MENU with GENRE lit opens the LIST MENU: Look (rows or stars), Knob (swaps the two ways), Arrange by SOUND, Colour, and Choose lists. SOUND reads the waveforms first, that takes a while.\n"
      "{Display/Song map}: STARS, ISLANDS and NAMES are the looks from before. There HOLD TRACK MARK arranges, HOLD PUSH goes nearer, and PUSH asks which deck.",
      "BACK on the widest map: out of it." },
    { "Song list", "Up Next", "song list", "",
      "Up to 99 songs from both sticks, in the order you want to play them. A song leaves the list once you have played it.",
      "* Hold TAG TRACK: adds a song, or removes it.\n"
      "* Hold TAG LIST: opens the list.\n"
      "* SHIFT + TURN in it: moves the song. PUSH loads it, as in every list.\n"
      "* MENU in it, Move this song: moves it with one hand. TURN moves the song, PUSH sets it, BACK cancels.\n"
      "[radio] Radio plays these songs first.\n"
      "[automix] Automix plays these songs first.",
      "Up Next is empty after power off." },
    { "Song list", "Song art", "song list", "Display/Song art",
      "The pictures of the songs, as rekordbox put them on the stick. They show in INFO, in the song list and over the decks.",
      "* LARGE: big where there is room.\n"
      "* SMALL: small everywhere.\n"
      "* OFF: no pictures. The text gets their room.", "" },
    { "Song list", "Preview", "preview", "Display/Preview",
      "Hear a song before you load it. It plays in your headphones only. The room hears nothing and the decks are not affected.",
      "* Hold CUE/LOOP CALL > on a song: plays it from its first chorus, or from the middle. Let go: it stops.\n"
      "* Turn while you hold it: 8 bars forward or back.\n"
      "* LOAD while you hold it: loads that song.",
      "Turn the MIXING knob away from MASTER first. A deck that is reading the stick has priority. Works with MP3, FLAC, WAV and AIFF. A short press of the button is stock." },
    { "Song list", "Tag list", "song list", "Display/Tag list",
      "Up to 500 songs from both sticks that you want to keep ready. The list is saved on the stick with ExtendRR.txt.",
      "* TAG TRACK: tags a song, or removes the tag.\n"
      "* TAG LIST: opens the list. Load from it as from any list.\n"
      "* SHIFT + TURN in it: moves the song.\n"
      "* MENU in it: clears the list. It asks first.\n"
      "* A grey song: its stick is not plugged in. The song stays on the list.",
      "The title bar says SAVED, or why the list is not saved. The stock tag list is a separate list: SHIFT + TAG LIST." },
    { "Song list", "Your own playlists", "song list", "",
      "Make playlists on the player: from your tag list, a filter, a search, or the songs you played tonight.",
      "* MENU in the list, Make a playlist of it: choose a name, then PUSH.\n"
      "* MENU on a song, Add to playlist: choose the playlist, then PUSH.\n"
      "* Where: BROWSE, one or two rows above the sticks: MY PLAYLISTS.\n"
      "* SHIFT + TURN in one: moves the song. MENU: remove a song, rename the playlist or delete it.\n"
      "They are saved on the stick with ExtendRR.txt, not in your rekordbox library. For the computer there is a file of each in ExtendRR_LOG, folder playlists.",
      "Delete playlist asks first. The songs stay on the stick." },
    { "Song list", "What you have played", "song list", "",
      "HISTORY lists the songs since power on, newest first. A song counts after the room has heard it for 20 seconds.",
      "* Where: BROWSE, a stick, then HISTORY.",
      "" },
    { "Song list", "Set Preflight", "set preflight", "More.../Set Preflight",
      "Checks a stick or one playlist before a set. The result is READY, WARNINGS or DO NOT USE. It is read-only.",
      "* PUSH: switches it on. It is off by default.\n"
      "* Turn and push: choose the stick or a playlist to start. A playlist takes seconds, a whole stick minutes.\n"
      "* The result has a line for each song: what is wrong and what to do. PUSH on it for more.\n"
      "* Save as text: saves the result on the stick with ExtendRR.txt.\n"
      "The check pauses while a deck loads, or plays from that stick. It continues if you close the menu.",
      "BACK stops the check at once." },
    { "Song list", "Track Memory", "track memory", "More.../Track Memory",
      "Your own notes for a song. They show for some seconds when the song loads. Track Memory never changes a fader, TRIM or the EQ.",
      "* PUSH: switches it on. It is off by default.\n"
      "* Turn to a note and push: switches the note on. PUSH again: off.\n"
      "* Vocal starts here, Mix out here: saves the current time of the deck.\n"
      "* Great with: saves the song on the other deck as a good partner.\n"
      "* Save on the stick: saves the notes. BACK asks if you forgot. Wait for \"saved\" before you remove the stick.",
      "The last line switches Track Memory off. With Warnings off the notes do not show when a song loads. They are still on this page." },
    { "Song list", "Open Library", "open library", "More.../Open Library|More.../Beat grid range",
      "For a stick without a rekordbox library. ExtendRR makes the waveform and a beat grid, and reads the title and artist from the file. Experimental, off by default.",
      "* LOAD in the player's FOLDER list: the song plays at once, as always.\n"
      "The waveform comes later, all of it at once. It is kept on the stick with ExtendRR.txt, so the next time it is there at once.\n"
      "[cdj view] CDJ View says MAKING WAVEFORM and how much is done.\n"
      "[cdj view] Blue lines and OUR GRID with a tempo: our own beat grid. With a question mark we are not sure of it. No blue lines: no grid was found.\n"
      "The blue lines are only to look at. SYNC, quantise, loops, sections and Decks 3 and 4 still need a rekordbox library.\n"
      "* Beat grid range: 100-200 shows a song at 90 BPM as 180. For slower music choose a lower one.",
      "It pauses while a deck needs the stick. NO WAVEFORM DATA: the song still plays, but its file cannot be analysed. Songs on a rekordbox stick are left as they are." },
    { "Song list", "Autoplay", "", "MODS/Loading|Decks/Autoplay|Player settings/Autoplay",
      "A stock feature: when a song ends, the next song of the list starts. It does not mix.",
      "ON switches AUTO CUE off, because the two do not work together. OFF restores it.",
      "[radio] Autoplay pauses while Radio is on.\n[automix] Autoplay pauses while Automix chooses the next song." },

    /* ---------------- Radio and Automix ---------------- */
    { "Radio and Automix", "What they do", "radio|automix", "More.../Auto",
      "The player chooses the next song, mixes it in, or both. Two rows of the menu set this.\n"
      "Next song: RADIO finds songs that fit, MANUAL uses your own. Transition: MANUAL, JUST START or MIX.",
      "* RADIO + MIX: finds the songs and mixes them.\n"
      "* RADIO + MANUAL: loads the next song on the free deck. You start it and mix it.\n"
      "* MANUAL + MIX: Automix mixes your own songs.\n"
      "* MANUAL + JUST START: plays your list without a mix.\n"
      "* MANUAL + MANUAL: off.\n"
      "They use decks 1 and 2 only. Decks 3 and 4 stay yours.\n"
      "Before you start: raise both channel faders, put the crossfader in the middle and play one song.",
      "Hold SHIFT + SYNC until the bar is full: off. The playing song continues." },
    { "Radio and Automix", "Next song", "radio", "Auto/Next song|Auto/Play|Auto/Order|Auto/Key|Auto/Songs|More.../Auto",
      "Chooses the next song. Up Next always has priority. RADIO never plays a song twice, nor another version of it. You can change these rows while it runs.",
      "* MANUAL: continues with the list you loaded the song from.\n"
      "* RADIO: songs that fit. The rows below set which songs.\n"
      "* Choose from: SAME VIBE plays songs like the last ones: from your playlist, then from lists near it, then from the same genre. Or choose the current list, a genre, or all songs.\n"
      "* Order: STEADY keeps the tempo. FASTER and SLOWER change it a little with every song. SHUFFLE plays any tempo and key.\n"
      "* Key change: STAY keeps the key. MOVE also plays the neighbouring keys, in small steps.\n"
      "* Which songs: all songs, songs with stars, or songs never played.",
      "Hold SHIFT + SYNC, or set both rows to MANUAL." },
    { "Radio and Automix", "Transition", "automix", "Auto/Change|Auto/Mix|Auto/After Up Next|More.../Auto",
      "How the next song starts.",
      "* MANUAL: the song is loaded, and you press PLAY. Nothing starts automatically, not even when the current song ends.\n"
      "* JUST START: the next song starts when the current song ends.\n"
      "* MIX: matches the tempo and the beats itself, without SYNC, and mixes the song in: volume, mids, bass and highs. The bass changes over four or eight bars. SMOOTH takes up to 32 bars, or 8 when the keys clash. QUICK takes 8 bars. CUT changes at once.\n"
      "* After Up Next: LIST continues with the list you loaded from, MATCHES with the songs that fit best.\n"
      "If the tempos are too far apart, the current song echoes out or fades out at the end of a part, and the next song starts there. The window tells you before.",
      "Hold SHIFT + SYNC: off." },
    { "Radio and Automix", "The window", "automix", "Auto/SHIFT + SYNC",
      "Shows the current song, the next song and when the mix begins. It opens automatically before a mix.",
      "* SHIFT + SYNC: starts Radio or Automix, whichever you used last. After that it opens and closes the window.\n"
      "* TURN in the window: MIX NOW, WAIT, OTHER SONG, then Next song, Change and Mix, and SETTINGS, which opens the page Radio and Automix.\n"
      "* PUSH: confirms. The window opens on WAIT, so a PUSH by habit never starts a mix.\n"
      "* BACK: closes the window. Automix stays on.\n"
      "* Hold SHIFT + SYNC: off.",
      "Set this row to OFF and SHIFT + SYNC is stock again." },
    { "Radio and Automix", "Taking over", "automix", "",
      "You can take over at any time. The sound does not jump.",
      "* Move a channel fader or the LOW knob: you control it, and Automix continues with the rest.\n"
      "* PLAY, CUE, a pad, a loop or LOAD: you control the whole mix. The window says YOUR MIX.\n"
      "* When you are done: Automix continues some seconds after only one song is playing.",
      "" },
    { "Radio and Automix", "It waits. Why?", "automix", "",
      "The window says what is missing. The usual reasons:",
      "* A fader is down: raise it.\n"
      "* The crossfader silences a deck: put it in the middle.\n"
      "* No song plays: press PLAY.\n"
      "* No next song: add songs to Up Next, or load one from the song list.",
      "" },

    /* ---------------- FX and EQ ---------------- */
    { "FX and EQ", "Beat FX", "beat fx", "MODS/Beat FX|More.../Effects|Effects/Beat FX now|Effects/ECHO plays|Effects/REVERB plays|Effects/FLANGER plays",
      "The Beat FX switch has three positions: ECHO, REVERB and FLANGER. A bank puts three other effects on them.",
      "* Beat FX in the menu: TURN through the banks. Each one shows its three effects. PUSH: sets it.\n"
      "* STOCK: ECHO, REVERB, FLANGER, as printed.\n"
      "* BANK 2: DELAY, SPIRAL, TRANS.\n"
      "* BANK 3: ROLL, PITCH, FILTER.\n"
      "* BANK 4: REV ROLL, CRUSH, TRANS GATE.\n"
      "* The other controls: FX ON/OFF, LEVEL/DEPTH, BEAT < and BEAT > work as usual.\n"
      "{Effects/ECHO plays}: your own effect for that position. The other two have their own rows. Together they are MY BANK. The rows are there while MY BANK is set.\n"
      "{Effects/Beat FX now}: one of the eight stock effects at once, until you move the switch.\n"
      "[fx page] * On the FX page: SHIFT + a pad of deck 2. The pad of the current bank again: MY BANK.",
      "STOCK: the stock effects return." },
    { "FX and EQ", "FX page", "fx page", "Effects/FX page|MODS/FX page settings|Effects/FX page size|Effects/Effects on the pads|Effects/A pad tap plays|Display/CUE/LOOP CALL",
      "All effects on one page: COLOR FX on the left, BEAT FX on the right. Both decks stay on the screen, and the 8 pads play the row marked PADS.",
      "* Hold BEAT < and BEAT > together: opens and closes the page.\n"
      "* SHIFT + a COLOR FX button: opens and closes it too.\n"
      "* SHIFT + CALL <: opens and closes it at that deck.\n"
      "[groovebox] * SHIFT + CALL >: the same for the Groovebox.\n"
      "* TRACK MARK: hides the open page, and shows it again.\n"
      "* SHIFT + TURN: the next row goes on the pads. The last row has the ways to end an effect. After it come SNAPSHOTS and BUTTONS.\n"
      "* A pad: plays that effect at once, in place of the other one on its side. Again: off, at once. Held longer: the effect ends when you let go, and the previous one returns.\n"
      "* One from each side can play together: a COLOR FX and a BEAT FX.\n"
      "* Two BEAT FX: press two pads together, or hold one and tap another. The pads that can be combined light up white.\n"
      "* A pad held, and TURN: the strength of that effect, also when the press switched it off. BEAT < and BEAT >: its beat.\n"
      "* The lights: green is on, dim is ready, dark is not available now. Flashing amber waits for its beat. A held one flashes with the beat.\n"
      "* COLOR FX: the COLOR knob of each channel controls it. TURN A COLOR KNOB flashes while both are in the middle.\n"
      "* HOT CUE: returns the pads of that side to the deck. BEAT LOOP, SLIP LOOP and BEAT JUMP do the same.\n"
      "* Hold SHIFT: the banks. SHIFT + a pad on the left: another bank for the COLOR FX buttons. On the right: for the Beat FX switch.\n"
      "* TURN: to an effect. PUSH: plays it alone. PUSH again: off. SHIFT + PUSH: adds it to the current one.\n"
      "{Effects/A pad tap plays} ONE EFFECT: as described here. STACK: a tap or PUSH adds to the active effects. A + marks what can be added.\n"
      "* LEVEL/DEPTH: the strength of both effects. BEAT < and BEAT >: the beat of the effect the page names.\n"
      "* CH SELECT: the channel.\n"
      "* ECHO OUT: hold its pad. The song fades into an echo and returns when you let go.\n"
      "* MANUAL of TRANS GATE: PUSH it, then TURN: how fast. PUSH again: choose effects.\n"
      "* SHIFT + FX ON/OFF: BACKSPIN when no effect is on and none ended in the last second. Else it ends the effect with CUT, ECHO OUT or BACKSPIN, whichever you chose with PUSH."
      " On the SMALL and FULL SCREEN page: as set in the last row.\n"
      "The first eight BEAT FX are stock. The player can run one stock effect at a time. Beside it, ExtendRR plays TRANS, FLANGER and REVERB as TRANS GATE, JET and SPACE. For the others the page says which effect was switched off.\n"
      "{Effects/FX page size} WITH DECKS: 8 at a time, larger. SMALL: a box over the stopped deck. FULL SCREEN: also shows what each control does now.",
      "The same button again, or BACK, closes the page. The effect stays on. FX ON/OFF switches all effects off." },
    { "FX and EQ", "More on the FX page", "", "Effects/FX chains|Effects/FX more|Effects/FX page: pairs|Effects/FX page: 7 more",
      "Two more groups for the FX page. By default the 7 more effects are on and the pairs are off.",
      "[fx chains] * Pairs: ready-made, like ECHO into GATE. OWN is a pair you choose yourself.\n"
      "[fx more] * 7 more: SPACE, NOISE UP, TREMOLO, JET, VOWEL, PHONE and NOISE RISER.\n"
      "[fx more] * LEVEL/DEPTH: the level of NOISE RISER. The riser starts only after the knob was at 0 once.",
      "" },
    { "FX and EQ", "Snapshots", "fx page", "",
      "A pad saves the current effects and loop. One press brings them back.",
      "* SHIFT + TURN on the FX page: to SNAPSHOTS.\n"
      "* A pad that says KEEP: saves what is on. The pad then shows its contents.\n"
      "* The same pad again: returns to what was on before. Once more: switches the snapshot on again.\n"
      "* Held: the snapshot is on until you let go.\n"
      "* TURN to a full one, SHIFT + PUSH: empties it.\n"
      "A snapshot saves the effects with their BEAT, the COLOR FX, and a loop in whole beats or parts of a beat. EQ, faders and knobs stay where you leave them.\n"
      "The loop starts on the deck chosen with CH SELECT. At MASTER: on the audible deck.",
      "Snapshots last until power off." },
    { "FX and EQ", "What the effect buttons play", "fx page", "",
      "The last row of the FX page shows what the buttons play: the four COLOR FX buttons, and the ECHO, REVERB and FLANGER positions of the Beat FX switch.",
      "* SHIFT + TURN on the FX page: to BUTTONS, the last row.\n"
      "* PUSH on one, TURN: another effect. PUSH: sets it. BACK: cancels.\n"
      "* A pad: plays the effect, like the button.\n"
      "The stock banks are unchanged: a changed COLOR FX button makes your own bank. The last tile chooses the bank.",
      "The menu has the same: Beat FX and Color FX, and with MY BANK the rows under FX and EQ. To keep them after power off, use ExtendRR.txt or Profiles." },
    { "FX and EQ", "Backspin and Rev Roll", "beat fx extra", "Effects/Beat FX extra|Effects/Replace Beat FX|Decks/Backspin length|Decks/An effect ends by",
      "Two effects that replace the Beat FX.",
      "* BACKSPIN: the song spins backwards and slows down, like a record you push back.\n"
      "* REV ROLL: repeats the last beats backwards.\n"
      "* FX ON/OFF: starts and stops the effect.\n"
      "* BEAT < and BEAT >: change its length.",
      "Choose OFF and FX ON/OFF plays the Beat FX again." },
    { "FX and EQ", "Free Beat FX time", "beat fx time", "Effects/Beat FX time",
      "Sets the time of a Beat FX freely, in steps of a thousandth of a second.",
      "* SHIFT + LEVEL/DEPTH: changes the time. The screen shows it.\n"
      "* LEVEL/DEPTH afterwards: the effect level waits until the knob passes its old place, so it does not jump.",
      "BEAT < or BEAT > returns to whole beats." },
    { "FX and EQ", "Beat FX on MIC or AUX", "eq style", "Effects/Mixer|Effects/Beat FX channel",
      "The Beat FX can work on the microphone or on the AUX input too.",
      "* SHIFT + CH SELECT, left end: MIC.\n"
      "* SHIFT + CH SELECT, middle: AUX.\n"
      "Take care with echo on an open microphone: it can cause feedback.",
      "Move CH SELECT without SHIFT to return to the stock channels. Mixer extras OFF removes this and the EQ styles." },
    { "FX and EQ", "Color FX in banks", "color fx", "MODS/Color FX|Effects/Color FX banks|Effects/DUB ECHO plays|Effects/PITCH plays|Effects/NOISE plays|Effects/FILTER plays",
      "The four COLOR FX buttons can play more than one effect each. Bank 1 is stock. Banks 2 to 4 have twelve more effects.",
      "* Hold the DUB ECHO button for a second: bank 1.\n"
      "* Hold PITCH: bank 2. Hold NOISE: bank 3. Hold FILTER: bank 4. The screen says FX BANK 2, for example.\n"
      "[fx page] * On the FX page: SHIFT + a pad of deck 1. The pad of the current bank again: MY BANK.\n"
      "* Color FX in the menu: TURN through the banks. Each one shows which effect is on which button.\n"
      "* Color FX in the menu, MY BANK: your own four effects, chosen in the rows below it.\n"
      "* COLOR knob of the channel: left and right of the centre have different effects, as usual.",
      "STOCK, or bank 1: the four stock effects." },
    { "FX and EQ", "EQ: what the knobs do", "", "Effects/EQ and knobs|EQ and knobs/EQ curve|Player settings/EQ curve",
      "The page EQ and knobs shows the current EQ curve, one line for each deck.",
      "* EQUALIZER: a knob turned left lowers its band.\n"
      "* ISOLATOR: a knob turned left cuts its band to silence.",
      "This is a stock setting. The player keeps it after power off." },
    { "FX and EQ", "EQ styles", "eq style", "EQ and knobs/EQ style",
      "Other curves for LOW, MID and HI. A large curve moves with the knobs.",
      "* TURN: shows a style. PUSH: sets it. PUSH again: the stock EQ.\n"
      "* DECK 1/2: for both decks, or for one deck.\n"
      "* SUB: LOW cuts only the deepest bass. WIDE: each knob works on a wider band. PRECISE: each knob stays in its own band.\n"
      "* +12 DB: fully right is louder. Turn TRIM down first when the song is loud.\n"
      "* TURN, on OWN: moves the border between two bands. Touch LOW or HI on the mixer to choose the border.",
      "PUSH returns to the stock EQ. With the knobs in the centre all styles sound the same. Profiles can keep a style after power off." },
    { "Decks", "Trim helper", "trim helper", "Decks/Trim helper",
      "Shows how far to turn TRIM so that the next song is as loud as the playing one.",
      "* SHOW: when the next song is 3 dB or more too loud or too quiet, the last line says so, for example TRIM -4 DB. Turn its TRIM until it shows TRIM OK.\n"
      "* AUTO: corrects the level of each song before the room hears it. TRIM works on top of this.\n"
      "It never changes the level of an audible song. It reads the waveform: most songs are within 1 dB, a few are not.",
      "OFF: every song plays at its own level." },
    { "FX and EQ", "The AUX knob", "aux knob", "EQ and knobs/AUX knob",
      "The AUX knob is free while its switch is at OFF. It can shape the Color FX of both decks.",
      "* COLOR FX: the knob changes the sound of the Color FX, for example the length of an echo.\n"
      "Turn the knob to its centre once. Until then it has no effect.",
      "STOCK, or the AUX switch at LINE or PORTABLE: the knob is the volume of the AUX input." },
    { "FX and EQ", "The MIC EQ knobs", "mic eq knobs", "EQ and knobs/Mic EQ knobs",
      "MIC EQ HI and MIC EQ LOW are free while the MIC switch is at OFF.",
      "* FX EQ: shapes the sound of the effects, not the song. For example, it can cut the bass of an echo.\n"
      "* RISER: MIC EQ HI plays a rising noise, MIC EQ LOW is its volume. The Beat FX switch CH SELECT has to be at MASTER.\n"
      "With {Decks/Volume of 3/4} on MIC KNOBS, HI is the volume of Deck 3, LOW that of Deck 4, or the bass of Deck 3 with 3 decks. FX EQ and RISER wait.\n"
      "Turn the knob to its centre once. Until then it has no effect.",
      "Switch the MIC on and the knobs control the microphone again." },

    /* ---------------- Pads and loops ---------------- */
    { "Pads and loops", "Bigger beat jumps", "beat jump", "Decks/Beat jump 3 + 4|Decks/Remember jump page",
      "BEAT JUMP has two stock pages. Two more pages jump 16, 32, 64 or 128 beats. The left pads jump back, the right pads jump forward.",
      "* BEAT JUMP: the next page.\n"
      "* On page 3 the button blinks evenly: 16 and 32 beats.\n"
      "* On page 4 it flashes twice: 64 and 128 beats.",
      "Press another pad mode button, like HOT CUE." },
    { "Pads and loops", "Gate cue", "gate cue", "Decks/Gate cue",
      "A hot cue plays only while you hold its pad. Use it to find a cue, or for short stabs.",
      "It works on a stopped deck.\n"
      "* Hold the pad: the song plays from there.\n"
      "* Let go: the song stops and returns to the hot cue.\n"
      "* PLAY while you hold: the song keeps playing.",
      "" },
    { "Pads and loops", "Hot cue protect", "hot cue protect", "Decks/Hot cue protect",
      "Prevents a hot cue from being deleted by accident.",
      "* SHIFT + pad: asks first.\n"
      "* The same again within 2 seconds: deletes it.",
      "" },
    { "Pads and loops", "Pad lights", "pad lights", "Decks/Pad lights",
      "The pads of a playing deck flash to the music. They work as usual.",
      "* BEAT: the pads count the four beats of a bar.\n"
      "* CHASE: a light runs across them.\n"
      "* SHOW: a new pattern every four bars. COLOUR: the same in colours.\n"
      "* Press a pad or hold SHIFT: shows the hot cue lights for a moment.",
      "" },
    { "Pads and loops", "Stems", "stems", "Decks/Stems|Decks/Stems page",
      "Switch the voice, the melody or the drums of a song off and on. The song needs stems on the stick, made on a computer in Studio or OverCue.\n"
      "Stems: OFF keeps the feature off, ON uses Decks 1 and 2, ON + 3/4 also uses Decks 3 and 4. Each deck's timing must be checked before its mutes are heard.",
      "* BEAT LOOP: opens STEMS on both decks with stems. Press again for stock loops.\n"
      "* 1: the voice. 2: the melody. 3: the drums. 4: the full song, again: your choice.\n"
      "* Hold 1, 2 or 3 and turn the knob: how loud it is.\n"
      "* SHIFT + 1, 2 or 3: only that part. Again: all back.\n"
      "* TURN and PUSH: a move, such as NO VOICE. SWAP DRUMS trades the drums of two songs in SYNC on the next bar.\n"
      "SONGS on that page opens the list of songs with stems. It is also in the song list.\n"
      "BEAT LOOP blinks while a part is off or turned down.",
      "BACK, or HOT CUE: the pads are normal again. What is off stays off until you change it or load another song." },
    { "Pads and loops", "Sample pad", "sample pad", "More.../Sample pad",
      "Eight of your own short sounds on the pads, over the music. The room hears them.",
      "Put WAV or MP3 files in a folder SAMPLES on the stick with ExtendRR.txt. The first eight by name are loaded.\n"
      "* Hold HOT CUE for half a second: the pads of that deck play sounds.\n"
      "* Pad: plays it. SHIFT + pad stops it.\n"
      "* BACK: shrinks the window to a thin line. TRACK MARK opens it again.\n"
      "* On its page: the volume, and whether a sound waits for the beat.",
      "Press any pad mode button of that deck, like HOT CUE. SHIFT + BACK does it for both decks, and the screen stays the same." },
    { "Pads and loops", "Catch", "sample pad", "More.../Sample pad",
      "A pad catches the last 4 bars of its deck as a loop, cut on the bar. The loop plays in time, also after you load another song.",
      "Switch the sample pad on. Hold HOT CUE: the pads open with two pages, SAMPLES and CATCH.\n"
      "* HOLD HOT CUE again: the other page. On CATCH all eight pads catch, four for each deck. On SAMPLES the empty pads do.\n"
      "* Empty pad: press it right after the part you like. READY means the loop is caught. It does not play yet.\n"
      "* The same pad again: the loop starts on the beat. Once more: it stops.\n"
      "* Pad held, BEAT < or >: 1, 2, 4 or 8 bars. Also while the loop plays.\n"
      "* SHIFT + pad: empties the pad. Again within 10 seconds: undo.\n"
      "While a deck plays its own bass, the loop leaves the bass out and shows NO LOWS. Turn that deck's LOW down to hear the bass of the loop. You can change this on the page of the sample pad.\n"
      "A green mark beside SAMPLES or CATCH: something is playing on that page.",
      "SHIFT + HOT CUE stops all loops. LOOP stays on the screen while a loop plays." },
    { "Pads and loops", "Groovebox", "", "Decks/Groovebox|Decks/Groovebox synth",
      "Your own drums and chords over the song, in time and in key. The song needs a beat grid from rekordbox.\n"
      "At every start only you hear it, in the headphones. Turn MIXING towards CUE.",
      "* Hold SLIP LOOP for half a second: opens it. It is silent at first.\n"
      "* Pads of deck 1: hats, clap, percussion, kick. Each starts with the next bar. Press again: it stops with the next bar.\n"
      "* Pads of deck 2: chords that fit the song. A chord repeats while you hold its pad.\n"
      "* SHIFT + pad: a single hit, or the chord an octave higher.\n"
      "* TURN: changes the value between the two arrows. PUSH: moves to the next value, from VOLUME to OUT and BEAT OF.\n"
      "* BEAT OF: which deck sets the beat: the MASTER, or always deck 1 or deck 2. It is at the top right.\n"
      "* ENERGY: 1 plays a few hits, 4 plays all of them.\n"
      "* KIT: HOUSE, 808, GARAGE or DUB. Each has its own drums and its own chord sound.\n"
      "* SYNTH: another sound for the chords. PAD lasts while you hold it, ACID plays a sequence. SUB is a bass: turn the song's LOW down first.\n"
      "* Hold a chord pad and TURN: another chord on that pad. CHORDS: other chords on all four.\n"
      "* BACK: shrinks it to a thin line, and it plays on. Hold SLIP LOOP: opens it again.\n"
      "* HOT CUE of a deck: returns the pads to that deck.\n"
      "[deck 3] The extra decks are off while the Groovebox is on: only one of the two can run.",
      "SHIFT + SLIP LOOP, on every screen: ends it with the next beat. OUT at STOP and PUSH does the same. SHIFT + BACK only hides it while it plays, and ends it when it is silent." },
    { "Pads and loops", "Groovebox: the DEMO", "", "Decks/Groovebox",
      "A demo of the Groovebox, about two minutes long, over your song and only in the headphones. A line on the screen names the button for what you hear.",
      "* 1: Choose DEMO in the menu, then press MENU to close it.\n"
      "* 2: Play a song that has a beat grid and a key.\n"
      "* 3: Turn MIXING towards CUE and listen.\n"
      "* A pad, or SLIP LOOP: ends the demo, and you play on.",
      "SHIFT + BACK ends it." },
    { "Pads and loops", "Groovebox: the room", "", "Decks/Groovebox",
      "The room does not hear the Groovebox until you choose ROOM. The screen always shows who hears it.",
      "* 1: PUSH until OUT is selected.\n"
      "* 2: TURN once. PHONES changes to ROOM. The room hears nothing yet.\n"
      "* 3: PUSH: the Groovebox fades in over one bar.\n"
      "* VOLUME: starts at 50 %. 100 % is as loud as a loud song.",
      "To return: OUT, PHONES, PUSH. To end it: OUT, STOP, PUSH." },
    { "Pads and loops", "Groovebox: on a fader", "", "Decks/Groovebox",
      "While one deck plays, the Groovebox can use the channel of the stopped deck: its fader, TRIM, EQ, Color FX and CUE, like a third deck.",
      "* 1: Close the fader of the deck that is stopped.\n"
      "* 2: PUSH until OUT is selected. TURN to FADER with the number of that deck.\n"
      "* 3: PUSH: the Groovebox is on that channel. You hear it in the headphones until the fader is open.\n"
      "* 4: Open the fader: the room hears it.",
      "Play a song on that deck and the Groovebox leaves the channel at once. It is in the headphones again." },

    /* ---------------- VJ View ---------------- */
    { "VJ View", "What it is", "vj view", "MODS/VJ View|More.../VJ View|VJ View/Picture",
      "Full-screen pictures that move to your music. They follow the faders and the EQ, so they show only what the room hears.",
      "* TURN: the next picture. Its name shows for a moment.\n"
      "* AUTO: chooses a picture that fits the music.\n"
      "* INFO: a small panel with the settings. PUSH: the next one. TURN: changes it.",
      "SHIFT + BACK returns to the stock screen. MENU and BROWSE open over the picture." },
    { "VJ View", "The lizard", "vj view", "More.../Lizard",
      "One more picture for VJ View: a lizard that hits a big button on every beat.",
      "* ON: TURN in VJ View finds it after AURORA.", "Off by default." },
    { "VJ View", "How much it moves", "vj view", "VJ View/Sensitivity",
      "How strongly the music moves the picture.",
      "* HIGH, MAX: for quiet songs.\n"
      "* LOW: for less movement.", "" },
    { "VJ View", "The tracks under it", "vj view", "VJ View/Tracks",
      "How much of the decks you see below the picture. TRACK MARK in VJ View: the next one of the three.",
      "* FULL: the decks with waveform, time, BPM, key, loops and cues, to mix by.\n"
      "* MINI: the waveforms, the time left and the BPM. A stopped deck is shown larger, to set the cue.\n"
      "* OFF: only the picture.\n"
      "With FULL the knob and the pads work the decks:\n"
      "* TURN: zooms the waveforms.\n"
      "* HOLD PUSH: the stock page GRID ADJUST.\n"
      "* INFO: details of the loaded songs.",
      "[deck 3] While Deck 3 is on, it also has a row. Light number: the selected deck. Red: ON AIR." },
    { "VJ View", "Pads in VJ View", "vj view", "VJ View/Pads",
      "The pads change the picture. They do not change the music.",
      "* SHIFT + pad: one of eight pictures.\n"
      "* Hold SHIFT + pad for a second: puts the current picture on that pad.\n"
      "* Pad of a playing deck: mirror, colour, freeze or burst, while you hold it.\n"
      "The pads of a stopped deck are your hot cues, as usual.",
      "OFF: the pads are stock in VJ View too." },
    { "VJ View", "Your own video", "clips", "VJ View/Clip|VJ View/Clip sound|VJ View/Clip to the beat",
      "Your own short video as one of the pictures. ExtendRR Studio on a computer converts it. Copy it to the folder CLIPS on the stick.",
      "* CLIP: the last picture in the list.\n"
      "* Clip to the beat: the video follows the tempo of the music.\n"
      "* Clip sound: the room hears the sound of the video over the music.",
      "Turn to another picture to stop the video and its sound." },

    /* ---------------- Decks ---------------- */
    { "Decks", "Tempo ranges", "tempo ranges", "More.../Tempo and practice|Tempo and practice/Tempo ranges|Tempo and practice/Own tempo range",
      "The ranges on the TEMPO RANGE button. A smaller range makes the slider finer.",
      "* Tempo ranges: another set of four.\n"
      "* Own tempo range: your own range, in percent.\n"
      "The change waits until both decks are stopped, so that the tempo does not jump.",
      "OFF: the stock ranges." },
    { "Decks", "Tempo glide", "tempo glide", "Tempo and practice/Tempo glide",
      "Returns a song slowly to its original tempo after a mix.",
      "* SHIFT + MASTER TEMPO: starts it. The menu sets over how many beats.\n"
      "* Again: returns to the tempo of the slider.\n"
      "* PICK UP on the screen: move the slider until it controls the tempo again.",
      "Tempo glide has no effect while SYNC is on." },
    { "Decks", "TEMPO slider lock", "slider guard", "Tempo and practice/Slider guard",
      "Locks the TEMPO slider of a playing deck after it has not moved for a while. A small bump has no effect.",
      "To unlock it, move the slider clearly. The tempo follows without a jump.", "" },
    { "Decks", "Start on the bar", "launch on bar", "Tempo and practice/Launch on bar",
      "The song starts automatically on the next bar of the other deck. You can press early.",
      "* SHIFT + PLAY: waits for the bar. The screen counts down.\n"
      "* PLAY: starts at once.\n"
      "* CUE: cancels.",
      "" },
    { "Decks", "Slip and reverse", "slip", "More.../Decks|Decks/SLIP and REV|Decks/SLIP after load|Decks/Reverse button",
      "With slip on, the song continues silently while you scratch, loop or play in reverse. Let go and it plays from where it would have been.",
      "* SHIFT + MEMORY: slip on and off. The playhead turns yellow.\n"
      "* SHIFT + DELETE: reverse. With slip on, only while you hold it.\n"
      "* Reverse button: sets whether reverse works while you hold the button, or on and off.\n"
      "* SLIP after load: slip stays on for the next song.",
      "" },
    { "Decks", "Brakes", "slip", "Decks/Brake mode|Decks/Brake deck 1|Decks/Brake deck 2",
      "How long a deck takes to stop and to start, like a turntable.",
      "* SHIFT + AUX: changes the time for the deck whose SHIFT you hold. Fully left: at once.\n"
      "* Brake mode: only the stop, only the start, or both.",
      "0 MS is stock." },
    { "Decks", "The jog wheel", "jog adjust", "Decks/Jog adjust",
      "How long the song keeps spinning after you let go of the jog wheel. Only with VINYL on.",
      "* LOW: shorter.\n"
      "* MEDIUM: stock.\n"
      "* HIGH: longer.\n"
      "* CUSTOM: your own value. You can try it on the deck while you change it.", "" },
    { "Decks", "Moving the beat grid", "", "Decks/Grid adjust",
      "If the beat lines of a song are not on the beat, move them on the stock page GRID ADJUST.",
      "[cdj view] * HOLD PUSH in CDJ View: opens the page, after half a second.\n"
      "* TURN: moves the grid.\n"
      "* MENU: more actions, for example to set the grid again.\n"
      "The player saves the moved grid on the stick.",
      "HOLD PUSH again: back to the last screen. If the screen says NO BEAT GRID, the song has none. Analyse it in rekordbox." },
    { "Decks", "Grid check", "", "Warnings/Grid check",
      "Checks whether the beat grid of each loaded song is on the kicks. If not, a message says so once. Grid check never changes a grid automatically.",
      "* BEAT GRID 40 MS LATE, or EARLY: HOLD PUSH while the message shows. The stock page GRID ADJUST opens and the grid moves onto the kicks. HOLD PUSH again: back.\n"
      "The player saves each moved grid on the stick and uses it the next time you load the song.\n"
      "* TURN there: adjusts the grid by ear. MENU > RESET restores the rekordbox grid. On a playing deck you turn the grid yourself.\n"
      "* BEAT GRID HALF A BEAT OFF: set CUE on a kick, HOLD PUSH, press MENU, choose SNAP GRID CUE.\n"
      "* GRID 60 MS OFF FROM 3:25: the tempo changes there. SYNC is not reliable after it: mix that part by ear.\n"
      "* BPM 128.06, GRID SAYS 128.00: the BPM of the grid is wrong. Moving the grid does not help. Analyse the song again in rekordbox.\n"
      "It needs a kick on every beat. For other songs there is no message.",
      "OFF by default." },
    { "Decks", "Extra decks", "", "MODS/Number of decks|MODS/Extra decks|Decks/Extra decks: how to|Decks/Volume of 3/4|Decks/VINYL changes|Decks/DECK 1/2 selects 3/4|Decks/Stock shows 3/4|Decks/SYNC of 3/4|Decks/CUE of 3/4 off at full",
      "A third and a fourth song. Deck 3 is on the left side, Deck 4 on the right side. The room hears one once you bring its fader up. New: try it at home first.\nThe screen shows Deck 3 or 4 once you load a song on it, or choose the number in the menu.",
      "* {MODS/Number of decks}: 3 at first. 4 adds Deck 4, 2 switches the extra decks off.\n"
      "* PUSH on a song: LOAD DECK 3 is in the list that opens.\n"
      "* SHIFT + LOAD 1: loads it on Deck 3. SHIFT + LOAD 2: on Deck 4, with 4 DECKS. HOLD it: removes the song.\n"
      "* VINYL: that side controls its extra deck. VINYL again: its own deck. All its buttons, the jog wheel, the pads and the lights change with it. SHIFT + VINYL: the stock VINYL button.\n"
      "* FADER 1, EQ 1 and TRIM 1 change with it too: they control Deck 3 while the left side does. The right side does the same with Deck 4. The sound of decks 1 and 2 is unchanged.\n"
      "* FADER 1 all the way down once, then up: now the room hears Deck 3. Until then the deck shows a small amber fader with an arrow.\n"
      "* DECK 1/2: the next deck, 1, 2, 3, 4, and its side follows. HOLD it: the mixer.\n"
      "* PLAY: starts at once. With QUANTIZE on: on the nearest beat of the MASTER. QUANTIZE of deck 1 counts for Deck 3, that of deck 2 for Deck 4.\n"
      "* SYNC: on and off, as on decks 1 and 2. Flashing: on, but not on the beat now.\n"
      "* The jog wheel: with VINYL on, the top holds the song and scratches, the edge nudges. VINYL off: every part nudges.\n"
      "* CUE of that channel: its headphones, on and off.\n"
      "* CUE: as on decks 1 and 2. HOLD it to play from the cue. CALL while it is stopped: its memory cues.\n"
      "* TRACK <: returns to the start of the song. HOLD SEARCH: moves through the song.\n"
      "* HOT CUE, BEAT LOOP, BEAT JUMP: the pads do this on the extra deck. RELOOP/EXIT ends a loop.\n"
      "* SLIP LOOP: HOLD a pad to loop. Let go: the song continues where it would have been.\n"
      "* SHIFT + pad: deletes a hot cue. An empty pad sets one, with QUANTIZE on the nearest beat. They last until the next song.\n"
      "* Hold SYNC twice: moves the song to deck 1 or 2, whichever is stopped with its fader down.\n"
      "MOVE TO MATCH on the screen: move that fader or knob to the value shown. Until then it has no effect.\nBeat FX and Color FX work on decks 1 and 2 only.",
      "For the first time: START at {Decks/Extra decks: how to} explains each step with Deck 3, in the headphones only.\nMIC KNOBS at {Decks/Volume of 3/4}: MIC EQ HI is the volume of Deck 3, MIC EQ LOW that of Deck 4, with MIC on OFF. The faders stay with decks 1 and 2. On CROSSFADER LEFT or RIGHT, for 3 decks: the CROSSFADER is the volume.\n{Decks/VINYL changes} on BOTH SIDES: one press changes both sides, with 4 decks.\nIf the player gets too busy, a line warns you. Then Deck 4, or Deck 3, loops its last bars and continues automatically. PLAY, CUE or a pad ends the loop at once. Only at the very end it is paused. Decks 1 and 2 play on.\nOFF in the menu fades the extra decks out and switches them off at once. {Decks/Groovebox} is off while they are on: only one of the two can run." },
    { "Decks", "Show the file type", "cdj view", "Decks/Show file type",
      "Shows [FLAC] beside the title of a song that is a FLAC file.",
      "[flac] It shows on every deck, in the menu and in the song list. Other files get no mark.",
      "" },
    { "Decks", "FLAC files", "flac", "Decks/FLAC",
      "Plays FLAC files like any other song.",
      "Insert the stick with the FLAC files after ExtendRR has loaded. Otherwise they do not show in the folders.", "" },
    { "Decks", "Song rescue", "keep songs", "MODS/Song rescue|Decks/Keep songs|Decks/Rescue messages|Decks/Rescue in stock|Decks/Quick restart|Decks/Rescue folder",
      "Copies each loaded song into memory, so that it can play on when its stick is removed.",
      "* PLAY: the copy takes some seconds. A small disk beside the song fills up.\n"
      "The disk is full: the whole song is safe. You can remove the stick.\n"
      "USB STOP: a song with a full disk stays on its deck, playing or stopped.\n"
      "The stick is out: the deck says so, and the song plays on to its end.\n"
      "The stick is back: the deck says so. LOAD the song again to use the stick.\n"
      "TRACK SEARCH < more than 2 seconds into a song in memory: it starts again at once.\n"
      "[cdj view] NOT PROTECTED: leave the stick in.",
      "If the copy is not complete, or the song is very long, the deck plays what it has and then loops up to 64 bars: RESCUE. Insert the stick again and the song continues. While you record, songs on USB2 are copied later: the recording has priority." },
    { "Decks", "The stock screen", "", "More.../Display|Display/Playhead|Display/Bar numbers",
      "Small additions to the stock screen with both decks.",
      "* Playhead: LEFT shows more of the song ahead.\n"
      "* Stock bar numbers: a number and a thin line at each bar.", "" },
    { "Decks", "How a key is written", "keys", "Display/Keys",
      "The same key has several names, like 8A, Am or 1m. Choose the one you know. It is used on every screen.",
      "", "AS EXPORTED: as written by rekordbox." },
    { "Decks", "DJ set timer", "set list", "Display/Set clock",
      "The time since your first song, or the time left of your set.",
      "* ON: counts up.\n"
      "* 60, 90 and so on: counts down from that many minutes, and tells you when 10 are left.",
      "" },
    { "Decks", "Stock settings: loading, cues", "", "Player settings/Load lock|Player settings/Quantize|Player settings/Hot cue load|Player settings/Hot cue colours|Player settings/Auto cue deck 1|Player settings/Auto cue deck 2|Player settings/Auto cue level",
      "From the stock UTILITY menu. The player keeps them after power off.",
      "* Load lock: a playing deck refuses a new song.\n"
      "* Quantize: the step that loops and cues snap to.\n"
      "* Load hot cues: loads the hot cues with the song.\n"
      "* Hot cue colours: the pads use the colours from rekordbox.\n"
      "* Auto cue deck 1, Auto cue deck 2: a loaded song waits at its first sound. The same as holding TIME MODE.\n"
      "* Auto cue level: the loudness at which AUTO CUE stops.", "" },
    { "Decks", "Songs start at", "song start", "Decks/Songs start at",
      "Where a song waits after LOAD, on every deck. A playing deck plays the new song at once, as usual.",
      "* FIRST BEAT: the first beat after the sound starts. Without a beat close to it: the first sound.\n"
      "* FIRST BAR: beat 1 of its first bar.\n"
      "* STOCK: at 0:00, or where AUTO CUE sets it.\n"
      "* Auto cue level: at MEMORY, a memory cue has priority.",
      "If a vocal starts before the first beat, its start is cut. Set a memory cue there." },
    { "Decks", "Stock settings: mixer", "", "Player settings/Fader curve|Player settings/Master level|Player settings/Headphones",
      "From the stock UTILITY menu. The player keeps them after power off.",
      "* Fader curve: how quickly a channel fader opens.\n"
      "* Master level: 0 DB is the loudest. If the sound is too loud at a low MASTER LEVEL, choose -6 or -12 DB.\n"
      "* Headphones: MONO SPLIT plays the cue in one ear and the master in the other.",
      "Turn the volume down before you change Master level: the sound can get louder at once." },
    { "Decks", "Stock settings: screen, power", "", "Player settings/On air display|Player settings/Brightness|Player settings/Stock screen saver|Player settings/Power off by itself",
      "From the stock UTILITY menu. The player keeps them after power off.",
      "* On air display: the stock screen shows which deck the room hears.\n"
      "* Brightness: 1 is dark, 5 is bright.\n"
      "* Stock screen saver: only dims the screen, after 5 minutes with empty decks, after 100 with a song loaded.\n"
      "* Auto power off: after 20 minutes without a playing song and without a USB stick. HELD OFF: Stock power off is on BLOCK, so the player stays on. It keeps its own setting. ALLOW restores the stock timer and can lose the mods.",
      "For a picture and then a black screen, also with songs loaded: Screen saver." },
    { "Decks", "Screen saver", "", "Display/Screen saver|MODS/Screen off and sleep|Display/Saver time|Display/Saver picture|Display/Saver brightness",
      "A picture, then a black screen, when nobody touches the player and nothing plays. Any touch brings it back and does its job, as with the stock screen saver.",
      "* A time, 1 MIN to 12 HOURS: also with songs loaded and paused.\n"
      "[vj view] * Before it goes black: a calm picture of VJ View, darker than usual. The menu and the lists open again with the touch. In a game: the same screen, dimmed.\n"
      "[vj view] * Saver time, Saver picture, Saver brightness: how long, which one, how bright. NONE only dims. ALWAYS: never black.\n"
      "* NEVER: the screen stays on. STOCK: only the stock screen saver, which dims.\n"
      "It waits while anything plays, also on AUX or MIC, and during a test.",
      "Not yet tested on a player." },
    { "Decks", "Light Master Tempo", "light master tempo", "Tempo and practice/Light Master Tempo",
      "Master Tempo takes less of the processor, at every tempo. The sound is the same.",
      "* ON: for the first seconds it only compares itself with the player. Then it does part of the work of Master Tempo on decks 1 and 2.\n"
      "* OFF: Master Tempo as the player does it.\n"
      "If anything is not the same, it stays off until you switch the player off and on.",
      "Not yet tested on a player." },
    { "Decks", "Fast start on 3/4", "deck 3", "MODS/Loading|Decks/Stream 3/4",
      "A FLAC song on Deck 3 or 4 can start before the whole file has loaded. Decks 1 and 2 do not change.",
      "{Decks/Stream 3/4}: ON or OFF. OFF waits for the whole file.",
      "Experimental and not yet tested on a player. Leave it OFF for a set." },
    { "Decks", "Fast load", "fast load", "Decks/Fast load",
      "Decks 1 and 2 load songs with hot cues faster.",
      "ON: from the next load, with every file type.",
      "Every hot cue is ready as before. A song without hot cues loads about as before.\n"
      "Not yet tested on a player in a set." },
    { "Decks", "ExtendRR sleep", "", "Display/ExtendRR sleep|Display/Stock power off",
      "All lights go out with the screen saver. Only REC / WAKE UP stays lit. The mods stay loaded, and background copies continue.",
      "* AT ONCE: with the screen saver. 1, 2, 5, 10, 20 or 30 MIN: so long after the black screen. OFF: the lights stay on.\n"
      "[keep songs] Song rescue copies wake it too.\n"
      "Any touch brings the screen and the lights back. Playback and recording do too.\n"
      "Stock power off BLOCK keeps the player on. ALLOW restores stock power-down, which removes the mods.",
      "" },

    /* ---------------- Games and fun ---------------- */
    { "Games and fun", "RR Arcade", "arcade", "More.../RR Arcade",
      "Games for one or two, one deck each: PONGRR, TAPRR, INVADERR, RACERR, FISHRR and BLOCKRR. A playing song continues.",
      "* TURN and PUSH: choose a game, the number of players and the level.\n"
      "* Jog wheel, pads, PLAY and CUE: play the game. The screen shows what they do.\n"
      "* BACK: pause.\n"
      "During a game these controls do not change the music. Faders and EQ work as usual.",
      "SHIFT + BACK: out. If your song ends, the game waits until another one plays." },
    { "Games and fun", "Beatmatching", "beatmatching", "Tempo and practice/Beatmatching",
      "Practise mixing by ear. The numbers are hidden, and you get points.",
      "* 1: easy. The screen says whether you are too slow or too fast.\n"
      "* 5: hard. You have only your ears.\n"
      "Load two songs and play one. Start the other and match it with the TEMPO slider and the jog wheel. A line says what to do next.\n"
      "* TURN: another level.\n"
      "[automix] If Automix or Radio is on, Beatmatching asks first. PUSH: switches them off and starts. BACK: cancels.",
      "The points stay until you push the knob, press BACK or start the next round. SHIFT + BACK ends it. SYNC has no effect during practice. Do not use it during a set." },
    { "Games and fun", "Rickroll", "clips", "More.../Rickroll|More.../Rickroll key",
      "The next time you press PLAY, your clip fills the screen with its sound and without the music, for 30 seconds at most. Then the song you wanted starts. A song that is already playing continues silently and is heard again afterwards.",
      "You need a clip in the folder CLIPS on the stick. Its name has to begin with rickroll.\n"
      "* ARM: starts at the next PLAY, once.\n"
      "* SHIFT + MASTER: arms it too, if Rickroll key is on. Press again to cancel.",
      "PLAY or SHIFT + BACK ends it at once, and the song starts. CUE ends it, and no song starts." },
    { "Games and fun", "Instant Sample", "instant sample", "More.../Instant Sample",
      "One short sound over the music. The room hears it.",
      "The sound is your own file next to ExtendRR.txt on the stick: sample1.wav or sample1.mp3.\n"
      "* SHIFT + INFO: plays it once for each press.",
      "OFF: SHIFT + INFO opens the stock info page." },
    { "Games and fun", "Demo", "demo", "More.../Demo",
      "Shows each feature in turn.",
      "* START: now.\n"
      "* WHEN IDLE: starts when nobody has touched the player for 2 minutes.\n"
      "* TURN: the next feature. PUSH: use the one on the screen.",
      "Any button ends it." },
    { "Games and fun", "Movies", "", "More.../Movies|More.../Movie list",
      "Your own full-screen films, with sound, while no deck plays. Convert them on a computer: ExtendRR Studio up to 15 minutes, longer films with the tool in the README. Copy them to a folder MOVIES on the stick.",
      "* 1: Stop all decks. Switch Movies ON.\n"
      "* 2: Movie list: push on MOVIES, turn to a film, push. BACK goes one level up.\n"
      "[clips] The clips of VJ View are also there, in CLIPS.\n"
      "* PUSH: pause and play.\n"
      "* TURN: 10 seconds back or forward. With SHIFT: a minute.\n"
      "* A deck without a song: PLAY, CUE and the jog wheel control the film. A bar shows the position.\n"
      "* A deck with a song: the same with SHIFT.\n"
      "* BACK: ends the film. Next time it continues from there, until power off.",
      "PLAY or CUE on a deck with a song ends the film at once and plays your song." },

    /* ---------------- Logs and tests ---------------- */
    { "Logs and tests", "Something is wrong", "", "More.../Logs and tests|MODS/Save log|Logs and tests/Save log",
      "ExtendRR keeps a log of what it does. The log helps to find a fault. It is in the folder ExtendRR_LOG on the stick.",
      "* Save log: saves a copy on the stick now. Do this before you switch the power off.\n"
      "{Logs and tests/Log to USB}: saves the log automatically, see the next text.",
      "You can delete these files." },
    { "Logs and tests", "The log writes itself", "", "Logs and tests/Log to USB",
      "With ON, new log lines are saved to the stick every 5 seconds, also while you play. You do not need Save log.",
      "The file is log-1.txt in the folder ExtendRR_LOG, with a new number at each power-on.\n"
      "When a file is full, the log continues in log-1-part2.txt.\n"
      "Remove the stick with USB STOP, as usual.",
      "If the power fails, only the last seconds are missing." },
    { "Logs and tests", "Screenshot", "song list", "Logs and tests/Screenshot",
      "Saves a picture of the screen.",
      "* SHIFT + REC: on any screen, menus too. While you record, REC only ends the recording.\n"
      "* The row in the menu: the menu closes first.\n"
      "A soft flash confirms the picture, and a message shows the file name.\n"
      "The pictures are in ExtendRR_LOG/screenshots on the ExtendRR stick: shot-1.png, shot-2.png and so on.\n"
      "If this stick is not inserted, or while you record to it, up to 9 pictures wait in memory and are saved later. They are lost if you switch the player off first.", "" },
    { "Logs and tests", "Set list of a recording", "set list", "Logs and tests/Set list",
      "When you record your set, a text with all songs and their times is saved next to the recording.",
      "* REC: record as usual, then stop.\n"
      "Wait until the screen says SET LIST before you remove the stick.", "" },
    { "Logs and tests", "DJ Telemetry", "telemetry", "Logs and tests/DJ Telemetry",
      "Records every button, fader and song while you play. ExtendRR Studio shows your set from it.",
      "It is saved on the stick automatically when no deck has played for 30 seconds. Save log does it at once.\n"
      "The file has the names of your songs in it. Remember this before you share it.", "" },
    { "Logs and tests", "Less work for the player", "", "MODS/Speed|Logs and tests/Rest the screen|Logs and tests/VJ View by chip|Display/Stock screen|Logs and tests/Quick waveform|Logs and tests/Rest the REVERB",
      "ExtendRR saves the player work that nobody sees or hears. All of it is on by default, and each has its own switch.",
      "* Pause hidden screen: the stock screen is drawn once a second while an ExtendRR screen covers it.\n"
      "* Skip hidden waveforms: the stock waveforms are not drawn while they are covered.\n"
      "* Quick stock waveform: draws the stock waveform with less work. The picture is the same.\n"
      "[vj view] * VJ View by chip: another chip copies VJ View to the screen, so the processor has less to do.\n"
      "* Pause silent REVERB: the Beat FX REVERB is not calculated after its end is silent.",
      "If the stock screen is ever old or incomplete, switch that row off and save the log." },
    { "Logs and tests", "More for fault finding", "", "Logs and tests/Debug log|Logs and tests/CPU log|Logs and tests/Sound guard|Logs and tests/Safety net|Logs and tests/Slip probe",
      "Change these only if somebody who helps you asks for it.",
      "* Sound guard: restarts the player's sound output if it stops. Keep it on.\n"
      "* Safety net: if an ExtendRR screen crashes, only that screen closes and the music continues. Keep it on.\n"
      "* Debug log: writes every button and knob into the log.\n"
      "* CPU log: writes how busy the player is into the log.", "" },
    { "Logs and tests", "Messages and warnings", "", "More.../Warnings|Warnings/Player messages|Warnings/Nothing loaded|Warnings/Recording room|Warnings/Master in the red|Warnings/Slow stick|Warnings/Plays, not heard|Warnings/Player busy",
      "The stock messages can show as one line on the ExtendRR screens, instead of opening the stock screen. ExtendRR adds more warnings.",
      "* Error messages: messages like E-8306 NO FILE and EMERGENCY LOOP show as one line. OFF: the stock screen opens for each of them.\n"
      "* Other deck empty: the song ends in 30 seconds and the other deck has no song.\n"
      "* Recording time: less than 10 minutes fit on the stick.\n"
      "* Master in the red: the master is too loud for some seconds.\n"
      "* Slow stick: a song is still loading after 10 seconds.\n"
      "* Plays, not heard: a deck plays, but its fader is down and nothing else is heard.\n"
      "* Player busy: the ExtendRR screens are slow.", "" },
    { "Logs and tests", "Tests", "", "More.../Tests|Tests/Full check|Tests/Performance profile|Tests/Find savings|Tests/Headroom test|Tests/Deck test",
      "The tests show what this player can handle, with the last result of each: OK, LOOK AT THIS or NOT RUN. Do not run them during a set. Some need two songs that play, and the room hears those if the faders are up.",
      "* 1: Play two long songs. If one is missing or too short, the screen says which button helps.\n"
      "* 2: PUSH on a test: a card says what to do. PUSH again: starts it.\n"
      "* 3: At the end the log is saved on the stick automatically.\n"
      "* Quick check: sticks, screen and sound. One minute, you only wait.\n"
      "[support] * Full check, hands off: all automatic tests, one after the other. You only wait.\n"
      "[support] * Full hands-on: the whole player. At the end you press every button and turn every knob once.\n"
      "* Controls: only the buttons, knobs, faders and wheels. The log gets the map of the keys.\n"
      "[developer] * Hardware check: the graphics chip, screen work and the speed for live stems.\n"
      "* One test at a time: every test on its own, and the test mode.",
      "BACK stops any test at once. PUSH or BACK closes a result.\n"
      "{>Logs and tests/Test mode} says which tests there are.\n"
      "[deck 3] Does Deck 3 play? The test asks before it stops it." },
    { "Logs and tests", "Anonymise logs", "", "Logs and tests/Anonymise logs",
      "A log is safe to give away: each song has a short code in it, like ~a1b2c3, not its name. The same song has the same code in every log.",
      "* ON: codes. This is the normal setting.\n"
      "* OFF: the names, for your own use.", "" },
    { "Logs and tests", "Test mode", "", "Logs and tests/Test mode",
      "Chooses which tests the player has. It is saved in ExtendRR.txt on your stick and counts from the next power-on.",
      "* STANDARD: the quick tests of the player, Lights and Controls. This is the normal setting.\n"
      "* SUPPORT: also the long tests, which measure the whole player. For finding a fault and for bug reports.\n"
      "* DEVELOPER: every test there is, and the three logs are on. For work on ExtendRR itself.\n"
      "Leave the stick in until the menu says Saved.",
      "No test starts automatically, in any mode. Your other settings stay as they are." },
    { "Logs and tests", "Is the player busy?", "", "Logs and tests/Performance|Logs and tests/Performance line",
      "One sentence says whether all is well, or what to switch off. Beside it: the temperature. Below it: both processors, the spare time of the sound, and the memory. Read-only.",
      "In a bar, grey is stock and white is ExtendRR.\n"
      "* Turn on the page: the parts of ExtendRR, the largest first.\n"
      "* PUSH on the page: shows the result as one line on every screen. PUSH again: hides it.\n"
      "* {>Logs and tests/Performance line} at SIGN: only a small sign in the corner. Green: all is well. Amber or red: a line gives the reason.",
      "BACK: back." },
    { "Logs and tests", "Looking inside", "", "Logs and tests/File browser|Logs and tests/Terminal|Tests/Look inside",
      "Shows what is on the sticks and in the player, and how busy the player is. Read-only.",
      "* {Logs and tests/File browser}: choose USB 1 or USB 2. PUSH opens a folder or a file, BACK goes one level up.\n"
      "* Select a file: shows its content, size and date.\n"
      "* In a text: TURN moves by a line, SHIFT + TURN by a page. PUSH changes between text and bytes.\n"
      "* Look inside, among the tests: the same, with processor, temperature and memory.\n"
      "[tests] * Live log: in the same list as the tests. Shows the log lines as they are written.\n"
      "[terminal] * Terminal: the same as lines of text. Start with tour: nine short stops.\n"
      "[terminal] * files, in the Terminal: browse the folders. PUSH opens, BACK goes one level up.\n"
      "[terminal] * SHIFT + TURN in the Terminal: scrolls back in the text.\n"
      "{Logs and tests/Performance}: how busy the player is, in one sentence.",
      "BACK goes one level up." },
    { "Logs and tests", "Deck demo", "deck test", "Logs and tests/Deck demo",
      "Shows the screens for three and four decks. You do not hear decks 3 and 4.",
      "* TURN: another layout.\n"
      "* PUSH: another zoom.", "BACK ends it." },

    { 0 }
};
