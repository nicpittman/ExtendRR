#!/bin/sh
# Host tests: the DSP, the USB log directories, the loader's syncs, and the modules' own source files
# against small stand-ins (tests/host_*_test.c, see tests/host.h) with the sanitizers on.
# Needs a C compiler and sha1sum; no ARM tools, no device, no keys.
#   HOST_CC=clang sh tools/test_host.sh     another compiler
#   HOST_TESTS="flac wave" ...              only these module tests
#   HOST_ONLY=1 HOST_TESTS="flac" ...       and without the loader's and the packing tests before them: a quick look while working
#   HOST_KEEP=/some/folder ...              keeps ThreadSanitizer's full output there
#   HOST_JOBS=4 ...                         so many tests side by side (default: by processors and memory, 1 or 2 on a small computer)
#   HOST_PART=2/4 ...                       the second of four parts of everything. Each test is in exactly one of them: GitHub runs them on four computers at once
#   HOST_ALONE_AFTER=<pid> ...              what runs once more alone waits until that process has ended (make check runs Studio's tests beside these)
#   HOST_REMEMBER=1 ...                     a test whose program is byte for byte one that passed is not run again (make quick, make check). HOST_AGAIN=1: it is
#   HOST_RESUME=/some/folder ...            goes on after a run that failed (docker_test.sh): a test whose program is byte for byte one that passed there is not run
#                                           again, also one with threads and clocks, so this says less than a run of everything
#   HOST_DEPS=/some/file ...                runs nothing: writes which files each test is made of (make quick asks the compiler here)
# HOST_TESTS also takes the names of the other parts: demo, arcade_pong ..., cfx, loader_sync ... (their list is further down).
# The results come in the order of the lists, whatever ends first. What fails beside the others runs once more ALONE, and that result counts; a memory
# fault, a data race or a crash counts at once, for no other test can cause those. Without HOST_REMEMBER every test always runs.
# A sanitizer is used only if its runtime works here (AddressSanitizer and ThreadSanitizer do not start on
# some macOS versions); the script says what it used. Without AddressSanitizer on macOS the module tests run
# under Guard Malloc, which stops at once on access to freed or out-of-range heap memory.
# Copyright (C) 2026 Nic Pittman.
# License: GPL-3.0-or-later (see LICENSE).
set -eu
cd "$(dirname "$0")/.."; src=$(pwd)
cc=${HOST_CC:-cc}

test_dir=$(mktemp -d "${TMPDIR:-/tmp}/rrmods-host.XXXXXX")
[ -d "$test_dir" ] || exit 1
trap 'rm -rf "$test_dir"' EXIT

# The tests that are no module tests. pre NAME: its words on the screen, its exit code. 77 = NOT RUN here, it says why
pres="cfx lizard_dsp loader_logdir loader_sync asleep_script loader_names loader_probe loader_look loader_security look repo_guide new_mod gen_modules xz_sync touched release_zip pack"
pre() {
    cd "$src" || exit 1                               # the scripts below name tests/, tools/ and the rest from the source folder
    case $1 in
    cfx) echo 'Color FX DSP'                      # The DSP reference hashes expect separate floating-point operations.
        "$cc" -O2 -ffp-contract=off -o "$test_dir/cfx_test" tests/cfx_test.c -lm || return 1
        if (cd "$test_dir" && ./cfx_test > cfx_result.txt 2>&1); then grep '^RESULT ALL_PASS' "$test_dir/cfx_result.txt"; else cat "$test_dir/cfx_result.txt"; return 1; fi ;;
    lizard_dsp) echo 'Instant Sample'; "$cc" -O2 -Wall -Wextra -o "$test_dir/lizard_test" tests/lizard_test.c -lm && "$test_dir/lizard_test" ;;
    loader_logdir) echo 'USB log directories'; sh tests/loader_logdir_test.sh ;;
    loader_sync) echo 'Loader syncs'; sh tests/loader_sync_test.sh ;;
    asleep_script) echo 'ExtendRR asleep: the script on the stick, and a normal stick beside it'; sh tests/asleep_script_test.sh ;;
    loader_names) echo 'Names on the stick'; sh tests/loader_names_test.sh ;;
    loader_probe) echo 'Facts about the storage of the player, read only'; sh tests/loader_probe_test.sh ;;
    loader_look) echo 'Which socket, and the look at the flash (private test sticks only)'; sh tests/loader_look_test.sh ;;
    loader_security) echo 'What the loader refuses, and that it does nothing on any other player'; sh tests/loader_security_test.sh ;;
    new_mod) echo 'A new mod in one step (tools/new_mod.py)'; sh tests/new_mod_test.sh ;;
    gen_modules) echo 'The module manifests generate the same registry and sources; and the code is no more entangled than it was'; sh tests/gen_modules_test.sh && python3 -I tools/check_tangles.py ;;
    xz_sync) echo 'XZ patches tolerate CRLF sources but refuse corrupt input'; sh tests/xz_sync_test.sh ;;
    look) echo 'The Original look: every word of the menu fits; Info, read-outs, splash and song list to the pixel'
        mkdir -p "$test_dir/look/xz" && sh tools/xz_sync.sh prepare "$test_dir/look/xz" > /dev/null || return 1
        CC="$cc" CFLAGS='-O1 -ffp-contract=off' sh tests/look_test.sh "$test_dir/look/xz" > "$test_dir/look/now.txt" 2>&1 || { cat "$test_dir/look/now.txt"; return 1; }
        diff tests/look_original.txt "$test_dir/look/now.txt" || { echo 'look: FAILED, other pixels than tests/look_original.txt'; return 1; }
        echo "RESULT ALL_PASS ($(grep -c pictures "$test_dir/look/now.txt") groups of pictures)" ;;
    repo_guide) echo 'The map of the repository is up to date'
        if [ -f ../ARCHITECTURE.md ] || [ -f ../README.md ]; then sh tools/check_repo_guide.sh || return 1; else echo "The repository guide is not here: source/ alone. Not checked."; fi
        python3 -I tools/gen_shipped.py --check ;;
    touched) echo 'make quick finds the tests that a change touches'; sh tests/touched_test.sh ;;
    release_zip) echo 'What may go out'; if command -v git >/dev/null && command -v python3 >/dev/null; then sh tests/release_zip_test.sh; else echo 'NOT RUN: git or python3 is missing'; fi ;;
    pack) sh tests/pack_test.sh ;;
    *) return 2 ;;
    esac
}
[ -z "${HOST_ONLY:-}" ] || [ -n "${HOST_TESTS:-}" ] || { echo 'HOST_ONLY=1 needs HOST_TESTS="..."'; exit 2; }

