/* Stock words of the PLAY screen's last steps: the module's own table names them. */
void sim_stock_bars(void);
void sim_stock_bars(void)
{
    static const uint32_t K[][2] = BARS_WORDS;
    for (unsigned i = 0; i < sizeof K / sizeof *K; i++) POKE(K[i][0], K[i][1]);
    POKE(BARS_SITE, 0xeb000000u | (((DS_GR_UNLOCK - BARS_SITE - 8) >> 2) & 0xffffffu));
}
