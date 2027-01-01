/* rr108.h -- every fixed rbp address ExtendRR uses, in one place.
 *
 * Pioneer XDJ-RR firmware 1.08, rbp SHA1 5501b312... (not PIE: these addresses are fixed).
 * Feature code takes addresses only from here. Each patch site still checks its stock value
 * (vtable slot or first instruction words, also listed here) before anything is changed.
 * Object layouts (field offsets, strides) stay with the code that reads them.
 *
 * A new firmware means a new header next to this one; the rest of the code should not change.
 *
 * Part of ExtendRR. Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR). GPL-3.0-or-later.
 */
#ifndef RR108_H
#define RR108_H

/* ---- loader/chip_sum.c: the OpenCL runtime supplied with firmware 1.08 ----
 * Symbol offsets in /usr/lib/libOpenCL.so, not addresses in rbp. MEASURED on the
 * extracted library with arm-linux-gnueabi-objdump; the external helper resolves
 * them from dladdr and refuses before any OpenCL call if one differs.
 * clCreateCommandQueue takes (context, device, uint64 properties, errcode_ret):
 * four arguments, seen at offset 0x2f20 loading errcode_ret from the stack. */
#define CL108_PLATFORM   0x0000ef9cu
#define CL108_DEVICES    0x00003dccu
#define CL108_DEVINFO    0x00003ff8u
#define CL108_CONTEXT    0x00003504u
#define CL108_QUEUE      0x00002f20u
#define CL108_BUFFER     0x0000da00u
#define CL108_PROGRAM    0x0000f1bcu
#define CL108_BUILD      0x0000f920u
#define CL108_BUILDINFO  0x0000ffc8u
#define CL108_KERNEL     0x0000b5e8u
#define CL108_ARG        0x0000c1a0u
#define CL108_NDRANGE    0x00008220u
#define CL108_MAP        0x00007728u
#define CL108_UNMAP      0x00007fc8u
#define CL108_FINISH     0x00003480u
#define CL108_FREEMEM    0x0000e664u
#define CL108_FREEKERNEL 0x0000bd30u
#define CL108_FREEPROG   0x0000f850u
#define CL108_FREEQUEUE  0x0000317cu
#define CL108_FREECTX    0x00003a70u

/* ---- core: engine, message thread, UI objects (xrr_core.c) ---- */
#define A_DJ_GETINSTANCE   0x00029ed8u           /* djengine::DjEngineIF::getInstance */
#define A_MM_INSTANCE      0x018764ccu           /* juce::MessageManager::instance    */
#define A_MM_CALLONMSG     0x0034a930u           /* callFunctionOnMessageThread       */
#define A_MM_ISMSGTHREAD   0x00343414u
#define A_UIOBJMGR_HOLDER  0x01872d70u           /* [+0x110] = UiObjectManager*       */

/* ---- core: ui::Mixer vtable slots (key events, LEDs) ---- */
#define MX_SLOT_AEC        0x0046d3dcu           /* vtable for ui::Mixer: asEventCode */
#define MX_ORIG_AEC        0x002475d0u
#define MX_SLOT_LED        0x0046d3d4u           /* vtable for ui::Mixer: checkLedStat */
#define MX_ORIG_LED        0x00248264u

/* ---- core: central key stream, ui::KeyManager vtable slot (uif::IKeyManager::onKey) ---- */
#define KM_SLOT_ONKEY      0x004771d4u
#define KM_ORIG_ONKEY      0x002ef118u
/* the player's power manager, a listener behind that key stream: it restarts the
 * auto-standby and screen-saver timers on every key it sees; keys a mod keeps are passed to it */
#define A_PM_GET           0x0028d2e8u           /* ui::IUiObjManager::getPowerManager() */
#define PMG_W0             0xe3023d70u           /* movw r3, #0x2d70  (A_UIOBJMGR_HOLDER) */
#define PMG_W1             0xe3403187u           /* movt r3, #0x187 */
#define A_PM_ONKEY         0x0024318cu           /* uif::IPowerManager::onKey(IKeyInput const&) */
#define PMK_W0             0xe92d4038u           /* push {r3, r4, r5, lr} */
#define PMK_W1             0xe1a04000u           /* mov r4, r0 */

/* ---- core: Beat FX execute slots and the manager's mix (xrr_bfx.c) ----
 * VT_* = vtable address; the execute slot is VT_* + 16. FN_*_EXEC = stock execute. */
#define VT_BE_PITCH        0x003c3e98u
#define FN_BE_PITCH_EXEC   0x0006d2d0u
#define VT_BE_REVERB       0x003c3fe8u
#define FN_BE_REVERB_EXEC  0x0006ec84u
#define VT_BE_ROLL         0x003c5110u
#define FN_BE_ROLL_EXEC    0x00070360u
#define VT_BE_SPIRAL       0x003c51f0u
#define FN_BE_SPIRAL_EXEC  0x000712c8u
#define VT_BE_TRANS        0x003c53b8u
#define FN_BE_TRANS_EXEC   0x0007197cu
#define VT_BE_DELAY        0x003ca830u
#define FN_BE_DELAY_EXEC   0x00098474u
#define VT_BE_ECHO         0x003ca8f8u
#define FN_BE_ECHO_EXEC    0x00098f80u
#define VT_BE_FLANGER      0x003ca9a0u
#define FN_BE_FLANGER_EXEC 0x00099c00u
#define OP_ADDR            0x0006b59cu           /* BeatEffectManager::operateBeatEffect(Float2*, int, bool) */
#define OP_W0              0xe92d45f8u           /* push {r3, r4, r5, r6, r7, r8, sl, lr} */
#define OP_W1              0xe1a06001u           /* mov r6, r1 */

/* ---- rest: the Beat FX REVERB once it has rung out (src/mods/rest/reverb_rest.c) ---- CODE.
 * BeatEffectReverb, one object, made by the manager at 0x6a994. After OFF its execute is called for every block and nothing ends that. All
 * that decides what it does stands in the object itself and in three ramps it points to; the sound in it is in seven delay lines of at most
 * 86 ms and nine filters. In the object: */
#define RV_BYTES           536                   /* new(536) */
#define RV_ON              0x38                  /* byte: Beat FX is ON for it */
#define RV_RAMPS           0x50                  /* three pointers: into the lines, the song beside it, the hall (LEVEL/DEPTH) */
#define RV_RAMP_BYTES      40                    /* new(40) each; +0x24: arrived, then nothing in it moves */
#define RV_SAVED           0xc4                  /* seven pointers: what the last block has put into each line, frame after frame */
#define RV_LINES           7
#define RV_SEND            0x200                 /* float: how much of the song goes in, 0 = nothing (OFF gets there in 192 frames) */
#define RV_SEND_STEP       0x204                 /* float: how that moves, 0 = it has arrived */
#define RV_WORDS { { 0x6a994u, 0xe3a00f86u }, { 0x6a9a0u, 0xeb000db9u }, { 0x6e154u, 0xe3a00028u }, { 0x6d9e4u, 0xe5903050u }, { 0x6da78u, 0xe5902054u }, { 0x6daa0u, 0xe5903058u }, \
    { 0x6ee38u, 0xedd57a81u }, { 0x6ee4cu, 0xed95ca80u }, { 0x6f2c0u, 0xe59a10c4u }, { 0x6f30cu, 0xeb001a65u }, { 0x6f310u, 0xe59a10c8u }, { 0x6f360u, 0xe59a10dcu }, \
    { 0x6f3a8u, 0xe59a3058u }, { 0x6f3b8u, 0xe5952054u }, { 0x6f3c8u, 0xe5d51038u }, { 0x6f404u, 0xedc90b00u }, { 0x6ec94u, 0xe5d00214u } }

/* ---- rrfx: Beat FX selection (DjEngineIF, ui::MasterInnards, ui::Mixer) ---- */
#define A_DJ_SETTYPE       0x0004a740u
#define A_DJ_GETTYPE       0x0004a7f0u
#define A_DJ_SWITCHMAXMIN  0x0004b2a0u
#define A_DJ_QVALID        0x0004b4d4u
#define A_DJ_SETQ          0x0004b350u
#define A_DJ_SETLEVEL      0x0004ac98u
#define A_DJ_GETPCT        0x0004b0a8u           /* DjEngineIF::getBeatEffectPercent() const */
#define A_DJ_SETPCT        0x0004aff8u           /* DjEngineIF::setBeatEffectPercent(long)   */
#define MSI_VPTR           0x004777f8u           /* vtable for ui::MasterInnards (+8)        */
#define MSI_SLOT_TYPE      (MSI_VPTR + 13 * 4)
#define MSI_SLOT_ENABLE    (MSI_VPTR + 14 * 4)
#define MSI_SLOT_BEAT      (MSI_VPTR + 16 * 4)
#define MSI_ORIG_TYPE      0x002bfa34u
#define MSI_ORIG_ENABLE    0x002bedfcu
#define MSI_ORIG_BEAT      0x002c0c10u
#define MX_SLOT_UPDMASTER  0x0046d3ccu           /* ui::Mixer::updateMasterStatus(bool) */
#define MX_ORIG_UPDMASTER  0x00247a50u
#define MX_SLOT_GETMASTER  0x0046d3f4u           /* ui::Mixer::getMasterStat()         */
#define MX_ORIG_GETMASTER  0x00247a1cu
#define MX_SLOT_GETMTHUNK  0x0046d438u           /* non-virtual thunk (this-116)       */
#define MX_ORIG_GETMTHUNK  0x00247a14u

/* ---- d28: free Beat FX TIME (module fxtime; CODE, rbp 1.08) ----
 * The RX2's MasterInnards::onEv_BeatFxTime (RX2 0x2eda04) has no RR copy; every engine call it
 * makes exists on the RR. Its order: getBeatEffectTime / Max / Min (or the % trio for Reverb and
 * Pitch, UI code 3 / 6 at MasterInnards+60), clamp, setBeatEffectTime(ms) (returns 0 = done),
 * btn = MasterInnards::checkBeatGrayOut(this, ms, step) (the RR has it, never called: it also sets
 * the "between buttons" byte +70 that getStat shows), setBeatEffectBeatButton(btn, false) when the
 * button differs (false: BeatEffect::checkBeatButtonRange keeps the time, only the button index
 * moves), setBeatEffectQuantizeOnOff(false), MasterInnards+220 = 12 (getStat re-applies the
 * button stored there when it is 0..11: 12 turns that off; RX2 +0xe0). The RX2's own free-time
 * byte (+0x4b) has no RR counterpart. Guard: words 2-3 of each. */
#define A_DJ_SETBFXTIME    0x0004a898u           /* setBeatEffectTime(unsigned long) -> int  */
#define A_DJ_GETBFXTIME    0x0004a948u           /* getBeatEffectTime()                      */
#define A_DJ_GETBFXMAXT    0x0004aa98u           /* getBeatEffectMaxTime() const             */
#define A_DJ_GETBFXMINT    0x0004ab40u           /* getBeatEffectMinTime() const             */
#define A_DJ_SETBFXBTN     0x0004ad48u           /* setBeatEffectBeatButton(EnBeatButtonType, bool) */
#define A_DJ_GETBFXBTN     0x0004ae00u           /* getBeatEffectBeatButton() const          */
#define A_DJ_GETBFXMAXP    0x0004b150u           /* getBeatEffectMaxPercent() const          */
#define A_DJ_GETBFXMINP    0x0004b1f8u           /* getBeatEffectMinPercent() const          */
#define A_DJ_ISBFXQ        0x0004b400u           /* isBeatEffectQuantizeOn() const           */
/* A_DJ_GETPCT, A_DJ_SETPCT, A_DJ_SETQ: see rrfx above */
#define BFX_GET_W2         0xe5940000u           /* the getters: ldr r0, [r4] */
#define BFX_GET_W3         0xe3500000u           /*              cmp r0, #0   */
#define BFX_SET_W2         0xe59f4090u           /* setBeatEffectTime / Percent / QuantizeOnOff: ldr r4, [pc, #144] */
#define BFX_SET_W3         0xe5940000u           /*                                              ldr r0, [r4]       */
#define BFX_SETBTN_W2      0xe59f6098u           /* setBeatEffectBeatButton: ldr r6, [pc, #152] */
#define BFX_SETBTN_W3      0xe1a04002u           /*                          mov r4, r2         */
#define MI_GRAYOUT2        0x002c255cu           /* ui::MasterInnards::checkBeatGrayOut(long, long) -> EnBeatButtonType */
#define MI_GRAYOUT2_W2     0xe59f849cu           /*   ldr r8, [pc, #1180] */
#define MI_GRAYOUT2_W3     0xe24dd00cu           /*   sub sp, sp, #12     */
#define MI_CODE            60u                   /* int: UI type code (3 Reverb, 6 Pitch: % types) */
#define MI_BTN_HOLD        220u                  /* int: button getStat re-applies when 0..11 */
#define MI_BTN_FREE        12

/* ---- param (d23): the AUX knob and AUX gain switch as the Color FX PARAMETER knob ----
 * onEv_AuxLevel(float v 0..1): stock only calls setDigitalTrim(aux ch 3, v); Trim::setValue
 * indexes a 256-entry curve with (int)(0.5 + v * 255), no clamp, so v is 0..1.
 * onEv_AuxGainSW(SW): stock stores SW at MasterInnards +232 and maps it (table 0x477898:
 * 0->0 1->1 2->2, else 1) to setAuxATT. AuxChannel::getGain by ATT: 0 -> 0.0 (muted),
 * 1 -> 0.977, 2 -> 1.979 (+6 dB). So ATT 0 = the switch's OFF (static analysis, d23). */
#define MSI_SLOT_AUXSW     (MSI_VPTR + 21 * 4)   /* ui::MasterInnards::onEv_AuxGainSW(SW_AUX_GAIN) */
#define MSI_ORIG_AUXSW     0x002be414u
#define MSI_SLOT_AUXLVL    (MSI_VPTR + 22 * 4)   /* ui::MasterInnards::onEv_AuxLevel(float)        */
#define MSI_ORIG_AUXLVL    0x002bdf7cu
#define MSI_AUXSW_OFF      232u                  /* MasterInnards: last SW_AUX_GAIN value         */
#define A_DJ_GETAUXATT     0x0004c680u           /* DjEngineIF::getAuxATT() const -> EnAuxATT     */
#define A_DJ_GETDTRIM      0x00049960u           /* DjEngineIF::getDigitalTrim(ch) const -> float (r0) */
#define DJ_CH_AUX          3                     /* EnMixerChannel of AUX (stock onEv_AuxLevel)  */
/* Stock PARAMETER input, never called on the RR: DjEngineIF::setSoundColorFxParameter(ch, v)
 * -> InputChannel +40 (the active Color FX) -> SoundColorFx::adjustParameter(6, v): v clamped
 * to 0..1, stored at +20, then changeColorParameter(). Every stock constructor sets +20 = 0.5.
 * Read by Filter::calcParameter (damping 2..0.06 = resonance) and Dubecho::calcFeedback
 * (feedback +128/+140); Noise and Pitch: empty changeColorParameter, +20 unused.
 * switchNextSoundColorFx copies +20 to the next effect. Decks = EnMixerChannel 0 / 1, as
 * MixerChInnards::onEv_ColorFxVolume passes them to setSoundColorFxColor (UI thread). */
#define A_DJ_SETCFXPARAM   0x0004b7b0u           /* DjEngineIF::setSoundColorFxParameter(ch, float) */
#define CFX_PARAM_STOCK    0.5f                  /* stock +20 from every constructor */

/* ---- colorfx: mixer channels and SoundColorFx ---- */
#define A_ME_SINGLETON     0x010d6500u           /* mixerengine::MixerEngine::_singletonInstance */
#define MIXCH_VPTR         0x003c9410u           /* vtable for mixerengine::MixerChannel (+8)    */
#define MICCH_VPTR         0x003c9348u           /* MicChannel. Its TRIM at +192 is not the MIC LEVEL pot, see "riser" below */
#define AUXCH_VPTR         0x003c5978u           /* AuxChannel                                   */
#define USBCH_VPTR         0x003c9500u           /* UsbChannel                                   */
#define CFX_VPTR_OFF       0x003d2ff8u           /* stock SoundColorFx vtables + 8, slot order:  */
#define CFX_VPTR_FILTER    0x003d2ad8u           /*   off, filter, noise, dubecho, pitch          */
#define CFX_VPTR_NOISE     0x003d2b78u
#define CFX_VPTR_DUBECHO   0x003d29c8u
#define CFX_VPTR_PITCH     0x003d3060u
#define A_SCFX_ADJUST      0x0009e208u           /* SoundColorFx::adjustParameter (stores +16/+20) */
#define A_AE_GETSR         0x0006bf18u           /* AbstractEffector::getSamplingRate              */
#define A_AE_GETNS         0x0006bf20u           /* AbstractEffector::getNumSamples                */
#define A_AE_GETINVSR      0x0006bf28u           /* AbstractEffector::getInverseSamplingRate       */
#define A_TI_SCFX          0x003d2990u           /* typeinfo for mixerengine::SoundColorFx         */

/* d24 Noise+: stock SoundColorFxNoise::execute (0x9f68c) reads the channel TRIM as
 * float *(obj+28) (MixerChannel+192, set at construction), index = (unsigned)((0.5 + v*1023)
 * * 0.25), gain = DigitalTrimCurve[index] (256 floats; the table at 0x3d2ba8 is the one it uses,
 * literal 0x3d2b70 + 56). Guards: [127] = 0.36351085, [255] = 1.0. */
#define CFX_NOISE_TRIMPTR  28                    /* stock Noise object: float* to the TRIM value  */
#define IC_TRIM            192                   /* MixerChannel: TRIM value 0..1                  */
#define A_TRIM_CURVE       0x003d2ba8u           /* DigitalTrimCurve (Noise's copy), 256 floats    */
#define TRIM_CURVE_G127    0x3eba1e18u
#define TRIM_CURVE_G255    0x3f800000u

/* d24 fix round, Filter Echo BPM. The display cache (0x011da7e8, read by
 * UiHid_CtrlDisp_Get_Bpmx10) never held a BPM in standalone mode (d24 run), so it is gone.
 * DjEngineIF::getPlayerBpm (0x4850c) -> dsp::BpmManager::getDeckBpm (0x4e118) is not used
 * either: it writes its own cache and clears the player's "reset BPM display" flag
 * (setResetBpmDisplayStatus), which the UI may need. We call what it calls for a track with a
 * beat grid, the const PlayEngine::getQBpmForDisplay(EnPlayerChannel, bool) (0x5b51c ->
 * BpmSync::getQBpmForDisplay 0x6059c): bool false = the grid BPM (u16), bool true =
 * round(grid * (1 + Player::getTempo)) = the BPM with the tempo slider (CODE). Returns
 * 0xffffffff when no grid. Unit: x100 by the Pioneer grid format, *unconfirmed* (the code
 * accepts x100 or x10 by range and logs which). Player channel 0 / 1 = MixerChannel id 0 / 1,
 * *unconfirmed* (logged as CFX_BPM). Guard: words 2-3 (the bench stub covers words 0-1). */
#define FN_PE_QBPM         0x0005b51cu           /* PlayEngine::getQBpmForDisplay(ch, bool) const */
#define FN_PE_QBPM_W2      0xe3500000u           /* cmp r0, #0       */
#define FN_PE_QBPM_W3      0xe24dd014u           /* sub sp, sp, #20  */
#define PE_BPM_NONE        0xffffffffu

/* ---- d24 step 6: slip reverse probe (CODE, rbp 1.08; on the unit *unconfirmed*) ----
 * DjEngineIF deck calls the RR panel never makes (no REV / SLIP key code on the RR). Each one
 * gets PlayEngine from its own cell and goes on to PlayEngine / Player; `this` is the
 * DjEngineIF instance. Guard: words 2-3 of each (the bench stub covers words 0-1). */
#define A_DJ_SETSLIPMODE   0x000485ccu           /* setSlipMode(EnPlayerChannel, bool)      */
#define A_DJ_ISSLIPMODEON  0x00048684u           /* isSlipModeOn(EnPlayerChannel) const     */
#define A_DJ_ISSLIPPING    0x00048734u           /* isSlipping(EnPlayerChannel) const       */
#define A_DJ_SETREVERSE    0x00044460u           /* setReverse(EnPlayerChannel, bool)       */
#define A_DJ_GETREVERSE    0x00044518u           /* getReverse(EnPlayerChannel) const       */
#define A_DJ_SETVSAVALUE   0x000455e8u           /* setVinylSpeedAdjustValue(EnPlayerChannel, int), d26; words as setSlipMode */
#define A_DJ_GETVSAVALUE   0x000456a0u           /* getVinylSpeedAdjustValue(EnPlayerChannel) const, d26; words as the getters */
#define DJ_SET_W2          0xe59f6098u           /* setSlipMode, setReverse: ldr r6, [pc, #152] */
#define DJ_SET_W3          0xe1a04002u           /*                          mov r4, r2         */
#define DJ_GET_W2          0xe59f4090u           /* the three getters: ldr r4, [pc, #144]   */
#define DJ_GET_W3          0xe5940000u           /*                    ldr r0, [r4]         */
/* d28: needle search on SHIFT + jog turn (CODE, rbp 1.08). The RR has the
 * engine (and the RX2's touch-strip classes, no touch screen); the RX2's onKey_NeedleSearch: if loaded,
 * not scratching, not in cue standby, not jog sampling, not slipping, not scanning:
 * startNeedleSearch(ch, fraction 0..1) and, without its touch hold, stopNeedleSearch at once (a jump).
 * NeedleSearch::searchMeasure snaps the target to the nearest beat / bar start when the track has a
 * beat grid (CODE). Times in ms (PlayEngine); total TOTAL_TIME_UNKNOWN = 0x7fffffff. Guard words 2-3:
 * the getters and stop as DJ_GET_W2 / W3, start as DJ_SET_W2 / W3. Jog keys (onKey_Jog 0x277ec0): op 4,
 * key+20 = the jog's RUNNING pulse counter, not a step (JogPulse::update 0xa2a2c takes new - last and
 * ignores a jump above a limit; HW d28 package 1: read as a step it gave millions of bars), speed
 * (float) at key+16; JogTouch op 0 = touch, else release.
 * d28 fix round: needle search taken out again; these addresses stay for a
 * rework. Nothing uses them now. */
#define A_DJ_NS_START      0x000479c4u           /* startNeedleSearch(EnPlayerChannel, float) */
#define A_DJ_NS_STOP       0x00047a7cu           /* stopNeedleSearch(EnPlayerChannel)         */
#define A_DJ_NS_ON         0x00047b2cu           /* isNeedleSearching(EnPlayerChannel) const  */
#define A_DJ_ISLOADED      0x000431d8u           /* isLoaded(EnPlayerChannel) const           */
#define A_DJ_TOTALTIME     0x000434a0u           /* getTotalTime(EnPlayerChannel) const, ms   */
#define A_DJ_ISPLAYING     0x000439e0u           /* isPlaying(EnPlayerChannel) const          */
#define A_DJ_PLAYTIME      0x00043b48u           /* getPlayingTime(EnPlayerChannel) const, ms */
#define A_DJ_ISSCRATCHING  0x00045050u           /* isJogScratching(EnPlayerChannel) const    */
#define A_DJ_ISCUESTANDBY  0x00045c40u           /* isInCueStandby(EnPlayerChannel) const     */
#define A_DJ_ISJOGSAMPLING 0x00045da0u           /* isJogSampling(EnPlayerChannel) const      */
#define A_DJ_ISSCANNING    0x000447e8u           /* isScanning(EnPlayerChannel) const         */
#define A_DJ_ISVINYL       0x00044c20u           /* isVinylMode(EnPlayerChannel) const (CODE): Player+0xea8, the flag setJogSpeed asks; words as the getters */
#define DJ_TOTAL_UNKNOWN   0x7fffffff
/* Jog wheel (CODE, read 2026-12-23, not tried on a unit). onKey_Jog 0x277ec0 passes every turn event's speed
 * (float, key+16, 1 = normal speed) to DjEngineIF::setJogSpeed -> Player::setJogSpeed 0x863d8 (kept within -8 .. 8).
 * What the player makes of it is one number, Player+0xeb4:
 *   1 hand on the wheel (vinyl), 2 / 3 let go and turning forwards / backwards: the sound follows the wheel,
 *   4 let go, but the song is back at its own speed, 0 no more of the wheel.
 * 2 -> 4 (controlScratch_core 0x85c68): playing, and the wheel turns the song's way slower than the song's own speed.
 * 4 -> 0 below 0.4; 2, 3 -> 0 below 0.06 (controlScratch 0x862b4: 0.4 once +0xf72 is set, which 4 does). */
#define A_DJ_ISSPINNING    0x00045100u           /* isJogSpinning(EnPlayerChannel) const: 2, 3, 4; words as the getters */
#define A_DJ_ISSPINNING2   0x000451b0u           /* isJogSpinning2(EnPlayerChannel) const: 2, 3; words as the getters    */
#define JOG_KEY_SPEED      16                    /* where onKey_Jog finds the speed, and the two loads that show it: */
#define JOG_KEY_WORDS      { 0x277ee4u, 0xe5952014u /* ldr r2, [r5, #20] pulses */ }, { 0x277f00u, 0xe5953010u /* ldr r3, [r5, #16] speed */ }
/* d27: vinyl brake mode and the brake time table (CODE).
 * setVinylSpeedAdjustMode(ch, touch, release): T&R = (1, 1), TOUCH = (1, 0), RELEASE = (0, 1);
 * the two getters answer the current flags (bool). INV_TIME_TBL_: 256 floats in .rodata,
 * 1 / entry = ms for a full stop or start (0 for values 0-11 = instant). */
#define A_DJ_SETVSAMODE    0x000453c8u           /* setVinylSpeedAdjustMode(EnPlayerChannel, bool, bool) */
#define DJ_SETVSAMODE_W2   0xe59f70a0u           /*   ldr r7, [pc, #160] */
#define DJ_SETVSAMODE_W3   0xe1a04002u           /*   mov r4, r2         */
#define A_DJ_GETVSATOUCH   0x00045488u           /* getVinylSpeedAdjustModeTouch(ch) const; words as the getters */
#define A_DJ_GETVSARELEASE 0x00045538u           /* getVinylSpeedAdjustModeRelease(ch) const; words as the getters */
#define VSA_INV_TIME_TBL   0x003ca090u           /* playengine::VinylSpeedAdjust::INV_TIME_TBL_ */
#define VSA_INV_128        0x3b46980cu           /* entry 128 (330 ms), identity check */
#define VSA_INV_255        0x393d460eu           /* entry 255 (5.54 s), identity check */
/* ui::PlayerInnards::onKey_Vinyl(IKeyInput const&): press (op low nibble 0) toggles vinyl mode
 * of player (this+0x26 == 2) and saves the player setting; no SHIFT check (CODE). Inline hook,
 * log only. */
#define PI_ONKEY_VINYL     0x002781ecu
#define PI_VINYL_W0        0xe92d4038u           /* push {r3, r4, r5, lr} */
#define PI_VINYL_W1        0xe1a04000u           /* mov r4, r0            */
#define PI_DECK_BYTE       0x26                  /* PlayerInnards: 2 = player 1 (deck 2)   */

/* d30 stems controls (d30 step 6, CODE). ui::Player (two objects, channel 1 / 2 at
 * +0x26, made by UiObjectManager::init 0x28a4a4 / 0x28a4dc). PlayerSkeleton::onLedStatAsked 0x243828
 * calls vtable +0x58 = ui::Player::checkLedStat(LedStat&). Player + 0x138 = PlayerInnards*
 * (Player::getInnards 0x269034). PlayerInnards (160 bytes, vtable address point 0x471248, channel at
 * +0x26): pad mode +0x74 (0/1 hot cue, 2 beat loop, 3 slip loop, 4 beat jump), beat loop page byte
 * +0x79 (BEAT LOOP in mode 2: page ^= 1, list not checked; else mode = 2 only if the held-pad list at
 * +0x7c is empty, i.e. its head points at itself; onPhysicalKey 0x27ab30 / 0x27ad00). */
#define UIP_SLOT_LED       0x00470f00u           /* vtable for ui::Player: checkLedStat */
#define UIP_ORIG_LED       0x0026e618u
#define UIP_VTBL           0x00470ea8u           /* ui::Player address point (identity check) */
#define UIP_CH             0x26                  /* u8 channel 1 / 2 */
#define UIP_INNARDS        0x138
#define PI_VTBL            0x00471248u           /* ui::PlayerInnards address point (identity check) */
#define PI_PADMODE         0x74                  /* int32 */
#define PI_PAGE_BEATLOOP   0x79                  /* u8 */
#define PI_PADLIST         0x7c                  /* list head: empty when it points at itself */
/* d35: beat jump bank 3 (CODE). Pad mode 4 = beat jump; its page byte +0x7b (0 = +-1 / +-2,
 * 1 = +-4 / +-8; BEAT JUMP flips it, PlayerInnards::onPhysicalKey 0x27acec). onKey_Pad 0x279a04 calls
 * DjEngineIF::playBeatJump(dj = innards +0x30, engine channel = deck byte == 2, signed beats); the
 * engine (Player::playBeatJump 0x8158c) takes any count inside getJumpableNumOfBeats and keeps it at
 * Player +0xf30 for the indicator, which only draws 1 / 2 / 4 / 8. The two ui::Players are the
 * first two entries of UiObjectManager +0x3c (count +0x44; UiObjectManager::init 0x28a4a4 / 0x28a50c). */
#define PI_PAGE_BEATJUMP   0x7b                  /* u8 */
#define PI_DJ              0x30                  /* DjEngineIF * (the one getInstance returns) */
#define UIM_PLAYERS        0x3c                  /* UiObject ** */
#define UIM_NPLAYERS       0x44                  /* int */
#define A_DJ_BEATJUMP      0x000476fcu           /* DjEngineIF::playBeatJump(ch, beats) */
#define DJBJ_W0            0xe92d41f0u           /* push {r4, r5, r6, r7, r8, lr} */
#define DJBJ_W1            0xe1a05001u           /* mov r5, r1 */
/* d37: page 4 direct jump (CODE). Player::playBeatJump 0x8158c refuses any count past
 * getJumpableNumOfBeats (what the deck's PcmReader holds decoded), so page 4 moves the position itself,
 * as the factory console's `jump` does (DjEngineIF::setPlayingTime 0x43a90 -> PlayEngine::setPlayingTime
 * 0x59a04 -> Player::setPlayingPosition(pos, false)), but in samples, not ms. PlayEngine singleton cell
 * 0x10d68b0 (getInstance / setPlayingTime literal); its Players: vector at +12 / +16, indexed by engine
 * channel. playengine::Player vtable address point 0x3c9a70 (Player::Player 0x8a730). The beat grid:
 * Player::getBeatPosInfo 0x7e928 -> common::BeatPosition: +0 non-zero = a grid, +4 grid offset (ms),
 * vector<myBeat> at +16 / +20, 8 bytes each: +2 u16 bpm x 100, +4 u32 ms (Player::getQuantizedBpm
 * 0x7ea6c searches it the same way; Loop::calcBeatJumpPoint 0xa4a48 steps along it, ms x 44.1). */
#define PE_CELL            0x010d68b0u           /* playengine::PlayEngine * (0 before the first use) */
#define PE_PLAYERS         12                    /* std::vector<Player *> begin / end at +12 / +16 */
#define PLE_VTBL           0x003c9a70u           /* playengine::Player address point */
#define A_PE_GETPOS        0x00059a78u           /* PlayEngine::getPlayingPosition(ch) -> samples */
#define PE_GET_W0          0xe590300cu           /* every PlayEngine getter used: ldr r3, [r0, #12] */
#define PE_GET_W1          0xe5902010u           /* ldr r2, [r0, #16] */
#define A_PE_ISLOOP        0x0005a9f8u           /* PlayEngine::isLooping(ch) */
#define A_PE_ISPLAY        0x000599d8u           /* PlayEngine::isPlaying(ch) */
#define A_PE_ISSLIPON      0x0005b9f4u           /* PlayEngine::isSlipModeOn(ch) */
#define A_PE_ISSYNC        0x0005bbe4u           /* PlayEngine::isSyncOn(ch) const (practice): a getter with its own first words */
#define PE_ISSYNC_W0       0xe590005cu           /* ldr r0, [r0, #92] */
#define PE_ISSYNC_W1       0xe3500000u           /* cmp r0, #0 */
#define A_PL_SETPOS        0x0007c540u           /* Player::setPlayingPosition(long, bool) */
#define PL_SETPOS_W0       0xe92d40f8u           /* push {r3, r4, r5, r6, r7, lr} */
#define PL_SETPOS_W1       0xe1a04000u           /* mov r4, r0 */
#define A_PL_BEATPOS       0x0007e928u           /* Player::getBeatPosInfo() -> BeatPosition * */
#define PL_BEATPOS_W0      0xe59000c8u           /* ldr r0, [r0, #200] */
#define PL_BEATPOS_W1      0xe3500000u           /* cmp r0, #0 */
#define A_PL_QBPM          0x0007ea6cu           /* Player::getQuantizedBpm() -> bpm x 100 */
#define PL_QBPM_W0         0xe5903e78u           /* ldr r3, [r0, #3704] */
#define PL_QBPM_W1         0xe92d4070u           /* push {r4, r5, r6, lr} */
#define A_PL_TOTLEN        0x0007c4a0u           /* Player::getTotalLength() -> samples */
#define PL_TOTLEN_W0       0xe59000c8u           /* ldr r0, [r0, #200] */
#define PL_TOTLEN_W1       0xe92d4008u           /* push {r3, lr} */
#define BP_OFFSET          4
#define BP_BEATS           16                    /* vector<myBeat> begin / end */
#define BEAT_BAR           0                     /* u16: beat of the bar 1..4, as in the rekordbox grid; *unconfirmed* */
#define BEAT_BPM           2                     /* u16 */
#define BEAT_MS            4                     /* u32 */
/* d38: page 4 through stock Player::playBeatJump without its buffer limit (CODE). Player::playBeatJump
 * 0x8158c: getJumpableNumOfBeats 0x7f6e0, the count against it (fwd low u16, back high u16), then at
 * 0x815d0 the stock jump: selectCurrentLoop(0), the current loop object +0xedc, cancelReservation(8),
 * LoopAdjust exit, the loop's own playBeatJump (vtable +72 Loop, +76 LoopQuantize when +0xec0 -> +8 is set:
 * moves a running loop, keeps the phase, handles pause with setToBackCue / startAudiblePause), the
 * indicator count +0xf30, delayedStartScan; epilogue at 0x81680 (add sp, #20; pop {r4, r5, pc}). Our
 * thunk makes the same frame (push {r4, r5, lr}; sub sp, #20; n at sp+12, r4 = Player, r5 = n) and
 * branches to 0x815d0. The buffer limit is the only part left out: getJumpableNumOfBeats's state checks
 * (0x7f6e0-0x7f78c) are read by us first, the same fields (all words below checked at install). */