# run SECONDS OUTPUT COMMAND...: the command's exit code, 124 when it took longer (then it is stopped)
run() {
    limit=$1 out=$2; shift 2
    python3 -I - "$limit" "$@" > "$out" 2>&1 <<'PY'
import os, signal, subprocess, sys

child = subprocess.Popen(sys.argv[2:], start_new_session=True)
try:
    status = child.wait(timeout=float(sys.argv[1]))
except subprocess.TimeoutExpired:
    try:
        os.killpg(child.pid, signal.SIGKILL)
    except ProcessLookupError:
        pass
    child.wait()
    print("Timed out after", sys.argv[1], "seconds")
    sys.exit(124)
sys.exit(status if status >= 0 else 128 - status)
PY
}
printf '#include <stdlib.h>\n#include <pthread.h>\nstatic void *f(void *a) { free(a); return 0; }\nint main(void) { pthread_t t; pthread_create(&t, 0, f, malloc(9)); pthread_join(t, 0); return 0; }\n' > "$test_dir/probe.c"
works() { "$cc" "-fsanitize=$1" -o "$test_dir/probe" "$test_dir/probe.c" -lpthread 2>/dev/null && run 10 "$test_dir/probe.txt" "$test_dir/probe" 2>/dev/null; }

san="-fno-sanitize=alignment -fno-sanitize-recover=undefined"
guard=
if works address,undefined; then san="-fsanitize=address,undefined $san"; what="AddressSanitizer and UBSan"
elif works undefined; then
    san="-fsanitize=undefined $san"; what="UBSan only"
    if [ -f /usr/lib/libgmalloc.dylib ] || [ "$(uname -s)" = Darwin ]; then guard=/usr/lib/libgmalloc.dylib; what="UBSan under Guard Malloc"; fi
    echo "NOTE: AddressSanitizer does not run on this machine: $what instead"
else san=; what="no sanitizer"; echo "NOTE: no sanitizer runs on this machine: the tests only check behaviour"; fi
tsan=0
if works thread; then tsan=1; else echo "NOTE: ThreadSanitizer does not run on this machine: data races are NOT checked"; fi

