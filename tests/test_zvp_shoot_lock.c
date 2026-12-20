#include "zvp_core.h"
#include "zvp_abi.h"
#include <assert.h>
#include <stdio.h>

#define CHECK(key, press, expected) \
    assert(zvp_input_process_key(&st, (key), (press), ++now) == (expected))
#define PASS ZVP_ACT_NONE
#define BLOCK ZVP_ACT_CONSUME_SYS

static void test_observer(void)
{
    zvp_shoot_observation_t o = {.known = ZVP_SHOOT_OBS_REQUIRED,
                               .category = ZVP_SHOOT_CONTEXT_STILL};
    assert(zvp_shoot_observe_context(NULL) == ZVP_SHOOT_CONTEXT_UNKNOWN);
    assert(zvp_shoot_observe_context(&o) == ZVP_SHOOT_CONTEXT_STILL);
    for (unsigned i = 0; i < 8; ++i) {
        o.known = ZVP_SHOOT_OBS_REQUIRED & ~(1u << i);
        assert(zvp_shoot_observe_context(&o) == ZVP_SHOOT_CONTEXT_UNKNOWN);
    }
    o.known = ZVP_SHOOT_OBS_REQUIRED;
    for (unsigned i = 0; i < 2; ++i) {
        o.active = 1u << i;
        assert(zvp_shoot_observe_context(&o) == ZVP_SHOOT_CONTEXT_PLAYBACK);
    }
    for (unsigned i = 2; i < 6; ++i) {
        o.active = 1u << i;
        assert(zvp_shoot_observe_context(&o) == ZVP_SHOOT_CONTEXT_NATIVE_UI);
    }
    o.active = ZVP_SHOOT_OBS_MOVIE;
    assert(zvp_shoot_observe_context(&o) == ZVP_SHOOT_CONTEXT_UNKNOWN);
    o.active |= ZVP_SHOOT_OBS_RECORDING;
    assert(zvp_shoot_observe_context(&o) == ZVP_SHOOT_CONTEXT_MOVIE);
    o.active = ZVP_SHOOT_OBS_RECORDING;
    assert(zvp_shoot_observe_context(&o) == ZVP_SHOOT_CONTEXT_UNKNOWN);
    o.active = ZVP_SHOOT_OBS_MOVIE;
    o.category = ZVP_SHOOT_CONTEXT_MOVIE;
    assert(zvp_shoot_observe_context(&o) == ZVP_SHOOT_CONTEXT_MOVIE);
    o.active |= ZVP_SHOOT_OBS_RECORDING;
    assert(zvp_shoot_observe_context(&o) == ZVP_SHOOT_CONTEXT_MOVIE);
    o.category = ZVP_SHOOT_CONTEXT_SQ;
    assert(zvp_shoot_observe_context(&o) == ZVP_SHOOT_CONTEXT_SQ);
    o.active = 0;
    assert(zvp_shoot_observe_context(&o) == ZVP_SHOOT_CONTEXT_UNKNOWN);
    o.category = ZVP_SHOOT_CONTEXT_UNKNOWN;
    assert(zvp_shoot_observe_context(&o) == ZVP_SHOOT_CONTEXT_UNKNOWN);
    o.known = ZVP_SHOOT_OBS_PB_OPEN;
    o.active = ZVP_SHOOT_OBS_PB_OPEN;
    assert(zvp_shoot_observe_context(&o) == ZVP_SHOOT_CONTEXT_PLAYBACK);
    o.known = 0;
    assert(zvp_shoot_observe_context(&o) == ZVP_SHOOT_CONTEXT_UNKNOWN);
}