#define A_PL_BEATJUMP      0x0008158cu           /* Player::playBeatJump(int) */
#define PLBJ_W0            0xe92d4030u           /* push {r4, r5, lr} */
#define PLBJ_W1            0xe24dd014u           /* sub sp, sp, #20 */
#define A_PLBJ_BODY        0x000815d0u           /* after the jumpable check */
#define A_PLBJ_BODY_ASM    "0x000815d0"          /* the same, for the thunk's literal */
#define PLBJ_B0            0xe1a00004u           /* mov r0, r4 */
#define PLBJ_B1            0xe3a01000u           /* mov r1, #0 */
#define PLBJ_B2            0xebffef7bu           /* bl selectCurrentLoop 0x7d3cc */
#define PLBJ_B3            0xe5940edcu           /* ldr r0, [r4, #3804] */
#define A_PLBJ_EPI         0x00081680u
#define PLBJ_E0            0xe28dd014u           /* add sp, sp, #20 */
#define PLBJ_E1            0xe8bd8030u           /* pop {r4, r5, pc} */
#define A_PL_JUMPABLE      0x0007f6e0u           /* Player::getJumpableNumOfBeats() const: its state checks */
#define PLJ_W_QCELL        0xe5903ec0u           /* 0x7f6e0 ldr r3, [r0, #3776]  (+0xec0 -> u8 +8) */
#define PLJ_W_QON          0xe5d35008u           /* 0x7f6ec ldrb r5, [r3, #8] */
#define PLJ_W_QWAIT        0xe5d03f35u           /* 0x7f6fc ldrb r3, [r0, #3893]  (+0xf35) */
#define PLJ_W_F36          0xe5d43f36u           /* 0x7f730 ldrb r3, [r4, #3894] */
#define PLJ_W_E67          0xe5d43e67u           /* 0x7f73c ldrb r3, [r4, #3687] */
#define PLJ_W_F04          0xe5943f04u           /* 0x7f748 ldr r3, [r4, #3844]  (-> u8 +12) */
#define PLJ_W_F04B         0xe5d3300cu           /* 0x7f754 ldrb r3, [r3, #12] */
#define PLJ_W_RSVM         0xe3e01008u           /* 0x7f764 mvn r1, #8 */
#define PLJ_W_RSV          0xebfffec6u           /* 0x7f768 bl isReserved 0x7f288 */
#define PLJ_W_E9C          0xe5943e9cu           /* 0x7f774 ldr r3, [r4, #3740]  (-> u8 +8) */
#define PLJ_W_E9CB         0xe5d33008u           /* 0x7f778 ldrb r3, [r3, #8] */
#define PLJ_W_F27          0xe5d43f27u           /* 0x7f784 ldrb r3, [r4, #3879] */
#define A_PL_ISRESERVED    0x0007f288u           /* Player::isReserved(unsigned) const */
#define PLRSV_W0           0xe3110001u           /* tst r1, #1 */
#define PLRSV_W1           0x0a000008u           /* beq 0x7f2b4 */
#define PLJ_CHECKS { { 0x0007f6e0u, PLJ_W_QCELL }, { 0x0007f6ecu, PLJ_W_QON }, { 0x0007f6fcu, PLJ_W_QWAIT }, \
    { 0x0007f730u, PLJ_W_F36 }, { 0x0007f73cu, PLJ_W_E67 }, { 0x0007f748u, PLJ_W_F04 }, { 0x0007f754u, PLJ_W_F04B }, \
    { 0x0007f764u, PLJ_W_RSVM }, { 0x0007f768u, PLJ_W_RSV }, { 0x0007f774u, PLJ_W_E9C }, { 0x0007f778u, PLJ_W_E9CB }, \
    { 0x0007f784u, PLJ_W_F27 }, { A_PL_ISRESERVED, PLRSV_W0 }, { A_PL_ISRESERVED + 4, PLRSV_W1 }, \
    { A_PL_BEATJUMP, PLBJ_W0 }, { A_PL_BEATJUMP + 4, PLBJ_W1 }, { A_PLBJ_BODY, PLBJ_B0 }, { A_PLBJ_BODY + 4, PLBJ_B1 }, \
    { A_PLBJ_BODY + 8, PLBJ_B2 }, { A_PLBJ_BODY + 12, PLBJ_B3 }, { A_PLBJ_EPI, PLBJ_E0 }, { A_PLBJ_EPI + 4, PLBJ_E1 } }
/* The loop as the engine has it now (CODE: Player::getCurrentLoopTime 0x7d6a0). Player +0xec0 = the LoopStatusManager: +0 its loops, 28 bytes each,
 * +4 how many, +8 u8 a loop is on, +0xc which one counts (0 the DJ's, 1 .. 8 a hot loop, 9 emergency). A loop's first word points to in and out
 * (s32, 44.1 kHz samples, 0x7fffffff = not set) and its length in beats (u16 / u16, 0 = by hand). 1/2X, 2X and a moved end change it at once.
 * PlayerInnards::getStat copies it into tPlayerStat; of a hot loop (PS_HOTLOOP_INOUT) only in its full pass, so that one can be old. */
#define PL_LOOPS           0xec0
#define PL_LOOP_SIZE       28u
#define PL_LOOP_NONE       0x7fffffff
#define PL_LOOP_CODE { { 0x0007d6b8u, 0xe5952ec0u }, { 0x0007d6c4u, 0xe5d21008u }, { 0x0007d6fcu, 0xe5905000u }, { 0x0007d700u, 0xe5953000u }, { 0x0007d734u, 0xe5953004u }, \
    { 0x0007d768u, 0xe1d510b8u }, { 0x0007d770u, 0xe1d520bau }, { 0x000aa940u, 0xe590300cu }, { 0x000aa944u, 0xe5902000u }, { 0x000aa948u, 0xe0633183u }, { 0x000aa94cu, 0xe0820103u } }
#define PL_QCELL           0xec0                 /* -> u8 +8: set = LoopQuantize jump (CODE); 0 with QUANTIZE on (HW d38): meaning *unconfirmed* */
#define PL_QWAIT           0xf35                 /* u8: a refusal of getJumpableNumOfBeats, read only with +0xec0 -> +8 set (CODE); meaning *unconfirmed* */
#define PL_F36             0xf36
#define PL_E67             0xe67
#define PL_F04             0xf04                 /* ptr -> u8 +12 */
#define PL_E9C             0xe9c                 /* ptr -> u8 +8 */
#define PL_F27             0xf27
/* uif::LedStat as made by UiObjectManager::init 0x289f18: 59 ID rows x 2 channels (index table
 * 236 bytes, calloc), records calloc(1, 4400) = 100 records of 44 bytes. Never append past it. */
#define LEDSTAT_MAX_RECS   100u
/* Every round of the lamps ends here: uif::LedManager::refStates 0x2b6d24 has asked all of the player's parts, and hands what they
 * wrote to uif::LedStat::update(new). CODE; *unconfirmed* on a unit */
#define LEDSTAT_UPDATE_SITE 0x002b6de4u
#define LEDSTAT_UPDATE_FN   0x002b6ff8u

/* The lamps of the top row and of the sources (CODE; *unconfirmed* on a unit). Ui_CycleTask 0x195954, every 16 ms ->
 * PlayInfoDataUpdate 0xf9b78 -> ModeIndicator 0xf7430 writes a word for each into MODE_LED, from getBrowseMode and
 * getBrowseDevice: 0 dark, 1 lit, 3 a computer is there, 4 the stick is read or was just put in (these blink, 1.8 s at
 * least). PlayInfoDataUpdate copies them to ui_ModeLED 0x1e700b8 with dis_dsp held; on the light thread, every 20 ms,
 * ui::BrowseUiIfDpl::onLedStatAsked 0x2af6f4 makes the lamps of it: 32 rekordbox, 31 MIDI, 30 of channel 1 USB1 and of
 * channel 2 USB2, 33 BROWSE, 34 TAG LIST, 35 INFO, 36 MENU. They are pins (MainGpioLed::GPIO_DEFINE 0x477ae0): on, off or
 * blinking, never dim. The song list (2) lights BROWSE and its source, TAG LIST (3) no source, track details (4, 5) INFO
 * alone, UTILITY (6) MENU alone, the decks (1) nothing; its menu window adds MENU, song info adds INFO. LED 46 in USB STOP
 * is ui::UsbStorageManager::checkLedStat's 0x296a90, by what the stick does. */
#define A_MODE_IND         0x000f7430u           /* ModeIndicator(): push {r4-r6,lr}; mov r3, #0 */
#define MODE_IND_W0        0xe92d4070u
#define MODE_IND_W1        0xe3a03000u
#define MODE_IND_CODE      { { 0x000f7438u, 0xe59f4378u }, { 0x000f743cu, 0xe5843020u }, { 0x000f77b8u, MODE_LED } }      /* ldr r4, =MODE_LED; str r3, [r4, #32]: BROWSE */
#define MODE_LED           0x016be158u           /* words, by number: */
#define RB_LINK            0x01e16ac8u           /* g_CmnSystemInfo + 0x151c: rekordbox on a computer as a source: 0 none, 1 it comes, 3 it is there (CODE) */
enum { MODE_LED_REKORDBOX = 4, MODE_LED_MIDI, MODE_LED_USB1, MODE_LED_USB2, MODE_LED_BROWSE, MODE_LED_TAGLIST, MODE_LED_INFO, MODE_LED_MENU };

/* ---- fxeq: Color FX execute slots (VT_* + 16) and the mic knobs ---- */
#define VT_SCFX_DUBECHO    0x003d29c0u
#define FN_SCFX_DUBECHO_EXEC 0x0009d05cu
#define VT_SCFX_FILTER     0x003d2ad0u
#define FN_SCFX_FILTER_EXEC  0x0009ea10u
#define VT_SCFX_NOISE      0x003d2b70u
#define FN_SCFX_NOISE_EXEC   0x0009f5b4u
#define VT_SCFX_PITCH      0x003d3058u
#define FN_SCFX_PITCH_EXEC   0x000a0c04u
#define MIC_SLOT_ENABLE    0x0047795cu           /* ui::MicInnards vtable slots */
#define MIC_ORIG_ENABLE    0x002c5134u
#define MIC_SLOT_TRIM      0x00477960u
#define MIC_ORIG_TRIM      0x002c504cu
#define MIC_SLOT_EQHI      0x00477964u
#define MIC_ORIG_EQHI      0x002c4e6cu
#define MIC_SLOT_EQLOW     0x00477968u
#define MIC_ORIG_EQLOW     0x002c4f5cu
#define DJIF_CELL          0x010d6420u           /* djengine::DjEngineIF::_singletonInstance */
#define DJIF_GETEQ         0x0004a1b8u           /* getEqualizer(ch, band) const -> float (r0) */
#define DJIF_GETVALID      0x0004d144u           /* getInputChValidStatus(ch) -> 0 off 1 on 2 talkover */

/* ---- observe: DirectFB display layer state ---- */
#define DS_SURFACE_INFO    0x016e13f8u           /* 55 entries x 36 bytes */
#define DS_LAYERS_INFO     0x016e1bb4u           /* 16 bytes per layer    */
#define DS_S_DFB           0x016e1c54u
#define DS_LAYER_COUNT     0x016e1c58u
#define DS_S_LAYER         0x016e1c5cu
#define DS_LAYER_IDX       0x016e1c60u
#define UI_DFB             0x01872b38u           /* ui::DirectFbIf statics */
#define UI_PRIMARY         0x01872b3cu
#define UI_SCR_W           0x01872b40u
#define UI_SCR_H           0x01872b44u

/* ---- wave: scrolling waveform ---- */
#define WV_SETUP           0x001f4dfcu           /* ui_PlayMode_Wave_SetUpData */
/* wave_quick: a column takes "no task change now" (one global mutex, and its own priority up and down again: six system calls) round
 * the read of one aligned word, 0x1e32cf8 + deck * 0x1e898 + 12. `mov r0, #1` in place of taking it is that function's own answer for "this
 * thread has it already": CmnFunc_ena_dsp then returns at once (cmp r0, #0; bxne lr). One word, so whoever is between the two
 * gives back what it took. CODE. gui_task is the only task of its priority (11), so dropping it lets nobody else run. */
#define WQ_SITE            0x001f4e1cu
#define WQ_STOCK           0xebfd22c9u           /* bl CmnFunc_dis_dsp (0x13d948) */
#define WQ_QUICK           0xe3a00001u           /* mov r0, #1 */
#define WQ_WORDS           { { 0x1f4e18u, 0xe1a0a003u }, { 0x1f4e20u, 0xe59f222cu }, { 0x1f4e3cu, 0xe593300cu }, { 0x1f4e44u, 0xe58d3008u }, \
    { 0x1f4e48u, 0xebfd22c4u }, { 0x1f4e4cu, 0xe0862008u }, { 0x13d960u, 0xe3500000u }, { 0x13d964u, 0x112fff1eu } }
#define WV_W0              0xe92d4ff0u           /* push {r4-r11, lr} */
#define WV_W1              0xed2d8b02u           /* vpush {d8} */
#define WV_ST              0x0171ae70u           /* st_ui_playmode_wave_data: deck*32+4 -> data owner */
#define WV_ENTRIES         0x0002ee18u           /* owner + : -> 8 bytes for each entry: +0 height (byte), +4 colour (u16, RGB565); owner + 0 = how many (150 a second) */
#define WV_TOP             52                    /* the height is drawn as 1 .. 52 rows from the middle, all of it in that one colour */
#define WV_LOOP_ON         0xb300u               /* RGB565, behind the waveform where a loop runs (0x1f4fe8), and where one is only set (0x1f4fbc) */
#define WV_LOOP_OFF        0x3186u
#define WV_ENTRY_CODE { { 0x1f4e54u, 0xe30e3e18u }, { 0x1f4e58u, 0xe3403002u }, { 0x1f4e5cu, 0xe5922004u }, { 0x1f4e64u, 0xe5922000u }, { 0x1f4e68u, 0xe7923003u }, { 0x1f4e74u, 0xe7d31185u }, \
    { 0x1f4ea0u, 0xe3570034u }, { 0x1f4efcu, 0xe5933004u }, { 0x1f509cu, 0xe5947004u }, { 0x1f50a0u, 0xe5971000u }, { 0x1f50a8u, 0xe5911000u } }
/* The whole song at the foot of its PLAY screen, ui_Counter_FillWaveBuff_New 0x224f30: 300 columns a deck, 6 bytes each: u16 colour of the outer part, u16 of the
 * inner one, u16 heights: bits 0-5 outer, 6-11 inner, 12-14 how white. Drawn h * 4 / 5 of 34 rows, outer at least 1, inner at most outer. With BLUE the colours are
 * 0 and come from two tables by "how white" */
#define WV_WHOLE           0x01e74f98u
#define WV_WHOLE_STRIDE    0x708u
#define WV_WHOLE_N         300
#define WV_WHOLE_TOP       34
#define WV_WHOLE_CODE { { 0x224ffcu, 0xe1a03085u }, { 0x225000u, 0xe0832005u }, { 0x225004u, 0xe08a2082u }, { 0x22500cu, 0xe5d24004u }, { 0x225010u, 0xe204403fu }, { 0x225040u, 0xe1d3e0b4u }, { 0x225070u, 0xe7e23253u }, { 0x2251a4u, 0x01e74f98u } }
/* With BLUE the player takes its colours from three tables of 8, the lighter the more highs (RGB565). Only where they are and their checksum (FNV-1a) is here: the
 * colours themselves are read from the player at start (platform/stocktext.h) */
#define WV_BLUE_TABLES     { { 0x003e5238u, 0x0abe47eau }, { 0x00469a78u, 0xb6358cdbu }, { 0x00469a88u, 0x30c89dc9u } }      /* uiPlaymodeWaveColor; the whole song's outer part, its inner one */
#define WV_FLAGS           0x0002ee10u           /* owner + : 16-byte entry records, flags at +12 */
#define WV_MONO            0x01e32cf8u           /* + deck*WV_MONO_STRIDE + 12: 1 = monochrome background */
#define WV_MONO_STRIDE     0x1e898u
/* ---- the words of the player's messages ----
 * They are not here: only which message, where its text stands (UTF-16, a zero word at its end), how many characters, and their checksum
 * (FNV-1a over the bytes). platform/stocktext_read.c reads them from the running player at start. The last number says what is done with
 * a text: 1 = without its "*" (the player puts the stick's number there), 2 = its first line only, 4 = without its first ":",
 * 8 = in capitals, without its full stop */
#define STX_LIST(X) \
    X(LINE, 200, 0x003e6eb0u, 26, 0x2b747161u, 0) X(LINE, 201, 0x003e6ee8u, 24, 0x835c3fe3u, 0) X(LINE, 202, 0x003e6f20u, 25, 0x75c2f869u, 0) \
    X(LINE, 203, 0x003e6f58u, 27, 0xfa15a361u, 0) X(LINE, 204, 0x003e6f90u, 10, 0x30171a7au, 0) X(LINE, 205, 0x003e6fa8u, 8, 0x11b96222u, 0) \
    X(LINE, 206, 0x003e6fc0u, 16, 0x69574facu, 1) X(LINE, 207, 0x003e6fe8u, 8, 0x10c1d6efu, 0) X(LINE, 208, 0x003e7000u, 9, 0xf441b1a1u, 0) \
    X(LINE, 209, 0x003e7018u, 26, 0xef1c75b1u, 0) X(LINE, 210, 0x003e7050u, 26, 0x1309c276u, 0) X(LINE, 211, 0x003e7088u, 30, 0x8bc8dc92u, 0) \
    X(BOX, 200, 0x003e85b0u, 22, 0x42cc5991u, 0) X(BOX, 302, 0x003e80c0u, 14, 0x8e0ff218u, 0) X(BOX, 304, 0x003e8128u, 29, 0x56d1136eu, 0) \
    X(BOX, 305, 0x003e8168u, 36, 0xd543b609u, 0) X(BOX, 306, 0x003e81b8u, 51, 0xa42a24a7u, 0) X(BOX, 307, 0x003e8220u, 102, 0x09001dbfu, 2) \
    X(BOX, 308, 0x003e82f0u, 37, 0x05b73577u, 0) X(BOX, 309, 0x003e8340u, 26, 0x13f10898u, 0) X(BOX, 310, 0x003e8378u, 27, 0x4d6b52b6u, 0) \
    X(BOX, 311, 0x003e83b0u, 55, 0x985cab61u, 0) X(BOX, 312, 0x003e8420u, 50, 0x9ae55927u, 0) X(BOX, 313, 0x003e8488u, 33, 0xe52704f1u, 0) \
    X(BOX, 314, 0x003e84d0u, 54, 0xd5becc03u, 0) X(BOX, 316, 0x003e7f78u, 41, 0x4db9ef54u, 0) X(BOX, 317, 0x003e8960u, 38, 0x5a698549u, 0) \
    X(BOX, 318, 0x003e89b0u, 36, 0xb59d0aedu, 0) X(BOX, 320, 0x003e8f28u, 34, 0xbb86c3cbu, 0) X(BOX, 321, 0x003e8f70u, 33, 0xd54ec899u, 0) \
    X(BOX, 325, 0x003e8c50u, 50, 0x4eff55f2u, 0) X(BOX, 329, 0x003e94b0u, 43, 0xf8d9ff1fu, 0) X(BOX, 330, 0x003e9508u, 28, 0xeeed7b94u, 0) \
    X(DECK, 101, 0x003e70d0u, 22, 0xe975026eu, 0) X(DECK, 102, 0x003e7100u, 24, 0x4dfdf064u, 0) X(DECK, 103, 0x003e7138u, 18, 0x44af2205u, 0) \
    X(DECK, 104, 0x003e7160u, 18, 0x79214f3cu, 0) X(DECK, 105, 0x003e7188u, 15, 0xba4fbe7du, 4) X(DECK, 116, 0x003e7320u, 17, 0x123ed620u, 0) \
    X(DECK, 117, 0x003e7348u, 16, 0x19758c98u, 0) X(DECK, 118, 0x003e7370u, 23, 0xcb24cabcu, 0) X(DECK, 127, 0x003e7470u, 17, 0x0e7ed4c3u, 8)
/* ---- bars: the end of ui_PLAYMODE_Set's waveform part ----
 * Every frame: lock the 536 x 268 window (pixels at its sp + 0x64, NULL = none, then it goes straight to the unlock), clear it,
 * both decks' columns, beat ticks and cue flags, the playhead, unlock at BARS_SITE. Per deck at WV_ST + deck*32: +4 -> the data's
 * owner, +0xc the position in columns, +0x18 entries per column (float); column c shows entry (int)((c - playhead + position) *
 * zoom + .5). State 3 (BARS_MODE): the position is that far before the track's start. In the data (*owner): +0 the number of
 * entries, +BARS_TABLE -> one byte per entry, 1..4 = that beat of the bar starts here; ui_PlayMode_Wave_SetUpHalfBeatData 0x1f4aa0
 * draws the ticks from it: 1 red, rows 0-13, the others rows 4-13. Cue flags: rows 0-9 of a deck (a 10 row buffer, copied over). */
#define BARS_SITE          0x001f7424u           /* bl DS_GR_UnlockWindow */
#define BARS_SP_PIXELS     0x64
#define BARS_TABLE         0x0002ee14u
#define BARS_POS           0x0cu
#define BARS_ZOOM          0x18u
#define BARS_MODE          0x01e6fe9cu           /* ui_PlayGroup + 0x64; deck 2 + 0xbc */
#define BARS_MODE_STRIDE   0xbcu
#define BARS_HEAD          0x001f7900u           /* cmp r3, #playhead column (screen.c changes the number) */
#define BARS_HEAD_W        0xe3530000u
#define BARS_WORDS { { 0x1f7084, 0xe521600cu }, { 0x1f708c, 0xe59d3064u }, { 0x1f70a8, 0xe5843044u },        /* the lock's pixels */ \
    { 0x1f70e4, 0xedd48a06u }, { 0x1f70ec, 0xed948a0eu }, { 0x1f797c, 0xe597300cu }, { 0x1f78f8, 0xe596302cu },        /* zoom, position */ \
    { 0x1f7970, 0xe5953064u }, { 0x1f78ec, 0xe5953120u }, { 0x1f7420, 0xe59400b8u }, { 0x1f7428, 0xeafffdb0u },         /* state, unlock */ \
    { 0x1f4aec, 0xe30e9e14u }, { 0x1f4af0, 0xe3409002u }, { 0x1f4b08, 0xe7986009u }, { 0x1f4b0c, 0xe7d66002u } }         /* the beat table */
/* d29 stems probe: PcmReader::getStreamAt. vtable for
 * common::PcmReader 0x3a7cb8, address point 0x3a7cc0, slot +16. Player +0xc8 = PcmReader*
 * (Player::Player 0x8a9f4 stores the new PcmReader there; decks.c reads its path from it). */
#define PCMR_SLOT_STREAMAT 0x003a7cd0u
/* The thread that plays: the ALSA callback thread, named "JuceALSA" (/proc/<pid>/task/<tid>/comm;
 * seen in the CPU_T lines of the d29 and d30 runs). Other threads read the decks too: right after
 * a load one reads ~35,000 calls/s from the track start (d30 run 2026-11-19: the cue buffering,
 * *unconfirmed* which code), AutoCue a few hundred. Only the playing threads may be mixed. */
#define RBP_AUDIO_THREAD   "JuceALSA"
#define RBP_MT_THREAD      "FGPR:"      /* Master Tempo worker "FGPR:N": TimeStretchFGPR::run 0x9581c -> calcurate
                                         * 0x94904 -> TimeStretch::getStreamAt 0xae6ac (4 calls), CODE */
#define PCMR_STREAMAT      0x0003c41cu
#define PLAYER_PCMREADER   0xc8u
/* d30 step 7: the player's cue buffers, inside the PcmReader (CODE: getCueStreamAt 0x39c70,
 * isCueBufferedAt 0x39dd4, HotCueBuffer::setInPoint 0x36240 / storeBuffer 0x36250). Cue type 0
 * (the CUE point): state word +168 (3 = buffered), in-point +172 (44.1 kHz frames). Hot cue types
 * 1-8 (storeBuffer refuses others): a HotCueBuffer at +PCMR_HOTCUE + (type - 1) * PCMR_HOTCUE_STRIDE,
 * +0 state (0 in-point set, 1 storing, 2 stored), +4 in-point; the buffer runs from 97,020 frames
 * before it to 97,019 after. Read only, from our worker (fault-safe peeks). */
#define PCMR_CUE_STATE     0xa8u
#define PCMR_CUE_POS       0xacu
#define PCMR_CUE_READY     3u
#define PCMR_HOTCUE        0x0042c170u
#define PCMR_HOTCUE_STRIDE 0x0017afc8u
#define PCMR_HOTCUE_STORED 2u
#define PE_CELL            0x010d68b0u           /* playengine::PlayEngine::_singletonInstance */
/* d27: 3-band bottom overview. ui_Counter_FillWaveBuff_New (CODE) locks the deck's 300 x 34
 * window s_ct_wave_windowid[stDeckNum], fills it bottom-up from ui_CntWaveData_RGB, draws the
 * cue lines (full-height 0xF800 with black borders), then unlocks at OV_UNLOCK_SITE. That BL is
 * pointed at our code (call-site patch): we redraw inside the lock, then call the unlock. At the
 * site the caller's sp + 24 holds the pixel pointer, sp + 32 the pitch in pixels (halved at
 * 0x224f98). Guards: the function's first two words, the BL and the two words after it. */
#define OV_FILL            0x00224f30u           /* ui_Counter_FillWaveBuff_New */
#define OV_FILL_W0         0xe92d4ff0u           /* push {r4-r11, lr}   */
#define OV_FILL_W1         0xe30112f8u           /* movw r1, #0x12f8    */
#define OV_UNLOCK_SITE     0x0022516cu           /* bl DS_GR_UnlockWindow */
#define OV_SITE_NEXT0      0xe28dd02cu           /* add sp, sp, #44     */
#define OV_SITE_NEXT1      0xe8bd8ff0u           /* pop {r4-r11, pc}    */
#define OV_SP_PIXELS       24                    /* caller sp + : locked pixels (u16 *) */
#define OV_SP_PITCH        32                    /* caller sp + : pitch in pixels       */
#define DS_GR_UNLOCK       0x001565e8u           /* DS_GR_UnlockWindow(window) -> 0 ok  */
#define OV_DECKNUM         0x018712f8u           /* stDeckNum: the deck being drawn (0 / 1) */
#define OV_WINDOWS         0x01871310u           /* s_ct_wave_windowid[2]                */
#define OV_W               300
#define OV_H               34

/* ---- screen (d31): the GUI frame loop and the PLAY screen playhead ---- */
/* gui_task 0xb9d1c (CODE): pinned to core 0; per frame t0 = get_tim, ui_com_draw() (every
 * screen), elapsed; if elapsed <= 49 then dly_tsk(50 - elapsed). 50 ms = the stock 20 frames/s.
 * The call to ui_com_draw is pointed at our code (call-site patch): the frame is drawn there,
 * and our word swaps happen there too, between two frames on the GUI thread. */
#define GT_DRAW_SITE       0x000b9d4cu           /* bl ui_com_draw                  */
#define GT_DRAW_FN         0x00144a4cu           /* ui_com_draw                     */
/* the frame loop's two immediates (d31's refresh rate; d32 only reads them, research) */
#define GT_CMP_ADDR        0x000b9d60u           /* cmp r4, #49                     */
#define GT_CMP_W           0xe3540031u
#define GT_BLS_W           0x9a000008u           /* + 4: bls (the sleep)            */
#define GT_RSB_ADDR        0x000b9d8cu           /* rsb r0, r4, #50                 */
#define GT_RSB_W           0xe2640032u
#define GT_DLY_W           0xeb021b04u           /* + 4: bl dly_tsk                 */
/* ui_PLAYMODE_Set 0x1f6474 (CODE) draws the two scrolling waveforms into one 536 x 268 RGB565
 * window (pitch 1072 bytes; deck 1 rows 0-131, deck 2 rows 136-267). Per deck, from position
 * pos and length len (waveform entries): first column = 268 - pos (pos <= 268) else 0 with
 * offset pos - 268; end column = 267 + len - pos (len - pos < 268) else 536; column c shows
 * entry c - 268 + pos. Mode 3 (+0x120 / +0x64 == 3): first = pos + 268. The playhead line:
 * 2 px (columns 268-269) on every row of a deck: yellow 0xffe0 if ui_PlayGroup 0x1e6fe38 +120 / +308
 * (SLIP on), else red 0xf800 if +128 / +316, else white; drawn from three code paths, as
 * window offsets 536 (deck 1 start), 0x22800 + 728 (deck 1 end; the loop runs to equality),
 * 0x23800 + 920 (deck 2 start, 132 rows counted). The beat marks, cue marks and our 3-band
 * take their columns from the same loop. One table, one entry per instruction word: stock
 * word and which value its 12-bit immediate gets for playhead column P (screen.c). */
#define PH_STOCK_COL       268
#define PH_W               536
#define PH_SET             0x001f6474u           /* ui_PLAYMODE_Set                 */

/* ---- prof (d34, watch only): where a GUI frame's time goes, and audio underruns ---- */
/* The screen table (data) entry that holds the PLAY screen's Set; ui_com_draw calls it with blx. */
#define PROF_PLAY_SET_SLOT 0x004c4388u           /* .data: holds ui_PLAYMODE_Set    */
#define PROF_PLAY_CLR_SLOT 0x004c438cu           /* next word: its Clear 0x1f7b74   */
#define PROF_PLAY_CLR      0x001f7b74u
/* ui_com_draw: ..., NS_EventManager_Timer_Elapse_Dispatch(50) (UI timers step 50 ms per frame),
 * On_NS_MessageQueue, then DS_GR_UpdateScreen(0): dirty-rect blits, then DirectFB
 * Flip(surface, NULL, DSFLIP_WAITFORSYNC) per flagged layer (0x15ad04 mov r2, #5). */
#define PROF_UPD_FN        0x0015736cu           /* DS_GR_UpdateScreen; its one call: SU_SITE */
/* juce::ALSAThread::run (audio thread, cpu1): two calls of snd_pcm_writei; a negative return is an
 * error, -32 (EPIPE) an underrun = an audible dropout. */
#define PROF_WR_SITE1      0x0034d138u           /* bl snd_pcm_writei@plt           */
#define PROF_WR_SITE2      0x0034d274u
#define PROF_WR_PLT        0x0000e8c8u           /* snd_pcm_writei@plt              */
#define SND_PREPARE_SITE   0x0034d2bcu           /* bl snd_pcm_prepare@plt: what it does after an underrun of an input; all four devices are linked (open, 0x34de2c) */
#define SND_PREPARE_PLT    0x0000e958u

/* ---- keys: the loaded decks' key text (d35 probe, d36 live refresh) ---- */
/* UiBrowseComm_ConvInfoListToDeckList 0xe6648 copies the browse info line of kind 15 / 51 / 52 into
 * the key line (getUiPlayKeyLinePointer 0xeaf94: 0x1e2f220 + deck * 548): +8 kind (15), +32 length
 * (UTF-16 units), +34 the text (512 bytes, zeroed first). ConvertPlayTitle2Gui 0x21a8e0 (Ui_CycleTask,
 * under the semaphore in 0x1e2ab14) copies it into ui_PlayKeyData (0x1e2ab18 + deck * 548), which
 * ui_Deck_Update 0x229860 draws (+34). The title line is 0x1e2edd4 (getUiPlayTitleLinePointer). CODE. */