# The compiler runs in a folder of its own with links to the tree: every path in a program is then the same wherever the tree is, and so are its bytes
for f in *; do [ "$f" = build ] || ln -s "$src/$f" "$test_dir/$f"; done
mkdir "$test_dir/xz" "$test_dir/job" "$test_dir/in"
sh tools/xz_sync.sh prepare "$test_dir/xz" > "$test_dir/xz.txt" || { cat "$test_dir/xz.txt"; exit 1; }
brwin="src/mods/browse/letters.c src/mods/browse/browser_sky.c src/mods/browse/places.c src/mods/browse/find.c src/mods/browse/browser_find.c src/mods/browse/browser_here.c src/mods/browse/browser_chips.c src/mods/browse/browser_home.c src/mods/browse/kept.c src/mods/browse/favs.c src/mods/browse/mine.c src/mods/browse/mine_page.c src/mods/browse/browser_more.c src/mods/browse/browser_keys.c src/mods/browse/browser_panel.c src/mods/browse/browser_peek.c src/ui/ui_write.c src/mods/browse/taglist.c src/mods/browse/taglist_text.c src/mods/browse/taglist_page.c tests/songlist_none.c"      # what the song list is made of besides
weak=-Wl,--unresolved-symbols=ignore-in-object-files; mac=; linux_only=; if [ "$(uname -s)" = Darwin ]; then weak="-Wl,-undefined,dynamic_lookup"; mac='-Wno-int-conversion -D_DARWIN_C_SOURCE'; linux_only=' colorfx brwstems lookinside terminal own plane chip '; fi                       # a weak function that is not there
whole=$test_dir                                  # extra() runs in that folder, with test_dir=. : a program must not know where it was built
extra() {                                        # the further arguments a test needs
    case $1 in
    flac) echo third_party/dr_libs/dr_flac_impl.c ;;
    fxsnap) echo "src/mods/beatx/fx_chain.c src/mods/beatx/fx_ctl.c src/mods/beatx/fx_list.c src/mods/beatx/fx_rack.c src/mods/beatx/fx_unit.c" ;;
    wave) echo "-I$test_dir/xz src/mods/phrases/phrases.c src/mods/phrases/keysec.c $test_dir/xz/ui/layered_wave.c $test_dir/xz/ui/layered_wave_source.c" ;;
    gridcheck|gridlog) echo src/mods/phrases/gridfix.c ;;
    ourgrid) echo "-I$test_dir/xz" ;;
    open_library) echo "third_party/dr_libs/dr_flac_impl.c src/mods/phrases/gridfix.c src/mods/phrases/gridnew.c" ;;
    gridmove) echo "-I$test_dir/xz $test_dir/xz/ui/layered_wave.c $test_dir/xz/ui/layered_wave_source.c" ;;
    phrases) echo "-I$test_dir/xz -Isrc $test_dir/xz/ui/layered_wave.c $test_dir/xz/ui/layered_wave_source.c" ;;
    flac|decks|hop|hand|lizard|samples) echo third_party/dr_libs/dr_flac_impl.c ;;
    logname) echo src/core/logname.c ;;
    fingerprint) echo "" ;;
    chipsum) echo '-include tests/host_chipsum_strong.h src/mods/tests/chipsum.c' ;;
    listen) echo "-I$test_dir/xz third_party/dr_libs/dr_flac_impl.c src/mods/phrases/phrases.c $test_dir/xz/ui/layered_wave.c $test_dir/xz/ui/layered_wave_source.c src/ui/ui.c src/ui/ui_font.c" ;;
    anlz) echo "-I$test_dir/xz $test_dir/xz/ui/layered_wave.c" ;;
    cdjstock) echo src/platform/stocktext.c ;;
    warn) echo "src/platform/stocktext.c src/mods/warn/warn_text.c src/mods/warn/warn_queue.c src/mods/warn/warn_draw.c src/ui/ui.c src/ui/ui_font.c" ;;
    bars|protect|automixmod|guide|tips|preflight|trackmem|groovepanel) echo "src/ui/ui.c src/ui/ui_font.c" ;;
    infocpu|alldecks) echo "src/mods/menu/full_draw.c src/ui/ui.c src/ui/ui_font.c" ;;
    asleepkeys|listfoot|shiftfour) echo "src/ui/ui.c src/ui/ui_font.c" ;;
    lookinside) echo "src/ui/ui.c src/ui/ui_font.c src/mods/lookinside/li_peek.c src/mods/lookinside/li_text.c src/mods/lookinside/li_parts.c" ;;
    terminal) echo "-include tests/host_terminal.h src/mods/terminal/*.c src/mods/lookinside/li_read.c src/mods/lookinside/li_live.c src/ui/ui.c src/ui/ui_font.c" ;;
    monitor) echo "src/mods/monitor/monitor.c src/mods/monitor/mon_sum.c src/mods/monitor/mon_page.c src/mods/lookinside/li_live.c src/mods/menu/filled.c src/ui/ui.c src/ui/ui_font.c" ;;
    own) echo "src/mods/lookinside/li_own.c" ;;                 # Linux only: a Mac has no dl_iterate_phdr of this kind
    testpage_run) echo "-include tests/host_testpage_fast.h src/mods/tests/tests.c src/mods/tests/need.c src/mods/tests/deck3.c src/mods/tests/tests_box.c src/mods/tests/tests_save.c src/mods/tests/speed.c src/mods/tests/chipsum.c src/mods/tests/fingerprint.c src/mods/profile/profile.c src/mods/profile/pf_run.c src/mods/profile/pf_save.c src/mods/profile/pf_rank.c src/mods/profile/pf_proc.c src/mods/profile/pf_mem.c src/mods/profile/pf_where.c src/mods/rest/savings.c src/ui/ui.c src/ui/ui_font.c" ;;
    findsave) echo "-DFINDSAVE -DFAST=40 $(extra testpage_run) src/mods/profile/pf_load.c src/mods/beatx/fx_unit.c src/mods/beatx/fx_list.c" ;;       # "Find savings", with the same stand-in for the player
    testdeck3) echo "src/mods/tests/deck3.c src/ui/ui.c src/ui/ui_font.c" ;;
    decktest) echo "src/mods/tests/need.c" ;;
    needs|testsongs) echo "src/mods/tests/need.c src/ui/ui.c src/ui/ui_font.c" ;;
    pfwhere) echo "src/mods/profile/pf_mem.c src/mods/profile/pf_where.c src/mods/profile/pf_proc.c" ;;
    testpage_page) echo "src/mods/tests/need.c src/mods/tests/deck3.c src/mods/tests/tests_page.c src/mods/tests/tests_live.c src/mods/tests/tests_box.c src/mods/menu/filled.c src/ui/ui.c src/ui/ui_font.c" ;;
    # only part of browse.c runs here: GNU ld must be told to leave out the rest, which needs the player
    brwstems) echo "-I$test_dir/xz $([ "$(uname -s)" = Darwin ] || echo -Wl,--unresolved-symbols=ignore-all)" ;;
    brwlib) echo "-I$test_dir/xz $test_dir/xz/pdb/pdb.c src/mods/browse/browser_sort.c src/mods/browse/browser_counts.c" ;;
    waveidx) echo "-I$test_dir/xz src/mods/phrases/phrases.c src/mods/phrases/keysec.c $test_dir/xz/ui/layered_wave.c" ;;
    fxtime) [ -z "$san" ] || echo "-fsanitize=float-cast-overflow -fno-sanitize-recover=float-cast-overflow" ;;   # not part of "undefined"
    radiopick) echo "src/mods/browse/best.c src/mods/radio/radio_pick.c src/mods/browse/mixes.c" ;;
    radio) echo "src/mods/browse/best.c src/mods/browse/browser_sort.c src/mods/browse/browser_counts.c src/mods/radio/radio_pick.c src/mods/radio/radio_rows.c src/mods/radio/radio_lib.c src/mods/browse/mixes.c" ;;
    mixes) echo "src/mods/browse/mixes.c src/mods/keys/keys.c" ;;
    browser) echo "-I$test_dir/xz src/mods/browse/mixes.c src/mods/browse/best.c src/mods/radio/radio_pick.c src/mods/radio/radio_lib.c src/mods/browse/browser_sort.c src/mods/browse/browser_counts.c $brwin src/mods/browse/browser_history.c src/mods/browse/browser_info.c src/mods/browse/upnext.c src/mods/browse/songinfo.c src/mods/browse/browser_original.c src/mods/browse/browser_professional.c tests/autoplay_none.c src/mods/keys/keys.c src/ui/ui.c src/ui/ui_font.c" ;;
    best) echo "src/mods/radio/radio_pick.c src/mods/browse/mixes.c" ;;
    galaxy) echo "-Isrc -I$test_dir/xz $(echo src/mods/galaxy/gal_*.c) src/mods/browse/browser_sort.c src/mods/browse/best.c src/mods/browse/mixes.c src/mods/radio/radio_pick.c src/ui/ui.c src/ui/ui_font.c" ;;
    clip) echo "tools/clip/clip_enc.c src/mods/clip/clip_dec.c" ;;
    movie) echo "src/mods/movies/movie_file.c src/mods/clip/clip_dec.c" ;;
    movieplay) echo "src/mods/movies/movie_file.c src/mods/arcade/arc_keys.c src/mods/clip/clip_dec.c src/mods/menu/savelog.c src/ui/ui.c src/ui/ui_font.c" ;;
    cliproll) echo "src/mods/clip/clip_dec.c src/mods/menu/savelog.c" ;;
    deck3) echo "-DCDJV_GUARD -Isrc -I$test_dir/xz src/platform/stocktext.c src/mods/menu/full_draw.c src/mods/deckc/dc_core.c src/mods/deckc/dc_pads.c src/mods/deckc/dc_cross.c src/mods/deckc/dc_board.c src/mods/deckc/dc_teach.c src/mods/deckc/dc_teach_page.c src/mods/deckc/dc_face.c src/mods/deckc/dc_knob.c src/mods/deckc/dc_three.c src/mods/deckc/dc_mixer.c src/mods/deckc/dc_strip.c src/mods/deckc/dc_stock.c src/mods/deckc/dc_tint.c src/mods/deckc/dc_unit.c src/mods/keys/keys.c src/mods/decks/deck_words.c $(ls src/mods/cdjview/cdjview_*.c | grep -v 'info\|which\|quick' | tr '\n' ' ') src/ui/ui.c src/ui/ui_font.c $test_dir/xz/ui/layered_wave.c $test_dir/xz/ui/layered_wave_source.c" ;;
    songstart) echo "src/mods/songstart/ss_pick.c" ;;
    mtlight) echo "-ffp-contract=off src/mods/mtlight/mtl_dsp.c" ;;      # each product and each sum rounded on its own, as the player's processor does
    dcwheel) echo src/mods/deckc/dc_wheel.c ;;
    dcsync) echo "src/mods/deckc/dc_busy.c src/mods/deckc/dc_core.c src/mods/deckc/dc_pads.c src/mods/deckc/dc_hop.c src/mods/deckc/dc_cue.c src/mods/deckc/dc_guard.c src/mods/deckc/dc_cross.c src/mods/deckc/dc_sync.c src/mods/deckc/dc_wheel.c src/mods/deckc/dc_turn.c src/mods/practice/bm_grid.c" ;;
    dcrun) echo "-I$test_dir/xz src/mods/deckc/dc_left.c src/mods/deckc/dc_busy.c src/mods/deckc/dc_line.c src/mods/deckc/dc_core.c src/mods/deckc/dc_pads.c src/mods/deckc/dc_hop.c src/mods/deckc/dc_cue.c src/mods/deckc/dc_back.c src/mods/deckc/dc_heard.c src/mods/deckc/dc_mem.c src/mods/deckc/dc_led.c src/mods/deckc/dc_meter.c src/mods/deckc/dc_guard.c src/mods/deckc/dc_cross.c src/mods/deckc/dc_sync.c src/mods/deckc/dc_wheel.c src/mods/deckc/dc_turn.c src/mods/deckc/dc_song.c src/mods/deckc/dc_keys.c src/mods/deckc/dc_show.c src/mods/deckc/dc_board.c src/mods/deckc/dc_teach.c src/mods/songstart/ss_pick.c src/mods/keys/keys.c src/mods/practice/bm_grid.c $test_dir/xz/ui/layered_wave.c $test_dir/xz/ui/layered_wave_source.c" ;;
    mixlist) echo "$(extra browser) tests/cover_none.c" ;;
    sort|counts) echo "-I$test_dir/xz" ;;
    sampler) echo "src/ui/ui.c src/ui/ui_font.c" ;;
    splash) echo "src/mods/splash/splash_draw.c src/mods/splash/splash_rows.c src/mods/splash/splash_take.c src/mods/splash/splash_points.c src/mods/splash/splash_marks.c src/mods/splash/splash_wave.c src/mods/splash/splash_page.c src/mods/splash/splash_mark.c src/mods/splash/splash_card.c src/ui/ui.c src/ui/ui_font.c" ;;
    saveline)                                    # the core's own reader and the loader's own filter, cut out of the source
        { sed -n '/^static int cfg_line(/,/^}/p; /^static int cfg_find(/,/^}/p' src/core/xrr_core.c; echo "#define SL_FILTER \"$whole/filter.sh\""; } > "$test_dir/saveline_real.h"
        sed -n "/^tr -d .*CFG.raw/,/head -n/p" src/loader/autoexec.in.sh | sed 's/ || {.*//' > "$test_dir/filter.sh"; echo "-I$test_dir" ;;
    setups) echo "$(echo src/mods/setups/setups*.c) src/mods/browse/letters.c src/ui/ui.c src/ui/ui_write.c src/ui/ui_font.c" ;;
    taglist) echo "src/mods/menu/savelog.c" ;;
    tagpage) echo "$(extra songlist) src/mods/browse/taglist_deck.c" ;;
    songlist2) echo "-DFAVS_REAL $(extra songlist) src/mods/browse/favs_file.c src/mods/browse/mine_file.c src/mods/menu/savelog.c" ;;
    mine) echo "-DFAVS_REAL $(extra songlist) src/mods/browse/favs_file.c tests/mine_stick.c src/mods/menu/savelog.c" ;;      # mine_file.c is in it
    songinfo|history|order|songlist) echo "$(extra browser) $(extra cover)" ;;
    upnext|upstock) extra history | sed "s| [^ ]*/upnext.c||" ;;                          # the test has it in itself
    shot) echo "src/mods/browse/shot_png.c" ;;
    cover) echo "src/mods/browse/cover.c src/mods/browse/preview.c third_party/tjpgd/tjpgd_impl.c ${mac:+-fno-sanitize=signed-integer-overflow}" ;;     # a Mac fills fresh memory: the decoder then counts with it in a damaged picture. Linux keeps the check
    vjfar) echo "-DVIS_GUARD -Ithird_party/xz/upstream src/mods/visual/visual_*.c" ;;
    vjpace|vjlong) echo -Ithird_party/xz/upstream src/mods/visual/visual_*.c ;;
    deck3cues|deck3cuesb) echo "$(extra deck3)" ;;                                                 # its cue marks, in two halves: the longest part
    vjdecks) echo "$(extra deck3) src/mods/deckc/dc_vj.c src/mods/visual/visual_*.c" ;;                 # VJ View with a third deck
    deckview) echo "-DCDJV_GUARD -Isrc -I$test_dir/xz src/platform/stocktext.c $(ls src/mods/cdjview/cdjview_*.c | grep -v 'info\|which\|quick' | tr '\n' ' ') src/mods/decks/deck_look.c src/mods/decks/deck_row.c src/mods/decks/deck_rows.c src/mods/decks/deck_columns.c src/mods/decks/deck_words.c $test_dir/xz/ui/layered_wave.c" ;;
    automixplace) echo "-DCDJV_GUARD -Isrc -I$test_dir/xz src/platform/stocktext.c $(ls src/mods/cdjview/cdjview_*.c | grep -v 'info\|which\|quick\|_draw\|_classic' | tr '\n' ' ') tests/automixplace_classic.c src/mods/decks/deck_look.c src/mods/decks/deck_row.c src/mods/decks/deck_rows.c src/mods/decks/deck_columns.c src/mods/decks/deck_words.c $test_dir/xz/ui/layered_wave.c" ;;
    deckdemo) echo "-Isrc -I$test_dir/xz src/mods/deckc/dc_sync.c $test_dir/xz/ui/layered_wave.c $test_dir/xz/ui/layered_wave_source.c" ;;
    esac
}
# Tests that read files of the tree while they run: a path in their text that is there. They run in source/, and make quick counts them as touched by everything.
# Every other test runs in an empty folder of its own, so one that is missed here fails and names the file
readers=' '; for f in $(awk '/#[ \t]*include|__has_include/ { next } { s = $0; q = ""; while (match(s, /(src|tests|tools|config|third_party)\/[A-Za-z0-9_.\/-]*/)) {
    c = RSTART > 1 ? substr(s, RSTART - 1, 1) : " "; f = substr(s, RSTART, RLENGTH); q = q substr(s, 1, RSTART - 1); s = substr(s, RSTART + RLENGTH)
    p = q; gsub(/\\"/, "", p); n = FILENAME; sub(/.*host_/, "", n); sub(/_test\.c$/, "", n)      # inside a string: an odd number of quotes before it
    if (gsub(/"/, "", p) % 2 && c !~ /[A-Za-z0-9_.\/-]/) print n ":" f } }' tests/host_*_test.c); do
    [ ! -e "${f#*:}" ] || case $readers in *" ${f%%:*} "*) ;; *) readers="$readers${f%%:*} " ;; esac; done

# --- what an earlier run of the same day has shown (HOST_RESUME). Not for tests that read files of the tree: their program does not say what is in those
resume_tools=; [ -z "${HOST_RESUME:-}" ] || resume_tools=$({ "$cc" --version; uname -srm; cat "$src/tools/test_host.sh"; } 2> /dev/null | sha256sum | cut -c1-64)
passed_before() {                                # NAME PROGRAM: 0 = it did, and says when. Sets rkey for passed_now
    rkey=; [ -n "${HOST_RESUME:-}" ] || return 1
    case $readers in *" ${1#race_} "*) return 1 ;; esac
    rkey=$({ echo "$resume_tools $1"; cat "$test_dir/$2"; } | sha256sum | cut -c1-64)
    [ -s "$HOST_RESUME/$rkey" ] || return 1
    printf '%-10s kept: the same program passed at %s\n' "$1" "$(cat "$HOST_RESUME/$rkey")"
}
passed_now() { [ -z "$rkey" ] || { date '+%Y-%m-%d %H:%M' > "$HOST_RESUME/$rkey.$$" && mv "$HOST_RESUME/$rkey.$$" "$HOST_RESUME/$rkey"; } 2> /dev/null || true; }

# --- the jobs: module, race, pre, demo and arcade. Each prints its lines; 0 = passed, 1 = failed, 2 = failed, and no other test can be the reason
build() {                                        # NAME PROGRAM FLAGS...: compiles in the folder with the links, so that the bytes do not depend on where that is
    b_t=$1 b_to=$2; shift 2
    # shellcheck disable=SC2046,SC2086
    (cd "$test_dir" && "$cc" -g -O1 -w "$@" $same -o "$b_to" "tests/host_${b_t}_test.c" $(test_dir=.; extra "$b_t") $weak -lm -lpthread)
}
report() {                                       # NAME EXITCODE: the result line, or everything when it failed
    if grep -qE 'runtime error:|ERROR: (Address|Leak|Thread)Sanitizer|WARNING: ThreadSanitizer|FATAL: ThreadSanitizer|SUMMARY: .*Sanitizer' "$test_dir/$1.txt"; then
        cat "$test_dir/$1.txt"
        echo "$1 FAILED: sanitizer report"
        return 2
    fi
    if [ "$2" = 0 ] && grep -q '^RESULT ALL_PASS' "$test_dir/$1.txt"; then printf '%-10s %s\n' "$1" "$(grep '^RESULT' "$test_dir/$1.txt")"; return 0; fi
    cat "$test_dir/$1.txt"; echo "$1 FAILED (exit $2)"
    case $2 in 66|132|133|134|135|136|138|139) return 2 ;; esac      # a data race or a crash
    return 1
}
module() {                                       # NAME
    t=$1
    case $linux_only in *" $t "*) echo "$t: left out on a Mac, it needs Linux: sh tools/docker_test.sh host $t"; return 0 ;; esac
    # shellcheck disable=SC2086
    build "$t" "t_$t" $mac $san || { echo "$t FAILED: does not build"; return 2; }
    key=; [ -z "$memory" ] || key=$(key_of "$t") || key=
    if [ -n "$key" ] && [ -z "${HOST_AGAIN:-}" ] && [ -s "$memory/$key" ]; then printf '%-10s unchanged, passed at %s\n' "$t" "$(cat "$memory/$key")"; return 0; fi
    ! passed_before "$t" "t_$t" || return 0
    rc=0; mkdir -p "$test_dir/in/$t"
    [ "$t" != chipsum ] || mkdir -p "$test_dir/in/chipsum"
    case $readers in *" $t "*) cd "$src" ;; *) cd "$test_dir/in/$t" ;; esac
    if [ -n "$guard" ]; then run 900 "$test_dir/$t.txt" env MALLOC_FILL_SPACE=1 DYLD_INSERT_LIBRARIES="$guard" "$test_dir/t_$t" || rc=$?
    else uar=; if [ "$t" = groove ]; then uar=:detect_stack_use_after_return=0; fi      # a hundred million small calls: with it over 15 minutes, without it one
        run 900 "$test_dir/$t.txt" env ASAN_OPTIONS=detect_leaks=0$uar "$test_dir/t_$t" || rc=$?; fi
    cd "$src"; report "$t" "$rc" || return $?
    [ -z "${HOST_KEEP:-}" ] || cp "$test_dir/$t.txt" "$HOST_KEEP/"
    [ -z "$key" ] || { date '+%Y-%m-%d %H:%M' > "$memory/$key.$$" && mv "$memory/$key.$$" "$memory/$key"; } 2> /dev/null || true
    passed_now
}
race() {                                         # NAME: with ThreadSanitizer
    t=$1
    # shellcheck disable=SC2046
    build "$t" "r_$t" -fsanitize=thread $(case $t in (open_library|decks|hop|hand|deckdemo|xdstems|dcrun|listen) echo $volatile ;; esac) || { echo "race_$t FAILED: does not build"; return 2; }
    ! passed_before "race_$t" "r_$t" || return 0
    rc=0; mkdir -p "$test_dir/in/$t"
    [ "$t" != chipsum ] || mkdir -p "$test_dir/in/chipsum"
    case $readers in *" $t "*) cd "$src" ;; *) cd "$test_dir/in/$t" ;; esac
    # dcrun deliberately waits through controller and recovery intervals.
    # Give its instrumented run the same deadline as the module run.
    race_limit=600
    if [ "$t" = dcrun ]; then race_limit=900; fi
    run "$race_limit" "$test_dir/race_$t.txt" env TSAN_OPTIONS=exitcode=0 "$test_dir/r_$t" || rc=$?
    cd "$src"
    if [ -n "${HOST_KEEP:-}" ]; then cp "$test_dir/race_$t.txt" "$HOST_KEEP/"; fi
    r_all=0; report "race_$t" "$rc" || r_all=$?
    echo "           $(grep -c 'WARNING: ThreadSanitizer: data race' "$test_dir/race_$t.txt" || true) data race reports"
    [ "$r_all" != 0 ] || passed_now
    return $r_all
}
demo() {
    rc=0; run 300 "$test_dir/demo.txt" env CC="$cc" CFLAGS="-g -O1 $san" GUARD="$guard" ASAN_OPTIONS=detect_leaks=0 sh tests/demo_test.sh "$test_dir/xz" || rc=$?
    report demo "$rc"
}
arcade() {                                       # NAME SCRIPT ARGUMENT...
    game=$1 rc=0; shift; run 300 "$test_dir/arcade_$game.txt" env CC="$cc" ASAN_OPTIONS=detect_leaks=0 sh "$@" || rc=$?
    if [ "$rc" = 0 ]; then grep '^PASS' "$test_dir/arcade_$game.txt"; else cat "$test_dir/arcade_$game.txt"; echo "arcade $game FAILED (exit $rc)"; return 1; fi
}

