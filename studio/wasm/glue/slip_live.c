/* Brake steps the menu offers (slip_live.c's own table). */
EXPORT(studio_brake_steps) int studio_brake_steps(void) { return N_VSA; }
EXPORT(studio_brake_step) int studio_brake_step(int i) { return i >= 0 && i < N_VSA ? VSA_STEPS[i] : -1; }