#define KEYS_GUI_REC       0x01e2ab18u           /* ui_PlayKeyData, deck * 548      */
#define KEYS_LINE_REC      0x01e2f220u           /* key line, deck * 548            */
#define KEYS_REC_N         548u
/* the deck's title in the same line layout, copied just before the key by ConvertPlayTitle2Gui under the same
 * semaphore: ui_PlayTitleData 0x1e2e0dc + deck * 1104 + 8. CODE. */
#define KEYS_TITLE_REC     0x01e2e0e4u
#define KEYS_TITLE_N       1104u
#define KEYS_SEM_VAR       0x01e2ab14u           /* .bss: the semaphore id          */
#define KEYS_POL_SEM       0x0013ef74u           /* pol_sem(id): 0 taken, -50 busy  */
/* the browse task writes the list rows (KEYS_BRW_LINE) without this semaphore, and fills some rows from a path
 * the DsqlKey_GetName hook does not see (issue #1): both *unconfirmed*, from the bench and the issue report. */
#define KEYS_PS_W0         0xe3a01000u           /* mov r1, #0                      */
#define KEYS_PS_W1         0xeaffffc7u           /* b twai_sem 0x13ee9c             */
#define KEYS_SIG_SEM       0x0013ee2cu           /* sig_sem(id)                     */
#define KEYS_SS_W0         0xe2400001u           /* sub r0, r0, #1                  */
#define KEYS_SS_W1         0xe350001fu           /* cmp r0, #31                     */
#define KEYS_DECK_UPDATE   0x00229860u           /* ui_Deck_Update(deck) (GUI)      */
#define KEYS_DU_W0         0xe92d4ff0u           /* push {r4-fp, lr}                */
#define KEYS_DU_W1         0xe1a05000u           /* mov r5, r0                      */
/* ui_com_draw's frame loop (GUI thread): bl On_NS_MessageQueue just before DS_GR_UpdateScreen */
#define KEYS_FRAME_SITE    0x00145b4cu
#define KEYS_FRAME_FN      0x00188144u
/* d39: the browser's list lines. getUiBrowseListLinePointer 0xeb02c: 0x1e2f86c + side * 4948 + row * 548,
 * side 0-1, row 0-8; the same line layout (+8 kind = the item's type byte, +10 the second column's type,
 * +32 length, +34 UTF-16). UiBrowseComm_SetBrowseLine_LeftList 0xe4808 writes them. Ui_CycleTask 0x195960
 * / 0x195b08: when the word 0x1e2e980 is not 0 it takes the draw semaphore (0x1e2ab14), clears it, and
 * ConvertBrowseUi2Gui 0x21ac58 copies both sides (4948 bytes each) into the GUI's copy, then
 * UiNotifyDispInfoUpdate; Ui_BrowseCommTask sets it to 1 after it changes the lines (e.g. 0xfc9e8), and
 * writes the lines without that semaphore. CODE.
 * Kind 15 = a key (the info line ConvInfoListToDeckList copies for the deck, CODE); that the KEY
 * category's rows are kind 15 too is *unconfirmed* (d39 logs it). */
#define KEYS_BRW_LINE      0x01e2f86cu
#define KEYS_BRW_SIDE      4948u
#define KEYS_BRW_ROWS      9
#define KEYS_BRW_FLAG      0x01e2e980u
/* key table 0x4b7018 (.data): 24 pairs {classic, Camelot} UTF-16 pointers, in Camelot order 1A, 1B,
 * 2A ... 12B; Dsql_getNewKeyName 0x11df20 (the KEY category) reads the classic word. */
#define KEYTAB_ADDR        0x004b7018u
#define KEYTAB_STOCK(i)    (0x003e5d08u - 8u * (uint32_t)(i))
#define KEYTAB_STOCK_CAM(i) (0x003e5dc8u - 8u * (uint32_t)(i))

/* ---- keys: key names ---- */
#define GKN_ADDR           0x000fff50u           /* DBCommon_GetKeyName(key 1..24, style) -> const u16* */
#define GKN_W0             0xe2400001u           /* sub r0, r0, #1 */
#define GKN_W1             0xe3500017u           /* cmp r0, #23    */
#define DKN_ADDR           0x0011c6ccu           /* DsqlKey_GetName(keyId, void **out) -> 0 ok */
#define DKN_W0             0xe92d4070u           /* push {r4, r5, r6, lr} */
#define DKN_W1             0xe2505000u           /* subs r5, r0, #0       */

/* ---- flac: reader choice, file open, folder browsing ---- */
#define EW_ADDR            0x00040220u           /* endsWithIgnoreCase(const char*, const char*) */
#define EW_W0              0xe92d4070u
#define EW_W1              0xe1a05001u
#define EW_LR_WAV          0x0003d290u           /* return address of loadFile's ".WAV" test */
#define FO_ADDR            0x0002ec34u           /* AbstractFileReader::fileOpen(StTrackInfo const&) */
#define FO_W0              0xe92d45f0u
#define FO_W1              0xe3002694u
#define FT_ADDR            0x0021e884u           /* DBSA_file_type_check(?, const u16 *name) */
#define FT_W0              0xe92d4030u
#define FT_W1              0xe1a00001u
#define WA_ADDR            0x001c5b7cu           /* wav_analyze(ctx, info) */
#define WA_W0              0xe92d4ff0u
#define WA_W1              0xe1a05000u
#define VFS_FREAD          0x0014a2f8u           /* vfs_fread(buf, size, count, file, ctx) */
#define VFS_FSEEK          0x0014a3ccu           /* vfs_fseek(file, off, whence, ctx) */
#define VFS_FLEN           0x0014aaf4u           /* vfs_get_filelen(file, &len, ctx) */
#define WAV_VPTR           0x003a7640u           /* vtable for common::FileReadWav + 8 */
#define WAV_D1             0x00036088u           /* ~FileReadWav() */
#define WAV_D0             0x00036104u           /* deleting destructor */
/* CODE: fileOpen stores an independently allocated PageBufferedInputStream at reader +4.
 * WAV_D0/D1 clear that pointer and call the stream vtable's deleting destructor (+4)
 * only if the pointer is non-null. PageBufferedInputStream owns its underlying stream
 * and worker; its deleting destructor joins that worker and frees the stream object.
 * The caller's locking/thread affinity is unconfirmed. */
#define WAV_STREAM_OFF     4u
#define STREAM_D0_SLOT    1u
#define PAGE_STREAM_VPTR  0x003a7778u
#define PAGE_STREAM_D0    0x00036900u
#define WAV_TYPEINFO       0x003a7678u

/* ---- Modern PLAY (d21): stock UiGetPlayTime 0x000dec90 -> ui::StatWatcher::getPlayTime ----
 * The cell holds a ui::Reception (a ui::UiObjectManager made by IReceptionForMAIN::initialize_);
 * its first word is the vtable guard. UiObjectManager::init() stores the StatWatcher at +56. StatWatcher: tPlayerStat * of deck 0 / 1 at +12 / +16 (update()).
 * tPlayerStat (PlayerInnards::getStat): mode +4, total +8, elapsed +12 in ms
 * (PlayEngine::getPlayingTime: ceil(samples * 1000 / 44100)), end-of-track bit 0x20 in byte +46
 * (IPlayingStatServer::isPlaying: playing = mode 2, 5 or 6 and the bit clear). */
#define UI_MANAGER_CELL    0x0187266cu          /* ui::uiObjectManager */
#define UI_MANAGER_VT      0x0046afc0u          /* vtable for ui::Reception + 8 (d21 hw: UiObjectManager's 0x00473680 was wrong) */
#define UIM_STAT_WATCHER   56u
#define SW_STAT_DECK0      12u                  /* deck 1 at +16 */
#define PS_MODE            4u                   /* mode, total, elapsed: three words */
#define PS_END_BYTE        46u
#define PS_END_BIT         0x20u
/* d30 step 8: the slip background playhead in tPlayerStat (CODE: StatWatcher::getPlaySlipping
 * 0x2366a8 = byte +54 bit 4; StatWatcher::getPlaySlipTime 0x236740 = word +592, the same time base
 * as elapsed +12, ms: *unconfirmed* on the unit) */
#define PS_SLIP_BYTE       54u
#define PS_SLIP_BIT        0x10u
#define PS_SLIP_TIME       592u
/* The rest of tPlayerStat (CODE: PlayerInnards::getStat 0x276828 writes each one, and the
 * StatWatcher getter that UiGetPlay... calls reads it at the same place; none *seen on a unit*).
 * Byte +46: bit 4 master tempo. Byte +47: bit 0 looping. Byte +48: bit 0 quantize, 3 sync master,
 * 4 sync on. Byte +54: bit 5 emergency loop. Beats of the loop: +36 / +38 (u16). The loop's in and
 * out: hot loop n = +524 (1..8) at +532, emergency loop at +580, any other at +60, ms. */
#define PS_RANGE           33u                  /* u8: 6, 10, 16, 100 = WIDE */
#define PS_RATE            34u                  /* s16: the tempo slider, % x 100 (SetPlayInfo shows a tenth of it in WIDE) */
#define PS_BEATS           36u                  /* u16 numerator, u16 denominator */
#define PS_FLAGS           46u                  /* three bytes: 46, 47, 48 */
#define PS_MT_BIT          0x10u
#define PS_LOOP_BIT        0x01u
#define PS_Q_BIT           0x01u
#define PS_MASTER_BIT      0x08u
#define PS_SYNC_BIT        0x10u
#define PS_EMERG_BIT       0x20u
#define PS_CUE_INOUT       60u                  /* in, out: ms, two words */
#define PS_HOT             108u                 /* hot cue A..H, PS_HOT_N bytes each: loop flag u16 +2, in +4, out +8 (ms), R G B +48 */
#define PS_HOT_N           52u
#define PS_LOOPNO          524u                 /* u8 */
#define PS_HOTLOOP_INOUT   532u
#define PS_EMERG_INOUT     580u
#define PS_NO_TIME         0xffffffffu          /* INVALID_TIME: not set */
/* the getters whose code says so: checked before the record is trusted */
#define A_SW_MASTER        0x00236ce8u          /* StatWatcher::getPlaySyncMaster: ldrb r0, [r3, #48]; ubfx r0, r0, #3, #1 */
#define SW_MASTER_W0       0xe5d30030u
#define SW_MASTER_W1       0xe7e001d0u
#define A_SW_HOTIN         0x002370b8u          /* getHotCueINtime: mla r3, r0, r2, r3 (r0 = 52); ldr r0, [r3, #112] */
#define SW_HOTIN_W0        0xe0233290u
#define SW_HOTIN_W1        0xe5930070u
#define A_SW_RANGE         0x00236a50u          /* getPlayTempoRange: ldrbeq r0, [r0, #33]; bxeq lr */
#define SW_RANGE_W0        0x05d30021u
#define SW_RANGE_W1        0x012fff1eu

/* ---- platform/stockui.c: the player's own messages, and which screen is up (CODE) ----
 * ui_WS_BROWSER_OnUserPre 0x1f8534 runs with every update of the screen. It draws two windows over
 * everything, and nothing when their number is 0: ui_com_DrawCautionStatus 0x1490c0 (USB, LINK and
 * REC errors, IDs 200..211) and ui_com_DrawCautionBrowse 0x14818c (300.., 200, 400). Per deck,
 * ui_Counter_DrawCautionWindow 0x22485c draws a text over the deck's own part (IDs 101..135).
 * Which screen: ui_Browser_WindowSet 0x1f7d28 shows and clears the entries of uiCtrlProperty (20
 * bytes: number, object, shown now, Set, Clear); 0 = PLAY, 1 = lists, 2 = track details,
 * 3 = PC control, 4 = service, 5 = calibration. The menu window has a word of its own. */
#define A_MSG_STATUS       0x000eeb2cu          /* Ui_CautionIDCheck_Status() */
#define MSG_STATUS_W2      0xe3a02d55u          /* +8: mov r2, #0x1540   */
#define MSG_STATUS_W4      0xe301153cu          /* +16: movw r1, #0x153c */
#define A_MSG_STATUS_LIT   0x000eebf4u          /* its literal: g_CmnSystemInfo */
#define CMN_SYSTEM_INFO    0x01e155acu
#define A_MSG_BROWSE       0x0018b71cu          /* TotalCou_GetBrowseDispMessageID(): movw, movt r3 = MSG_BROWSE */
#define MSG_BROWSE_W0      0xe3093accu
#define MSG_BROWSE_W1      0xe340339eu
#define A_MSG_DECK         0x0018b644u          /* TotalCou_GetWaveDispMessageID_Only(deck) */
#define MSG_DECK_W0        0xe2800e55u          /* add r0, r0, #0x550    */
#define MSG_DECK_W1        0xe30535acu          /* movw r3, #0x55ac      */
#define MSG_DECK_W2        0xe2800002u          /* add r0, r0, #2        */
#define MSG_STATUS         (CMN_SYSTEM_INFO + 0x153cu)
#define MSG_BROWSE         0x039e9accu          /* the low half-word counts */
#define MSG_DECK(d)        (CMN_SYSTEM_INFO + 0x154cu + 4u * (uint32_t)(d))
#define UI_WINDOW          0x039f8810u          /* uiWindowData: +16 -> UI_CTRL, once the screen is set up */
#define UI_CTRL            0x004c437cu          /* uiCtrlProperty */
#define UI_CTRL_N          20u
#define UI_CTRL_SHOWN      8u
#define UI_MENU_SHOWN      0x0176a830u          /* stMenuWinVisible */
/* The deck the screen works on, 1 / 2 (CODE, *unconfirmed* on a unit): UiKey_DeckSelect 0xec788 (the DECK 1/2 button;
 * only to a deck with a track), LOAD, a track search and a few others write it with Ui_setActiveDeck 0xfae98. */
#define A_ACTIVE_DECK      0x000fae68u          /* Ui_getActiveDeck(): movw, movt r3 = ACTIVE_DECK; ldr r0, [r3] */
#define ACTIVE_DECK_W0     0xe3033b80u
#define ACTIVE_DECK_W1     0xe34031e1u
#define ACTIVE_DECK_W2     0xe5930000u
#define ACTIVE_DECK        0x01e13b80u
/* The deck's tempo, in the same record, also while the deck is empty (CODE: PlayerInnards::getStat
 * 0x276828 writes it, the StatWatcher getters below read it at the same place; *not seen on a unit*).
 * The BPM words are DjEngineIF::getPlayerBpm(deck, with / without the slider) x 100, and 5 more for
 * the rounding of the display; PE_BPM_NONE = none. Byte +46 bit 4: DjEngineIF::isMasterTempo. */
#define PS_BPM             20u
#define PS_BPM_OWN         24u
#define PS_BPM_MORE        5u
/* the code that says so: { address, word, next word }, checked before the record is trusted */
#define PS_TEMPO_CODE      { 0x00236990u, 0x05930014u, 0x012fff1eu },   /* getPlayBpm: ldreq r0, [r3, #20]; bxeq lr        */ \
                           { 0x002369d0u, 0x05930018u, 0x012fff1eu },   /* getPlayOrignalBpm: ldreq r0, [r3, #24]; bxeq lr */ \
                           { 0x00236a50u, 0x05d30021u, 0x012fff1eu },   /* getPlayTempoRange: ldrbeq r0, [r3, #33]; bxeq lr */ \
                           { 0x00276eb0u, 0xe7c43210u, 0xe5c4302eu }    /* getStat: bfi r3, r0, #4, #1; strb r3, [r4, #46] */

/* ---- browse: player state, deck load records, load by id ---- */
#define TOTAL_WK           0x01e291a4u           /* stTotalWk */
#define UI_BROWSE          0x01e2f67cu           /* uiBrowse */
/* d30 step 10 (d): the stock browser's list lines (CODE: getUiBrowseListLinePointer 0xeb02c,
 * getActiveCursorNo 0xeb184, IsCursorItemTrack 0xeb588, UiBrowseComm_SetLineData 0xe6ee0).
 * Two lists (screens) of 9 lines each (line 0 = the title line, 1..8 = the rows); the active
 * list = uiBrowse +16, its cursor row (0..7) = uiBrowse + 0x68 + 4 × list; line +3 bit 3 = the
 * row is a track; +32 = text length (UTF-16 units), +34 = text (UTF-16, 256 units). No track
 * id in a line (title text and flags only). Read only; *unconfirmed* on the unit. */
#define UIB_MODE_LIST      2u                    /* uiBrowse +0: 2 = browse list on screen */
#define UIB_ACTIVE_LIST    16u
#define UIB_CURSOR         0x68u
#define UIB_LINES          0x01e2f86cu
#define UIB_LIST_STRIDE    0x1354u
#define UIB_LINE_STRIDE    0x224u
#define UIB_ROWS           8u
#define UIB_LINE_FLAGS     3u
#define UIB_LINE_TRACK     0x08u
#define UIB_LINE_LEN       32u
#define UIB_LINE_TEXT      34u
#define UIB_LINE_TEXT_MAX  256u
/* What the player's own TAG TRACK asks of a list (IsValidBrowseTagTrack 0xebbdc, IsMemCueList 0xeb5fc) */
#define UIB_DEVICE         4u                    /* 3 = USB1, 2 = USB2, 1 = rekordbox */
#define UIB_MENU           20u                   /* 1 = its MENU is open */
/* Where BACK does nothing. UTILITY: UtilityBack 0xe1f34 leaves the list of values (getActiveList 0xeb13c == 1) and does nothing else.
 * The song list and TAG LIST: BrowseBack 0xe19ec asks IsAbleUpDirectory 0xeba84, the depth as a u16, 0 or 0xffff = there is no folder above
 * (depth 0 and 1 of the song list were *seen* on a unit). */
#define UIB_DEPTH_LIST     76u
#define UIB_DEPTH_TAGS     78u
#define UIB_MODE_TAGS      3u
#define UIB_MODE_DETAILS   4u                    /* track details, from uiBrowse's mode values */
#define UIB_MODE_UTILITY   6u
#define UIB_BACK_CODE      { { 0x000e1f38u, 0xeb00247fu }, { 0x000e1f3cu, 0xe3500001u }, { 0x000eb13cu, 0xe30f367cu }, { 0x000eb144u, 0xe5930010u }, \
                             { 0x000e19f0u, 0xeb002823u }, { 0x000eba90u, 0x01d204bcu }, { 0x000ebaa4u, 0xe1d204beu }, { 0x000ebac8u, 0x01e2f67cu } }
#define UIB_TITLE_ICON     8u                    /* u16 of line 0; not under 43 */
/* The browse server's side of the same list, with the songs' numbers: pCurState points at its state, made once at
 * start (DbCliInit) and never moved. +0 as uiBrowse +0, +4 the level; per level u32 how many rows are on the screen,
 * then the rows: +0 the song's number on its stick (what TAG TRACK tags, AddPrepare 0x16d05c), +20 the same UTF-16
 * text that goes to the screen, ended by 0. GetAllRecFromDB 0x173ee0 sets the count to 0, fills the rows and writes
 * the count last; SendLeftMenu 0x1754ec sends them. Read only; *unconfirmed* on the unit. */
#define DBS_STATE          0x0170f8a0u           /* pCurState */
#define DBS_LEVEL          4u
#define DBS_LEVELS         5u
#define DBS_ROWS(level)    ((level) * 0x14ccu + 62300u)
#define DBS_ROW_STRIDE     532u
#define DBS_ROW_TEXT       20u
#define DBS_TEXT_MAX       255u
/* the code that says so: { address, word, next word }, checked before it is trusted */
#define DBS_CODE           { 0x0016d73cu, 0xe30f38a0u, 0xe3403170u },   /* GetGuiState: movw/movt r3, #0x170f8a0         */ \
                           { 0x00173f48u, 0xe30124ccu, 0xe0216392u },   /* GetAllRecFromDB: movw r2, #0x14cc; mla by it  */ \
                           { 0x00175818u, 0xe2844cf3u, 0xe58d3020u },   /* SendLeftMenu: add r4, r4, #62208 (then #96)   */ \
                           { 0x00175870u, 0xe284c014u, 0xe2855001u },   /* add r12, r4, #20: the text                    */ \
                           { 0x00175898u, 0xe59dc078u, 0xe2844f85u }    /* add r4, r4, #532: the next row                */
/* Songs that did not load are marked "cannot be played" by the player's database until their stick goes out (DBSMain command 0x3503):
 * one table for each of 4 sticks, DBS_MARKS + 4 * stick = a DBMscStat {magic, its end (the magic again), bytes, places, next, ids, marks},
 * one byte for each song, bit 0 = the mark, bit 1 = was played. The first four are by a song's number in the library (its byte: number - 1),
 * the other four are for files from folders. A marked song is answered to the loader (GetFileAttrMusicID2 0x213d3c) without its number, and
 * the loader (0xd5e70) then asks for the next song of the list the deck had before. A load by id has no next one: the deck says LOADING for ever. */
#define DBS_MARKS          0x01e70538u           /* 0x1e703b8 + 4 * 96, checked by DBSMain_UnplaybleCheck 0x10b024: */
#define DBS_MARKS_CODE     { 0x0010b060u, 0xe59f3018u, 0xe2800060u, 0xe7930100u, 0x0010b080u, 0x01e703b8u }     /* ldr r3, =0x1e703b8; add r0, r0, #96; ldr r0, [r3, r0, lsl #2] */
#define DBS_MARK_SONGS     0xe1293879u
#define DBS_MARK_FILES     0xaef37829u
#define DBS_MARK_NO        1u                    /* cannot be played */
#define A_LOAD_BY_ID       0x00138ae4u           /* CmnFunc_CmnInfo_Local2CdjMusicDragAndDropHandler */
#define LOAD_FN_W0         0xe92d41f0u           /* its first four stock words */
#define LOAD_FN_W1         0xe1a04000u
#define LOAD_FN_W2         0xe24dd048u
#define LOAD_FN_W3         0xe1a00001u


/* ---- d40 mixer: DJM-600 style channel EQ, Beat FX on MIC / AUX, mic peak log ----
 * Addresses below: CODE, rbp 1.08, read 2026-12-01.
 * Channel EQ (EQ CURVE = EQ): MixerChannel::updateFilter 0x7920c calls the active EQ object (+168)
 * through vtable +8; for an Equalizer that is execute 0x9a458 (vtable word 0x3ceed0). execute loads
 * the MID table from literal 0x9a99c (ldr at 0x9a480 and 0x9a964), LOW = MID + 0x1400 (add at 0x9a494
 * and 0x9a978), HI from literal 0x9a9a0 (ldr at 0x9a49c and 0x9a984), at the start of every block,
 * and calls secondOrder_IIRFilter::setCoefficients (a plain 5-float copy, 0x74528) for each band at
 * every block end. So a new table pointer takes effect from the next block. Rows: 256 x {b0 b1 b2
 * a1 a2}, y = b0x + b1x1 + b2x2 - a1y1 - a2y2 (direct form I, operate 0x75190). The isolator and the
 * mic EQ have their own tables and are not touched. AUX runs no EQ (AuxChannel::update 0x76af4). */
#define EQ_LIT_MIDLOW      0x0009a99cu           /* .word EqualizerCurveMid441 (LOW follows at +0x1400) */
#define EQ_LIT_HI          0x0009a9a0u           /* .word EqualizerCurveHigh441                    */
#define EQ_TAB_HI          0x003caac0u           /* stock values of the two words                  */
#define EQ_TAB_MID         0x003cbec0u
#define EQ_TAB_LOW         0x003cd2c0u           /* = EQ_TAB_MID + EQ_LOW_OFF                      */
#define EQ_LOW_OFF         0x1400u
#define EQ_ROWS            256
#define EQ_VT_EXEC         0x003ceed0u           /* Equalizer vtable +8 = execute (identity only)  */
#define EQ_FN_EXEC         0x0009a458u
#define EQ_LD_MID1         0x0009a480u           /* ldr ip, [pc, #1300] (-> 0x9a99c)               */
#define EQ_LD_MID1_W       0xe59fc514u
#define EQ_ADD_LOW1        0x0009a494u           /* add ip, ip, #0x1400                            */
#define EQ_ADD_LOW_W       0xe28ccb05u
#define EQ_LD_HI1          0x0009a49cu           /* ldr ip, [pc, #1276] (-> 0x9a9a0)               */
#define EQ_LD_HI1_W        0xe59fc4fcu
#define EQ_LD_MID2         0x0009a964u           /* ldr ip, [pc, #48]   (-> 0x9a99c)               */
#define EQ_LD_MID2_W       0xe59fc030u
#define EQ_ADD_LOW2        0x0009a978u
#define EQ_LD_HI2          0x0009a984u           /* ldr ip, [pc, #20]   (-> 0x9a9a0)               */
#define EQ_LD_HI2_W        0xe59fc014u
#define EQ_VPTR            0x003ceec8u           /* the EQ object, as ISO_VPTR is the isolator's; both keep the knobs at ISO_VOL (HIGH, MID, LOW) */
#define EQK_CHANNEL        0x14u                 /* MixerChannel: its number, deck 1 = 0 (getId 0x7755c) */
/* A style per deck (eqtwin.c). execute reads the two literal words once a block, on either way through it (0x9a480 and 0x9a49c,
 * or 0x9a964 and 0x9a984 for one sample), and gives each row it picks to the object's three filters, HIGH, MID, LOW, by their
 * vtable +8, setCoefficients: a plain copy of the five numbers, so nothing keeps the row. The object is made once per deck, with
 * its channel, and stays (InputChannel's constructor 0x7744c); its filters are made in its constructor 0x9ace8 and belong to it
 * alone. The program holds EQ_VPTR three times and EQF_VPTR twice, in constructors and destructors, and only stores them: it
 * never compares them. One thread: execute stands in one word of the program (EQ_VT_EXEC); updateFilter 0x7920c, which calls
 * it, has one caller, MixerChannel::update; the channels follow one another in MixerEngine::update 0x53e90, called from
 * audioDeviceIOCallback 0x42504 only. */
#define EQ_FN_WORDS        337u
#define EQ_FN_SUM          0xb2eb842au           /* FNV-1a of these words, low byte first */
#define EQ_FN_SET          0x00074528u           /* secondOrder_IIRFilter::setCoefficients(float const*) */
#define EQ_SET_WORDS       28u
#define EQ_SET_SUM         0xf429e365u
#define EQ_ROW_BYTES       20u
#define EQO_FILTERS        0x1cu                 /* Equalizer: its three filters, HIGH, MID, LOW */
#define EQO_NFILTERS       3
/* The two vtables from their start: offset, type information, functions in their order. A: one of the player's; OURS: execute / setCoefficients */
#define EQ_VT              0x003ceec0u
#define EQ_VT_WORDS        14u
#define EQ_VT_LIST(A, OURS) \
    A(0), A(0x003cef14u), A(0x0009aa54u), A(0x0009ab30u), OURS, A(0x0009b094u), A(0x0006bf18u), A(0x0006bf20u), A(0x0006bf28u), \
    A(0x0009aa40u), A(0x0009b098u), A(0x0009a9a4u), A(0x0009ac14u), A(0x0009a9e4u)
#define EQF_VT             0x003c56f8u
#define EQF_VPTR           0x003c5700u
#define EQF_VT_WORDS       12u
#define EQF_VT_LIST(A, OURS) \
    A(0), A(0x003c5748u), A(0x0007504cu), A(0x00075104u), OURS, A(0x00074490u), A(0x000747a0u), A(0x00074cb8u), A(0x00075190u), \
    A(0x00075158u), A(0x000745d8u), A(0x00075120u)
#define IC_EQ              176u                  /* InputChannel: its Equalizer, active or not */
/* Beat FX channel: ui::MasterInnards::onEv_BeatEffectCh(SW_BFX_CH) 0x2bf57c (vtable slot 12) accepts
 * 1, 5, 0 and returns for anything else (0x2bf57c...0x2bf5a0); accepted values go to
 * DjEngineIF::setBeatEffectSelectChannel (0x2bf5d4) and are stored at MasterInnards +64. It is the
 * only caller of setBeatEffectSelectChannel in rbp. MixerEngine::MixerEngine gives the MicChannel
 * select id 2 (0x54094 / 0x540ac) and the AuxChannel 6 (0x54138); each update runs
 * operateBeatEffect on its own buffer when getBeatEffectSelectChannel() equals its id (mic 0x78944,
 * aux 0x76c3c). Which switch position sends 0 / 1 / 5: *unconfirmed* (logged). */
#define MSI_SLOT_BFXCH     (MSI_VPTR + 12 * 4)   /* ui::MasterInnards::onEv_BeatEffectCh           */
#define MSI_ORIG_BFXCH     0x002bf57cu
#define MSI_BFXCH          64u                   /* MasterInnards: last accepted SW_BFX_CH         */
#define A_DJ_SETBFXSEL     0x0004a5e8u           /* DjEngineIF::setBeatEffectSelectChannel(sel)    */
#define BFXSEL_W2          0xe59f4090u           /*   ldr r4, [pc, #144] */
#define BFXSEL_W3          0xe5940000u           /*   ldr r0, [r4]       */
#define A_DJ_GETBFXSEL     0x0004a698u           /* DjEngineIF::getBeatEffectSelectChannel() const */
#define GETBFXSEL_W2       0xe5940000u           /*   ldr r0, [r4]       */
#define GETBFXSEL_W3       0xe3500000u           /*   cmp r0, #0         */
#define BFXSEL_MIC         2                     /* MicChannel select id (CODE)                    */
#define BFXSEL_AUX         6                     /* AuxChannel select id (CODE)                    */
#define DJ_CH_MIC          2                     /* EnMixerChannel of the mic (MicChannel ctor r1 = 2, CODE) */
/* Mic EQ: MicChannel::update 0x78818 runs +412's vtable +28 on buffer +28 (0x788c4, object
 * *unconfirmed*), then the TwoBandEqualizer (+168) execute(+28 -> +32) (0x788e0), then
 * MicTalkOver::operate. TwoBandEqualizer vtable 0x3d24a8, execute at +8+8. */
#define TBEQ_VPTR          0x003d24b0u           /* vtable 0x3d24a8 + 8                            */
#define TBEQ_SLOT_EXEC     0x003d24b8u
#define TBEQ_ORIG_EXEC     0x0009be20u

/* ---- d41: ISOLATOR to +12 dB (EQ CURVE = ISOLATOR), with eqcurve = djm600 (CODE, read 2026-12-01) ----
 * InputChannel ctor 0x77424-0x77450: every input except the mic (+20 id == 2) gets an Isolator
 * (new 0x70, ctor 0x9b5d0) at +172 and an Equalizer at +176; +168 = the active one (boot: Isolator).
 * Isolator ctor: vptr 0x3cf770 at +0 and +96 = vptr + 0x30 = IsolatorGainCurve 0x3cf7a0 (0x9b5f4,
 * 0x9b5f8). No other Isolator method writes +96 (initialize, assignReset, initResources,
 * changeBufferSize, read 2026-12-01). Readers: volumeConvert 0x9b3b0 (vtable +0x2c; ldr ip, [r0,
 * #0x60] at 0x9b3bc) turns the knob value (0..1, round(v * 255)) into the band's gain target
 * through +96; convertVolumeToGain 0x9ba9c (ldr r3, [r0, #0x60] at 0x9baa8). execute 0x9b148 only
 * ramps toward the target (no clamp). InputChannel::changeEqualizerMode 0x784fc swaps +168 between
 * +172 / +176 (no new object) and calls volumeConvert for the three bands, so a UTILITY EQ CURVE
 * change re-reads +96. changeEqualizerMode is called from MixerChannel::updateFilter (0x7960c), on
 * the audio path. Stock table: 0.0 at step 0, exactly 1.0 at steps 124-131, rising to 1.9952623
 * (+6.0 dB) at 254-255. +16 / +20 / +24 = the knob values of bands 0 / 1 / 2 (changeEqualizerMode
 * stores them there and passes the same band index to volumeConvert, 0x785d8-0x78618). */
#define IC_EQ_ACTIVE       168u                  /* InputChannel: the active EQ object             */
#define IC_ISO             172u                  /* InputChannel: its Isolator                     */
#define ISO_VPTR           0x003cf770u           /* vtable for mixerengine::Isolator (0x3cf768) + 8 */
#define ISO_GAINTAB        96u                   /* Isolator: float[256] gain table pointer        */
#define ISO_VOL            16u                   /* Isolator: knob values 0..1 of bands 0-2        */
#define ISO_SLOT_VOLCONV   0x003cf79cu           /* vtable +0x2c = volumeConvert(band, float)      */
#define ISO_FN_VOLCONV     0x0009b3b0u
#define ISO_VOLCONV_LD     0x0009b3bcu           /*   ldr ip, [r0, #0x60]                          */
#define ISO_VOLCONV_LD_W   0xe590c060u
#define ISO_CVG_LD         0x0009baa8u           /* convertVolumeToGain: ldr r3, [r0, #0x60]       */
#define ISO_CVG_LD_W       0xe5903060u
#define ISO_TAB_STOCK      0x003cf7a0u           /* IsolatorGainCurve                              */
#define ISO_ROWS           256
#define ISO_UNITY_FIRST    124                   /* steps 124..131 exactly 1.0f                    */
#define ISO_UNITY_LAST     131
#define ISO_TOP_W          0x3fff64c1u           /* steps 254 and 255: 1.9952623f (+6.0 dB)        */