# --- what is remembered (HOST_REMEMBER=1): only a test that does the same every time. Its program asks the system for nothing but the functions here:
# no clock, no thread, no other program, no chance, no file, no word from outside. A function that is not here: the test always runs.
# The key is the checksum of the program without its line numbers for a debugger, of the tools it was made and run with, and of this script
harmless=' printf fprintf vprintf vfprintf snprintf vsnprintf sprintf vsprintf puts putchar fputs fputc putc fwrite fflush setvbuf stdout stderr __stdoutp __stderrp
 memcpy memmove memset memcmp memchr bzero strlen strcmp strncmp strcasecmp strncasecmp strcpy strncpy strcat strncat strchr strrchr strstr strcspn strspn strpbrk strtok_r
 strtol strtoul strtod atoi atol atof qsort bsearch abs labs malloc calloc realloc free abort exit _exit __errno_location __error __assert_rtn __assert_fail
 sin cos tan sinf cosf tanf tanh tanhf atan2 atan2f atan atanf asin asinf acos acosf exp expf exp2 exp2f log logf log2 log2f log10 log10f pow powf sqrt sqrtf fmod fmodf hypot hypotf
 floor floorf ceil ceilf round roundf lround lroundf lrint lrintf rint rintf trunc truncf fabs fabsf ldexp ldexpf frexp __sincos_stret __sincosf_stret __exp10f sincos sincosf
 pthread_mutex_lock pthread_mutex_unlock pthread_mutex_trylock pthread_mutex_init pthread_mutex_destroy
 __stack_chk_guard __stack_chk_fail __chkstk_darwin dyld_stub_binder __libc_start_main __cxa_finalize __gmon_start__ _ITM_deregisterTMCloneTable _ITM_registerTMCloneTable
 __isoc99_sscanf sscanf __ctype_b_loc __ctype_tolower_loc __ctype_toupper_loc __DefaultRuneLocale __tolower __toupper __maskrune tolower toupper isdigit isalpha isalnum isspace '
