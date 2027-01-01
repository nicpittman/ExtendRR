/* Stock words round the one question before the PLAY screen's waveforms, and that call itself. */
void sim_stock_rest(void);
void sim_stock_rest(void)
{
    static const uint32_t K[][2] = SR_WORDS;
    for (unsigned i = 0; i < sizeof K / sizeof *K; i++) POKE(K[i][0], K[i][1]);
    POKE(SR_SITE, 0xeb000000u | (((SR_CHECK - SR_SITE - 8) >> 2) & 0xffffffu));
}
