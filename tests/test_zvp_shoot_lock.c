#include "zvp_core.h"
#include "zvp_abi.h"
#include <assert.h>
#include <stdio.h>

#define CHECK(key, press, expected) \
    assert(zvp_input_process_key(&st, (key), (press), ++now) == (expected))
#define PASS ZVP_ACT_NONE
#define BLOCK ZVP_ACT_CONSUME_SYS

int main(void) {
    zvp_input_state_t st;
    uint64_t now = 0;
    zvp_input_init(&st, 0);
    assert(ZVP_ZOOM_FUNC_DISABLE == 10);
    assert(ZVP_ZOOM_FUNC_SHOOT_LOCK == 27);
    assert(zvp_zoom_func_selectable(ZVP_ZOOM_FUNC_SHOOT_LOCK));
    zvp_input_set_zoom_map(&st, ZVP_ZOOM_FUNC_SHOOT_LOCK, ZVP_ZOOM_FUNC_SHOOT_LOCK);
    zvp_zoom_slot_plan_t plan;
    zvp_zoom_build_slot_plan(st.zoom_w_func, st.zoom_t_func, &plan);
    assert(plan.vslot_used == 0 && plan.w_keycode == 0 && plan.t_keycode == 0);

    /* Unknown / startup context is pass-through. */
    CHECK(ZVP_KEY_ZOOM_W, true, PASS);
    CHECK(ZVP_KEY_ZOOM_W_AUX, true, PASS);
    CHECK(ZVP_KEY_ZOOM_W, false, PASS);
    CHECK(ZVP_KEY_ZOOM_W_AUX, false, PASS);

    /* Confirmed shooting mode (still): both directions, both packet orders, repeat. */
    zvp_input_set_shoot_lock_context(&st, ZVP_SHOOT_CONTEXT_STILL);
    CHECK(ZVP_KEY_ZOOM_W_AUX, true, BLOCK);
    CHECK(ZVP_KEY_ZOOM_W, true, BLOCK);
    CHECK(ZVP_KEY_ZOOM_W, true, BLOCK);
    CHECK(ZVP_KEY_ZOOM_T, true, BLOCK);
    CHECK(ZVP_KEY_ZOOM_T_AUX, true, BLOCK);
    /* Playback transition mid-gesture preserves release ownership. */
    st.playback_active = true;
    CHECK(ZVP_KEY_ZOOM_T_AUX, false, BLOCK);
    CHECK(ZVP_KEY_ZOOM_T, false, BLOCK);
    CHECK(ZVP_KEY_ZOOM_W, false, BLOCK);
    CHECK(ZVP_KEY_ZOOM_W_AUX, false, BLOCK);
    CHECK(ZVP_KEY_ZOOM_T, true, PASS);
    CHECK(ZVP_KEY_ZOOM_T_AUX, true, PASS);
    CHECK(ZVP_KEY_ZOOM_T_AUX, false, PASS);
    CHECK(ZVP_KEY_ZOOM_T, false, PASS);

    /* Stock gesture starting before shoot-ready stays stock until neutral. */
    st.playback_active = false;
    zvp_input_set_shoot_lock_context(&st, ZVP_SHOOT_CONTEXT_UNKNOWN);
    CHECK(ZVP_KEY_ZOOM_W_AUX, true, PASS);
    zvp_input_set_shoot_lock_context(&st, ZVP_SHOOT_CONTEXT_STILL);
    CHECK(ZVP_KEY_ZOOM_W, true, PASS);
    CHECK(ZVP_KEY_ZOOM_W, false, PASS);
    CHECK(ZVP_KEY_ZOOM_W_AUX, false, PASS);
    CHECK(ZVP_KEY_ZOOM_W, true, BLOCK);
    CHECK(ZVP_KEY_ZOOM_W, false, BLOCK);
    CHECK(ZVP_KEY_ZOOM_W, false, PASS); /* orphan release */

    /* Stock menu and unknown context must not suppress zoom. */
    st.native_ui_open = true;
    CHECK(ZVP_KEY_ZOOM_T, true, PASS);
    CHECK(ZVP_KEY_ZOOM_T, false, PASS);
    st.native_ui_open = false;
    zvp_input_set_shoot_lock_context(&st, ZVP_SHOOT_CONTEXT_UNKNOWN);
    CHECK(ZVP_KEY_ZOOM_T, true, PASS);
    CHECK(ZVP_KEY_ZOOM_T, false, PASS);

    /* Confirmed movie and S&Q: both directions lock, playback passes. */
    const zvp_shoot_context_t contexts[] = {ZVP_SHOOT_CONTEXT_MOVIE, ZVP_SHOOT_CONTEXT_SQ};
    for (unsigned i = 0; i < sizeof(contexts)/sizeof(contexts[0]); ++i) {
        zvp_input_set_shoot_lock_context(&st, contexts[i]);
        CHECK(ZVP_KEY_ZOOM_W, true, BLOCK);
        CHECK(ZVP_KEY_ZOOM_W, false, BLOCK);
        CHECK(ZVP_KEY_ZOOM_T_AUX, true, BLOCK);
        CHECK(ZVP_KEY_ZOOM_T, true, BLOCK);
        CHECK(ZVP_KEY_ZOOM_T, false, BLOCK);
        CHECK(ZVP_KEY_ZOOM_T_AUX, false, BLOCK);
        zvp_input_set_shoot_lock_context(&st, ZVP_SHOOT_CONTEXT_PLAYBACK);
        CHECK(ZVP_KEY_ZOOM_W, true, PASS);
        CHECK(ZVP_KEY_ZOOM_W, false, PASS);
    }
    zvp_input_set_shoot_lock_context(&st, ZVP_SHOOT_CONTEXT_NATIVE_UI);
    CHECK(ZVP_KEY_ZOOM_T, true, PASS);
    CHECK(ZVP_KEY_ZOOM_T, false, PASS);
    zvp_input_set_shoot_lock_context(&st, (zvp_shoot_context_t)99);
    CHECK(ZVP_KEY_ZOOM_W, true, PASS);
    CHECK(ZVP_KEY_ZOOM_W, false, PASS);

    /* Plugin menu keeps upstream interception behaviour. */
    st.menu_visible = true;
    CHECK(ZVP_KEY_ZOOM_T, true, BLOCK);
    CHECK(ZVP_KEY_ZOOM_T, false, BLOCK);
    st.menu_visible = false;
    /* Existing global Disable is unchanged, including playback. */
    zvp_input_set_zoom_map(&st, ZVP_ZOOM_FUNC_DISABLE, ZVP_ZOOM_FUNC_STOCK);
    st.playback_active = true;
    CHECK(ZVP_KEY_ZOOM_W, true, BLOCK);
    CHECK(ZVP_KEY_ZOOM_W, false, BLOCK);
    CHECK(ZVP_KEY_ZOOM_T, true, PASS);
    CHECK(ZVP_KEY_ZOOM_T, false, PASS);

    puts("PASS: shooting-only lever policy, 54 routed packet assertions, slot-free mapping");
    return 0;
}