harmless=$(echo $harmless)
same="-fdebug-prefix-map=$test_dir=."; if [ "$(uname -s)" = Darwin ] && "$cc" -Wl,-reproducible -o "$test_dir/probe" "$test_dir/probe.c" 2> /dev/null; then same="$same -Wl,-reproducible"; fi
memory=
if [ -n "${HOST_REMEMBER:-}" ]; then
    memory=${RR_TEST_MEMORY:-${XDG_CACHE_HOME:-$HOME/.cache}/extendrr-tests}
    if mkdir -p "$memory" 2> /dev/null && [ -w "$memory" ]; then
        find "$memory" -type f -mtime +30 -exec rm -f {} + 2> /dev/null || true      # after a month everything runs again
        # shellcheck disable=SC2086
        tools=$({ "$cc" --version; uname -srm; sw_vers 2> /dev/null; echo "$san $guard $same" | sed "s|$test_dir||g"; cat "$src/tools/test_host.sh"
            "$cc" $san -o "$test_dir/probe" "$test_dir/probe.c" -lm -lpthread && { ldd "$test_dir/probe" 2> /dev/null | sed -n 's|.* \(/[^ ]*\) (.*|\1|p' | sort | xargs cat
            cat "$("$cc" -print-resource-dir 2> /dev/null)"/lib/darwin/libclang_rt.*san_osx_dynamic.dylib; }; } 2> /dev/null | sha256sum | cut -c1-64)
    else echo "NOTE: $memory cannot be written: every test runs"; memory=; fi