/* ---- d42: pmwatch, read-only standby diagnostic (src/mods/pmwatch; read 2026-12-02, CODE) ----
 * Screen saver: ui::IUiObjManager::getScreenSaverManager 0x28d2fc returns *(*(0x1872d70 + 0x110)
 * + 0x78) (same first two words as getPowerManager). The object's vptr is ui::ScreenSaverManager's
 * (vtable 0x478e78 + 8). uif::IScreenSaverManager: permitters array +0x50, count +0x58
 * (regPermitter 0x242b5c), cached answer byte +0x5c, its UiTimer at +0x30 (UiTimer: +8 start time
 * low word from juce::Time::currentTimeMillis, +16 period; regTimer 0x24718c sets both,
 * stopTimerInternal 0x24757c zeroes the period). notifyPermissionChanged 0x242c24 calls every
 * permitter's isScreenSaverPermitted(bool&) (vtable +8): any "no" stops the timer; all "yes" starts it
 * if stopped, with 300,000 ms, or 6,000,000 ms when any permitter set its bool. onKey 0x2430bc
 * on key ops 0 (press), 4 (rotate) and 5 (analog), id 0x8001 skipped: if the timer is stopped it
 * first calls its own vtable +8 (notifyScreenSaverMode(false)); then, with the setting on and the
 * cached answer yes, it (re)starts the timer (its period, or 300,000 ms if stopped). Auto standby:
 * uif::IPowerManager (vptr ui::PowerManager 0x478ea8 + 8): permitters +0x68, count +0x70, capacity
 * +0x6c, isAutoStandbyPermitted 0x241d9c (all must say yes); its UiTimer at +0x48 (start +0x50,
 * period +0x58); onKey 0x24318c returns at once while byte +0x8c is set, else restarts the timer
 * only while it runs (period > 0), on ops other than 0 (op 5 only with key +20 set), then hands
 * the key to the screen saver's onKey. regPermitter stores the new count before the element and
 * frees the old array on a grow (runtime adds: demo mode and test mode add an Illuminator). The permitter
 * functions below are pure reads (each read 2026-12-02); IScreenSaverManager::isScreenSaverPermitted
 * 0x242fec is NOT used (it writes +0x5c). */
#define A_SSM_GET          0x0028d2fcu           /* ui::IUiObjManager::getScreenSaverManager()     */
#define SSM_VPTR           0x00478e80u
#define PM_VPTR            0x00478eb0u
#define SSM_PERM           0x50u
#define SSM_NPERM          0x58u
#define SSM_CAP            0x54u                 /* array capacity (regPermitter grows it with realloc) */
#define SSM_CACHED         0x5cu
#define SSM_T_START        0x38u                 /* +0x30 UiTimer: +8 */
#define SSM_T_PERIOD       0x40u                 /* +0x30 UiTimer: +16; > 0 = running */
#define PM_PERM            0x68u
#define PM_NPERM           0x70u
#define PM_CAP             0x6cu
#define PM_T_START         0x50u                 /* +0x48 UiTimer: +8 */
#define PM_T_PERIOD        0x58u
/* When a UiTimer is over (CODE, read 2026-12-24): uif::MsgManager::checkTimer 0x246f00 goes through all of them and asks, for each one and
 * every time anew, start (+8) + period (+16) - now, the low words alone; nothing else is worked out from the start. "now" is juce's
 * currentTimeMillis: a millisecond counter and the wall clock of its first call. A static function, called from any thread. */
#define A_JUCE_NOW         0x003280ecu           /* int64_t juce::Time::currentTimeMillis() */
#define JUCE_NOW_W0        0xe92d4070u
#define JUCE_NOW_W1        0xe24dd010u
/* What the screen saver does (CODE, read 2026-12-26). It is no picture: IScreenSaverManager::timerCallback 0x241b40 stops the timer, asks
 * the setting SCREEN SAVER and calls the object's own setScreenSaver(true) (vtable +8), which sets the light of the screen to a step just
 * under brightness 1 (ChangeLCDBrightness 0xfb2d4 with 6). It never goes off, and what is drawn goes on. offScreenSaver 0x242ad4 does
 * nothing while the timer runs; else it sets the light back and, with the setting on and the cached answer yes, starts the 5 minutes.
 * Both belong to the message thread. ChangeLCDBrightness(0) is NOT for us: on one of the two kinds of screen it takes a line away that
 * the way back never sets again. */
#define SSM_TIMER          0x30u                 /* the UiTimer in it */
#define SSM_SLOT_SET       8u                    /* vtable: setScreenSaver(bool) */
#define A_SSM_SET          0x002da7ccu           /* ui::ScreenSaverManager::setScreenSaver(bool) */
#define A_SSM_OFF          0x00242ad4u           /* uif::IScreenSaverManager::offScreenSaver() */
#define A_UT_STOP          0x0024757cu           /* uif::UiTimer::stopTimerInternal() */
#define SSM_CODE \
    { 0x002da7ccu, 0xe92d40f8u }, { 0x002da7d0u, 0xe1a05001u }, { 0x002da7d4u, 0xe59f4090u }, { 0x00242ad4u, 0xe5903040u }, \
    { 0x00242ad8u, 0xe92d4010u }, { 0x00242adcu, 0xe3530000u }, { 0x0024757cu, 0xe59f3030u }, { 0x00247580u, 0xe92d4010u }, \
    { 0x00247584u, 0xe1a04000u }, { 0x00478e88u, 0x002da7ccu }
/* The light alone (CODE): ChangeLCDBrightness(1 .. 5) sets it and keeps the number as the one the way back from the dimming goes to; the
 * setting, which is the one that is saved, stays (SetUtilityLcdBrightness calls both). UiGetUtilLcdBrightness: that setting, 1 .. 5. */
#define A_LIGHT            0x000fb2d4u           /* Pub_GuiCom_ChangeLCDBrightness */
#define A_LIGHT_SET        0x000e01bcu           /* UiGetUtilLcdBrightness */
#define LIGHT_CODE \
    { 0x000fb2d4u, 0xe92d40f8u }, { 0x000fb2d8u, 0xe1a04000u }, { 0x000fb2dcu, 0xe3500007u }, { 0x000fb2e0u, 0x979ff100u }, \
    { 0x000fb2ecu, 0x000fb368u }, { 0x000fb2fcu, 0x000fb368u }, { 0x000fb368u, 0xe1a05000u }, { 0x000fb36cu, 0xe2406001u }, \
    { 0x000e01bcu, 0xe59f3018u }, { 0x000e01c0u, 0xe5930000u }, { 0x000e01dcu, 0x0187266cu }
/* uif::IPowerManager::notifyPermissionChanged (CODE): asks all permitters; with a no it stops the 20 minutes, else it starts them if they
 * do not run and the setting wants them. The player calls it itself whenever a deck, the level lights or a stick changes. It is needed
 * once more after POWER MANAGEMENT is set to 20 MIN: ui::Settings::onUpdated (0x299458) hands on a time below zero then, which STOPS the
 * timer, and it stays so until one of those changes. */
/* Over (CODE, read 2026-12-27): timerCallback 0x243774 -> prepareToStandy 0x2425c0 sets +0x8c, from then on onKey returns at once: no key stops it
 * any more. The sticks are let go and the decks unloaded (UsbStorageManager::goStandbyMode 0x297638), and 1.5 s later goStandby 0x2da7bc sets
 * the byte +0x50 of the PanelComController, which its timer sends to the panel's own chip. That one cuts the power: the next button is a cold
 * start and all that lives in RAM is gone, ExtendRR too (seen on a player). So the time begins anew before it is over (src/mods/sleep). */
#define A_PM_NOTIFY        0x00241df8u
#define PMN_W0             0xe92d4038u
#define PMN_W1             0xe1a05000u
/* permitter calls (vtable +8): non-virtual thunk (sub r0, r0, #adj; b func) and the function */
#define PW_THUNK_W1        0xeaffffffu           /* b <next word> */
#define SS_PLAYER_THK      0x002696bcu           /* ui::Player::isScreenSaverPermitted(bool&), adj 0xc8 */
#define SS_PLAYER_THK_W0   0xe24000c8u
#define SS_PLAYER_FN       0x002696c4u
#define SS_PLAYER_W0       0xe92d40f8u
#define SS_PLAYER_W1       0xe2805f73u
#define SS_MIXER_THK       0x00247930u           /* ui::Mixer, adj 0x80: returns byte +0x138 */
#define SS_MIXER_THK_W0    0xe2400080u
#define SS_MIXER_FN        0x00247938u
#define SS_MIXER_W0        0xe5d00138u
#define SS_MIXER_W1        0xe12fff1eu
#define SS_PCC_THK         0x002627ecu           /* ui::PcController, adj 0x4c: no if +0x70, else !+0x71 */
#define SS_PCC_THK_W0      0xe240004cu
#define SS_PCC_FN          0x002627f4u
#define SS_PCC_W0          0xe5d03070u
#define SS_PCC_W1          0xe3530000u
#define SS_TEST_THK        0x002813a8u           /* ui::TestMode, adj 0x6c: always no */
#define SS_TEST_THK_W0     0xe240006cu
#define SS_TEST_FN         0x002813b0u
#define SS_TEST_W0         0xe3a00000u
#define SS_TEST_W1         0xe5c10000u
#define AS_PLAYER_THK      0x0026973cu           /* ui::Player::isAutoStandbyPermitted, adj 0xc0 */
#define AS_PLAYER_THK_W0   0xe24000c0u
#define AS_PLAYER_FN       0x00269744u
#define AS_PLAYER_W0       0xe92d4010u
#define AS_PLAYER_W1       0xe1a04000u
#define AS_MIXER_THK       0x00247914u           /* ui::Mixer, adj 0x78: no if +0xc0 bit 1, else +0x138 */
#define AS_MIXER_THK_W0    0xe2400078u
#define AS_MIXER_FN        0x0024791cu
#define AS_MIXER_W0        0xe5d030c0u
#define AS_MIXER_W1        0xe3130002u
#define AS_WIFI_THK        0x0023d404u           /* ui::Wifi, adj 0x40 */
#define AS_WIFI_THK_W0     0xe2400040u
#define AS_WIFI_FN         0x0023d40cu
#define AS_WIFI_W0         0xe5903078u
#define AS_WIFI_W1         0xe3530000u
#define AS_USB_THK         0x00293688u           /* ui::UsbStorageManager, adj 0x4c: yes if +0x88 == 0 */
#define AS_USB_THK_W0      0xe240004cu
#define AS_USB_FN          0x00293690u
#define AS_USB_W0          0xe5900088u
#define AS_USB_W1          0xe2700001u
#define AS_PCC_THK         0x002627d8u           /* ui::PcController, adj 0x44: !+0x69 */
#define AS_PCC_THK_W0      0xe2400044u
#define AS_PCC_ADJ         0x44u
#define AS_PCC_ON          0x68u                 /* the word with that byte: +0x69 is its second */
#define AS_PCC_FN          0x002627e0u
#define AS_PCC_W0          0xe5d00069u
#define AS_PCC_W1          0xe2200001u
#define AS_TEST_THK        0x00281398u           /* ui::TestMode, adj 0x64: always no */
#define AS_TEST_THK_W0     0xe2400064u
#define AS_TEST_FN         0x002813a0u
#define AS_TEST_W0         0xe3a00000u
#define AS_TEST_W1         0xe12fff1eu
#define AS_ILLUM_THK       0x002edf38u           /* uif::Illuminator, adj 0x8c: always no */
#define AS_ILLUM_THK_W0    0xe240008cu
#define AS_ILLUM_FN        0x002edf40u
#define AS_ILLUM_W0        0xe3a00000u
#define AS_ILLUM_W1        0xe12fff1eu
/* ui::Player: the permitters ask a tPlayerStatEx at +0x1cc for its mode (vtable +8 =
 * getMode 0x2717ec: 1 if byte +0x265 bit 3, else word +4). Modes 1 / 5 / 6 -> no; mode 2 -> yes
 * only with bit 5 of Player byte +0x1fa; other -> yes. The bool = mode > 1. What the modes and
 * bit 5 mean: *unconfirmed*. ui::Mixer: +0x138 = 1 when the four level-LED values are all 0
 * (checkLedStat 0x248920-0x248960, which then notifies both managers); +0xc0 bit 1 blocks auto
 * standby (meaning *unconfirmed*). */
#define PL_STAT            0x1ccu
#define PL_STAT_GETMODE    0x002717ecu
#define PL_STAT_GM_W0      0xe5d03265u
#define PL_STAT_GM_W1      0xe3130008u
#define PL_STAT_FLAGS      0x265u
#define PL_STAT_MODE       4u
#define PL_MODE_JOG        6                     /* the deck stands, jog mode CDJ (VINYL off): "jog sampling" (CODE; not seen on a unit) */
#define PL_SS_BITS         0x1fau
#define MX_SS_OK           0x138u
#define MX_AS_FLAGS        0xc0u

/* ---- faders and channel EQ knobs, read only (CODE, 2026-12-23) ----
 * MixerEngine (A_ME_SINGLETON): InputChannel* vector at +0 / +4, MasterOutChannel* at +0x18. A deck's channel has
 * MIXCH_VPTR and its number (deck 1 = 0) at +0x14: getChannelFader 0x526f0, getId 0x7755c. In it: channel fader
 * 0..1 at +0x124; cross fader side at +0x150 (1, 2; else not assigned) and gain table at +0x15c, 1024 u16 of
 * 32767ths, side 2 reads it backwards (convertCrossFaderValueToGain 0x78460); the active EQ object at IC_EQ_ACTIVE, its
 * knobs 0..1 at +0x10: high, mid, low (getEqualizerVolume 0x77598; the order from Equalizer::execute, which gives
 * the first the High table and the last the Low one). Cross fader 0..1: MasterOutChannel +0x64. */
#define ME_MASTER          0x18u
#define MO_XFADER          0x64u
#define IC_NUMBER          0x14u
#define IC_FADER           0x124u
#define IC_XF_SIDE         0x150u
#define IC_XF_TABLE        0x15cu
#define EQO_KNOBS          0x10u
#define MIX_CODE \
    { 0x5274cu, 0xe5930124u, 0xe8bd80f8u }, { 0x77598u, 0xe59030a8u, 0xe0833101u }, { 0x775a0u, 0xe5930010u, 0xe12fff1eu }, \
    { 0x52834u, 0xe5900018u, 0xe3500000u }, { 0x558dcu, 0xe5900064u, 0xe12fff1eu }, { 0x78458u, 0xe5900150u, 0xe12fff1eu }, \
    { 0x7755cu, 0xe5900014u, 0xe12fff1eu }
/* ---- tempo: custom tempo ranges (src/mods/tempo) ---- CODE unless marked
 * playengine::Tempo::STEP_TBL_: four rows {int range in %, int step in 0.01 %, double 1 / step}, picked
 * by the row index at Tempo +8. tempo = trunc(slider * range * (1 / step) * 100) * step, held between
 * -10000 and 10000. Only the four Tempo functions below read numbers from it, each through one ldr of
 * its own literal word (two debug-text functions use the names behind the rows, +0x50: left alone).
 * updateRange counts 0 1 2 3 0; setRange and the takeover after SYNC compare row indexes, so a higher
 * row must be a wider range.
 * BpmSync::compareBpm(int const& i, bool const& which, double const& master): -1 a BPM is unknown;
 * 4 / 3 / 2 / 1 = the master is within 6 / 10 / 16 / 100 % of the track (numbers built in); 0 = none.
 * Track BPM: *(this +0x34) = QuantizedBpm: count +0x18, uint16 pairs +0x20, [i][which]. The table at
 * TR_LIMIT_TBL turns the result into the lowest row the deck may use (0..3 -> 3 3 2 1, 4 -> 0).
 * StatWatcher::getPlayTempoRange(deck 0 / 1): the range as 6, 10, 16, 100 from the player record
 * (+0x21), used only by SetPlayInfo for the picture beside the tempo: 6, 10, 16, 100 have one, any
 * other number hides it. 100 also switches the tempo text to one decimal.
 * Left alone: the UI's row names 6, 10, 16, 100 at 0x471470. They go into the saved settings, and
 * loading turns any other number into WIDE.
 * For later: the TEMPO RANGE key is id 0x4107, channel 1 / 2, op 0 = press (the player acts on it). */
#define TR_STEP_TBL        0x003c9f00u
#define TR_LIT_SLIDER      0x0008f340u           /* Tempo::setSliderPosition(float) */
#define TR_LIT_RANGE       0x0008f448u           /* Tempo::setRange(EnRange)        */
#define TR_LIT_NEXT        0x0008f5b0u           /* Tempo::updateRange()            */
#define TR_LIT_CTRL        0x0008f860u           /* Tempo::setCtrlState(EnCtrl)     */
#define TR_TABLE_WORDS     { 0x3c9f00, 6 },   { 0x3c9f04, 2 },  { 0x3c9f08, 0 },           { 0x3c9f0c, 0x3fe00000u }, \
                           { 0x3c9f10, 10 },  { 0x3c9f14, 5 },  { 0x3c9f18, 0x9999999au }, { 0x3c9f1c, 0x3fc99999u }, \
                           { 0x3c9f20, 16 },  { 0x3c9f24, 5 },  { 0x3c9f28, 0x9999999au }, { 0x3c9f2c, 0x3fc99999u }, \
                           { 0x3c9f30, 100 }, { 0x3c9f34, 50 }, { 0x3c9f38, 0x47ae147bu }, { 0x3c9f3c, 0x3f947ae1u }
/* the four ldr that read the literals */
#define TR_CODE_WORDS      { 0x8f240, 0xe59f10f8u }, { 0x8f364, 0xe59f20dcu }, { 0x8f494, 0xe59f4114u }, { 0x8f73c, 0xe59f311cu }
#define TR_LIMIT_TBL       0x003c32b8u
#define TR_LIMIT_WORDS     { 0x3c32b8, 3 }, { 0x3c32bc, 3 }, { 0x3c32c0, 2 }, { 0x3c32c4, 1 }
#define TR_CMP_BPM         0x0006077cu           /* playengine::BpmSync::compareBpm */
#define TR_CMP_BPM_W0      0xedd30b00u           /* vldr d16, [r3] */
#define TR_CMP_BPM_W1      0xeef50bc0u           /* vcmpe.f64 d16, #0 */
#define TR_CMP_WORDS       { 0x60790, 0xe5902034u }, { 0x607a8, 0xe5921018u }, { 0x607b4, 0xe5922020u }   /* the three offsets */
#define BS_QBPM            0x34u
#define QB_COUNT           0x18u
#define QB_BPM             0x20u
#define TR_UI_RANGE        0x00236a30u           /* ui::StatWatcher::getPlayTempoRange(ENUM_DECK) */
#define TR_UI_RANGE_W0     0xe590300cu           /* ldr r3, [r0, #12] */
#define TR_UI_RANGE_W1     0xe3530000u           /* cmp r3, #0 */
/* DjEngineIF, ch 0 / 1 = deck 1 / 2. Guard words 2-3: DJ_GET_W2 / W3, setTempoRange DJ_SET_W2 / W3.
 * setTempoRange works the tempo out anew also when the row stays the same, then sets the speed. */
#define A_DJ_GETRANGE      0x00044198u           /* getTempoRange(ch) const -> row 0..3   */
#define A_DJ_SETRANGE      0x000440e0u           /* setTempoRange(ch, row)                */
#define A_DJ_TEMPOFREE     0x00044248u           /* isTempoCtrlAvailable(ch) const: the slider sets the tempo, or no SYNC tempo is set */
/* ---- practice: the BPM and tempo numbers on the PLAY screen (CODE, not seen on a unit) ----
 * SetPlayInfo 0xf7e50 fills buf_PlayGroup (0x16be1a4 + deck * 188) for the deck panels, SetBeatFxInfo
 * 0xf97c8 the Beat FX panel. The player's own "none": BPM -1 switches the digits and the point off, tempo
 * 0xffff in the SYNC form (UiGetPlayTempoBpm not -1) switches the tempo digits off
 * (ui_CTRL_COUNTER_CounterInfoUpdate 0x227358), Beat FX BPM -1 as well (ui_PLAYMODE_Set 0x1f67e4). These
 * five calls decide it. Each is `bl` callee; xrr_call_hook_plain checks that. */
#define UI_TEMPOBPM_FN     0x000defa0u           /* UiGetPlayTempoBpm(deck): BPM x100 while synced, -1 else */
#define UI_TEMPOBPM_SITE1  0x000f812cu           /* the tempo field's form */
#define UI_TEMPOBPM_SITE2  0x000f83d0u           /* its value */
#define UI_BPMVALID_FN     0x00136bf0u           /* CmnFunc_CmnInfo_BpmValidCheckFull(deck): 0xffff = no BPM */
#define UI_BPMVALID_SITE1  0x000f83e0u           /* tempo */
#define UI_BPMVALID_SITE2  0x000f8420u           /* BPM */
#define UI_BFXBPM_FN       0x000dfae8u           /* UiGetMixBeatFxBpm10(): BPM x10, -1 = none */
#define UI_BFXBPM_SITE     0x000f9898u
#define UI_NO_BPM          0xffff
/* ---- the recorder, read only (CODE, 2026-12-23) ----
 * WavWriter: MixerEngine (A_ME_SINGLETON) +0x18 MasterOutChannel, +0x6c. +0xb4 byte: records (getRecordingStatus
 * 0x53270); cleared by eventRecExit 0x57f54 once the file is synced, closed and renamed. +0xa4: that final name,
 * a juce::String (pointer to 4-byte characters), set when the file is begun (fixNextFileName 0x58488); a track mark or
 * 3 hours ends the file and begins the next one (fileRenew 0x58960). +0xa8: the name while it records. */
#define MO_WAVWRITER       0x6cu
#define WAVW_VPTR          0x003c2e88u
#define WAVW_NAME          0xa4u
#define WAVW_ON  0xb4u
#define REC_CODE \
    { 0x53270u, 0xe5900018u, 0xe3500000u }, { 0x53278u, 0x1590306cu, 0x15d300b4u }, { 0x57f84u, 0xe28400a8u, 0xe28450a4u }, \
    { 0x57fc4u, 0xe3a03002u, 0xe5c450b4u }
/* ---- launch on the bar (src/mods/launch; CODE, not seen on a unit) ----
 * PLAY (key 0x4101) ends in PlayerInnards::onKey_PlayPause 0x27789c, which never looks at SHIFT. For a deck that stands
 * still it calls DjEngineIF::play(deck, false, true, false, !innards[+0x99]) on the engine at innards + PI_DJ. */
#define RRP_KEY_PLAY       0x4101u
#define RRP_KEY_CUE        0x4102u
#define A_DJ_PLAY          0x00043600u           /* play(deck, bool, bool, bool, bool) */
#define PI_PLAY_FLAG       0x99u
#define LAUNCH_WORDS { \
    { 0x002778a4u, 0xe5d1400bu }, \
    { 0x002778acu, 0xe5d06026u }, \
    { 0x002778b4u, 0xe5d05099u }, \
    { 0x002778ccu, 0xe5970030u }, \
    { 0x002778d4u, 0xe2255001u }, \
    { 0x00277920u, 0xe1a0200cu }, \
    { 0x00277924u, 0xe3a03001u }, \
    { 0x00277928u, 0xe58dc000u }, \
    { 0x0027792cu, 0xe58d5004u }, \
    { 0x00277930u, 0xebf72f32u }, \
    { 0x00043600u, 0xe92d4ff0u }, \
    { 0x00043604u, 0xe24dd004u }, \
    { 0x0004360cu, 0xe1a05001u }, \
    { 0x00043610u, 0xe1a04002u }, \
    { 0x00043614u, 0xe1a06003u }, \
    { 0x0005974cu, 0xe590c00cu }, \
    { 0x00059750u, 0xe5900010u } }
/* ---- RR Radio (src/mods/radio; CODE, not seen on a unit) ----
 * It starts a deck as above. The same key on a deck that plays: isPlaying 0x439e0, then DjEngineIF::pause(deck, true,
 * true, false), called at 0x27794c. TRACK SEARCH, SEARCH, CALL, LOOP and REV: the ids of the keys, unconfirmed. */
#define RRP_KEY_LOOPIN     0x410du           /* LOOP IN, LOOP OUT, RELOOP */
#define RRP_KEY_RELOOP     0x410fu
#define RRP_KEY_REV        0x4110u
#define RRP_KEY_SEARCHB    0x4120u           /* 0x4117 .. 0x411e the pads, 0x411f and 0x4120 SEARCH */
#define RRP_KEY_TRACKNEXT  0x4211u
#define RRP_KEY_TRACKBACK  0x4212u
#define RRP_KEY_CALLF      0x4322u
#define RRP_KEY_CALLB      0x4323u
#define A_DJ_PAUSE         0x000437a0u           /* pause(deck, bool, bool, bool) */
#define RADIO_WORDS { \
    { 0x002778dcu, 0xe1a01006u }, \
    { 0x002778e0u, 0xebf7303eu }, \
    { 0x0027793cu, 0xe3a02001u }, \
    { 0x00277940u, 0xe1a01006u }, \
    { 0x00277944u, 0xe1a03002u }, \
    { 0x00277948u, 0xe58dc000u }, \
    { 0x0027794cu, 0xebf72f93u }, \
    { 0x000437a0u, 0xe92d47f0u }, \
    { 0x000437a4u, 0xe1a05001u }, \
    { 0x000437acu, 0xe1a04002u }, \
    { 0x000437b0u, 0xe1a06003u }, \
    { 0x000437b4u, 0xe5dd8020u }, \
    { 0x000439e0u, 0xe92d40f8u }, \
    { 0x000439e4u, 0xe1a05001u } }
/* ---- tempo glide (src/mods/glide; CODE, not seen on a unit) ----
 * MASTER TEMPO (key 0x4108) never looks at SHIFT. The slider (key 0x4109, op 5, a float -1..1 at key +0x10) ends in
 * DjEngineIF::setTempoSlider: tempo = value x range, cut to the range's step (TR_STEP_TBL, or the table the four TR_LIT
 * words name). After SYNC the player keeps the tempo until the slider says the same BPM: then it is the slider's. */
#define RRP_KEY_MASTER_TEMPO 0x4108u
#define RRP_KEY_TEMPO      0x4109u
/* The key itself (CODE, not seen on a unit): PlayerInnards::onKey_MasterTempo 0x277dfc asks DjEngineIF::isMasterTempo and hands the
 * opposite to setMasterTempo(deck, bool) on the engine at innards + PI_DJ. tests/songs.c calls it as the key does. */
#define A_DJ_SETMASTER     0x000442f8u
#define MASTER_WORDS { \
    { 0x00277e3cu, 0xe1a02005u }, \
    { 0x00277e40u, 0xebf7312cu }, \
    { 0x000442f8u, 0xe92d41f0u }, \
    { 0x000442fcu, 0xe1a05001u }, \
    { 0x00044304u, 0xe1a04002u } }
#define A_DJ_SETSLIDER     0x00043ec8u           /* setTempoSlider(deck, float) */
#define A_DJ_GETSLIDER     0x00043f80u           /* getTempoSlider(deck) const -> float */
/* setSyncOn(deck, bool): what the SYNC key calls, with the opposite of A_PE_ISSYNC. Off, the tempo it held stays until the slider says the same
 * BPM or passes it. The words: its own first two, and what the key hands over (r1 = deck, r2 = on; bl to it) */
#define A_DJ_SETSYNC       0x00048c9cu
#define SYNC_WORDS \
    { 0x00048c9cu, 0xe92d41f0u }, \
    { 0x00048ca0u, 0xe1a05001u }, \
    { 0x00048ca8u, 0xe1a04002u }, \
    { 0x002780c4u, 0xe1a02005u }, \
    { 0x002780c8u, 0xebf742f3u }
#define GLIDE_WORDS { \
    { 0x0027aba8u, 0xe5d1300bu }, \
    { 0x0027abacu, 0xe313000fu }, \
    { 0x0027abd0u, 0xe1a01005u }, \
    { 0x0027abe4u, 0xebf725c3u }, \
    { 0x00277c6cu, 0xe5d1300bu }, \
    { 0x00277c88u, 0xe5913010u }, \
    { 0x00277c9cu, 0xe5843044u }, \
    { 0x00277cb8u, 0xebf73082u }, \
    { 0x00043ed0u, 0xe59f6098u }, \
    { 0x00043ed4u, 0xe1a04002u }, \
    { 0x00043f88u, 0xe59f4090u }, \
    { 0x00043f8cu, 0xe5940000u }, \
    { 0x00059d28u, 0xe92d4008u }, \
    { 0x00059d2cu, 0xe590300cu }, \
    { 0x00059d4cu, 0xe1a01002u }, \
    { 0x00059d50u, 0xeb008a88u }, \
    { 0x0007c778u, 0xe92d4010u }, \
    { 0x0007c780u, 0xe5900e94u }, \
    { 0x0007c784u, 0xeb004a9fu }, \
    { 0x0008f208u, 0xeeb77a00u }, \
    { 0x0008f22cu, 0xe5801004u }, \
    { 0x0008f238u, 0xe5903008u }, \
    { 0x0008f23cu, 0xe5d04025u } }
/* ---- the pad light show (src/mods/padlights; CODE, not seen on a unit) ----
 * checkLedStat (UIP_SLOT_LED) fills a LedStat every round; SubMiconTx::setFullColorLed 0x25c8e8 sends a pad's red, green
 * and blue (record +40..42) and its state (+16) to the panel. The player itself only ever asks for ff ff ff there: whether
 * the RR's pads show another colour is *unconfirmed*.
 * CODE, what it makes of a colour: three values of 0..33 (white = 21, 30, 33). Equal red, green and blue, however dark, is
 * always full white. The player's own dim (state 1, 0x25cc50) is a fifth of that: 4, 6, 6, which 0x222427 gives as well. */
#define PADL_WORDS { \
    { 0x0026e628u, 0xe1a05001u }, \
    { 0x0026e638u, 0xe5d42026u }, \
    { 0x0026e650u, 0xe1a00005u }, \
    { 0x002694c0u, 0xe92d47f0u }, \
    { 0x0025c8e8u, 0xe92d4ff0u }, \
    { 0x0025c944u, 0x01a05007u }, \
    { 0x0025c950u, 0x15d76028u }, \
    { 0x0025c954u, 0x15d75029u }, \
    { 0x0025c990u, 0xe5920010u } }

/* ---- autoplay: UTILITY > AUTO PLAY MODE (src/mods/autoplay) ----
 * CODE, rbp 1.08, read 2026-12-23. The setting is entry 105 of ui::Settings (value 144 off, 145 on; no
 * entry = off). The player's menu reads it with UiGetUtilAutoPlayMode 0xdff10 and changes it with
 * UiSetUtilAutoPlayMode(0 / 1) 0xdff34 -> StatWatcher::setUtilAutoPlayMode 0x239d50 -> Settings::onUpdated
 * 0x299148, which starts the player's own save timer (20 ms, timerCallback 0x298848 ->
 * FlashWriter::writeReq). ON also switches AUTO CUE off on both decks (PlayerSkeleton::setAutoPlayMode
 * 0x244ebc -> PlayerInnards::onEv_AutoPlayMode 0x275b70); OFF does not bring it back. The save timer's
 * list has no lock (MsgManager::regTimer 0x24718c), so we call the setter on the message thread.
 * End of a song: ui::Player::checkLedStat -> onEndOfTrack 0x26cd20 asks isAutoPlayOn_ and then, once per
 * end, DbProxy::reqLoadNext 0x2b3b6c, whose only call of db::DbIF::request_NextTrackChange(deck) 0x1012a0
 * is at 0x2b3ba0. That takes the playing song's track number + 1 in the list it was loaded from; 0 or the last = no
 * next song. A load by id has no list: HW, its record says track 1 at + 16, list kind 50 at + 20, 0 songs at + 24 (decks.h
 * rrp_rec_byid; the code alone looked like track 0, and until test11 we took a 1 for the player's own list).
 * Return 0 = coming: Player +0x91 is set and PlayerSkeleton::onKey 0x245d14 keeps the deck's keys from the
 * player until the load arrives or notifyLoadNextResult(false); else = none: END, keys as usual. A load
 * that arrives while the deck stands at its end in play starts by itself when AUTO CUE is off
 * (PlayerInnards::onEv_Load 0x275738: getPlayPause -> +0x3c -> play_core), whoever asked for it. */
#define AP_NEXT_SITE       0x002b3ba0u           /* in reqLoadNext: bl request_NextTrackChange */
#define A_DB_NEXT          0x001012a0u           /* db::DbIF::request_NextTrackChange(int deck) */
#define AP_NEXT_CODE \
    { 0x002b3b98u, 0xe2541001u }, { 0x002b3b9cu, 0x13a01001u },      /* r1 = deck 0 / 1 */ \
    { 0x002b3ba4u, 0xe2700001u }, { 0x002b3ba8u, 0x33a00000u },      /* true only for 0 */ \
    { 0x001012a0u, 0xe92d4070u }, { 0x001012a4u, 0xe2914000u }, { 0x001012a8u, 0xe24dd048u }, { 0x001012acu, 0xe1a05000u }
