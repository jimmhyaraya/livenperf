/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF on VIBE, the screen census build (targets/vibe/tests/screen_census.mjs): the firmware as shipped plus one
 * export, lnp_census_state(), the overlays that change what a page shows (bits) and BROWSE's own screens (bits 16-23).
 * Not shipped: tools/build_vibe.sh builds livenperf.c alone. */
#include "../livenperf/livenperf.c"
__attribute__((export_name("lnp_census_state"))) uint32_t lnp_census_state(void)
{
    uint32_t s = 0;
    s |= (uint32_t)(lnp_stage != 0) << 0 | (uint32_t)(lnp_show != 0) << 1 | (uint32_t)(lnp_show_list != 0) << 2;
    s |= (uint32_t)(lnp_pick != 0) << 3 | (uint32_t)(lnp_ask != 0) << 4 | (uint32_t)(lnp_gd != 0) << 5;
    s |= (uint32_t)(ui.home != 0) << 6 | (uint32_t)(ui.menu != 0) << 7 | (uint32_t)(lnp_pon_on() != 0) << 8;
    s |= (uint32_t)(lnp_usub_on() != 0) << 9 | (uint32_t)(lnp_urn_on() != 0) << 10 | (uint32_t)(lnp_lconf != 0) << 11;
    s |= (uint32_t)(on_drum_page() != 0) << 12 | (uint32_t)(v_help != 0) << 13 | (uint32_t)(lnp_spk != 0) << 14;
    s |= (uint32_t)(ui.sheet != 0) << 15;
    if (cur_page()->graph == GR_BROWSE)
        s |= (lnp_brw_g() & 0xFFu) << 16;
    return s;
}