fi
key_of() {                                       # NAME: the key, or nothing when its program could do something else the next time
    strip -S -o "$test_dir/k_$1" "$test_dir/t_$1" 2> /dev/null || return 1
    # a weak name of ours that nobody has is no function of the system (nm -m on a Mac says so itself, on Linux by its first letters)
    if [ "$(uname -s)" = Darwin ]; then nm -m -u "$test_dir/k_$1" | sed -n '/dynamically looked up/!s/.*external _\([^ ]*\).*/\1/p'; else nm -u "$test_dir/k_$1" | sed -e '/^ *w *rr[mp]_/d' -e 's/^ *[A-Za-z] *//' -e 's/@.*//'; fi > "$test_dir/k_$1.asks"
    [ -s "$test_dir/k_$1.asks" ] || return 1
    awk -v ok="$harmless" 'BEGIN { n = split(ok, w); for (i = 1; i <= n; i++) h[w[i]] = 1 } { sub(/\$.*/, "") } !($0 in h) && !/^__(asan|ubsan)_/ && !/^__(memcpy|memmove|memset|strcpy|strncpy|strcat|strncat|printf|fprintf|snprintf|vsnprintf|sprintf|vsprintf)_chk$/ { bad = 1 } END { exit bad }' "$test_dir/k_$1.asks" || return 1
    { echo "$tools $1"; cat "$test_dir/k_$1"; } | sha256sum | cut -c1-64
    rm -f "$test_dir/k_$1" "$test_dir/k_$1.asks"
}