#define A_UI_SET_AUTOPLAY  0x000dff34u           /* UiSetUtilAutoPlayMode(int on) */
#define AP_SETTINGS_CELL   0x01872f60u           /* ui::Settings::instance */
#define AP_SETTINGS_VPTR   0x00474918u           /* vtable for ui::Settings + 8 */
#define AP_SET_ARRAY       0x164u                /* its entries, sorted by id, ... */
#define AP_SET_COUNT       0x16cu
#define AP_SET_STRIDE      140u
#define AP_SET_VALUE       0x88u                 /* id at +0 */
#define AP_SET_ID          105
#define AP_SET_OFF         144
#define AP_SET_ON          145
#define AP_SETTING_CODE \
    { 0x000dff34u, 0xe59f301cu }, { 0x000dff38u, 0xe1a01000u }, { 0x000dff3cu, 0xe5933000u }, { 0x000dff40u, 0xe3530000u }, \
    { 0x000dff54u, 0xea05677du }, { 0x000dff58u, 0x0187266cu },      /* b setUtilAutoPlayMode; ui::uiObjectManager */ \
    { 0x00239d50u, 0xe92d47f0u }, { 0x00239d54u, 0xe3510001u }, { 0x00239d60u, 0x03a05091u }, { 0x00239f5cu, 0xe58a5088u }, \
    { 0x00299148u, 0xe3110201u }, { 0x0029914cu, 0xe92d4030u }, \
    { 0x00239c78u, 0xe597c16cu }, { 0x00239c80u, 0xe3a0408cu }, { 0x00239c9cu, 0xe3530069u },   /* count, stride, id */ \
    { 0x00239d34u, 0xe5960088u }, { 0x00239d3cu, 0xe2401091u }, { 0x00239d4cu, 0x01872f60u }     /* value, 145, the cell */
/* ---- extra decks 3 and 4 (src/mods/decks) ----
 * CODE, rbp 1.08, read 2026-12-23; every call below also ran in the real program under qemu.
 *
 * Tempo. Each playengine::Player holds a dsp::TimeStretchManager at +0xd0 (made at 0x8a77c), which we make once
 * more for an extra deck: constructor (this, number, BpmWaveDataProvider &); it never looks at the third.
 * It owns TimeStretchFGPR at +4 (Master Tempo, 1.7 MB, with a worker thread "FGPR:<n>" that puts itself on cpu1 in run()),
 * TimeStretchScratch at +8 (tempo without it) and TimeStretchScan at +0xc. setReader gives them an AbstractReader; of
 * its vtable they call getStreamAt(pos, Float2 *, n) +0x10, isReady(pos, bool) +0x14, a loop note +0x2c and getLength()
 * +0x38, on the caller's thread and, for Master Tempo, on the worker's. operate(pos, out, n, pos) makes n frames and
 * returns the next position; emitMessage() after each block hands the worker what operate asked for (512 frames a time).
 * What Master Tempo has made ahead waits in a ring at FGPR +0x1996f0: {Float2 *, frames, read, write, waiting}. +0x1a1bfc:
 * 0 it plays the simple way, 1 it changes over, 2 the real one. With fewer frames waiting than asked for the real one
 * gives none (makeData 0x95dc4): that is how its dropout sounds.
 * Of fixed memory the whole path names two tables that start-up fills (0x10d7798, 0x10d7810) and the guard of a third
 * (0x10d8288), so two managers may run on two threads at the same time.
 *
 * Sound. MixerEngine::update calls MasterOutChannel::update through its vtable once per block of 64 frames (44100 Hz,
 * audio thread), after all input channels. A juce::ALSADevice is opened with two periods (0x34d4a8) and with
 * stop_threshold = boundary (0x34d640): a dropout is not reported by snd_pcm_writei, only seen as a gap of over 2 blocks.
 *
 * A deck's reader: PcmReader +0x68 position, +0x80 frames decoded after it; its own thread (run 0x3b378) goes on when
 * they are 768000 or fewer (getBufAmountLevel 0x39784), so a playing deck should stay at about 17.4 s.
 * MP3: the player's libmpg123, called through its own PLT, set up as in FileReadMp3::decoderOpen 0x2fe38. */
#define XD_TSM_BYTES       256u                  /* it uses 0x5c of them                                         */
#define A_TSM_CTOR         0x000902f8u           /* dsp::TimeStretchManager::TimeStretchManager(int, const &)   */
#define A_TSM_SET_READER   0x000906c8u           /* (AbstractReader *)                                          */
#define A_TSM_CHANGE_TRACK 0x00090748u
#define A_TSM_SET_SPEED    0x00090794u           /* (float, bool at once)                                       */
#define A_TSM_OPERATE      0x00090830u           /* (long pos, Float2 *, long n, long pos) -> next pos          */
#define A_TSM_SET_MODE     0x00090b14u           /* 0 plain, 1 Master Tempo                                     */
#define A_TSM_BUFFER_SIZE  0x00090ba0u           /* (int most frames per operate)                               */
#define A_TSM_SET_PLAYING  0x00090d70u           /* (bool)                                                      */
#define A_TSM_EMIT         0x00091158u
#define TSM_FGPR           4u
#define FGPR_RING          0x001996f0u
#define FGPR_RING_WAITING  0x10u
#define FGPR_LEFT          0x00199794u           /* frames until it asks its worker for 512 more; 0 or less = with this block. Just then 512 have to be waiting (0x9725c), 1024 the first time, and FGPR_AIM has to be FGPR_BEGUN; else it begins anew (0x97338). The worker's begin makes it 0 too (0x92f14) */
#define FGPR_PLAIN         0x00199888u           /* frames it still makes the plain way: 3584 at a beginning (reset 0x96ab8), and at 0 it goes over */
#define FGPR_AIM           0x00199778u           /* double, set at a beginning: the place where it goes over */
#define FGPR_BEGUN         0x00199808u           /* double, the same by the worker, once it began there (calcInitPosition 0x93658) */
#define FGPR_WAY           0x001a1bfcu
#define FGPR_VPTR          0x003ca670u           /* vtable for dsp::TimeStretchFGPR + 8                         */
/* ---- lighter Master Tempo (src/mods/mtlight) ----
 * CODE, read 2026-12-31. For each 512 frames the worker's calcurate (0x94904) calls, one after the other: Ds (the song eight times slower, for what
 * is below 2.7 kHz), Hi (the song less that), FGPRImpl (the phase vocoder: two transforms there, two back, 256 points), Os (eight times faster
 * again) and the cross-fade for what is above. Nothing but the worker calls them. Offsets in words of 4 bytes in the object of each. */
#define MTL_MOST           2048                  /* frames in one call: the room for them in the objects */
#define MTL_DS_RING        112                   /* Ds: the last frames, newest at MTL_DS_POS + 1, 14 x 8 taps */
#define MTL_DS_POS         0
#define MTL_DS_PHASE       1
#define MTL_DS_L           2
#define MTL_DS_R           114
#define MTL_DS_OUT_L       226
#define MTL_DS_OUT_R       2274
#define MTL_DS_H           4322
#define MTL_DS_KEPT        4434                  /* frames that waited for the rest of their 8, */
#define MTL_DS_LEFT        4435                  /* and how many do so after this call */
#define MTL_DS_KEEP_L      4436
#define MTL_DS_KEEP_R      4444
#define MTL_DS_SKIP        4452                  /* the first so many that come out are thrown away */
#define MTL_UP_POS         0                     /* Os, and Hi in the same places: 14 frames, 8 x 14 taps */
#define MTL_UP_PHASE       1
#define MTL_UP_L           2
#define MTL_UP_R           16
#define MTL_UP_OUT_L       30
#define MTL_UP_OUT_R       2078
#define MTL_UP_H           4126
#define MTL_HI_RING        4096                  /* Hi: the song itself, as late as the filters are */
#define MTL_HI_L           4238
#define MTL_HI_R           8334
#define MTL_HI_GET         12430
#define MTL_HI_PUT         12431
#define MTL_HI_SKIP        12433
#define MTL_HI_WAIT        12434
#define MTL_DS_WORDS       4453                  /* so long are the objects; Os::Os and Hi::Hi fill all of theirs, Ds::Ds too */
#define MTL_OS_WORDS       4238
#define MTL_HI_WORDS       12435
#define MTL_LR_WORDS       577                   /* Fft_lr: 256, its 256 swaps, 320 sines. Fft: 256, a pointer to the swaps, one to the sines */
#define MTL_LR_SWAPS       1
#define MTL_LR_SINES       257
#define A_MTL_DS           0x000b4fecu           /* dsp::Ds::operate(int, float (*)[2], unsigned long *, float (*)[2]) */
#define A_MTL_HI           0x000b6458u           /* dsp::Hi::operate(int, float (*)[2], int, float (*)[2], int *)      */
#define A_MTL_OS           0x000b6a44u           /* dsp::Os::operate(int, float (*)[2])                                */
#define A_MTL_FFT_LR       0x000b5d54u           /* dsp::Fft_lr::operate(float *, float *, float *, float *)           */
#define A_MTL_FFT          0x000b7a90u           /* dsp::Fft::operate(int, float *, float *): 0 = done                 */
#define A_MTL_DS_CTOR      0x000b5cb0u
#define A_MTL_HI_CTOR      0x000b63c8u
#define A_MTL_OS_CTOR      0x000b7a0cu
#define A_MTL_LR_CTOR      0x000b62e8u
/* Where the engine (TimeStretchFGPR) keeps the objects that these functions are called for; the transforms' are in its FGPRImpl */
#define MTL_FGPR_DS        0x00199700u
#define MTL_FGPR_HI        0x00199708u
#define MTL_FGPR_OS        0x00199704u
#define MTL_FGPR_IMPL      0x001996fcu
#define MTL_IMPL_FFT_LR    0x4954u
#define MTL_IMPL_FFT       0x4950u
/* The calls: in calcurate the first three, in FGPRImpl::operate (0xb24e8) the others: { site, callee } */
#define MTL_CALLS \
    { 0x95070u, A_MTL_DS }, { 0x950b8u, A_MTL_HI }, { 0x95150u, A_MTL_OS }, { 0xb2740u, A_MTL_FFT_LR }, { 0xb27e4u, A_MTL_FFT_LR }, \
    { 0xb2904u, A_MTL_FFT }, { 0xb2920u, A_MTL_FFT }
/* { start, bytes, FNV-1a over the words }: the five, and what makes their objects. A number for each, no code */
#define MTL_CODE \
    { 0xb4fecu, 1668, 0x701b67efu }, { 0xb5670u, 1600, 0xed63711eu }, { 0xb5cb0u, 20, 0xc954142fu }, { 0xb5d54u, 788, 0x3357f3edu }, \
    { 0xb6068u, 528, 0xc03035a7u }, { 0xb62e8u, 120, 0xf44be7d5u }, { 0xb63c8u, 124, 0xfd0c6708u }, { 0xb6458u, 1276, 0xd155df3du }, \
    { 0xb6a44u, 996, 0x98febf89u }, { 0xb6e28u, 3044, 0xd4b5af2bu }, { 0xb7a0cu, 20, 0x544046feu }, { 0xb7a90u, 588, 0xd356262bu }
#define PLAYER_TSM         0xd0u
#define PCMR_VPTR          0x003a7cc0u           /* vtable for common::PcmReader + 8                            */
#define PCMR_FILE          4u                    /* its file reader; +0x69c there: the song's numbers, +8 of those: */
#define PCMR_FILE_INFO     0x69cu                /* length in frames (ReaderOwner::getLength 0x3e358)           */
#define PCMR_INFO_LENGTH   8u
#define PCMR_POSITION      0x68u
#define PCMR_AHEAD         0x80u
#define MASTERCH_SLOT_UPDATE 0x003c0600u         /* vtable word of mixerengine::MasterOutChannel::update        */
#define A_MASTERCH_UPDATE  0x00055050u           /* (int frames)                                                */
#define MASTERCH_UPDATE_W0 0xe92d41f0u
#define PLT_MPG_INIT       0x0000f1f8u
#define PLT_MPG_NEW        0x0000e1c0u
#define PLT_MPG_PARAM      0x0000e298u
#define PLT_MPG_FORMAT0    0x0000e5f8u           /* mpg123_format_none                                          */
#define PLT_MPG_FORMAT     0x0000e064u
#define PLT_MPG_OPEN_FEED  0x0000edc0u
#define PLT_MPG_FEED       0x0000f2dcu
#define PLT_MPG_DECODE     0x0000eb38u           /* mpg123_decode_frame                                         */
#define PLT_MPG_DELETE     0x0000ee8cu
#define XD_TEMPO_CODE \
    { 0x902f8u, 0xe92d4030u }, { 0x902fcu, 0xe24dd014u }, { 0x906c8u, 0xe5903004u }, { 0x906ccu, 0xe92d4010u }, \
    { 0x90748u, 0xe92d4010u }, { 0x9074cu, 0xe1a04000u }, { 0x90794u, 0xe92d4070u }, { 0x90798u, 0xe1a04000u }, \
    { 0x90830u, 0xe92d41f0u }, { 0x90834u, 0xe1a08001u }, { 0x90b14u, 0xe92d4038u }, { 0x90b18u, 0xe1a04000u }, \
    { 0x90ba0u, 0xe92d40f8u }, { 0x90ba4u, 0xe1a04000u }, { 0x90d70u, 0xe5902008u }, { 0x90d74u, 0xe5903004u }, \
    { 0x91158u, 0xe5900010u }, { 0x9115cu, 0xe92d4008u }, \
    { 0x9581cu, 0xe92d40f8u }, { 0x95820u, 0xe1a05000u },            /* the worker's run()              */ \
    { 0x95dc0u, 0xe5953010u }, { 0x95dc4u, 0xe1570003u },            /* makeData: waiting >= asked for? */ \
    { 0x96dfcu, 0xe3093794u }, { 0x96e00u, 0xe3403019u }, { 0x96e0cu, 0xda0000edu }, { 0x97260u, 0xe153000cu },       /* operate: FGPR_LEFT; enough waiting? */ \
    { 0x96b8cu, 0xe3091888u }, { 0x96b94u, 0xe3401019u }, { 0x971c8u, 0xe3092778u }, { 0x971ccu, 0xe3093808u }         /* FGPR_PLAIN, _AIM, _BEGUN */
/* AAC: the decoder that FileReadMp4 and FileReadAac use (TMC_AACDec, 0x39ff14 to 0x3a566c). It calls nothing outside itself and has no memory of its own but
 * tables that are only read; what it writes is in the room its caller brings, 0x4e20 bytes in FileReadMp4's constructor (the last of AAC_CODE).
 * Init(struct aac_init *) gives the handle, which is that room; Decode(handle, frame, bytes, 1024 left and right, s32 info[4]) gives 0 = done.
 * info: rate, channels, bits, error. More than AAC_MOST bytes of a frame are not looked at. Close does nothing */
#define A_AAC_INIT         0x0039ff14u           /* TMC_AACDec_Init                                             */
#define A_AAC_DECODE       0x003a0018u           /* TMC_AACDec_Decode                                           */
#define AAC_ROOM           0x4e20u
#define AAC_MOST           1536
struct aac_init { void *room; int kind, rate, x, error; };      /* kind 0: bare frames. rate: 0 = 48000, 1 = 44100 (tblTMCSampleRate 0x3a7498) */
#define AAC_CODE \
    { 0x39ff14u, 0xe3500000u }, { 0x39ff18u, 0x012fff1eu }, { 0x39ff1cu, 0xe3a02001u }, { 0x39ff28u, 0xe5905000u }, \
    { 0x39ff2cu, 0xe3550000u }, { 0x39ff30u, 0x0a000035u }, { 0x39ffe4u, 0xe3a06000u }, { 0x39ffe8u, 0xe1a03000u }, \
    { 0x39ffecu, 0xe585603cu }, { 0x39fffcu, 0xeb0000ffu }, { 0x3a0000u, 0xe1a00005u }, { 0x3a0004u, 0xe5846010u }, \
    { 0x3a0018u, 0xe92d4fffu }, { 0x3a001cu, 0xe1b04000u }, { 0x3a0020u, 0xe24dd00cu }, { 0x3a0044u, 0xe3010088u }, \
    { 0x3a0048u, 0xe0849000u }, { 0x3a004cu, 0xe2840db6u }, { 0x3a0074u, 0xe3560c06u }, { 0x3a0078u, 0xe3021778u }, \
    { 0x3a007cu, 0xc3a06c06u }, { 0x3a00b8u, 0xeb0000e4u }, { 0x3a00bcu, 0xe1b06000u }, { 0x3a00c0u, 0xe585000cu }, \
    { 0x3a0124u, 0xed2dcb04u }, { 0x3a0128u, 0xed2d8b04u }, { 0x3a012cu, 0xe1d020f6u }, { 0x3a020cu, 0xe1a0c342u }, \
    { 0x3a0210u, 0xe3a03000u }, { 0x3a0214u, 0xe35c0000u }, { 0x3a0308u, 0xe59fc0e0u }, { 0x3a030cu, 0xe2012007u }, \
    { 0x3a0310u, 0xe92d0030u }, { 0x3a0400u, 0xe52d4004u }, { 0x3a0404u, 0xe3a0c000u }, { 0x3a0408u, 0xe3510001u }, \
    { 0x3a0450u, 0xe92d47f0u }, { 0x3a0454u, 0xe1a06000u }, { 0x3a0458u, 0xe1a04001u }, { 0x334a4u, 0xe3040e20u }
#define XD_MP3_CODE \
    { 0xe1c0u, 0xe28fc604u }, { 0xe1c4u, 0xe28ccaa7u }, { 0xe1c8u, 0xe5bcf5bcu }, \
    { 0xf1f8u, 0xe28fc604u }, { 0xf1fcu, 0xe28ccaa6u }, { 0xf200u, 0xe5bcfaecu }, \
    { 0xe298u, 0xe28fc604u }, { 0xe29cu, 0xe28ccaa7u }, { 0xe2a0u, 0xe5bcf52cu }, \
    { 0xe5f8u, 0xe28fc604u }, { 0xe5fcu, 0xe28ccaa7u }, { 0xe600u, 0xe5bcf2ecu }, \
    { 0xe064u, 0xe28fc604u }, { 0xe068u, 0xe28ccaa7u }, { 0xe06cu, 0xe5bcf6a4u }, \
    { 0xedc0u, 0xe28fc604u }, { 0xedc4u, 0xe28ccaa6u }, { 0xedc8u, 0xe5bcfdbcu }, \
    { 0xf2dcu, 0xe28fc604u }, { 0xf2e0u, 0xe28ccaa6u }, { 0xf2e4u, 0xe5bcfa54u }, \
    { 0xeb38u, 0xe28fc604u }, { 0xeb3cu, 0xe28ccaa6u }, { 0xeb40u, 0xe5bcff6cu }, \
    { 0xee8cu, 0xe28fc604u }, { 0xee90u, 0xe28ccaa6u }, { 0xee94u, 0xe5bcfd34u }

/* ---- auto cue: what AUTO PLAY MODE takes away (src/mods/autoplay/acue.c) ----
 * CODE, rbp 1.08, read 2026-12-23. AUTO CUE is an entry of ui::Settings for each deck: 0x10000001 deck 1,
 * 0x10000002 deck 2 (isAutoCueOn_ 0x29b224: 0 or no entry = off, anything else = on; memAutoCueStat_ 0x29c438).
 * TotalMainIf_Xdj_SetAutoCueOnOff(deck 0 / 1, on) 0xbcd8c takes that deck's ui::Player from ui::uiObjectManager
 * (+0x3c the list, +0x44 how many; UiObjectManager::init 0x28a490 puts channel 1 first) and jumps to
 * PlayerSkeleton::setACueOnOff 0x24495c. On the message thread that is done at once: slot +0x28 of the innards,
 * PlayerInnards::onEv_ACueOnOff 0x276008, asks the engine, does nothing if it is so already, else tells the engine
 * (DjEngineIF::setAutoCueOn 0x47d44) and saves the entry. From another thread it would only be posted. It counts
 * when the next track is loaded. The player's own callers of 0xbcd8c: My Settings, and settings that come in over the
 * network (TotalSentinel_Duplication_RcvUDP 0xc7740, from whom is *unconfirmed*). */
#define A_UI_SET_ACUE      0x000bcd8cu           /* TotalMainIf_Xdj_SetAutoCueOnOff(int deck, int on) */
/* Its sister for Master Tempo (deck C's hand-over, src/mods/deckc/dc_move.c): the deck's ui::Player, then PlayerSkeleton::setMasterTempoOnOff
 * 0x244cb8. From another thread it is posted (0x24734c), and on the message thread PlayerInnards::onEv_MasterTempoOnOff 0x275e58 asks the
 * engine, does nothing if it is so already, else DjEngineIF::setMasterTempo 0x442f8 and saves the entry, as the key does. CODE, not seen on a unit */
#define A_UI_SET_MT        0x000bcd1cu           /* TotalMainIf_Xdj_SetMasterTempo(int deck, int on) */
#define MT_CODE \
    { 0x000bcd1cu, 0xe59f3030u }, { 0x000bcd20u, 0xe5933000u }, { 0x000bcd3cu, 0xe7930100u }, { 0x000bcd50u, 0xea061fd8u }, { 0x000bcd54u, 0x0187266cu }, \
    { 0x00244cb8u, 0xe92d4038u }, { 0x00244cc0u, 0xe5900004u }, { 0x00244cfcu, 0xe5805004u }, { 0x00244d0cu, 0xea00098eu }, { 0x00244d5cu, 0x0046b558u }, \
    { 0x00275e58u, 0xe92d4070u }, { 0x00275e7cu, 0xebf7394bu }, { 0x00275e98u, 0xebf73916u }
#define AC_SET_ID          0x10000001            /* + deck 0 / 1 */
#define AC_CODE \
    { 0x000bcd8cu, 0xe3500000u }, { 0x000bcd90u, 0x1a00000bu }, { 0x000bcdb0u, 0xe593303cu }, { 0x000bcdecu, 0xe5930004u }, \
    { 0x000bcdfcu, 0x13a01001u }, { 0x000bce00u, 0xea061ed5u }, { 0x000bce04u, 0x0187266cu },      /* on = 0 / 1; b setACueOnOff; the object manager */ \
    { 0x0024495cu, 0xe92d4038u }, { 0x00244964u, 0xe5900004u }, { 0x002449bcu, 0xe5933024u }, { 0x002449ccu, 0xe5933028u }, \
    { 0x00471270u, 0x00276008u }, { 0x00276008u, 0xe92d4070u }, { 0x00276010u, 0xe5d06026u },      /* slot +0x28; the channel at +0x26 */ \
    { 0x00276048u, 0xebf7473du }, { 0x00276078u, 0xe5933018u }, { 0x0027608cu, 0x0187287cu },      /* bl setAutoCueOn; save: slot +0x18 of IPlayerSetting */ \
    { 0x00474a5cu, 0x0029c430u }, { 0x0029c448u, 0x13a04221u }, { 0x0029c44cu, 0x03a04211u },      /* memAutoCueStat_: the two ids */ \
    { 0x0029b230u, 0x13a01221u }, { 0x0029b234u, 0x03a01211u }, { 0x0029b2f8u, 0xe5930088u }       /* isAutoCueOn_: the same two; the value */

/* ---- the finished mix (src/core/xrr_master.c) ---- mixerengine::MicTalkOver::attenuate(Float2 *buf, int frames): turns the master down
 * while the talkover is on. MasterOutChannel::update 0x55050 calls it for every block, on or not, after the channels are added up and a
 * Beat FX on MASTER has run, before the mic is added and the MASTER knob counts. That is its only caller (CODE, all of it). */
#define A_TALKOVER_ATT     0x00076298u
#define TALKOVER_ATT_W0    0xe5d03003u           /* ldrb r3, [r0, #3] */
#define TALKOVER_ATT_W1    0xe3530000u           /* cmp r3, #0        */
#define TALKOVER_CALL      0x00055158u           /* in update: bl 0x76298 */
#define TALKOVER_CALL_W    0xeb00844eu

/* ---- riser: a noise wash on a mic EQ knob, into the master (src/mods/riser) ----
 * The knob: the physical MIC LEVEL pot is analog on the XDJ-RR -- the firmware never sees it
 * (CODE, confirmed on the unit, PR #10: onEv_Trim MIC_SLOT_TRIM never fires for it, and the
 * MicChannel TRIM word at +192 stays 0.500 whatever the pot does; observe logged every mic knob).
 * The two mic tone knobs do send events and keep sending them with the MIC switch OFF (fxeq uses
 * them that way): MIC_SLOT_EQHI (onEv_EqHi) and MIC_SLOT_EQLOW (onEv_EqLow), value as float bits
 * 0..1 (CODE). The riser rides one of them (riser_knob = hi default / lo), read through fxeq, which has
 * the hooks. The mic's status: DJIF_GETVALID(dj, DJ_CH_MIC) 0 = OFF (CODE, confirmed on the unit; no lock
 * once the engine exists, so it can be read in every block). The sound goes in through the Beat FX block hook
 * (OP_ADDR): operateBeatEffect runs once per block on the buffer of the channel the Beat FX is
 * set to (CODE, see "Beat FX channel" above). The riser adds to it only while that is the master.
 * Which select value the panel's MASTER position sends: 5 (CODE: MasterOutChannel is made with that number, 0x541fc;
 * confirmed on the unit, PR #10); `riser_sel` in ExtendRR.txt overrides it. That buffer is the sum of decks and AUX before
 * talkover, mic and the MASTER knob (CODE: MasterOutChannel::update 0x55050), so the wash follows that knob, and values
 * above 1.0 in it are not clipped yet. */
#define RISER_SEL_MASTER   5
#define RISER_FS           44100.0f

/* ---- hot cues under the pads (src/mods/hotcue; CODE, rbp 1.08, read 2026-12-23) ----
 * onKey_Pad 0x2790cc: in pad mode 0 or 1 the pads are hot cues 1 .. 4, with the byte PI_BANK_HOTCUE not 0 they are 5 .. 8.
 * The deck's PcmReader (Player + PLAYER_PCMREADER) has the records: 64 bytes each at *(reader + PCMR_CUES), number 0 is the CUE
 * point. Position in samples; -1 = not stored. */
#define PI_BANK_HOTCUE     0x78                  /* u8 */
#define PCMR_VTBL          0x003a7cc0u           /* common::PcmReader address point */
#define PCMR_CUES          0xa4u
#define CUE_BYTES          64u
#define CUE_START          0x20u
#define HC_CODE \
    { 0x002790e8u, 0xe1d130b8u }, { 0x002790ecu, 0xe2433c41u }, { 0x002790f0u, 0xe2433017u }, { 0x00279160u, 0xe5943074u },      /* onKey_Pad: the key less 0x4117 is the pad; the pad mode, two of them hot cues */ \
    { 0x00279170u, 0x00279184u }, { 0x00279174u, 0x00279184u }, { 0x00279184u, 0xe5d43078u }, { 0x0027918cu, 0x11a06002u },      /* both the same: the bank byte, not 0 adds 4 */ \
    { 0x003a7d00u, 0x0003caecu }, { 0x0003caecu, 0xe3510008u }, { 0x0003caf0u, 0x959000a4u }, { 0x0003caf4u, 0x83a00000u }, \
    { 0x0003caf8u, 0x90800301u }, { 0x0003cafcu, 0xe12fff1eu },      /* the reader finds the record of a cue: slot, then PcmReader::getCue */ \
    { 0x0008528cu, 0xe5903000u }, { 0x00085290u, 0xe5933040u }, { 0x000852a8u, 0xe5983020u }, { 0x000852acu, 0xe3730001u }       /* playHotCue asks it, and takes the start from there; -1 none */
/* ---- gate cue (src/mods/hotcue/gate.c; CODE, not seen on a unit) ----
 * A hot cue on a deck that stands still plays at once (Player::playHotCue 0x85120), and its release does nothing. To stop,
 * DjEngineIF::pause(deck, brake, sound of a paused CDJ, bool): PLAY gives 1, 1, 0; the factory console's `pause` 0, 1, 0, without
 * the VINYL STOP time. The CUE key stops and sets the position in one go as well (Player::backCueStandby 0x85844). */
#define A_DJ_PAUSE         0x000437a0u
#define GATE_CODE \
    { 0x000437a0u, 0xe92d47f0u }, { 0x000437a4u, 0xe1a05001u }, { 0x000437a8u, 0xe59f70a8u }, { 0x000437acu, 0xe1a04002u }, \
    { 0x000437b0u, 0xe1a06003u }, { 0x000437b4u, 0xe5dd8020u },      /* DjEngineIF::pause and its values */ \
    { 0x00022018u, 0xe3a0c000u }, { 0x00022020u, 0xe1a0200cu }, { 0x00022024u, 0xe3a03001u }, { 0x00022028u, 0xe58dc000u }, \
    { 0x0002202cu, 0xeb0085dbu },      /* the factory console's call of it: 0, 1, 0 */ \
    { 0x00080f14u, 0xe5c48e77u }, { 0x0007be04u, 0xe35c0000u }, { 0x0007be08u, 0x0a00004au }, { 0x0007bf38u, 0xe5943ebcu },      /* it no longer plays; the first value 0: past the brake */ \
    { 0x0007c540u, 0xe92d40f8u }, { 0x0007c544u, 0xe1a04000u },      /* Player::setPlayingPosition */ \
    { 0x000599d8u, 0xe590300cu }, { 0x000599dcu, 0xe5902010u }, { 0x000599f4u, 0x15d00e77u }, { 0x0005b9f4u, 0xe590300cu }, \
    { 0x0005b9f8u, 0xe5902010u }       /* plays now; SLIP is on */
/* ---- hot cue protection (src/mods/hotcue/protect.c; CODE, not seen on a unit) ----
 * onKey_Pad stores a hot cue only under a pad that has none, and deletes one with the SHIFT of the pad's own deck held:
 * DjEngineIF::clearHotCue 0x467dc is called there only, once for each of the two hot cue modes. The record on the stick goes with that press too (Player::onHotCueDeleteEvent
 * 0x272924). DbProxy::deleteCue 0x2b46f4 has two more: CUE/LOOP DELETE, for the memory cue, and 0x26b2d0, a delete that had to
 * wait until the hot cue was written. A deck clears its own copies when a track is loaded or taken out, not those on the stick. */
#define PROTECT_CODE \
    { 0x0027a094u, 0xe3500000u }, { 0x0027a098u, 0x1a0000a5u }, { 0x0027a334u, 0xe5d5000au }, { 0x0027a338u, 0xe2403001u }, \
    { 0x0027a33cu, 0xe3530001u }, { 0x0027a340u, 0x9a000047u },      /* a stored hot cue: is the key of a deck */ \
    { 0x0027a464u, 0xe595c020u }, { 0x0027a468u, 0xe5953018u }, { 0x0027a47cu, 0xe1500002u }, { 0x0027a484u, 0x0a000005u }, \
    { 0x0027a4acu, 0xe5842038u },      /* its own channel in the key's list of SHIFTs that are held (IKeyInput::isShifted 0x262bcc is the same) */ \
    { 0x0027a520u, 0xebf730dbu }, { 0x0027a524u, 0xe3500000u }, { 0x0027a528u, 0x0afffafcu }, { 0x0027a538u, 0xebf730a7u },      /* then, if it is still stored, DjEngineIF::clearHotCue */ \
    { 0x0027a2d8u, 0x1a0000a4u }, { 0x0027a570u, 0xe5d5200au }, { 0x0027a578u, 0xe3530001u }, { 0x0027a57cu, 0x9a00005du }, \
    { 0x0027a6f8u, 0xe5950020u }, { 0x0027a6fcu, 0xe5953018u }, { 0x0027a710u, 0xe1520001u }, { 0x0027a718u, 0x0a000005u }, \
    { 0x0027a740u, 0xe5842038u }, { 0x0027a7ccu, 0xebf73002u },      /* the same for the second hot cue mode */ \
    { 0x0007dcf0u, 0xe59000c8u }, { 0x0007dcfcu, 0xe5933040u }, { 0x0007dd10u, 0xe5900020u }, { 0x0007dd18u, 0xe0500003u }      /* isRegisteredHotCue: the record of cue.c, its start not -1 */
/* ---- tempo slider guard (src/mods/guard; CODE, not seen on a unit) ----
 * EupRxDataCheck::checkDeckData 0x2cb970 sends the slider's place each time the panel's 14-bit number changes at all (0x3ff0 = 1023 x 16,
 * so it may have only 1024 places), as a float from -1 to 1 at key +0x10. Nothing smooths or waits there. That float is what the
 * deck, rekordbox and MIDI read; IKeyManager::onKey takes the key as one that may be changed. */
#define RRP_KEY_TEMPO_AT   0x10
#define GUARD_CODE \
    { 0x002cba14u, 0xe2631dffu }, { 0x002cba20u, 0xe2811030u }, { 0x002cba44u, 0xee877a27u }, { 0x002cba4cu, 0xee777a67u }, \
    { 0x002cba54u, 0xe3041109u }, { 0x002cba5cu, 0xedcd7a01u }, { 0x002cba6cu, 0xe3a02005u }, { 0x002cc490u, 0xe303eff0u }, \
    { 0x002cc4b4u, 0xeec77a27u },      /* the panel: place / middle - 1, or place / the rest above it; key 0x4109, a number, op 5 */ \
    { 0x0027aa7cu, 0xe3042109u }, { 0x0027aa80u, 0xe1530002u }, { 0x0027aa8cu, 0xeafff474u }, { 0x00277c70u, 0xe203300fu }, \
    { 0x00277c74u, 0xe3530005u }, { 0x00277c88u, 0xe5913010u }, { 0x00277c9cu, 0xe5843044u }, { 0x00277cb8u, 0xebf73082u },      /* the deck: op 5, the number at +0x10, kept and given to setTempoSlider */ \
    { 0x002f71d4u, 0xedd17a04u },      /* a computer gets the same number */ \
    { 0x00044248u, 0xe92d40f8u }, { 0x0004424cu, 0xe1a05001u }, { 0x00044250u, 0xe59f4090u }, { 0x000599d8u, 0xe590300cu }, \
    { 0x000599dcu, 0xe5902010u }, { 0x000599f4u, 0x15d00e77u }      /* isTempoCtrlAvailable; plays now */

