/* Stock words of the player's setting and of the place where it asks for the next song (rr108.h AP_SETTING_CODE, AP_NEXT_CODE, AC_CODE, PS_CODE). */
void sim_stock_autoplay(void);
void sim_stock_autoplay(void)
{
    static const uint32_t C[][2] = { AP_SETTING_CODE, AP_NEXT_CODE, AC_CODE, PS_CODE, PS_CODE2 };
    for (unsigned i = 0; i < sizeof C / sizeof *C; i++) POKE(C[i][0], C[i][1]);
}