# --- side by side
side() {                                         # how many: half of the processors and half of the memory stay with everything else, for some tests measure time
    s_cpu=$(getconf _NPROCESSORS_ONLN 2> /dev/null || echo 1); s_mb=$(($(sysctl -n hw.memsize 2> /dev/null || echo 0) / 1048576))
    [ "$s_mb" -gt 0 ] || s_mb=$(awk '/^MemTotal/ { print int($2 / 1024) }' /proc/meminfo 2> /dev/null || echo 1024)
    s_box=$(cat /sys/fs/cgroup/memory.max 2> /dev/null || cat /sys/fs/cgroup/memory/memory.limit_in_bytes 2> /dev/null || echo max)      # a container has less
    case $s_box in ''|*[!0-9]*) ;; *) [ "${#s_box}" -gt 15 ] || [ "$((s_box / 1048576))" -ge "$s_mb" ] || s_mb=$((s_box / 1048576)) ;; esac
    s_n=$((s_cpu / 2)); [ "$s_n" -le "$((s_mb / 2 / 600))" ] || s_n=$((s_mb / 2 / 600))
    [ "$s_n" -ge 1 ] || s_n=1; echo "$s_n"
}
jobs=${HOST_JOBS:-$(side)}; case $jobs in ''|0|*[!0-9]*) echo "HOST_JOBS: a number of tests side by side"; exit 2 ;; esac
part=${HOST_PART:-1/1}; case $part in [1-9]/[1-9]) [ "${part%/*}" -le "${part#*/}" ] ;; *) false ;; esac || { echo "HOST_PART: 2/4 is the second of four parts"; exit 2; }
J=$test_dir/job; n=0; first=' dcrun deck3cues deck3cuesb deck3 hop asleep findsave testpage_run vjlong listen cliproll movieplay decks keep hand asleep_script '; late=; early=      # these take longest: they start first
fails=0
add() {                                          # KIND NAME ARGUMENT...: one more job, printed in this order. say WORDS: a line between them
    n=$((n + 1)); echo "$*" > "$J/$n"; [ "$1" != say ] || return 0
    : > "$J/there_$1_$2"; case $first in *" $2 "*) echo "$n" >> "$J/early_$2" ;; *) late="$late $n" ;; esac
}
do_job() {                                       # NUMBER
    d_n=$1 d_rc=0; read -r d_kind d_name d_rest < "$J/$d_n"
    cd "$src" || exit 1                              # every retry begins where the first run did: the pre tests make paths from here
    # shellcheck disable=SC2086
    if [ -n "${HOST_DEPS:-}" ]; then deps "$d_kind" "$d_name" $d_rest > "$J/$d_n.out" 2>&1 || d_rc=$?; else "$d_kind" "$d_name" $d_rest > "$J/$d_n.out" 2>&1 || d_rc=$?; fi
    echo "$d_rc" > "$J/$d_n.tmp"; cd "$src"; : > "$J/done_${d_kind}_$d_name"; mv "$J/$d_n.tmp" "$J/$d_n.rc"
}
worker() {                                       # takes the next job that nobody has, until there is none
    set +e; pid=; trap '[ -z "$pid" ] || kill -9 "$pid" 2> /dev/null; exit 1' INT TERM HUP
    w_left=1
    while [ "$w_left" = 1 ]; do
        w_left=0
        for w_n in $early $late; do
            [ ! -d "$J/$w_n.mine" ] || continue
            read -r w_kind w_name w_rest < "$J/$w_n"
            # some tests have a file with a fixed name in /tmp: a test and its race test never run at the same time
            if [ "$w_kind" = race ] && [ -f "$J/there_module_$w_name" ] && [ ! -f "$J/done_module_$w_name" ]; then w_left=1; continue; fi
            mkdir "$J/$w_n.mine" 2> /dev/null || continue
            do_job "$w_n"
        done
        [ "$w_left" = 0 ] || sleep 0.3
    done
}
# HOST_DEPS: which files a test is made of, as the compiler says (-MM), one line for each test: KIND NAME: FILE ... "?" = not known, so it always counts
deps() {                                         # KIND NAME ARGUMENT...
    p_kind=$1 p_name=$2; shift 2; p_out=$test_dir/deps_$d_n; : > "$p_out"
    case $p_kind in
    module|race) # shellcheck disable=SC2046,SC2086
        (cd "$test_dir" && "$cc" -MM -w $mac $san "tests/host_${p_name}_test.c" $(test_dir=.; extra "$p_name") 2> /dev/null) > "$p_out" || echo '?' >> "$p_out"
        case $readers in *" $p_name "*) echo '?' >> "$p_out" ;; esac ;;
    demo|arcade) # its own script calls the compiler: here one that only writes down the files and makes a program that does nothing
        printf '%s\n' '#!/bin/sh' 'o=; n=$#; while [ "$n" -gt 0 ]; do a=$1; shift; n=$((n - 1)); if [ "$a" = -o ]; then o=$1; shift; n=$((n - 1)); else set -- "$@" "$a"; fi; done' \
            '"$DEPS_CC" -MM -w "$@" >> "$DEPS_TO" 2> /dev/null || echo "?" >> "$DEPS_TO"' '[ -z "$o" ] || { printf "#!/bin/sh\n" > "$o"; chmod +x "$o"; }' > "$test_dir/deps_cc_$d_n"
        [ "$p_kind" = arcade ] || set -- tests/demo_test.sh "$test_dir/xz"
        DEPS_CC=$cc DEPS_TO=$p_out CC="sh $test_dir/deps_cc_$d_n" CFLAGS=$san sh "$@" > /dev/null 2>&1; echo "$1" >> "$p_out"
        [ "$(wc -l < "$p_out")" -gt 1 ] || echo '?' >> "$p_out" ;;
    pre) case $p_name in
        cfx|lizard_dsp) (cd "$test_dir" && "$cc" -MM -w "tests/${p_name%_dsp}_test.c") > "$p_out" || echo '?' >> "$p_out" ;;
        repo_guide) echo '?' >> "$p_out" ;;       # it reads everything
        look) echo 'tests/look_test.c tests/look_test.sh tests/look_none.c tests/look_original.txt src/mods/menu/ src/mods/browse/ src/mods/radio/ src/ui/ src/core/' >> "$p_out" ;;
        *) # a script: itself, and what it names of the tree. The loader and the tools belong to all of them
            echo "tests/${p_name}_test.sh src/loader/ tools/ config/" $(grep -oE '(src|tests|tools|config|third_party)/[A-Za-z0-9_./-]+' "tests/${p_name}_test.sh") >> "$p_out" ;;
        esac ;;
    esac
    # one name for one file: tests/../src/a.c is src/a.c; the copies in xz/ are made from third_party/xz/
    printf '%s %s: ' "$p_kind" "$p_name"
    tr ' \\' '\n\n' < "$p_out" | sed -e '/^$/d' -e '/:$/d' -e "s|^$test_dir/||" -e 's|^\./||' -e ':a' -e 's|[^/.][^/]*/\.\./||' -e 'ta' -e 's|^xz/.*|third_party/xz/|' | sort -u | tr '\n' ' '; echo
}
full_name() { case $kind in race|arcade) echo "${kind}_$name" ;; *) echo "$name" ;; esac; }
why() { grep -E '^FAIL|^ +BAD line|FAILED|rror:|MEMORY' "$1" | head -5 | cut -c1-200; }
part_of() {                                      # HOST_PART=2/4: only each fourth job, dealt out like cards, so that the long ones are spread too
    p_of=${part#*/}; p_i=0; p_mine=0; p_early=; p_late=
    for p_n in $early $late; do
        p_i=$((p_i + 1)); read -r p_kind p_name p_rest < "$J/$p_n"
        if [ "$(((p_i - 1) % p_of + 1))" != "${part%/*}" ]; then echo "skip $p_name" > "$J/$p_n"; : > "$J/done_${p_kind}_$p_name"; continue; fi      # a race test must not wait for it
        p_mine=$((p_mine + 1)); case " $early " in *" $p_n "*) p_early="$p_early $p_n" ;; *) p_late="$p_late $p_n" ;; esac
    done
    early=$p_early late=$p_late; echo "Part ${part%/*} of $p_of: $p_mine of $p_i tests"
}
run_all() {                                      # all jobs; the results in the order of the lists
    early=; for t in $first; do [ ! -f "$J/early_$t" ] || early="$early $(cat "$J/early_$t")"; done      # the longest of all first: no run is shorter than that one
    [ "$part" = 1/1 ] || part_of
    all=$(($(echo $early $late | wc -w))); [ "$jobs" -le "$all" ] || jobs=$all; [ "$jobs" -ge 1 ] || jobs=1
    [ "$jobs" = 1 ] || echo "$all tests, $jobs side by side"
    workers=; i=0; while [ "$i" -lt "$jobs" ]; do i=$((i + 1)); worker & workers="$workers $!"; done
    trap 'kill -TERM $workers 2> /dev/null; wait; rm -rf "$test_dir"; trap - EXIT; exit 130' INT TERM HUP
    again=; i=0
    while [ "$i" -lt "$n" ]; do
        i=$((i + 1)); read -r kind name rest < "$J/$i"
        if [ "$kind" = say ]; then echo "$name $rest"; continue; fi
        [ "$kind" != skip ] || continue
        until [ -f "$J/$i.rc" ]; do
            [ ! -t 1 ] || printf '\r%s of %s done, waiting for %s ' "$(ls "$J" | grep -c 'rc$')" "$all" "$name"
            alive=0; for w in $workers; do ! kill -0 "$w" 2> /dev/null || alive=1; done
            [ "$alive" = 1 ] || [ -f "$J/$i.rc" ] || { echo "$name FAILED: it was stopped from outside" > "$J/$i.out"; echo 2 > "$J/$i.rc"; }
            sleep 0.2
        done
        [ ! -t 1 ] || printf '\r\033[K'
        rc=$(cat "$J/$i.rc")
        if [ "$rc" = 1 ] && [ "$jobs" -gt 1 ]; then again="$again $i"; echo "$name failed beside the others and runs once more alone, further down:"; why "$J/$i.out" | sed 's/^/    /'; continue; fi
        cat "$J/$i.out"; [ "$rc" = 0 ] || [ "$rc" = 77 ] || { fails=$((fails + 1)); bad="$bad $(full_name)"; }
    done
    # shellcheck disable=SC2086
    wait $workers || true
    [ -z "$again" ] || echo 'Once more, each of them alone: this result counts'
    [ -z "$again" ] || [ -z "${HOST_ALONE_AFTER:-}" ] || while kill -0 "$HOST_ALONE_AFTER" 2> /dev/null; do sleep 1; done
    for i in $again; do
        read -r kind name rest < "$J/$i"; cp "$J/$i.out" "$J/$i.first"; do_job "$i"; cat "$J/$i.out"
        if [ "$(cat "$J/$i.rc")" = 0 ]; then alone="$alone $(full_name)"; else fails=$((fails + 1)); bad="$bad $(full_name)"; fi
    done
}
bad=; alone=
# A test that is in no list never runs. Only these are not in the one below: fell and last come with $net, own is Linux's, keepstress has tests/keepstress.sh
full=$(sed -n 's/^for t in ${HOST_TESTS:-$net \(.*\)}; do.*/ \1 fell last own keepstress /p' tools/test_host.sh)
[ -z "$full" ] || for f in tests/host_*_test.c; do t=${f#tests/host_}; t=${t%_test.c}; case $full in *" $t "*) ;; *) echo "$t FAILED: $f is in no list"; fails=$((fails + 1)) ;; esac; done
if [ -z "${HOST_ONLY:-}" ]; then for t in $pres; do add pre "$t"; done; else echo 'HOST_ONLY: without the loader tests and the packing tests'; fi
others=                                          # names of other parts among HOST_TESTS
for t in ${HOST_TESTS:-}; do case " $pres " in *" $t "*) [ -z "${HOST_ONLY:-}" ] || add pre "$t"; others="$others $t " ;; esac; case $t in arcade_*|demo) others="$others $t " ;; esac; done
add say "Module tests ($what)"
net=; [ "$(uname -s)" != Linux ] || net='last fell'      # the safety net: signals and registers as Linux has them
for t in ${HOST_TESTS:-$net moving fast_load mtlight plane chip needs mp4 listfoot shiftfour smooth dcown dcladder logname fingerprint chipsum reverbrest audit_lifecycle sleep deep awake oldstick keysec gridfit gridfix gridcheck gridmove gridlog gridnew ourgrid open_library asleepkeys asleepwatch asleep store storagelook pickup knobs flac marks loadhand wave anlz refuse mtlog settings shipped infocpu oneplace dchands tree autoplay panel acue songstart stems stemmix prof gfxtest inject injaudit codelock corestart pollwatch takeover dcobey dcmeter msgask keys jump keyfuzz colorfx beatx fx fxctl fxchain fxtaps fxdeck fxsnap fxlight brwstems meminfo counts brwlib waveidx bounds fxeq mixer fxtime tempo mixes best galaxy mixlist sort order songlist songlist2 mine taglist tagpage songinfo history upnext upstock cover practice prask lizard samples setlist bars launch radiopick radio glide padlights pagelights phrases decks hop rate vary dtrules decktest deckview deckdemo xdstems stemsettings eq joglog quick cdjstock gate protect guard loud playerset telemetry fullcheck lookinside clip cliproll movie movieplay fade hold automix automixclean automixplace automixcuts automixways automixload automixsets automixhands automixheard automixmod terminal monitor $([ "$(uname -s)" = Darwin ] || echo lookinside own) vjfar vjpace vjlong vjdecks autosave logusb saveline testmode shot testpage pfwhere testpage_page testpage_run findsave pfload testsongs testdeck3 warn feedmore features preflight trackmem nap deckc dcguard dcsync dcwheel hand dcgive deck3 deck3cues deck3cuesb alldecks dcrun groove groovedemo groovepanel tips splash setups sampler catch keep keepjump keepbar listen sound guide power stocktext eqtwin}; do
    case " $others " in *" $t "*) ;; *) add module "$t" ;; esac      # those are no module tests: further up and down