/* ---- player's page: seven more settings of UTILITY (src/mods/menu/playerset.c) ----
 * CODE, rbp 1.08, read 2026-12-23. Entries of ui::Settings as in "autoplay", factory value first in brackets:
 *   96 LOAD LOCK (16 off, 17 on)   98 QUANTIZE BEAT VALUE (51 = 1, 50 = 1/2, 49 = 1/4, 48 = 1/8 beat)
 *   99 HOT CUE AUTO LOAD (65 rekordbox SETTING, 64 off, 66 on)   101 AUTO CUE LEVEL (1 MEMORY, else dB, -78 .. -36)
 *   128 EQUALIZER CURVE (160 EQUALIZER, 161 ISOLATOR)   132 HEADPHONES (193 STEREO, 192 MONO SPLIT)
 *   145 LCD BRIGHTNESS (3, of 1 .. 5)
 * Each UiSetUtil...(number) goes through the StatWatcher of ui::uiObjectManager to StatWatcher::setUtil..., which does
 * nothing when the value is the same, else stores it and calls Settings::onUpdated 0x299148 (save timer, then the decks
 * or the mixer). The numbers are not in the order of the values: PS_ROWS in playerset.c.
 * Brightness: its setter only saves. CmnFunc_CmnInfo_SetUtilityLcdBrightness 0x136eb4 (My Settings uses it) also sets the
 * light, one write to the backlight's file in /sys (LcdBrightness::setLevel 0x298604), so from any thread. */
#define A_UI_SET_CUELEVEL  0x000dfe04u           /* 0 .. 7 = -78 .. -36 dB in steps of 6, 8 = MEMORY */
#define A_UI_SET_HOTLOAD   0x000dfd6cu           /* 0 off, 1 on, 2 rekordbox SETTING */
#define A_UI_SET_QUANTVAL  0x000dfd20u           /* 0 = 1 beat .. 3 = 1/8 */
#define A_UI_SET_LOADLOCK  0x000dfc88u
#define A_UI_SET_EQCURVE   0x000dffccu           /* 0 EQUALIZER, 1 ISOLATOR */
#define A_UI_SET_PHONES    0x000e00fcu           /* 0 MONO SPLIT, 1 STEREO */
#define A_SET_BRIGHTNESS   0x00136eb4u           /* 1 .. 5: the light and the setting */
#define PS_CODE \
    { 0x000dfe04u, 0xe59f301cu }, { 0x000dfe24u, 0xea056419u }, { 0x000dfe28u, 0x0187266cu }, { 0x00238ea4u, 0x83a05001u }, \
    { 0x00238eb4u, 0x95915090u }, { 0x002390acu, 0xe3a01065u }, { 0x002390b8u, 0xea018022u },      /* AUTO CUE LEVEL */ \
    { 0x000dfd6cu, 0xe59f301cu }, { 0x000dfd8cu, 0xea05626bu }, { 0x000dfd90u, 0x0187266cu }, { 0x00238754u, 0x83a05041u }, \
    { 0x00238764u, 0x95915048u }, { 0x0023895cu, 0xe3a01063u }, { 0x00238968u, 0xea0181f6u },      /* HOT CUE AUTO LOAD */ \
    { 0x000dfd20u, 0xe59f301cu }, { 0x000dfd40u, 0xea056193u }, { 0x000dfd44u, 0x0187266cu }, { 0x002383a8u, 0x83a05033u }, \
    { 0x002383b8u, 0x95915028u }, { 0x002385b0u, 0xe3a01062u }, { 0x002385bcu, 0xea0182e1u },      /* QUANTIZE BEAT VALUE */ \
    { 0x000dfc88u, 0xe59f301cu }, { 0x000dfca8u, 0xea055febu }, { 0x000dfcacu, 0x0187266cu }, { 0x00237c6cu, 0x03a05011u }, \
    { 0x00237c70u, 0x13a05010u }, { 0x00237e70u, 0xe3a01060u }, { 0x00237e7cu, 0xea0184b1u },      /* LOAD LOCK */ \
    { 0x000dffccu, 0xe59f301cu }, { 0x000dffecu, 0xea056925u }, { 0x000dfff0u, 0x0187266cu }, { 0x0023a498u, 0x03a050a1u }, \
    { 0x0023a49cu, 0x13a050a0u }, { 0x0023a69cu, 0xe3a01080u }, { 0x0023a6a8u, 0xea017aa6u },      /* EQUALIZER CURVE */ \
    { 0x000e00fcu, 0xe59f301cu }, { 0x000e011cu, 0xea056c82u }, { 0x000e0120u, 0x0187266cu }, { 0x0023b33cu, 0x03a050c0u }, \
    { 0x0023b340u, 0x13a050c1u }, { 0x0023b498u, 0xe3a01084u }, { 0x0023b4a4u, 0xea017727u },      /* HEADPHONES */ \
    { 0x000e01e0u, 0xe59f301cu }, { 0x000e0200u, 0xea056f12u }, { 0x000e0204u, 0x0187266cu }, { 0x0023be6cu, 0x83a05003u }, \
    { 0x0023be7cu, 0x95915200u }, { 0x0023c070u, 0xe3a01091u }, { 0x0023c07cu, 0xea017431u },      /* LCD BRIGHTNESS */ \
    { 0x0046b1e8u, 0x00000033u }, { 0x0046b1ecu, 0x00000032u }, { 0x0046b1f0u, 0x00000031u }, { 0x0046b1f4u, 0x00000030u },      /* what they store by number: quantize 1, 1/2, 1/4, 1/8 */ \
    { 0x0046b208u, 0x00000040u }, { 0x0046b20cu, 0x00000042u }, { 0x0046b210u, 0x00000041u },      /* hot cues OFF, ON, rekordbox SETTING */ \
    { 0x0046b250u, 0xffffffb2u }, { 0x0046b254u, 0xffffffb8u }, { 0x0046b258u, 0xffffffbeu }, { 0x0046b25cu, 0xffffffc4u }, \
    { 0x0046b260u, 0xffffffcau }, { 0x0046b264u, 0xffffffd0u }, { 0x0046b268u, 0xffffffd6u }, { 0x0046b26cu, 0xffffffdcu },      /* the level, -78 to -36 dB */ \
    { 0x0046b3c0u, 0x00000001u }, { 0x0046b3c4u, 0x00000002u }, { 0x0046b3c8u, 0x00000003u }, { 0x0046b3ccu, 0x00000004u }, \
    { 0x0046b3d0u, 0x00000005u },      /* brightness */ \
    { 0x00136ed0u, 0x95904140u }, { 0x00136ed8u, 0xebff10fdu }, { 0x00136ee4u, 0xeafea4bdu }, { 0x00136ee8u, 0x003e3c70u }, \
    { 0x003e3db0u, 0x00000001u }, { 0x003e3db4u, 0x00000002u }, { 0x003e3db8u, 0x00000003u }, { 0x003e3dbcu, 0x00000004u }, \
    { 0x003e3dc0u, 0x00000005u }       /* the light, then the setter; its own table */

/* ---- hot cues under the pads (src/mods/hotcue; CODE, rbp 1.08, read 2026-12-23) ----
 * onKey_Pad 0x2790cc: in pad mode 0 or 1 the pads are hot cues 1 .. 4, with the byte PI_BANK_HOTCUE not 0 they are 5 .. 8.
 * The deck's PcmReader (Player + PLAYER_PCMREADER) has the records: 64 bytes each at *(reader + PCMR_CUES), number 0 is the CUE
 * point. Position in samples; -1 = not stored. */
#define PI_BANK_HOTCUE     0x78                  /* u8 */
#define PCMR_VTBL          0x003a7cc0u           /* common::PcmReader address point */
#define PCMR_CUES          0xa4u
#define CUE_BYTES          64u
#define CUE_START          0x20u
#define HC_CODE \
    { 0x002790e8u, 0xe1d130b8u }, { 0x002790ecu, 0xe2433c41u }, { 0x002790f0u, 0xe2433017u }, { 0x00279160u, 0xe5943074u },      /* onKey_Pad: the key less 0x4117 is the pad; the pad mode, two of them hot cues */ \
    { 0x00279170u, 0x00279184u }, { 0x00279174u, 0x00279184u }, { 0x00279184u, 0xe5d43078u }, { 0x0027918cu, 0x11a06002u },      /* both the same: the bank byte, not 0 adds 4 */ \
    { 0x003a7d00u, 0x0003caecu }, { 0x0003caecu, 0xe3510008u }, { 0x0003caf0u, 0x959000a4u }, { 0x0003caf4u, 0x83a00000u }, \
    { 0x0003caf8u, 0x90800301u }, { 0x0003cafcu, 0xe12fff1eu },      /* the reader finds the record of a cue: slot, then PcmReader::getCue */ \
    { 0x0008528cu, 0xe5903000u }, { 0x00085290u, 0xe5933040u }, { 0x000852a8u, 0xe5983020u }, { 0x000852acu, 0xe3730001u }       /* playHotCue asks it, and takes the start from there; -1 none */
/* ---- gate cue (src/mods/hotcue/gate.c; CODE, not seen on a unit) ----
 * A hot cue on a deck that stands still plays at once (Player::playHotCue 0x85120), and its release does nothing. To stop,
 * DjEngineIF::pause(deck, brake, sound of a paused CDJ, bool): PLAY gives 1, 1, 0; the factory console's `pause` 0, 1, 0, without
 * the VINYL STOP time. The CUE key stops and sets the position in one go as well (Player::backCueStandby 0x85844). */
#define A_DJ_PAUSE         0x000437a0u
#define GATE_CODE \
    { 0x000437a0u, 0xe92d47f0u }, { 0x000437a4u, 0xe1a05001u }, { 0x000437a8u, 0xe59f70a8u }, { 0x000437acu, 0xe1a04002u }, \
    { 0x000437b0u, 0xe1a06003u }, { 0x000437b4u, 0xe5dd8020u },      /* DjEngineIF::pause and its values */ \
    { 0x00022018u, 0xe3a0c000u }, { 0x00022020u, 0xe1a0200cu }, { 0x00022024u, 0xe3a03001u }, { 0x00022028u, 0xe58dc000u }, \
    { 0x0002202cu, 0xeb0085dbu },      /* the factory console's call of it: 0, 1, 0 */ \
    { 0x00080f14u, 0xe5c48e77u }, { 0x0007be04u, 0xe35c0000u }, { 0x0007be08u, 0x0a00004au }, { 0x0007bf38u, 0xe5943ebcu },      /* it no longer plays; the first value 0: past the brake */ \
    { 0x0007c540u, 0xe92d40f8u }, { 0x0007c544u, 0xe1a04000u },      /* Player::setPlayingPosition */ \
    { 0x000599d8u, 0xe590300cu }, { 0x000599dcu, 0xe5902010u }, { 0x000599f4u, 0x15d00e77u }, { 0x0005b9f4u, 0xe590300cu }, \
    { 0x0005b9f8u, 0xe5902010u }       /* plays now; SLIP is on */
/* ---- hot cue protection (src/mods/hotcue/protect.c; CODE, not seen on a unit) ----
 * onKey_Pad stores a hot cue only under a pad that has none, and deletes one with the SHIFT of the pad's own deck held:
 * DjEngineIF::clearHotCue 0x467dc is called there only, once for each of the two hot cue modes. The record on the stick goes with that press too (Player::onHotCueDeleteEvent
 * 0x272924). DbProxy::deleteCue 0x2b46f4 has two more: CUE/LOOP DELETE, for the memory cue, and 0x26b2d0, a delete that had to
 * wait until the hot cue was written. A deck clears its own copies when a track is loaded or taken out, not those on the stick. */
#define PROTECT_CODE \
    { 0x0027a094u, 0xe3500000u }, { 0x0027a098u, 0x1a0000a5u }, { 0x0027a334u, 0xe5d5000au }, { 0x0027a338u, 0xe2403001u }, \
    { 0x0027a33cu, 0xe3530001u }, { 0x0027a340u, 0x9a000047u },      /* a stored hot cue: is the key of a deck */ \
    { 0x0027a464u, 0xe595c020u }, { 0x0027a468u, 0xe5953018u }, { 0x0027a47cu, 0xe1500002u }, { 0x0027a484u, 0x0a000005u }, \
    { 0x0027a4acu, 0xe5842038u },      /* its own channel in the key's list of SHIFTs that are held (IKeyInput::isShifted 0x262bcc is the same) */ \
    { 0x0027a520u, 0xebf730dbu }, { 0x0027a524u, 0xe3500000u }, { 0x0027a528u, 0x0afffafcu }, { 0x0027a538u, 0xebf730a7u },      /* then, if it is still stored, DjEngineIF::clearHotCue */ \
    { 0x0027a2d8u, 0x1a0000a4u }, { 0x0027a570u, 0xe5d5200au }, { 0x0027a578u, 0xe3530001u }, { 0x0027a57cu, 0x9a00005du }, \
    { 0x0027a6f8u, 0xe5950020u }, { 0x0027a6fcu, 0xe5953018u }, { 0x0027a710u, 0xe1520001u }, { 0x0027a718u, 0x0a000005u }, \
    { 0x0027a740u, 0xe5842038u }, { 0x0027a7ccu, 0xebf73002u },      /* the same for the second hot cue mode */ \
    { 0x0007dcf0u, 0xe59000c8u }, { 0x0007dcfcu, 0xe5933040u }, { 0x0007dd10u, 0xe5900020u }, { 0x0007dd18u, 0xe0500003u }      /* isRegisteredHotCue: the record of cue.c, its start not -1 */
/* ---- tempo slider guard (src/mods/guard; CODE, not seen on a unit) ----
 * EupRxDataCheck::checkDeckData 0x2cb970 sends the slider's place each time the panel's 14-bit number changes at all (0x3ff0 = 1023 x 16,
 * so it may have only 1024 places), as a float from -1 to 1 at key +0x10. Nothing smooths or waits there. That float is what the
 * deck, rekordbox and MIDI read; IKeyManager::onKey takes the key as one that may be changed. */
#define RRP_KEY_TEMPO_AT   0x10
#define GUARD_CODE \
    { 0x002cba14u, 0xe2631dffu }, { 0x002cba20u, 0xe2811030u }, { 0x002cba44u, 0xee877a27u }, { 0x002cba4cu, 0xee777a67u }, \
    { 0x002cba54u, 0xe3041109u }, { 0x002cba5cu, 0xedcd7a01u }, { 0x002cba6cu, 0xe3a02005u }, { 0x002cc490u, 0xe303eff0u }, \
    { 0x002cc4b4u, 0xeec77a27u },      /* the panel: place / middle - 1, or place / the rest above it; key 0x4109, a number, op 5 */ \
    { 0x0027aa7cu, 0xe3042109u }, { 0x0027aa80u, 0xe1530002u }, { 0x0027aa8cu, 0xeafff474u }, { 0x00277c70u, 0xe203300fu }, \
    { 0x00277c74u, 0xe3530005u }, { 0x00277c88u, 0xe5913010u }, { 0x00277c9cu, 0xe5843044u }, { 0x00277cb8u, 0xebf73082u },      /* the deck: op 5, the number at +0x10, kept and given to setTempoSlider */ \
    { 0x002f71d4u, 0xedd17a04u },      /* a computer gets the same number */ \
    { 0x00044248u, 0xe92d40f8u }, { 0x0004424cu, 0xe1a05001u }, { 0x00044250u, 0xe59f4090u }, { 0x000599d8u, 0xe590300cu }, \
    { 0x000599dcu, 0xe5902010u }, { 0x000599f4u, 0x15d00e77u }      /* isTempoCtrlAvailable; plays now */
/* ---- telemetry: what else it reads of a deck's mixer channel, read only (CODE, 2026-12-23) ----
 * On top of MIX_CODE, in the same InputChannel: the COLOR knob 0..1 is SoundColorFx +0x10 of the effect at +0x28
 * (getSoundColorFxColor 0x77cfc), the chosen Color FX +0x44 (getSoundColorFxType 0x77ca0; 0 off, 1 filter, 2 noise,
 * 3 dub echo, 4 pitch), TRIM 0..1 at IC_TRIM (setDigitalTrim 0x77e98 -> Trim::setValue 0x9c984 stores it at +0), the
 * channel fader's curve 0..2 at +0x120 (0x5281c) and the cross fader's 0..3 at +0x154 (setCrossFaderCurve 0x78244).
 * The curves themselves, 1024 u16 of 32767ths each: channel fader 0x3c6288 + 0x800 * curve, read backwards; cross
 * fader: IC_XF_TABLE. */
#define IC_CFX             0x28u
#define IC_CFX_TYPE        0x44u
#define IC_FADER_CURVE     0x120u
#define IC_XF_CURVE        0x154u
#define IC_READ            0x160u                /* bytes: all of the above and of MIX_CODE in one reading */
#define CFX_COLOR          0x10u
#define TELE_CODE \
    { 0x77cfcu, 0xe5903028u, 0xe5930010u }, { 0x77ca0u, 0xe5900044u, 0xe12fff1eu }, { 0x77e98u, 0xe28000c0u, 0xea0092b8u }, \
    { 0x9c9b8u, 0xe5801000u, 0xee477a26u }, { 0x5281cu, 0xe5930120u, 0xe8bd80f8u }, { 0x7827cu, 0xe5801154u, 0xe3530001u }

/* ---- the FX page (src/mods/beatx/fx_play.c, fx_beat.c) ---- All of it CODE; nothing of it was tried on a unit yet.
 * BeatEffectManager: the current effect's object at +8 (its own words: xrr_bfx.c, beatx.c), the type it goes to at +0x38, 0 = OFF. The
 * object keeps the BEAT button at +0x40: 0..11 = 1/16 1/8 1/4 1/2 3/4 1 2 4 8 16 32 64 beats (the table is at 0x3ca7d0). */
#define BEM_OBJ            8
#define BEM_TYPE_NEXT      0x38
#define BE_BUTTON          0x40
#define A_BE_GETBUTTON     0x0006ad94u           /* BeatEffectManager::getBeatEffectBeatButton() */
#define BE_GETBUTTON_W0    0xe5903008u           /* ldr r3, [r0, #8]  */
#define BE_GETBUTTON_W1    0xe5930040u           /* ldr r0, [r3, #64] */
#define A_BE_ISON          0x0006ac2cu           /* BeatEffectManager::isBeatEffectOn() */
#define BE_ISON_W0         0xe5903008u           /* ldr r3, [r0, #8]   */
#define BE_ISON_W1         0xe5d30038u           /* ldrb r0, [r3, #56] */
#define FX_BX_LR           0xe12fff1eu
/* dsp::BpmManager, a static object: whose tempo the Beat FX has (0 / 1, -1 = nobody's; for MASTER, MIC and AUX too), and
 * that tempo x 100, 0xffffffff = none (the player then takes 12000). */
#define BPMMGR_OBJ         0x010d64c0u
#define BPMMGR_DECK        8
#define BPMMGR_TEMPO       0x14
#define A_BPMMGR_GET       0x0004dfd4u           /* BpmManager::getInstance() */
#define BPMMGR_GET_W0      0xe92d4038u           /* push {r3, r4, r5, lr}  */
#define BPMMGR_GET_W1      0xe59f40a8u           /* ldr r4, [pc, #168]     */
#define A_BPMMGR_CELLS     0x0004e088u           /* its two words: the guard, the object */
#define BPMMGR_GUARD       0x010d64bcu
#define A_BPMMGR_X100      0x000508d8u           /* BpmManager::getBfxBpmNoCheck() */
#define BPMMGR_X100_W2     0xe5903014u           /* ldr r3, [r0, #20]      */
#define BPMMGR_X100_W3     0xe5910000u           /* ldr r0, [r1]           */
/* ---- automix: a channel's volume and bass in software (fade.c) ----
 * CODE, rbp 1.08, read 2026-12-23. MixerEngine::update 0x53e90 (audio thread, one block, 44100 Hz) calls update of
 * every input channel through its vtable, then the output channels, then updateOnAir. MixerChannel::update 0x79b08 is
 * used by the two deck channels only (AUX, MIC and USB have their own). In it: source gain and TRIM into the buffer at
 * +0x1c, EQ, Color FX; +0x20 = +0x1c * fader * crossfader; +0x24 = +0x1c * headphone CUE; Beat FX last, on +0x20.
 * getAudioData(kind) 0x77564 gives the buffer at (kind + 6) * 4: MasterOutChannel::update adds up kind 2 (+0x20),
 * HeadphoneChannel::update kind 3 (+0x24) of the deck channels. They are its only two callers.
 * Not used, DjEngineIF::setDigitalTrim: it is the TRIM knob's own value (ui::MixerChInnards::onEv_Trim 0x24a9d4 writes
 * it, so the next turn of the knob wins), it sits before the EQ and the headphones, its table 0x3d2548 has 256 steps
 * of up to 6 dB, and nothing puts the old value back if we stop. The fader's setter 0x7805c has the same faults
 * except the headphones. A new value is reached in 147 samples (TRIM) or 88 (fader); the last of them jumps by what
 * is left of the movement before, 1/147 or 1/88 of it (the setters subtract the old step once: 0x7807c, 0x9c9a4).
 * The hand: every knob and fader is one key event through IKeyManager::onKey 0x2ef118 (our key hook's slot), op 5, value
 * 0..1 at +0x10, deck 1 / 2 at +0x0a: TRIM 0x5018, HI 0x5019, MID 0x501a, LOW 0x501b, fader 0x501d (ui::Mixer::
 * asEventCode 0x2475d0); then MixerSkeleton::onKeyEvent 0x2b881c and one handler each, which only sets the value. */
#define MIXCH_SLOT_UPDATE  (MIXCH_VPTR + 8u)     /* vtable word of MixerChannel::update                          */
#define A_MIXCH_UPDATE     0x00079b08u           /* mixerengine::MixerChannel::update(int samples)               */
#define IC_OUT             0x20u                 /* InputChannel: Float2 *, what the master adds                 */
#define FADE_CODE \
    { 0x79b08, 0xe92d4038 }, { 0x79b0c, 0xe1a04001 }, { 0x79b10, 0xe1a05000 },      /* update: this in r0, samples in r1 */ \
    { 0x79b2c, 0xebffff9b }, { 0x79b3c, 0xeafffdb2 },                               /* updateInput, then updateFilter    */ \
    { 0x7932c, 0xe594001c }, { 0x79334, 0xe594c020 }, { 0x793c0, 0xe5947024 },      /* the three buffers                 */ \
    { 0x7755c, 0xe5900014 }, { 0x77560, 0xe12fff1e },                               /* getId: the number at +0x14        */ \
    { 0x77564, 0xe2822006 }, { 0x77568, 0xe7903102 },                               /* getAudioData                      */ \
    { 0x550a4, 0xe3a02002 }, { 0x54ccc, 0xe3a02003 },                               /* master kind 2, headphones kind 3  */ \
    { 0x3bece8, 0x0000ac44 }                                                        /* OVER_SAMPLING_RATE 44100          */
/* The hold (hold.c): the values the hand's handlers set, and InputChannel's own setters. TRIM at IC_TRIM, fader at IC_FADER, the
 * EQ knobs at +0x10 + 4 * band (0 HI, 1 MID, 2 LOW) of the EQ object at IC_EQ_ACTIVE; setEqualizerVolume tells the object through
 * its vtable +0x2c, so an EQ style and the isolator are asked too. */
#define A_IC_SETTRIM       0x00077e98u           /* InputChannel::setDigitalTrim(float)          */
#define A_IC_SETFADER      0x0007805cu           /* InputChannel::setChannelFader(float)         */
#define A_IC_SETEQ         0x00077578u           /* InputChannel::setEqualizerVolume(band, float) */
#define IC_EQ_KNOB         0x10u
#define HOLD_CODE \
    { 0x77e98, 0xe28000c0 }, { 0x77e9c, 0xea0092b8 }, { 0x77ea0, 0xe59000c0 },      /* TRIM: Trim::setValue; getDigitalTrim   */ \
    { 0x7805c, 0xeef76a00 }, { 0x78060, 0xee071a90 }, { 0x78064, 0xedc07a49 },      /* fader: the value to +0x124             */ \
    { 0x5274c, 0xe5930124 },                                                        /* getChannelFader                        */ \
    { 0x77578, 0xe59000a8 }, { 0x77580, 0xe080c101 }, { 0x77588, 0xe58c2010 }, { 0x7758c, 0xe593302c },     /* EQ: object, band, value, tell it */ \
    { 0x77598, 0xe59030a8 }, { 0x7759c, 0xe0833101 }, { 0x775a0, 0xe5930010 }       /* getEqualizerVolume                     */

/* ---- the sample pad (src/mods/samples; CODE, not seen on a unit) ----
 * Which key opens it: PlayerInnards::onPhysicalKey 0x27a87c takes HOT CUE (0x4112) only when it is let go (op 2, or 3 after a long
 * press): in hot cue mode op 2 changes A-D / E-H and op 3 does nothing, in the other pad modes both go to hot cue mode. The press and the
 * hold do nothing. BEAT LOOP, BEAT JUMP and SLIP LOOP act on the press. So a HOT CUE that was kept until it is let go is not late.
 * SMP_WORDS: that test on the op. SMP_BEAT_WORDS: the getters for the next beat (above). */
#define SMP_WORDS { \
    { 0x0027aabcu, 0xe5d2300bu }, \
    { 0x0027aac0u, 0xe203100fu }, \
    { 0x0027aac4u, 0xe2411002u }, \
    { 0x0027aac8u, 0xe3510001u } }
#define SMP_BEAT_WORDS { \
    { A_PE_GETPOS, PE_GET_W0 }, { A_PE_GETPOS + 4, PE_GET_W1 }, \
    { A_PE_ISPLAY, PE_GET_W0 }, { A_PE_ISPLAY + 4, PE_GET_W1 }, \
    { A_PL_BEATPOS, PL_BEATPOS_W0 }, { A_PL_BEATPOS + 4, PL_BEATPOS_W1 } }

/* ---- platform/stockui.c: back to the PLAY screen (part playtest) ---- CODE; the numbers 1 and 2 were *seen* on a unit (BROWSE_UI).
 * uiBrowse +0, the screen: 1 PLAY, 2 the list, 3 TAG LIST, 4 track details, 6 UTILITY, 7..9 pages of the same, 10 calibration.
 * BROWSE goes from 2 to 1 and from all others to 2; TAG LIST 3 <-> 1; BACK in 2 and 3 only goes up a folder, and in 1 it OPENS 2
 * (*seen* on a unit, 0.15 s after the press).
 * None of them asks for SHIFT. The way home that needs no key is an event of the UI task: bit 8 of FLG_Ui_Event, raised by the
 * player itself from other threads once a song is loaded (Total_MainLinkMessageProc 0xda868, UiHid_NotifyLoadTrackChange
 * 0x194620). Ui_EventTask then does what BROWSE does in the list: if the screen is not 1, ChangeBrowseMode(1). */
#define UIB_MODE_PLAY      1u
#define UIB_MODE_SERVICE   10u                   /* from here on it is not a DJ's screen: left alone */
#define A_UI_MODE          0x000eb0d4u           /* getBrowseMode() */
#define UI_MODE_CODE       { 0xe30f367cu, 0xe34031e2u, 0xe5930000u }      /* movw, movt r3 = UI_BROWSE; ldr r0, [r3] */
#define A_UI_TASK_HOME     0x001965ccu           /* Ui_EventTask: what it does with bit 8 */
#define UI_TASK_HOME_CODE  { 0xe3130c01u, 0x0affff7eu, 0xe3c33c01u, 0xe58d3000u, 0xebfd52bcu, 0xe3500001u, 0x0a000005u, 0xe3a00001u, 0xebfd2c92u }
#define UI_FLG_HOME        0x100u
#define FLG_UI_EVENT       0x01e29164u           /* the flag's number, 1..32, once the task has made it */
#define A_SET_FLG          0x0012ede0u           /* set_flg(number, bits): 0 = done, less = no such flag. Any thread */
#define SET_FLG_CODE       { 0xe2400001u, 0xe350001fu, 0xe92d4008u, 0x83e00011u, 0x88bd8008u }

/* platform/stockkey.c. A key of the screen: UiKey_KeyPush(kind, down, held, turned, shift) notes it in pushKey[kind], 20 bytes each (+8:
 * 2 = went down, 3 = and is held), then bit 0 of FLG_Ui_Event, as BrowseUiIf::InputKey 0xb8f90 does for ui::BrowseUiIfDpl::onKey 0x2b1c4c.
 * The kinds are from there: MENU 0x020a = 7, BROWSE 0x0208 = 4, knob 0x4206 = 8. Held: UiKey_Menu 0xed1a0 opens UTILITY from every
 * screen, UiKey_EncoderPush 0xecc18 turns GRID ADJUST on or off on the PLAY screen, if IsAbleGridAdjust (a deck has a beat grid). */
#define SK_BROWSE          4
#define SK_MENU            7
#define SK_KNOB            8
#define SK_FLG_KEY         1u
#define A_UIKEY_PUSH       0x000ee618u
#define A_GRID_ABLE        0x000ebe28u           /* 1 = a deck has a grid to adjust. Only reads */
#define GRID_ADJUST_ON     0x01e16ae4u           /* CmnFunc_CmnInfo_GetGridAdjustModeFlg 0x136b60: g_CmnSystemInfo + 0x1538 */
#define SK_PRESS_CODE { \
    { 0x000ee618u, 0xe92d4070u }, { 0x000ee61cu, 0xe1a06100u }, { 0x000ee620u, 0xe086c000u }, { 0x000ee628u, 0xe3500015u }, \
    { 0x000ee630u, 0xe085c10cu }, { 0x000ee644u, 0xe1510000u }, { 0x000ee64cu, 0xe59c3008u }, { 0x000ee654u, 0x0a000019u }, \
    { 0x000ee67cu, 0xe3520000u }, { 0x000ee684u, 0xe59c3008u }, { 0x000ee68cu, 0x13a03003u }, { 0x000ee694u, 0x158c3008u }, \
    { 0x000ee6c0u, 0xe3a03002u }, { 0x000ee6c4u, 0xe58c3008u }, { 0x000ee6f4u, 0x01e32958u }, { 0x000b8fb4u, 0xe1a01002u }, \
    { 0x000b8fb8u, 0xe1a02003u }, { 0x000b8fc0u, 0xe58dc000u }, { 0x000b8fc4u, 0xeb00d593u }, { 0x000b8fd4u, 0xe3a01001u }, \
    { 0x000b8ff8u, 0x01e29164u }, { 0x0012ede0u, 0xe2400001u }, { 0x0012ede4u, 0xe350001fu }, { 0x0012ede8u, 0xe92d4008u } }
#define SK_MENU_CODE { \
    { 0x000ed1c4u, 0x000ed300u }, { 0x000ed300u, 0xe5953008u }, { 0x000ed304u, 0xe3530002u }, { 0x000ed308u, 0x8a000050u }, \
    { 0x000ed450u, 0xe59f30e8u }, { 0x000ed454u, 0xe3a02001u }, { 0x000ed458u, 0xe3a00006u }, { 0x000ed45cu, 0xe5832000u }, \
    { 0x000ed460u, 0xebffd0f5u }, { 0x000ed540u, 0x010d8a28u }, { 0x000ed1c8u, 0x000ed370u }, { 0x000ed370u, 0xe5953008u }, \
    { 0x000ed374u, 0xe3530002u }, { 0x000ed378u, 0x8a000024u }, { 0x000ed414u, 0xe3a00006u }, { 0x000ed41cu, 0xebffd106u } }
#define SK_KNOB_CODE { \
    { 0x000eccd8u, 0xe3500001u }, { 0x000eccdcu, 0x0a000035u }, { 0x000ecdc4u, 0xe5953008u }, { 0x000ecdc8u, 0xe3530002u }, \
    { 0x000ecdd0u, 0xebfffc14u }, { 0x000ecdd4u, 0xe3500000u }, { 0x000ecde0u, 0xeb0035efu }, { 0x000ebe28u, 0xe92d4038u }, \
    { 0x000ebe2cu, 0xe3013610u }, { 0x000ebe30u, 0xe59f4050u }, { 0x000ebe34u, 0xe7943003u }, { 0x000ebe38u, 0xe3530012u }, \
    { 0x000ebe88u, 0x01e291a4u } }
#define SK_GRID_CODE { \
    { 0x00136b60u, 0xe30535acu }, { 0x00136b64u, 0xe34031e1u }, { 0x00136b68u, 0xe3012538u }, { 0x00136b6cu, 0xe7930002u }, \
    { 0x00136b70u, 0xe12fff1eu } }
/* A turn of the knob: BrowseUiIf::InputEncoder 0xb8ffc gives its steps to UiKey_EncoderRotate, which adds them up (more than two at once count
 * twice), and raises bit 1 of FLG_Ui_Event. The UI task: BrowseEncoderRotate 0xee8a0; with GRID ADJUST on CursorGridAdjust 0xe26d4 -> GridAdjust(by)
 * 0xfa638: the active deck's grid offset, in ms, + by. CODE, 2026-12-25, not tried on a unit */
