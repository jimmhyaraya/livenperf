
/* ===== QA ONLY (tests/qa/v20/smk_v20_fake_contract.h): a STAND-IN for Core's 2.0 contract, appended by
 * run_smk_v20.sh to the COPY's lnp_pads.c when QA_V20_FAKE_CONTRACT=1, never to firmware/src. It exists to check the
 * detector and that the contract's cases build and run; it does none of 2.0's behaviour (no automatic assignment, no
 * new STAGE pads, K4 as today), so the cases are expected to fail with it. ===== */
static uint8_t qa_fake_place;
static uint32_t lnp_place_of(uint32_t n)                 /* place n 1..15 -> the song's n-th synth sound (its slot) */
{
    uint32_t i, k = 0;
    if (lnp_cur == LNP_NONE || n < 1u || n > 15u)
        return LNP_NONE;
    for (i = 0; i < LNP_SNDS; i++)
        if (lnp_snd_kind(lnp_song(lnp_cur), i) == LNP_SND_PART && ++k == n)
            return i;
    return LNP_NONE;
}
static void lnp_play_place(uint32_t n)                   /* the selected synth track takes it (no assignment) */
{
    uint32_t s = lnp_place_of(n);
    if (s >= LNP_SNDS)
        return;
    if (song.sel >= NPART)
        song.sel = 0;
    lnp_snd_on(song.sel, s);
    qa_fake_place = (uint8_t)n;
}
#define QA_V20_CHOSEN() qa_fake_place
