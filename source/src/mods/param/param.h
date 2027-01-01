/* param.h -- ExtendRR: public interface of the PARAMETER module (src/mods/param).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The AUX knob as the Color FX PARAMETER knob (d23): while the AUX gain switch is
 * OFF, the knob gives one PARAMETER value for all channels, as on Pioneer mixers.
 */
#ifndef XRR_PARAM_H
#define XRR_PARAM_H

/* PARAMETER as a signed amount: -1 (full left) .. 0 (neutral) .. +1 (full right).
 * 0 when the module is off, the switch is not OFF, or the knob is in its centre zone.
 * Safe from any thread, the audio thread included (one aligned load). */
float xrr_param_amount(void);

/* Knob value 0..1 and switch value as the stock handler last saw them (-1 unknown). active: the AUX switch is on OFF.
 * -1 = the knob is not followed (parameter was not on at power-on). */
int   xrr_param_info(float *knob, int *sw, int *att, int *active);

/* xrr_param_there: 1 = the hooks are in, so it can be switched while the player runs. xrr_param_use: the setting has
 * changed (poll thread). */
int   xrr_param_there(void);
void  xrr_param_use(void);
void  xrr_param_refresh(void);                   /* everything once more (poll thread) */
void  xrr_param_away(void);                      /* SHIFT + AUX turned the knob (key thread, src/mods/slip) */
/* What the knob does for PARAMETER right now. -1 = it is not its own. Any thread */
enum { KNOB_WORKS, KNOB_IN_USE, KNOB_CENTRE_ONCE, KNOB_AWAY };
int   xrr_param_why(void);
/* The knob is being turned, or was a moment ago: what it does, in a word for the screen ("PARAM +40"). 1 = t has it, 0 = it rests. Any thread */
int   xrr_param_said(char *t, unsigned n);

/* The knob's raw value (0..1) -> signed amount, with a centre dead zone. */
static inline float xrr_param_map(float v)
{
    const float DZ = 0.02f;                       /* +-2 % of travel around the centre */
    if (!(v >= 0.0f)) v = 0.0f;                   /* also NaN */
    if (v > 1.0f) v = 1.0f;
    float d = v - 0.5f;
    if (d > -DZ && d < DZ) return 0.0f;
    float a = (d > 0.0f ? d - DZ : d + DZ) / (0.5f - DZ);
    return a > 1.0f ? 1.0f : a < -1.0f ? -1.0f : a;
}

#endif