static void test_native_gate(void)
{
    zvp_shoot_gate_t gate = {0};
    /* Actual observed createEvent sequence, both directions. */
    for (unsigned d = 0; d < 2; ++d) {
        uint32_t base = d ? ZVP_KEY_ZOOM_W : ZVP_KEY_ZOOM_T;
        assert(!zvp_shoot_gate_route(&gate, base | 4u, 4, true)); /* orphan repeat */
        assert(!zvp_shoot_gate_route(&gate, base | 1u, 4, true)); /* orphan release */
        assert(!zvp_shoot_gate_route(&gate, base | 2u, 3, true)); /* wrong flag */
        assert(!zvp_shoot_gate_route(&gate, base | 3u, 4, true)); /* unknown edge */
        assert(zvp_shoot_gate_route(&gate, base | 2u, 4, true));
        assert(zvp_shoot_gate_route(&gate, base | 6u, 4, false));
        assert(zvp_shoot_gate_route(&gate, base | 4u, 4, false));
        assert(zvp_shoot_gate_route(&gate, base | 8u, 4, false));
        assert(zvp_shoot_gate_route(&gate, base | 1u, 4, false));
        assert(zvp_shoot_gate_route(&gate, base | 5u, 4, false));
        assert(!zvp_shoot_gate_route(&gate, base | 2u, 4, false));
        assert(!zvp_shoot_gate_route(&gate, base | 6u, 4, true));
        assert(!zvp_shoot_gate_route(&gate, base | 4u, 4, true));
        assert(!zvp_shoot_gate_route(&gate, base | 8u, 4, true));
        assert(!zvp_shoot_gate_route(&gate, base | 5u, 4, true));
        assert(!zvp_shoot_gate_route(&gate, base | 1u, 4, true));
    }
    assert(!gate.w && !gate.t);
    assert(!zvp_shoot_gate_route(&gate, ZVP_KEY_PLAY | 2u, 4, true));
    assert(!zvp_shoot_gate_route(&gate, ZVP_KEY_MENU | 2u, 4, true));
    assert(!zvp_shoot_gate_route(&gate, ZVP_KEY_FN | 2u, 4, true));
    assert(!zvp_shoot_gate_route(&gate, ZVP_KEY_ENTER | 2u, 4, true));
    assert(!zvp_shoot_gate_route(&gate, ZVP_KEY_POWER | 2u, 4, true));
    assert(zvp_shoot_gate_route(&gate, ZVP_KEY_ZOOM_W | 2u, 4, true));
    assert(!zvp_shoot_gate_route(&gate, ZVP_KEY_ZOOM_T | 2u, 4, false));
    assert(zvp_shoot_gate_route(&gate, ZVP_KEY_ZOOM_W | 1u, 4, false));
    assert(!zvp_shoot_gate_route(&gate, ZVP_KEY_ZOOM_T | 1u, 4, true));
    for (unsigned context = 0; context <= 5; context++) {
        uint32_t sample = zvp_shoot_gate_sample((zvp_shoot_context_t)context, 1000);
        assert(zvp_shoot_gate_ready(sample, 1000, 0) == (context >= 1 && context <= 3));
        assert(zvp_shoot_gate_ready(sample, 1250, 0) == (context >= 1 && context <= 3));
        assert(!zvp_shoot_gate_ready(sample, 1251, 0)); /* stale */
        assert(!zvp_shoot_gate_ready(sample, 1206, 1000)); /* recent input veto */
        assert(!zvp_shoot_gate_ready(sample, 1005, 1000)); /* transition */
    }
    assert(zvp_shoot_gate_ready(zvp_shoot_gate_sample(ZVP_SHOOT_CONTEXT_STILL,
                                                     UINT32_MAX - 15u), 8, UINT32_MAX - 500u));
    assert(!zvp_shoot_gate_ready(0, 1000, 0));
    /* Reproduce both observed missed-press ages, including timestamp packing. */
    const uint32_t times[][2] = {{78972u, 79178u}, {92914u, 93115u}};
    for (unsigned i = 0; i < 2; ++i) {
        uint32_t now = times[i][1];
        uint32_t sample = zvp_shoot_gate_sample(ZVP_SHOOT_CONTEXT_STILL, times[i][0]);
        bool ready = zvp_shoot_gate_ready(sample, now, now - 500u);
        assert(ready);
        assert(zvp_shoot_gate_route(&gate, ZVP_KEY_ZOOM_W | 2u, 4, ready));
        assert(zvp_shoot_gate_route(&gate, ZVP_KEY_ZOOM_W | 6u, 4, ready));
        assert(zvp_shoot_gate_route(&gate, ZVP_KEY_ZOOM_W | 4u, 4, false));
        assert(zvp_shoot_gate_route(&gate, ZVP_KEY_ZOOM_W | 8u, 4, false));
        assert(zvp_shoot_gate_route(&gate, ZVP_KEY_ZOOM_W | 1u, 4, false));
        assert(zvp_shoot_gate_route(&gate, ZVP_KEY_ZOOM_W | 5u, 4, false));
        assert(!zvp_shoot_gate_ready(sample, now, now - 399u));
        assert(!zvp_shoot_gate_ready(zvp_shoot_gate_sample(ZVP_SHOOT_CONTEXT_PLAYBACK,
                                                         times[i][0]), now, now - 500u));
    }
}

int main(void) {
    test_observer();
    test_native_gate();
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

    puts("PASS: shooting-only lever policy, raw and native event routes, fresh context checks, slot-free mapping");
    return 0;
}