#define A_UIKEY_ROTATE     0x000ee6f8u
#define SK_FLG_TURN        2u
#define SK_TURN_CODE { \
    { 0x000b9048u, 0xe3540008u }, { 0x000b9054u, 0xeb00d5a7u }, { 0x000b9064u, 0xe3a01002u }, { 0x000ee6f8u, 0xe92d4010u }, \
    { 0x000ee70cu, 0xe2843002u }, { 0x000ee710u, 0xe3530004u }, { 0x000ee714u, 0x81a04084u }, { 0x000ee720u, 0xe0844002u }, \
    { 0x000ee724u, 0xe5834000u }, { 0x000ee758u, 0x01e32b10u }, { 0x000ee9b8u, 0xe5950000u }, { 0x000ee9bcu, 0xebffcf44u }, \
    { 0x000e26dcu, 0xeb005fd5u }, { 0x000fa638u, 0xe92d4070u }, { 0x000fa63cu, 0xe1a05000u }, { 0x000fa640u, 0xeb000208u }, \
    { 0x000fa668u, 0xeb0102d4u }, { 0x000fa67cu, 0xe0805005u }, { 0x000fa704u, 0xebff0757u } }

/* ---- the FX page switches a Color FX off (src/mods/beatx/fx_on.c) ---- CODE; not tried on a unit yet.
 * djengine::DjEngineIF::setSoundColorFxType(channel 0 / 1, type), type 0 = off: what the player calls itself when the same COLOR FX
 * button is pressed again (ui::MixerChInnards::onEv_ColorFxSW 0x24ac80, onEv_ColorFxOff 0x24a8f4). The sound has no other state. The
 * four lights do: ui::Mixer::checkLedStat takes them from a record per channel, which counts the COLOR FX again only after a key of the
 * mixer, so after a change of ours it has to be asked for (MXUPD_CODE). Both calls go through MixerEngine (0x52cd4, 0x52d3c) to InputChannel
 * (0x77c78, 0x77ca0): one word, IC_CFX_TYPE, which the sound thread takes over with a fade of its own. */
#define A_DJ_SETCFXTYPE    0x0004b4e0u
#define A_DJ_GETCFXTYPE    0x0004b598u
/* where a channel's COLOR knob stands, 0 .. 1, 0.5 = in the middle: DjEngineIF::getSoundColorFxColor(channel 0 / 1). It asks
 * InputChannel::getSoundColorFxColor, one word of the effect that is there (IC_CFX, CFX_COLOR). The float comes back in r0. CODE. */
#define A_DJ_GETCFXCOLOR   0x0004b700u
#define CFXCOLOR_CODE \
    { 0x4b700u, { 0xe92d40f8u, 0xe1a05001u, 0xe59f4090u, 0xe5940000u } }, { 0x77cfcu, { 0xe5903028u, 0xe5930010u, 0xe12fff1eu, 0u } }
/* ui::Mixer::updateChannelStatus(channel 1 / 2, bool all): writes that record (Mixer +0xb4, 16 bytes a channel) from the engine's own words;
 * all = 1 with the COLOR FX, which the player does in MixerSkeleton::onKey (0x2b8d90) after a key it took. With every refresh of the lights
 * MixerSkeleton::onLedStatAsked (0x2b7664) calls it with 0, on the same thread as checkLedStat after it. CODE. */
#define A_MX_UPDCHANNEL    0x00247ad4u
#define MXUPD_CODE \
    { 0x247ad4u, { 0xe2511001u, 0x412fff1eu, 0xe5d03070u, 0xe1530001u } }, { 0x247ae4u, { 0xd12fff1eu, 0xe590c094u, 0xe59030b4u, 0xe79c0101u } }
#define CFXTYPE_CODE \
    { 0x4b4e0u, { 0xe92d41f0u, 0xe1a05001u, 0xe59f6098u, 0xe1a04002u } }, { 0x4b598u, { 0xe92d40f8u, 0xe1a05001u, 0xe59f4090u, 0xe5940000u } }, \
    { 0x77c78u, { 0xe5903078u, 0xe3530000u, 0x13530005u, 0x05801044u } }

/* ---- the channel level lights show Deck 3 or 4 (src/mods/deckc/dc_meter.c) ---- READ; not tried on a unit yet.
 * The first two words of that record (Mixer +0xb4, 16 bytes a channel) are the channel's level left and right: 20 log10 of the peak, + 21, a whole
 * number, so 21 is full scale. ui::Mixer::checkLedStat takes the louder one: below -24 dark, then one more step with about every 3 to 6 dB, the last
 * above 11 (table 0x46d358 + 0x1b8). It holds the peak itself (MonoLvMeter::getLedValue 0x24819c). */
#define MX_REC             0xb4u
#define MXLEVEL_CODE \
    { 0x2484e8u, { 0xe59530b4u, 0xe2850c01u, 0xe893000cu, 0xe1530002u } }, { 0x24852cu, { 0xe59530b4u, 0xe2850f46u, 0xe5932010u, 0xe5933014u } }

/* ---- platform/stockui.c: back to the PLAY screen (part playtest) ---- CODE; the numbers 1 and 2 were *seen* on a unit (BROWSE_UI).
 * uiBrowse +0, the screen: 1 PLAY, 2 the list, 3 TAG LIST, 4 track details, 6 UTILITY, 7..9 pages of the same, 10 calibration.
 * BROWSE goes from 2 to 1 and from all others to 2; TAG LIST 3 <-> 1; BACK in 2 and 3 only goes up a folder, and in 1 it OPENS 2
 * (*seen* on a unit, 0.15 s after the press).
 * None of them asks for SHIFT. The way home that needs no key is an event of the UI task: bit 8 of FLG_Ui_Event, raised by the
 * player itself from other threads once a song is loaded (Total_MainLinkMessageProc 0xda868, UiHid_NotifyLoadTrackChange
 * 0x194620). Ui_EventTask then does what BROWSE does in the list: if the screen is not 1, ChangeBrowseMode(1). */
#define UIB_MODE_PLAY      1u
#define UIB_MODE_SERVICE   10u                   /* from here on it is not a DJ's screen: left alone */
#define A_UI_MODE          0x000eb0d4u           /* getBrowseMode() */
#define UI_MODE_CODE       { 0xe30f367cu, 0xe34031e2u, 0xe5930000u }      /* movw, movt r3 = UI_BROWSE; ldr r0, [r3] */
#define A_UI_TASK_HOME     0x001965ccu           /* Ui_EventTask: what it does with bit 8 */
#define UI_TASK_HOME_CODE  { 0xe3130c01u, 0x0affff7eu, 0xe3c33c01u, 0xe58d3000u, 0xebfd52bcu, 0xe3500001u, 0x0a000005u, 0xe3a00001u, 0xebfd2c92u }
#define UI_FLG_HOME        0x100u
#define FLG_UI_EVENT       0x01e29164u           /* the flag's number, 1..32, once the task has made it */
#define A_SET_FLG          0x0012ede0u           /* set_flg(number, bits): 0 = done, less = no such flag. Any thread */
#define SET_FLG_CODE       { 0xe2400001u, 0xe350001fu, 0xe92d4008u, 0x83e00011u, 0x88bd8008u }

/* ---- platform/stockrest.c: the PLAY screen's waveforms rest while they are covered (part playtest) ---- CODE.
 * ui_PLAYMODE_Set, before it draws them: bl Ui_CautionIDCheck_Browse; r0 not 0 -> 0x1f6ad4, DS_GR_DestroyWindow of their window
 * (st_ui_playmode_wave_data +0xb8, set to 0) and out. With 0 the window is made again if it is gone, cleared (memset 0x46240) and
 * drawn whole. A box of the player's takes the same way. */
#define SR_SITE            0x001f705cu
#define SR_CHECK           0x000eec04u           /* Ui_CautionIDCheck_Browse(): the number of the box that is up, 0 = none */
#define SR_WORDS           { { 0x1f7060u, 0xe3500000u }, { 0x1f7064u, 0x1afffe9au }, { 0x1f6ad4u, 0xe59400b8u }, { 0x1f6ad8u, 0xe3500000u }, \
    { 0x1f6adcu, 0x0a000003u }, { 0x1f6ae0u, 0xebfd81f8u }, { 0x1f6aecu, 0x058300b8u }, { 0x1f70acu, 0xebf85d84u }, { 0x1f79bcu, 0xe28600b8u }, \
    { 0xeec04u, 0xe92d4038u }, { 0xeec38u, 0xe1a00004u }, { 0xeec3cu, 0xe8bd8038u } }

/* ---- platform/screenrest.c: the player's windows are not put together while they are covered ---- CODE.
 * ui_com_draw, the screen task's round: On_NS_MessageQueue 0x145b4c, then bl DS_GR_UpdateScreen(0), then only copies of what was shown for the next
 * round. DS_HW_UpdateScreen 0x15a990: each layer (+0x34 .. +0x40) and each window (+0x40 .. +0x4c) keeps one box round all that changed
 * (ChangeUpdateArea 0x157aec makes it larger); it copies what is in there and only then sets the box to nothing. So a call that is left
 * out loses nothing. The task sleeps 50 ms less its own time by itself. The same call site was prof's (PROF_UPD_SITE). */
#define SU_SITE            0x00145b54u           /* bl DS_GR_UpdateScreen           */
#define SU_FN              0x0015736cu
#define SU_WORDS           { { 0x145b50u, 0xe3a00000u }, { 0x157374u, 0xe5933010u }, { 0x157378u, 0xe3530000u }, { 0x157388u, 0xeb0038b8u }, \
    { 0x15a9a8u, 0xe7970008u }, { 0x15a9d8u, 0xe2850034u }, { 0x15aa1cu, 0xe5952034u }, { 0x15aa28u, 0xba000002u }, { 0x15ab8cu, 0xe2840040u }, \
    { 0x15abc0u, 0xe2843040u }, { 0x15ac34u, 0xe584a040u }, { 0x15ac40u, 0xe584a04cu }, { 0x15ad3cu, 0xe3a03000u }, { 0x15ad40u, 0xe5853034u }, \
    { 0x15ad4cu, 0xe5853040u } }

/* ---- the master's level (src/mods/warn, read only; CODE, not seen on a unit) ----
 * ui::MasterInnards::getStat 0x2c2d9c fills tMasterStat for the player's screen code: words +0 / +4 = left / right, the peak since it was last cleared, in dB
 * with 21 = full scale (LevelMeter::THRESHOLDS_ 0x3c5788: -25 .. 21; +0x60 of MasterOutChannel holds the peak itself). Mixer::checkLedStat 0x248264 clears it for
 * the level lights. StatWatcher (UIM_STAT_WATCHER) has that record at +0x1c: getMixerOnAirMasterLevel 0x237990 reads it there. */
#define SW_STAT_MASTER     0x1cu
#define MASTER_LEVEL_CODE  { 0x237990u, 0xe590001cu }, { 0x237998u, 0x15d00020u }, { 0x2c2dc0u, 0xe1a02005u }, { 0x2c2dc4u, 0xe2853004u }, { 0x2c2dc8u, 0xebf62853u }

/* ---- views: what the player's PLAY screen says and CDJ View did not (src/mods/cdjview/cdjfeed_more.c) ----
 * CODE, rbp 1.08, read 2026-12-24. The player's screen task copies the cues of a deck (0 / 1) from stUiCueWk_Deck into ui_CntCueData
 * whenever they change (ui_dataIO_Backup_CueData 0x143844): 448 bytes a deck, the ten memory cues at +0x90, 16 bytes each: which
 * picture, flags in the top byte of the second word (2 = there is one), ms. The song's length in ms beside it, for each deck.
 * ui_draw_SetMemoryCueData4Display 0x142838 draws the marks of the overview from it.
 * TIME MODE: ui::Settings 0x10000003 deck 1, 0x10000004 deck 2 (StatWatcher::getKeyTimeMode 0x23cad0): 0x101 = REMAIN, anything
 * else and no entry = the time that went by (ComputeDispTime 0xf79a0 takes it from the length only when that says 1). */
#define A_VC_TABLE         0x01ef079cu           /* ui_CntCueData                          */
#define A_VC_LENGTH        0x01ef17c0u           /* ui_CntCueData_ulMaxTime                */
#define VC_DECK            448u
#define VC_MEMORY          0x90u
#define VC_CUES            10
#define VC_SET             0x02000000u
#define VC_SET_TIME        0x10000003            /* + deck 0 / 1 */
#define VC_TIME_REMAIN     0x101
#define VC_CODE \
    { 0x001438fcu, 0x01ef079cu }, { 0x00143900u, 0x01ef17c0u }, { 0x001438acu, 0xe28710a8u }, { 0x001438b0u, 0xe3a020a0u }, \
    { 0x001438b4u, 0xe2880090u }, { 0x00143880u, 0xe0648184u }, { 0x0014388cu, 0xe0838308u },      /* the copy: 160 bytes to +0x90, deck x 7 x 64 */ \
    { 0x00142a7cu, 0x01ef079cu }, { 0x001428acu, 0xe5d21097u }, { 0x001428b0u, 0xe3110002u }, { 0x001428b8u, 0xe5962098u }, \
    { 0x001429a4u, 0xe2866010u }, { 0x001429a8u, 0xe354000au }      /* the marks: flag 2, ms at +0x98, 16 a cue, ten of them */

/* ---- platform/stockui.c: back to the PLAY screen (part playtest) ---- CODE; the numbers 1 and 2 were *seen* on a unit (BROWSE_UI).
 * uiBrowse +0, the screen: 1 PLAY, 2 the list, 3 TAG LIST, 4 track details, 6 UTILITY, 7..9 pages of the same, 10 calibration.
 * BROWSE goes from 2 to 1 and from all others to 2; TAG LIST 3 <-> 1; BACK in 2 and 3 only goes up a folder, and in 1 it OPENS 2
 * (*seen* on a unit, 0.15 s after the press).
 * None of them asks for SHIFT. The way home that needs no key is an event of the UI task: bit 8 of FLG_Ui_Event, raised by the
 * player itself from other threads once a song is loaded (Total_MainLinkMessageProc 0xda868, UiHid_NotifyLoadTrackChange
 * 0x194620). Ui_EventTask then does what BROWSE does in the list: if the screen is not 1, ChangeBrowseMode(1). */
#define UIB_MODE_PLAY      1u
#define UIB_MODE_SERVICE   10u                   /* from here on it is not a DJ's screen: left alone */
#define A_UI_MODE          0x000eb0d4u           /* getBrowseMode() */
#define UI_MODE_CODE       { 0xe30f367cu, 0xe34031e2u, 0xe5930000u }      /* movw, movt r3 = UI_BROWSE; ldr r0, [r3] */
#define A_UI_TASK_HOME     0x001965ccu           /* Ui_EventTask: what it does with bit 8 */
#define UI_TASK_HOME_CODE  { 0xe3130c01u, 0x0affff7eu, 0xe3c33c01u, 0xe58d3000u, 0xebfd52bcu, 0xe3500001u, 0x0a000005u, 0xe3a00001u, 0xebfd2c92u }
#define UI_FLG_HOME        0x100u
#define FLG_UI_EVENT       0x01e29164u           /* the flag's number, 1..32, once the task has made it */
#define A_SET_FLG          0x0012ede0u           /* set_flg(number, bits): 0 = done, less = no such flag. Any thread */
#define SET_FLG_CODE       { 0xe2400001u, 0xe350001fu, 0xe92d4008u, 0x83e00011u, 0x88bd8008u }

/* ---- part fullmenu: the rest of UTILITY, and its pages opened for us ---- CODE, rbp 1.08, read 2026-12-24.
 * Six more entries of ui::Settings, as in "player's page" above (factory value first):
 *   100 HOT CUE COLOR (80 off, 81 on)   103 ON AIR DISPLAY (113 on, 112 off)   129 CHANNEL FADER CURVE (177 = 2, 176 = 1, 178 = 3)
 *   130 MASTER ATTENUATOR (0, -6, -12 dB)   146 SCREEN SAVER (225 on, 224 off)   160 POWER MANAGEMENT (241 = 20 min, 240 NEVER)
 * Not here: MIXER MODE (133; UTILITY greys it by a rule of its own) and LANGUAGE (144; it also tells the data base). */
#define A_UI_SET_CUECOLOR  0x000dfdb8u           /* 0 off, 1 on */
#define A_UI_SET_ONAIR     0x000dfe9cu           /* 0 off, 1 on */
#define A_UI_SET_CHFADER   0x000e0018u           /* 0, 1, 2 = CURVE 1, 2, 3 */
#define A_UI_SET_MASTERATT 0x000e0064u           /* 0 = -12 dB, 1 = -6 dB, 2 = 0 dB */
#define A_UI_SET_SAVER     0x000e022cu           /* 0 off, 1 on */
#define A_UI_SET_STANDBY   0x000e0278u           /* 0 never, 1 after 20 minutes */
#define PS_CODE2 \
    { 0x000dfdb8u, 0xe59f301cu }, { 0x000dfdd8u, 0xea056341u }, { 0x000dfddcu, 0x0187266cu }, { 0x00238ae8u, 0xe3510001u }, \
    { 0x00238af4u, 0x959f3288u }, { 0x00238af8u, 0x83a05051u }, { 0x00238b04u, 0x90831101u }, { 0x00238b08u, 0x95915058u }, \
    { 0x00238d00u, 0xe3a01064u }, { 0x00238d0cu, 0xea01810du }, { 0x0046b218u, 0x00000050u }, { 0x0046b21cu, 0x00000051u },      /* HOT CUE COLOR */ \
    { 0x000dfe9cu, 0xe59f301cu }, { 0x000dfebcu, 0xea0565c8u }, { 0x000dfec0u, 0x0187266cu }, { 0x002395e8u, 0xe3510000u }, \
    { 0x002395f4u, 0x03a05070u }, { 0x002395f8u, 0x13a05071u }, { 0x00239750u, 0xe3a01067u }, { 0x0023975cu, 0xea017e79u },      /* ON AIR DISPLAY */ \
    { 0x000e0018u, 0xe59f301cu }, { 0x000e0038u, 0xea0569fau }, { 0x000e003cu, 0x0187266cu }, { 0x0023a82cu, 0xe3510002u }, \
    { 0x0023a838u, 0x959f3288u }, { 0x0023a83cu, 0x83a050b1u }, { 0x0023a848u, 0x90831101u }, { 0x0023a84cu, 0x959150e0u }, \
    { 0x0023aa44u, 0xe3a01081u }, { 0x0023aa50u, 0xea0179bcu }, { 0x0046b2a0u, 0x000000b0u }, { 0x0046b2a4u, 0x000000b1u }, \
    { 0x0046b2a8u, 0x000000b2u },      /* CHANNEL FADER CURVE */ \
    { 0x000e0064u, 0xe59f301cu }, { 0x000e0084u, 0xea056ad2u }, { 0x000e0088u, 0x0187266cu }, { 0x0023abd8u, 0xe3510001u }, \
    { 0x0023abe4u, 0x959f3288u }, { 0x0023abe8u, 0x83a05000u }, { 0x0023abf4u, 0x90831101u }, { 0x0023abf8u, 0x95915110u }, \
    { 0x0023adf0u, 0xe3a01082u }, { 0x0023adfcu, 0xea0178d1u }, { 0x0046b2d0u, 0xfffffff4u }, { 0x0046b2d4u, 0xfffffffau },      /* MASTER ATTENUATOR */ \
    { 0x000e022cu, 0xe59f301cu }, { 0x000e024cu, 0xea056fe7u }, { 0x000e0250u, 0x0187266cu }, { 0x0023c1f4u, 0xe3510000u }, \
    { 0x0023c200u, 0x03a050e0u }, { 0x0023c204u, 0x13a050e1u }, { 0x0023c35cu, 0xe3a01092u }, { 0x0023c368u, 0xea017376u },      /* SCREEN SAVER */ \
    { 0x000e0278u, 0xe59f301cu }, { 0x000e0298u, 0xea0570c2u }, { 0x000e029cu, 0x0187266cu }, { 0x0023c5acu, 0xe3510000u }, \
    { 0x0023c5b8u, 0x03a050f0u }, { 0x0023c5bcu, 0x13a050f1u }, { 0x0023c714u, 0xe3a010a0u }, { 0x0023c720u, 0xea017288u }      /* POWER MANAGEMENT */
/* platform/stockkey.c. A key of the screen: UiKey_KeyPush(kind, down, held, turned, shift) notes it in pushKey[kind], 20 bytes each (+8:
 * 2 = went down, 3 = and is held), then bit 0 of FLG_Ui_Event, as BrowseUiIf::InputKey 0xb8f90 does for ui::BrowseUiIfDpl::onKey 0x2b1c4c.
 * The kinds are from there: MENU 0x020a = 7, BROWSE 0x0208 = 4, knob 0x4206 = 8. Held: UiKey_Menu 0xed1a0 opens UTILITY from every
 * screen, UiKey_EncoderPush 0xecc18 turns GRID ADJUST on or off on the PLAY screen, if IsAbleGridAdjust (a deck has a beat grid). */
#define SK_BROWSE          4
#define SK_MENU            7
#define SK_KNOB            8
#define SK_FLG_KEY         1u
#define A_UIKEY_PUSH       0x000ee618u
#define A_GRID_ABLE        0x000ebe28u           /* 1 = a deck has a grid to adjust. Only reads */
#define GRID_ADJUST_ON     0x01e16ae4u           /* CmnFunc_CmnInfo_GetGridAdjustModeFlg 0x136b60: g_CmnSystemInfo + 0x1538 */
#define SK_PRESS_CODE { \
    { 0x000ee618u, 0xe92d4070u }, { 0x000ee61cu, 0xe1a06100u }, { 0x000ee620u, 0xe086c000u }, { 0x000ee628u, 0xe3500015u }, \
    { 0x000ee630u, 0xe085c10cu }, { 0x000ee644u, 0xe1510000u }, { 0x000ee64cu, 0xe59c3008u }, { 0x000ee654u, 0x0a000019u }, \
    { 0x000ee67cu, 0xe3520000u }, { 0x000ee684u, 0xe59c3008u }, { 0x000ee68cu, 0x13a03003u }, { 0x000ee694u, 0x158c3008u }, \
    { 0x000ee6c0u, 0xe3a03002u }, { 0x000ee6c4u, 0xe58c3008u }, { 0x000ee6f4u, 0x01e32958u }, { 0x000b8fb4u, 0xe1a01002u }, \
    { 0x000b8fb8u, 0xe1a02003u }, { 0x000b8fc0u, 0xe58dc000u }, { 0x000b8fc4u, 0xeb00d593u }, { 0x000b8fd4u, 0xe3a01001u }, \
    { 0x000b8ff8u, 0x01e29164u }, { 0x0012ede0u, 0xe2400001u }, { 0x0012ede4u, 0xe350001fu }, { 0x0012ede8u, 0xe92d4008u } }
#define SK_MENU_CODE { \
    { 0x000ed1c4u, 0x000ed300u }, { 0x000ed300u, 0xe5953008u }, { 0x000ed304u, 0xe3530002u }, { 0x000ed308u, 0x8a000050u }, \
    { 0x000ed450u, 0xe59f30e8u }, { 0x000ed454u, 0xe3a02001u }, { 0x000ed458u, 0xe3a00006u }, { 0x000ed45cu, 0xe5832000u }, \
    { 0x000ed460u, 0xebffd0f5u }, { 0x000ed540u, 0x010d8a28u }, { 0x000ed1c8u, 0x000ed370u }, { 0x000ed370u, 0xe5953008u }, \
    { 0x000ed374u, 0xe3530002u }, { 0x000ed378u, 0x8a000024u }, { 0x000ed414u, 0xe3a00006u }, { 0x000ed41cu, 0xebffd106u } }
#define SK_KNOB_CODE { \
    { 0x000eccd8u, 0xe3500001u }, { 0x000eccdcu, 0x0a000035u }, { 0x000ecdc4u, 0xe5953008u }, { 0x000ecdc8u, 0xe3530002u }, \
    { 0x000ecdd0u, 0xebfffc14u }, { 0x000ecdd4u, 0xe3500000u }, { 0x000ecde0u, 0xeb0035efu }, { 0x000ebe28u, 0xe92d4038u }, \
    { 0x000ebe2cu, 0xe3013610u }, { 0x000ebe30u, 0xe59f4050u }, { 0x000ebe34u, 0xe7943003u }, { 0x000ebe38u, 0xe3530012u }, \
    { 0x000ebe88u, 0x01e291a4u } }
#define SK_GRID_CODE { \
    { 0x00136b60u, 0xe30535acu }, { 0x00136b64u, 0xe34031e1u }, { 0x00136b68u, 0xe3012538u }, { 0x00136b6cu, 0xe7930002u }, \
    { 0x00136b70u, 0xe12fff1eu } }

/* ---- deck C: where an extra deck comes in (src/mods/decks/xd_out.c) ---- CODE, 2026-12-24; run in the real program in the
 * emulator, not on a unit.
 * HeadphoneChannel::update(int frames) empties its own buffer (+0x20) and adds up what has CUE on; MIXING, LEVEL and MONO
 * SPLIT come later, in another object. MixerChannel::update(int frames) asks MixerRouteMngr::getPlayerDataPointer(number)
 * for the deck's sound and does everything of that channel with it: TRIM, EQ, Color FX, Beat FX, fader, cross fader, CUE,
 * meter. m_stPlayerOutput: eight times {number, pointer to the sound}, then for each channel a pointer to one of those.
 * Channel fader as a gain, left and right: where it is now +0x108, where it goes +0x100 (updateFilter 0x7920c; it
 * arrives exactly). CUE of the channel: byte +0xbd (isHeadphoneCue 0x79b5c). */
#define HPCH_SLOT_UPDATE   0x003c05a0u           /* vtable word of mixerengine::HeadphoneChannel::update */
#define A_HPCH_UPDATE      0x00054c90u
#define HPCH_BUFFER        0x20u
#define A_MIXCH_UPDATE     0x00079b08u
#define MIXCH_ROUTE        0x010d6cf8u           /* m_stPlayerOutput + 0x40: the entry in use, by channel */
#define ROUTE_SOUND        4u
#define IC_FADE_TO         0x100u
#define IC_FADE_NOW        0x108u
#define IC_CUE_ON          0xbdu
#define HPCH_CODE  { 0x54c90u, 0xe92d40f0u }, { 0x54c94u, 0xe1a06000u }, { 0x54d18u, 0xe5966020u }
#define MIXCH_CODE \
    { 0x79b08u, 0xe92d4038u }, { 0x79b0cu, 0xe1a04001u }, { 0x79b14u, 0xebfff690u }, { 0x79b18u, 0xebffb45eu }, \
    { 0x66c98u, 0xe59f3010u }, { 0x66c9cu, 0xe0833100u }, { 0x66ca0u, 0xe5930040u }, { 0x66ca8u, 0x15900004u }, { 0x66cb0u, 0x010d6cb8u }, \
    { 0x7935cu, 0xedd41b42u }, { 0x7939cu, 0xedc40b42u }, { 0x793a8u, 0x2dd40b40u }, { 0x79b5cu, 0xe5d000bdu }, { 0x7755cu, 0xe5900014u }
/* MixerEngine + 0x30: what comes after that buffer. Where the knobs stand, floats 0 .. 1: MIXING (0 CUE, 1 MASTER) +0x20,
 * the player's own getter for it is at 0x53130; LEVEL +0x24, its setter 0x53144 writes it there. Read only. */
#define ME_PHONES          0x30u
#define PHONES_MIXING      0x20u
#define PHONES_LEVEL       0x24u
#define PHONES_CODE { 0x53130u, 0xe5903030u }, { 0x53138u, 0x15930020u }, { 0x53144u, 0xe5903030u }, { 0x53168u, 0xe5831024u }
/* A channel's sound at +0x20 is what MasterOutChannel::update adds up (InputChannel::getAudioData(.., 2) 0x77564; its list of
 * channels at +0x14 .. +0x18, decks 1 and 2 first), then Beat FX on MASTER, talkover, mic, MASTER knob. That knob as a gain: the
 * object at +0x44, where it goes +8, where it is now +0x10, left and right. A recording is written from the sum before that knob
 * (+0x5c, 0x55220). Measured in the emulator: a song is x 0.2496 in +0x1c and +0x20 with TRIM in the middle and the fader up; the
 * MASTER knob is x 0.269 in the middle and x 1.778 at its end: three songs like that, all at their loudest, fit up to x 1.3. THRU on the cross fader's switch sets both IC_XF_SIDE to 0
 * (ui::XFaderInnards 0x24cc88); the cross fader's place is still written to MO_XFADER then (0x558c4). */
#define MO_CHANNELS        0x14u
#define MO_KNOB            0x44u
#define KNOB_TO            8u
#define KNOB_NOW           0x10u
#define IC_SOUND           0x20u
#define STRIP_GAIN         0.2496f
/* LISTEN (src/mods/listen/ls_out.c): the headphones' way out, HeadPhone::update(int frames, int out): after every sum of the mixer. CODE; the
 * object is the one behind ME_PHONES. Its list of sums, begin and end, at +8: master, headphones and booth, each told by its vtable; it reads
 * the headphones' one at HPCH_BUFFER (OutputChannel::getAudioData 0x55be4). Not run on a unit. */
#define PHONES_SLOT_UPDATE 0x003c2d28u           /* vtable word of mixerengine::HeadPhone::update */
#define A_PHONES_UPDATE    0x000572e4u
#define PHONES_SUMS        8u
#define HPCH_VPTR          0x003c0598u
#define LISTEN_CODE \
    { 0x572e4u, 0xe92d4070u }, { 0x572e8u, 0xe1a04002u }, { 0x572fcu, 0xe1a06001u }, { 0x57024u, 0xe5907008u }, { 0x57044u, 0xe594300cu }, \
    { 0x5697cu, 0xe590a008u }, { 0x56998u, 0xe594300cu }, { 0x55be4u, 0xe5903020u }, { 0x55be8u, 0xe5813000u }, { 0x54d18u, 0xe5966020u }, \
    { HPCH_VPTR, 0x00054db0u }, { 0x53138u, 0x15930020u }, { 0x53168u, 0xe5831024u }
#define MIXJOIN_CODE \
    { 0x55064u, 0xe5908014u }, { 0x5509cu, 0xe5953018u }, { 0x550a4u, 0xe3a02002u }, { 0x55194u, 0xe5953044u }, { 0x551b0u, 0xedd30b04u }, \
    { 0x55208u, 0x2dd30b02u }, { 0x558c4u, 0xe5856064u }, { 0x77564u, 0xe2822006u }, { 0x77568u, 0xe7903102u }, { 0x7755cu, 0xe5900014u }
/* From a position to its sound: with Master Tempo on dsp::TimeStretchManager is so many frames later for each 100 % of
 * tempo; off, or at 0 %, not at all. Measured with a click in the real program in the emulator, -12 to +10 %. */
#define TSM_MT_LATE        1180

/* ---- keep: a deck's song in memory (src/mods/keep). CODE, rbp 1.08, read 2026-12-24; not seen on a unit ----
 * Every byte of a deck's file comes through one place: common::LocalInputStream::read, called only by the page thread of the
 * PageBufferedInputStream around it (write 0x37078, on its own juce thread). fileOpen makes both. A short read before the end puts
 * the page stream into an error it never leaves, so an answer from memory has to come instead of it, not after it.
 * LocalInputStream: FILE * +0x31c, place and length (64 bit) +0x320 / +0x328, "seek first" +0x330. */
#define LIS_VPTR           0x003a7698u           /* vtable for common::LocalInputStream + 8 */
#define LIS_SLOT_D0        0x003a769cu           /* its deleting destructor: the page stream's destructor calls it, after its thread has ended */
#define LIS_D0             0x000365b0u
#define LIS_SLOT_READ      0x003a76a8u           /* read(void *, int) */
#define LIS_READ           0x000364a8u
#define LIS_PATH           4u                    /* char[0x316], the path it was made with (0x36614) */
#define LIS_FILE           0x31cu
#define LIS_POS            0x320u
#define LIS_LEN            0x328u
#define LIS_SEEK           0x330u
#define PBS_PAGE           0x40u                 /* PageBufferedInputStream: bytes of a page, 12,288 */
#define PBS_SOURCE         0x58u                 /* PageBufferedInputStream: its LocalInputStream */
#define PBS_AT             0x60u                 /* s64: the byte of the file the decoder reads next (read 0x3691c) */
/* s32: what its page thread's last read gave. 0 = go on, -2 = again in 100 ms. -1 (a read that came up short) and -3: the thread (run 0x37790)
 * reads nothing any more, read() answers -1 for every page that is not there, isReady() says yes. Nobody but that thread writes it, and only
 * run()'s first lines set it to 0. It is deleted (0x3681c) after its thread has ended, and it deletes its LocalInputStream before itself */
#define PBS_STATE          0x74cu
/* s32: the last page, counted from 0, of the run that is in its own memory round the decoder's place, -1 = none (write 0x37078). A song has 512 pages of
 * 12,288 bytes there, in the player's static memory and not on the stick: up to 3 MB ahead of the decoder and 3 MB behind; a file under 6 MB is there whole */
