/* The song map in Studio: there is no stick with ExtendRR_LOG/songmap.txt, so what it says the first time it says once each time the page is
 * loaded. (Included at the end of galaxy.c.) */
static int once_said;
void gal_once_look(void) { }
int  gal_once_new(void) { return !once_said; }
void gal_once_said(void) { once_said = 1; }