done

# The sanitizers stop the run on a use of freed memory or a data race. TSan also runs where the
# runtime works; a race that only the firmware's own threads can explain belongs in the test stand-in.
if [ "$tsan" = 1 ]; then
    add say 'Race tests (ThreadSanitizer)'
    volatile='--param=tsan-distinguish-volatile=1'
    echo 'int x;' > "$test_dir/vol.c"; "$cc" $volatile -c -o "$test_dir/vol.o" "$test_dir/vol.c" 2>/dev/null || volatile='-mllvm -tsan-distinguish-volatile=1'
    raced=" open_library mtlight injaudit codelock corestart takeover gridlog msgask knobs fxctl fxchain fxdeck fxsnap fxlight flac wave settings autoplay acue stems stemmix prof gfxtest chip keyfuzz mtlog mixlist order songlist mine taglist tagpage songinfo history upnext upstock cover setlist lizard samples decks hop hand deckdemo xdstems stemsettings eq eqtwin joglog radio quick cdjstock telemetry fullcheck lookinside clip cliproll movie movieplay fade hold automix automixheard automixmod terminal monitor own autosave logusb saveline testmode shot testpage_run findsave warn preflight trackmem nap dcrun tips setups sampler keep keepjump listen sound sleep deep store "
    for t in ${HOST_TESTS:-$raced}; do
        case $raced in *" $t "*) ;; *) continue ;; esac          # asked for by name, and it has no threads to race
        add race "$t"
    done
fi
[ -n "${HOST_TESTS:-}" ] || others="$others demo "
case $others in *" demo "*) add demo demo ;; esac
# RR Arcade has its own scripts: the rules of the games, the pages, the drawing; then the module inside CDJ View
games=; for t in $others; do case $t in arcade_*) games="$games ${t#arcade_} " ;; esac; done
play() { [ -z "$games" ] || case $games in *" $1 "*) ;; *) return 0 ;; esac; : > "$J/game_$1"; add arcade "$@"; }
if [ -z "${HOST_TESTS:-}" ] || [ -n "$games" ]; then
    how=host; case $san in *address*) how=san ;; esac
    add say "RR Arcade ($how)"
    for t in keys "gfx 300" shell pong "taptap 6" "invaders 25" "blocks 12" "session 6" "song 40" offset doom; do play "${t%% *}" tests/arcade_test.sh $how $t; done
    for t in fishing kart; do play $t tests/fishkart_test.sh host $t; [ $how = host ] || play ${t}_rough tests/fishkart_test.sh san $t rough 60000; done
    play draw tests/fishkart_test.sh $how draw 40
    if [ $how = san ] && [ "$(uname -s)" = Linux ]; then
        play module tests/arcade_module_test.sh san 10
        [ "$tsan" = 0 ] || play module_race tests/arcade_module_test.sh race 10
    fi
    for t in $games; do [ -f "$J/game_$t" ] || { echo "arcade_$t FAILED: there is no such part here"; fails=$((fails + 1)); }; done
fi
if [ -n "${HOST_DEPS:-}" ]; then run_all | grep -E '^(module|race|pre|demo|arcade) [a-zA-Z0-9_]*: ' > "$HOST_DEPS"; exit 0; fi
run_all
[ -z "$alone" ] || echo "NOTE: failed beside the others and passed alone, which counts:$alone"
[ "$fails" = 0 ] && echo 'HOST TESTS: ALL PASS' || { echo "HOST TESTS: $fails FAILED:$bad"; exit 1; }