#define PBS_LAST           0x724u
/* common::PcmReader, one for each deck, never deleted. s32: what notifyDecodeError 0x3ca64 was told last; a read that came up short is
 * PCMR_NOREAD. As long as it is not 0 the decoder's thread (run, 0x3bb98) only sleeps: it is for ever, only the next song sets it to 0 */
#define PCMR_ERROR         0x140d9e8u
#define PCMR_NOREAD        (-6)
/* common::AbstractFileReader: who hears of a read that failed, the deck's PcmReader + 0x20; its [2] is notifyDecodeError. FileReadWav::fileRead tells it
 * at 0x35c3c, with PCMR_NOREAD and 0. The decoder then does not count that piece as decoded */
#define READER_TELLS       0x34u
#define PCMR_TOLD          0x0003ca5cu
/* s32: what it has told already. All of the player's readers (MP3 0x32c30, AAC, WAV 0x35c3c ..) tell PCMR_NOREAD once for a song: every later read that
 * fails is silence, and counts as decoded. Only opening a song sets it to 0 */
#define READER_TOLD        0x38u
/* Its copy of the ENGINE's track info (djengine::StTrackInfo): the path, then from +0x318 on node, stick, list, 0 (u8 each) and the song's number (u32).
 * The SCREEN's (ui::TrackInfo) has the same 8 bytes at +0x314; PlayerInnards::onEv_Load 0x275738 copies them over. Until test14 the stick was read at
 * +0x315 here, which is the end of the path, always 0: no song was ever kept. So these two are taken out of the player's own instructions, and
 * KEEP_CODE asks the running program for the same words */
#define STI_KIND_WORD      0xe5d52319u           /* 0x39398 in PcmReader::waitForLoading(const StTrackInfo &): ldrb r2, [r5, #kind] */
#define STI_FROM_WORD      0xe5953320u           /* 0x2ec68 in AbstractFileReader::fileOpen(const StTrackInfo &): ldr r3, [r5, #from] */
#define PBS_TRACK_WORD     0xe2860068u           /* 0x36dc4 in the page stream's constructor: add r0, r6, #copy */
#define PBS_TRACK          (PBS_TRACK_WORD & 0xffu)
#define PBS_KIND           (PBS_TRACK + (STI_KIND_WORD & 0xfffu))      /* u8: device kind, 2 = USB1, 3 = USB2 */
#define PBS_FROM           (PBS_TRACK + (STI_FROM_WORD & 0xfffu))      /* s32: 0 or 2 = a file, anything else comes over LINK and has another stream (RemoteInputStream) */
#define READER_FILE        0x694u                /* ReaderOwner's song (PCMR_FILE): its file reader; that one's stream at WAV_STREAM_OFF */
/* ui::UsbStorageManager, one for each socket: request_play_unload(this, deck) is what a pulled stick (state 3) and USB STOP (state 4)
 * both come to: step 1 -> 2, then PlayerSkeleton::emergency or ::unload. The deck answers with ui::Player::notifyEmergencyResult(looping,
 * done), which tells every manager (0x2964d0: step 2 -> 0; when both decks are through, the mute ends, the library lets go, umount). */
/* DbProxy::reqDetach(usb, pulled) tells the library that the stick has gone, once both decks have answered (CODE: calls at 0x296418, 0x296594, 0x2966c0).
 * pulled = 1: it asks UI_EMLOOP for each deck of that stick, and one that says yes keeps title, waveform and record. 0, as USB STOP has it: it does not
 * ask, it empties them (0xd95c0, 0xd9984, 0xdb6fc, 0xdbcb8), also those of a deck that plays on. The third word is relative to pc: only two may move */
#define DB_DETACH          0x002b3310u
#define DB_DETACH_W0       0xe92d41f0u
#define DB_DETACH_W1       0xe1a05000u
#define USM_UNLOAD         0x002956e0u           /* request_play_unload(this, deck 0/1) */
#define USM_UNLOAD_W0      0xe0802001u
#define USM_UNLOAD_W1      0xe92d4010u
#define USM_STEP           0x95u                 /* + deck */
#define USM_KIND           0x3b0u
#define USM_STATE          0x88u                 /* what is going on with the stick */
#define USM_PULLED         3u                    /* it was pulled (notify_usb_remove 0x295c10); USB STOP has another number */
#define USM_FLAGS          0x3d0u                /* bit 1: the player goes to standby, everything is unloaded */
#define USM_PLAYER         0x3d8u                /* + 4 * deck: ui::Player */
#define PLSK_MUTE          0x002450f8u           /* PlayerSkeleton::mute(this, on, device kind): USB STOP pressed mutes the decks of that stick */
#define PLSK_MUTE_W0       0xe92d40f8u
#define PLSK_MUTE_W1       0xe1a04000u
#define UIP_CHANNEL        0x26u                 /* ui::Player: 1 or 2 */
#define UIP_EMRESULT       0x00269a9cu           /* ui::Player::notifyEmergencyResult(this, looping, done): on any thread, it posts itself */
#define EMLOOP_BEATS       0x010d7528u           /* playengine::Player::EMERGENCY_LOOP_BEAT: u16 beats, u16 part of a beat (4, 1; seen in the running program). Read by
                                                  * setAutoBeatLoop 0x82538 and setEmergencyStatus 0x84ca8 when the loop begins, and nowhere else */
#define DJ_EMLOOP          0x000472acu           /* DjEngineIF::setEmergencyLoop(deck): two flags of the Player, the next audio block starts the loop */
#define DJ_EMLOOP_W0       0xe92d40f8u
#define DJ_EMLOOP_W1       0xe1a05001u
#define DJ_BEATLOOP        0x00046b6cu           /* DjEngineIF::setAutoBeatLoop(deck, u16 beats[2] = { beats, part }, quantize, 0): what the pads of BEAT LOOP call, 0x279a94 */
#define DJ_BEATLOOP_W0     0xe92d47f0u
#define DJ_BEATLOOP_W1     0xe1a05001u
#define DJ_LOOPEXIT        0x00045f00u           /* DjEngineIF::exitLoop(deck, 0): what the pad of a running loop calls when it is pressed again, 0x279fe0, and RELOOP/EXIT, 0x278334 */
#define DJ_LOOPEXIT_W0     0xe92d41f0u
#define DJ_LOOPEXIT_W1     0xe1a05001u
/* A loop that is saved in the song (rekordbox: active loop), any length: the audio thread begins it by itself when the deck comes to its first
 * frame (execActiveLoop 0xa14c4), and the way back is not heard however far it is: 2.2 s from there on are kept decoded, like those of a cue. RIG: 64 and
 * 128 beats, WAV and MP3, no gap. The engine keeps it until somebody clears it, also when the next song comes */
#define DJ_SAVELOOP        0x00046a04u           /* DjEngineIF::setActiveLoop(deck, const StCueInfo *) */
#define DJ_SAVECLEAR       0x00046abcu           /* DjEngineIF::clearActiveLoop(deck) */
#define CUE_SIZE           0x338u                /* StCueInfo: u32 ms from +0x318, to +0x324; u16 beats +0x330, part +0x332; u8 there is one +0x334, it is on +0x335 */
#define CUE_FROM           0x318u
#define CUE_TO             0x324u
#define CUE_BEATS          0x330u
#define CUE_SET            0x334u
#define PLAYER_SAVED       0xef0u                /* Player: its ActiveLoop. s32 frames from +8, to +12; u8 +0x14: one is set */
#define SAVED_FROM         8u
#define SAVED_SET          0x14u
#define KEEP_SAVED_CODE \
    { 0x00046a04u, 0xe92d41f0u }, { 0x00046a08u, 0xe1a05001u }, { 0x00046abcu, 0xe92d40f8u }, { 0x00046ac0u, 0xe1a05001u }, { 0x00045f00u, 0xe92d41f0u }, { 0x00045f04u, 0xe1a05001u }, \
    { 0x0007dd78u, 0xe5900ef0u }, { 0x0007dd7cu, 0xea008d5du }, { 0x0007dd84u, 0xe5900ef0u }, { 0x000a1304u, 0xe5d10334u }, { 0x000a1318u, 0xe5d10335u }, { 0x000a1328u, 0xe5912318u }, \
    { 0x000a1338u, 0xe5916324u }, { 0x000a144cu, 0xe5c53014u }, { 0x000a1490u, 0xe5801008u }, { 0x000a14ccu, 0xe5d03015u }, { 0x000a1554u, 0xe5947008u }, { 0x000a1610u, 0xeaff71dfu }
#define DJ_LOOPCUT         0x00046344u           /* DjEngineIF::setLoopCutterDouble(deck, 1 = half as long / 0 = twice): LOOP 1/2X and 2X, for whatever loop runs */
#define DJ_LOOPCUT_W0      0xe92d41f0u
#define DJ_LOOPCUT_W1      0xe1a05001u
/* No deck plays nearer than this to the end of what is decoded, but for the end of the song: TimeStretchFGPR::operate 0x96bfc asks
 * PcmReader::isReady(place) 0x3a218, which wants 8,820 frames after it, and gives silence and the same place again as long as it says no.
 * The stock emergency loop is let through (TimeStretchManager::setEmergency 0x91140), any other loop stands still there */
#define READY_AHEAD        8820
#define PLAYER_LOOPS       0xec0u                /* Player: its LoopStatusManager. +0 the loops, 28 bytes each, +4 how many, +8 u8: it loops now, +12 which one. The first
                                                  * word of a loop points to its in and out, s32 frames, 0x7fffffff = not set (isLooping 0x7d530, getLoopOutPoint 0x7e278) */
#define READER_LENGTH      0x14u                 /* the file reader's own length in frames, for a song without PCMR_FILE_INFO (getLength 0x3e358) */
#define KEEP_LOOP_CODE \
    { 0x0007d530u, 0xe5903ec0u }, { 0x0007d534u, 0xe5d30008u }, { 0x000aa940u, 0xe590300cu }, { 0x000aa944u, 0xe5902000u }, { 0x000aa948u, 0xe0633183u }, { 0x000aa94cu, 0xe0820103u }, \
    { 0x0007e2a0u, 0xe5903000u }, { 0x0007e2a4u, 0xe5930004u }, { 0x0003e358u, 0xe5903004u }, { 0x0003e368u, 0xe593269cu }, \
    { 0x00096c30u, 0xe5933014u }, { 0x00096c3cu, 0x0a00010du }, { 0x0003a724u, 0xe2853d89u }, { 0x0003a728u, 0xe2833034u }, { 0x0003a72cu, 0xe1570003u }
/* What Bpm::getBeatWidthSample 0x7af40 reads, CODE: the grid at PCMR_FILE -> +0x6a0 (ReaderOwner::getBeatPos 0x3e328), searched by
 * getQuantizedBpm with the place the deck plays; without one BpmWaveDataProvider::isDetectedBpm 0x66cc4 / getDetectBpm 0x66cdc at Player
 * +0x10 (its manager +8, the number of its entry +12), else 120.00. Frames = whole ms of 60 s / bpm, x 44.1 */
#define PLAYER_AT          0xe78u                /* Player: s32 frames, where it plays */
#define PLAYER_PLAYS       0xe77u                /* Player: u8, PlayEngine::isPlaying 0x599d8 */
#define PCMR_FILE_BEATS    0x6a0u                /* common::BeatPosition *, see BP_OFFSET */
#define PLAYER_HEARD       0x10u
#define HEARD_BY           8u
#define HEARD_NR           12u
#define HEARD_COUNT        0x80u                 /* the manager: entries, their list; +0x7c u8: not in use now */
#define HEARD_LIST         0x84u
#define HEARD_OFF          0x7cu
#define HEARD_NOT          0x19u                 /* an entry: +0 the detector, +0x19 u8: not valid */
#define HEARD_DONE         0xedu                 /* the detector: u8 done, float bpm x 100 */
#define HEARD_BPM          0xe4u
#define KEEP_BEAT_CODE \
    { 0x000599f4u, 0x15d00e77u }, { 0x0007e928u, 0xe59000c8u }, { 0x0003e328u, 0xe5900004u }, { 0x0003e330u, 0x159006a0u }, { 0x0007ea6cu, 0xe5903e78u }, { 0x0007eac4u, 0xe5930000u }, \
    { 0x0007ead8u, 0xe5934004u }, { 0x0007eaecu, 0xe5935010u }, { 0x0007eaf0u, 0xe5936014u }, { 0x0007eb64u, 0xe59c3004u }, { 0x0007eb80u, 0xe1dc00b2u }, \
    { 0x0007eb98u, 0xf2a605ceu }, { 0x0007eb9cu, 0x3f97384eu }, { 0x0007afb4u, 0x03020ee0u }, { 0x0007afccu, 0x4156e360u }, { 0x0007afd4u, 0x40460cccu }, \
    { 0x00066cc8u, 0xe5900008u }, { 0x00066cd4u, 0xe281100cu }, { 0x00051404u, 0xe5902080u }, { 0x00051410u, 0xe5902084u }, { 0x00051424u, 0xe5d32019u }, \
    { 0x00051430u, 0xe5d0107cu }, { 0x00051440u, 0xe5d300edu }, { 0x00051480u, 0xed937a39u }, { 0x00082690u, 0xe1570008u }, { 0x000826ccu, 0xe1580007u }, \
    { 0x00084eecu, 0xe5925080u }, { 0x00084ef4u, 0xe5920068u }, { 0x00084f00u, 0xe0800005u }
/* UiGetPlayEmergencyLoop(deck): asked by the library's side alone when a stick goes. 1 = the deck keeps its song, title and
 * waveform, marked as one whose stick is away; 0 = all of that is cleared */
#define UI_EMLOOP          0x000df9c0u
#define UI_EMLOOP_W0       0xe92d4008u
#define UI_EMLOOP_W1       0xe1a01000u
#define KEEP_CODE \
    { LIS_VPTR, 0x00036554u }, { 0x000364bcu, 0xe590331cu }, { 0x000364ccu, 0xe5d42330u }, { 0x000364dcu, 0xe5941320u }, { 0x000364f8u, 0xe5c42330u }, \
    { 0x00036404u, 0xe1c540d0u }, { 0x00036da0u, 0xe5867058u }, { 0x00036dc4u, PBS_TRACK_WORD }, { 0x0003e30cu, 0xe3500000u }, { 0x0003e310u, 0x15900694u }, \
    { 0x0027574cu, 0xe281afc5u }, { 0x002757dcu, 0xe28d3fc6u }, { 0x002757e0u, 0xe8830003u }, { 0x00039398u, STI_KIND_WORD }, { 0x000393a8u, 0xe5d53318u }, { 0x0002ec68u, STI_FROM_WORD }, \
    { 0x000377acu, 0xe584374cu }, { 0x000377d8u, 0xe594374cu }, { 0x000377dcu, 0xe3730001u }, { 0x000377e0u, 0x13730003u }, { 0x000377fcu, 0xe594c040u }, \
    { 0x00037800u, 0xe1c406d0u }, { 0x00036bb8u, 0xe596374cu }, { 0x00036bbcu, 0xe3730001u }, { 0x00036868u, 0xeb0c1a4du }, { 0x0003687cu, 0xe594005cu }, \
    { 0x0003bb90u, 0xe30d39e8u }, { 0x0003bb94u, 0xe3403140u }, { 0x0003bb98u, 0xe7943003u }, { 0x0003bb9cu, 0xe3530000u }, { 0x0003bba0u, 0x1a000075u }, \
    { 0x0003ca68u, 0xe30d39e8u }, { 0x0003ca6cu, 0xe3403140u }, { 0x00037118u, 0xe5943724u }, { 0x00037288u, 0xe5846724u }
#define KEEP_GONE_CODE \
    { 0x002956e8u, 0xe5d23095u }, { 0x00295700u, 0xe5c2c005u }, { 0x00295718u, 0xe5d043d0u }, { 0x0029572cu, 0xe59013b0u }, { 0x00295734u, 0xe7900103u }, \
    { 0x00245168u, 0xe5d73315u }, { UIP_EMRESULT, 0xe92d4070u }, { 0x00269aa0u, 0xe1a04000u }, { 0x00269af4u, 0xe5d41026u }, { 0x00269afcu, 0xe2411001u }, \
    { 0x002964d0u, 0xe92d4038u }, { 0x002964f4u, 0xe5d12095u }, { 0x00296500u, 0x05c123d1u }

/* ---- where a song stands after LOAD (src/mods/songstart; CODE, read 2026-12-26, not seen on a unit) ----
 * Player::eventLoadFile 0x88c18 runs on the deck's own thread (Player::run). The reader has the song, its cues and its grid; PcmReader::waitForLoading
 * waits for the first sound to be decoded, and is the last call before the branch for AUTO CUE. With AUTO CUE on: AutoCue::searchAutoCuePoint(level):
 * at level MEMORY the first memory cue, else, and without one, the first sound (searchCuePoint, one call; 0 found, -2 none in 20 s, -1 another load
 * came, -4 cannot be decoded), then setPosition and the cue buffer; and eventLoadFile sets +0xf14 (cue set by AUTO CUE) and calls backCueStandby(1).
 * At a memory cue the same function moves with jumpPosition and waitForRingBufferReady. INSTANT DOUBLES (+0x7b9) and a song that was loaded with a cue
 * (+0x47c) never get there. Only after all that the deck counts as loaded (+0xe66) and the sound thread plays it.
 * With AUTO CUE off nobody looks for anything. The screen's side (PlayerInnards::onEv_Load) then says what follows the load: a deck that is empty, or
 * plays (+0xe76), or stands at its cue point (+0xecc) starts the new song; any other is paused. It asks isAutoCueOn first: 1 = neither. */
#define SS_ASKS_SITE       0x002759b8u           /* onEv_Load: bl DjEngineIF::isAutoCueOn(engine, deck 0 / 1) */
#define SS_ASKS_FN         0x00047dfcu
#define SS_WAIT_SITE       0x00088f88u           /* eventLoadFile: bl PcmReader::waitForLoading(reader, &Player +0x134, for a cue, 1): 0 = there */
#define SS_WAIT_FN         0x00039350u
#define SS_SOUND_SITE      0x000a2720u           /* searchAutoCuePoint: bl searchCuePoint(AutoCue, &level, &place) */
#define SS_SOUND_FN        0x000a241cu
#define A_AC_SEARCH        0x000a26b0u           /* AutoCue::searchAutoCuePoint(&level): 0 = the cue is set */
#define A_AC_WAITRING      0x000a2240u           /* AutoCue::waitForRingBufferReady(&place): 0, -1, -4 */
#define A_PR_JUMP          0x000385c4u           /* PcmReader::jumpPosition(place) */
#define A_PR_GETCUE        0x0003caecu           /* PcmReader::getCue(0) -> the current cue, its place at +0x20 */
#define A_PL_CUESTAND      0x00085844u           /* Player::backCueStandby(bool) */
#define PCMR_VTBL          0x003a7cc0u
#define SS_PL_TRACK        0x134u                /* Player: the song's StTrackInfo */
#define SS_PL_READER       0xc8u
#define SS_PL_GIVEN        0x47cu                /* u8: loaded with a cue */
#define SS_PL_DOUBLE       0x7b9u                /* u8: INSTANT DOUBLES */
#define SS_PL_LOADING      0xe64u                /* u8, isLoading */
#define SS_PL_LOADED       0xe66u                /* u8, isLoaded */
#define SS_PL_PLAY         0xe76u                /* u8, getPlayPause; play() sets it while a song still loads */
#define SS_PL_ATCUE        0xeccu                /* u8, doesNeedToBackCue */
#define SS_PL_AUTOCUE      0xf10u                /* AutoCue *: +0 Player, +4 reader, +8 on, +12 level */
#define SS_PL_AUTOSET      0xf14u                /* u8, isCueSetByAutoCue */
#define SS_AC_LEVEL        12u
#define SS_CUE_AT          0x20u
#define SS_CODE \
    { SS_ASKS_SITE, 0xebf7490fu }, { SS_WAIT_SITE, 0xebfec0f0u }, { SS_SOUND_SITE, 0xebffff3du },                  /* the three calls */ \
    { SS_ASKS_FN, 0xe92d40f8u }, { 0x002759b0u, 0xe1a01007u }, { 0x002759b4u, 0xe5950030u }, { 0x002759bcu, 0xe3500000u }, { 0x002759f4u, 0x15c5303cu }, \
    { 0x002759f8u, 0x05c5303du }, { 0x0005b33cu, 0xe7930101u }, { 0x0007e880u, 0x15d00008u }, { 0x000599c8u, 0x15d00e76u }, { 0x00059604u, 0x15d00e66u }, \
    { 0x00059630u, 0x15d00e64u }, { 0x000858c4u, 0xe5d43eccu },                                    /* the screen's side, and the deck's state */ \
    { SS_WAIT_FN, 0xe3520000u }, { 0x00088f78u, 0xe1a01005u }, { 0x00088f7cu, 0xe59400c8u }, { 0x00088f80u, 0xe1a0200bu }, { 0x00088f8cu, 0xe2505000u }, \
    { 0x00088f94u, 0xe5d457b9u }, { 0x00088facu, 0xe5d4647cu }, { 0x00088fb8u, 0xe5943f10u }, { 0x00088fc4u, 0xe35a0000u }, \
    { 0x000894b0u, 0xeb00647eu }, { 0x000894c0u, 0xe1a00004u }, { 0x000894c4u, 0xe5c41f14u }, { 0x000894c8u, 0xebfff0ddu },      /* the branch for AUTO CUE */ \
    { SS_SOUND_FN, 0xe92d47f0u }, { 0x000a2424u, 0xe1a07002u }, { 0x000a257cu, 0xe5870000u }, { 0x000a2710u, 0xe1a00004u }, { 0x000a2718u, 0xe1a01006u }, \
    { 0x000a271cu, 0xe1a02005u }, { 0x000a2724u, 0xe3700002u }, { 0x000a273cu, 0xe59d1688u }, { 0x000a27b8u, 0xe5945004u }, \
    { A_AC_SEARCH, 0xe92d4ff0u }, { 0x000a26ccu, 0xe5900000u }, { A_AC_WAITRING, 0xe92d4038u }, { 0x000a2248u, 0xe5915000u }, { 0x0007e890u, 0x1583100cu }, \
    { PCMR_VTBL + 0x2c, A_PR_JUMP }, { PCMR_VTBL + 0x40, A_PR_GETCUE }, { A_PR_JUMP, 0xe92d4038u }, { 0x00038600u, 0xe584c07cu }, { A_PR_GETCUE, 0xe3510008u }, \
    { A_PL_CUESTAND, 0xe92d47f0u }, { 0x00085874u, 0xe5965020u }, { A_PL_SETPOS, PL_SETPOS_W0 }, { A_PL_SETPOS + 4, PL_SETPOS_W1 }, \
    { A_PL_BEATPOS, PL_BEATPOS_W0 }, { A_PL_BEATPOS + 4, PL_BEATPOS_W1 }, { A_PL_TOTLEN, PL_TOTLEN_W0 }, { A_PL_TOTLEN + 4, PL_TOTLEN_W1 }

/* ---- the pauses of a deck's reader (src/mods/fast_load; CODE, read 2026-12-31, not seen on a unit) ----
 * PcmReader::readStream(reader, from, frames) 0x3a8a4 is how every file type is decoded, called by the deck's reader thread alone. It goes in pieces of at
 * most 512 frames and calls nanosleep(1,000,000 ns) before each, at four places (with or without a change of sample rate, a whole piece or the last one).
 * It keeps the PcmReader in r4 from its third word on. Player::setAutoLoadHotCue 0x83e78 (HOT CUE AUTO LOAD), inside eventLoadFile, goes from hot cue to
 * hot cue, one after the other, and wants 97,020 frames before and after each; the reader fills about 225,000 for that. Meanwhile Player +0xe64 is 1 and +0xe66 is 0. */
#define FL_SLEEP_FN        0x0000e6a0u           /* the player's way to nanosleep */
#define FL_SITES           0x0003a960u, 0x0003ab2cu, 0x0003ad5cu, 0x0003af38u
#define PL_HOTLOAD         0x7b8u                /* u8: this load puts the saved hot cues on the pads before the deck counts as loaded (tested at 0x88f6c) */
#define PL_HOTLOAD_AT      0x00088f6cu           /* ldrb of it in eventLoadFile */
#define PL_HOTLOAD_W       0xe5d437b8u
#define FL_CODE \
    { 0x0003a8a4u, 0xe92d4ff0u }, { 0x0003a8acu, 0xe1a04000u },                                      /* readStream: r4 = the reader */ \
    { 0x0003a950u, 0xe58d201cu }, { 0x0003a958u, 0xe1a01006u }, { 0x0003a960u, 0xebff4f4eu }, { 0x0003a964u, 0xe1a00004u }, \
    { 0x0003ab14u, 0xe28d0018u }, { 0x0003ab20u, 0xe58d201cu }, { 0x0003ab2cu, 0xebff4edbu }, { 0x0003ab30u, 0xe1a00004u }, \
    { 0x0003ad34u, 0xe28d0018u }, { 0x0003ad4cu, 0xe58d201cu }, { 0x0003ad5cu, 0xebff4e4fu }, { 0x0003ad60u, 0xe1a00004u }, \
    { 0x0003af20u, 0xe28d0018u }, { 0x0003af2cu, 0xe58d201cu }, { 0x0003af38u, 0xebff4dd8u }, { 0x0003af3cu, 0xe1a00004u }, \
    { FL_SLEEP_FN, 0xe28fc604u }, { 0x0000e6a4u, 0xe28ccaa7u }, { 0x0000e6a8u, 0xe5bcf27cu }, { 0x004b5fdcu, 1000000u },      /* nanosleep, and how long */ \
    { 0x0003b228u, 0xe5943080u }, { 0x00088c34u, 0xe5c06e64u }, { 0x00088c40u, 0xe5c05e66u }, { 0x00088fd8u, 0xe5c43e66u }, { 0x00088fdcu, 0xe5c42e64u }

/* ---- the player's windows, as its screen task lays them over each other (src/mods/gfxtest, read only) ---- CODE, read 2026-12-26.
 * DS_HW_UpdateScreen(layer) 0x15a990. A layer has 164 bytes: +0 bit 30 = there is one; boxes of what changed at +0x34, +0x48 (added to the first) and
 * +0x5c (the background came free there; added too), each x0 y0 x1 y1 and then the address of its limits, four words as well; +0x70 its lowest window;
 * +0x80 the picture memory; +0x88 bit 30 = there is a background picture, +0x8c / +0x8e its width and height (16 bit), +0x98 / +0x9c its place. A window: +4 bit 3 = it is shown, bit 0 = it has a see-through
 * colour; +0x10 how solid; +0x1c its layer; +0x40 its own box (in its own dots), +0x50 the address of its limits; +0x54 / +0x58 its place;
 * +0x84 the next one above it. ChangeUpdateArea 0x157aec(box, other, dx, dy): the box becomes one round both, inside its limits. For each window the
 * layer's box is added to its own, and all of that is copied. One task makes, draws and copies them: there is no lock. */
#define GW_LAYER           0x016e3d28u
#define GW_LAYER_N         164u
#define GW_WORDS           { { 0x15a994u, 0xe3a080a4u }, { 0x15a9b4u, 0xe5952048u }, { 0x15a9dcu, 0xe2851048u }, { 0x15a9f8u, 0xe5952060u }, { 0x15aa10u, 0xe285105cu }, \
    { 0x15aa68u, 0xe5956088u }, { 0x15aa6cu, 0xe3160101u }, { 0x15aa74u, 0xe5950098u }, { 0x15aa78u, 0xe1d548bcu }, { 0x15aa7cu, 0xe595c09cu }, { 0x15aa84u, 0xe1d5a8beu }, \
    { 0x15ab2cu, 0xe5954070u }, { 0x15ab48u, 0xe5944084u }, { 0x15ab54u, 0xe5943004u }, { 0x15ab58u, 0xe3130008u }, { 0x15ab60u, 0xe594501cu }, { 0x15ab64u, 0xe5942054u }, \
    { 0x15ab68u, 0xe5943058u }, { 0x15ab94u, 0xe2622000u }, { 0x15abd4u, 0xe212c001u }, { 0x157b04u, 0xe15c0004u }, { 0x157b34u, 0xe5904010u }, { 0x157b38u, 0xe8941002u }, \
    { 0x15ad74u, GW_LAYER } }

/* ---- the library of the graphics chip, libg2d.so.0.8 of firmware 1.08 (src/mods/gfxtest) ---- CODE, read 2026-12-26: offsets in the library and the
 * first two words there. The player calls the first seven itself, for covers (DecodeScalingJpeg 0x232ab8, resize 0x2329bc). A handle is for the thread
 * that opened it. g2d_finish waits without an end. */
#define G2D_LIB_NAME       "/libg2d.so.0.8"
#define G2D_CODE           { { 0x19ecu, 0xe92d45f0u, 0xe3a04000u },     /* open(void **handle): 0 or -1 */ \
    { 0x4260u, 0xe92d4038u, 0xe2504000u },   /* close(handle)                                     */ \
    { 0x1dd0u, 0xe92d4070u, 0xe2504000u },   /* make_current(handle, 0 = the 2D part)             */ \
    { 0x2688u, 0xe92d4ff0u, 0xe2505000u },   /* blit(handle, from, to): two of 60 bytes           */ \
    { 0x4168u, 0xe92d4030u, 0xe3a03001u },   /* finish(handle)                                    */ \
    { 0x4414u, 0xe92d40f0u, 0xe3a0c001u },   /* alloc(bytes, 1 = cached): 16 bytes, or NULL       */ \
    { 0x4590u, 0xe92d4070u, 0xe2505000u },   /* free(what alloc gave)                             */ \
    { 0x1eacu, 0xe92d4ff0u, 0xe2504000u },   /* clear(handle, where)                              */ \
    { 0x42ecu, 0xe92d4030u, 0xe3500000u } }  /* cache_op(what alloc gave, 1 = write out and forget) */
/* the player starts DirectFB with "no-hardware": the card, 0x83b78 into libdirectfb-1.4.so; +0x10 points into libdirectfb_gal.so; +0x94 is then 0, and so are the
 * five words from +0x1c on (what the driver can do). CODE */
#define DFB_LIB_NAME       "/libdirectfb-1.4.so"
#define DFB_CARD           0x00083b78u

/* ---- TRACK SEARCH back (src/mods/keep/keep_jump.c; CODE, read 2026-12-26, not seen on a unit) ----
 * The key goes to TotalTrackSearch_TrackUpdate_Proc 0xcd744, which asks TotalTrackSearch_JdgTrackBack(deck, &) 0xcd088: 1 = the song before this one, 0 = this one
 * again. 1 when a search runs already (work +0), when the last press is less than 500 ms ago (work +0x1c, time of get_tim), and when the deck stands at 0:00 or at
 * the cue that AUTO CUE has set. For 0, TotalTrackSearch_TrackLoad_RevCurrent_OnTrack 0xcdc78 stops the sound and sends the message of an ordinary LOAD of the same
 * song (0x4b1): all of it is opened, looked up and decoded anew. What the deck does after that load is onEv_Load's, as above ("where a song stands after LOAD"):
 * AUTO CUE off: at 0:00, playing if it played. AUTO CUE on: in standby at the cue it has set.
 * DjEngineIF::backCueToStandby(deck, 0) is what CUE calls while a deck plays (onKey_Cue 0x277b20): it fades out, SYNC goes off, and the deck stands at its cue. */
#define TS_WORK            0x01e13f7cu           /* stTotalTrackSearchWk_Deck, 32 bytes for each deck: s32 +0 a search runs, u32 +0x1c time of the last press */
#define TS_WORK_SIZE       32u
#define TS_WORK_PRESS      0x1cu
#define TS_TIME            0x0013d8c8u           /* CmnFunc_OsTim_GetTime() -> ms */
#define DJ_CUEBACK         0x00045750u           /* DjEngineIF::backCueToStandby(deck 0 / 1, bool) */
#define SS_AC_ON           8u                    /* AutoCue: u8, isAutoCueOn */
#define KEEP_JUMP_CODE \
    { 0x000cd088u, 0xe59f30c8u }, { 0x000cd094u, 0xe7935280u }, { 0x000cd0b0u, 0xe0837280u }, { 0x000cd0b4u, 0xe3a01f7du }, { 0x000cd0b8u, 0xe597001cu }, \
    { 0x000cd0d0u, 0xe587001cu }, { 0x000cd158u, TS_WORK }, { TS_TIME, 0xe52de004u }, { TS_TIME + 4, 0xe24dd00cu }, \
    { DJ_CUEBACK, 0xe92d41f0u }, { DJ_CUEBACK + 4, 0xe1a05001u }, { 0x0005a588u, 0xe92d4070u }, { 0x0005a648u, 0xea009ed4u }, { 0x000821a0u, 0xe92d40f8u }, \
    { A_PL_SETPOS, PL_SETPOS_W0 }, { A_PL_SETPOS + 4, PL_SETPOS_W1 }, { DJ_LOOPEXIT, DJ_LOOPEXIT_W0 }, { DJ_LOOPEXIT + 4, DJ_LOOPEXIT_W1 }, \
    { 0x0007e880u, 0x15d00008u }, { 0x0005b33cu, 0xe7930101u }, { 0x000894c4u, 0xe5c41f14u }, { A_PR_GETCUE, 0xe3510008u }, { PCMR_VTBL + 0x40, A_PR_GETCUE }

#endif
