/* SPDX-License-Identifier: GPL-2.0-or-later */
DEF_HELPER_2(read_csfr, i32, env, i32)
DEF_HELPER_3(write_csfr, void, env, i32, i32)

DEF_HELPER_FLAGS_2(raise_class_b, TCG_CALL_NO_WG, noreturn, env, i32)
DEF_HELPER_1(check_odd_word, void, env)
DEF_HELPER_2(illegal_jump, noreturn, env, i32)
DEF_HELPER_2(raise_stack_trap, noreturn, env, i32)
DEF_HELPER_1(check_sp_change, void, env)
DEF_HELPER_1(count_delays, void, env)
DEF_HELPER_3(trap, void, env, i32, i32)
DEF_HELPER_1(reti, void, env)

DEF_HELPER_2(load_word, i32, env, i32)
DEF_HELPER_3(load_direct_word, i32, env, i32, i32)
DEF_HELPER_3(store_word, void, env, i32, i32)

DEF_HELPER_4(muldiv, void, env, i32, i32, i32)
DEF_HELPER_5(multiply_two_banks, void, env, i32, i32, i32, i32)
DEF_HELPER_4(muldiv_step, i32, env, i32, i32, i32)

DEF_HELPER_4(mac, void, env, i32, i32, i32)
DEF_HELPER_2(mac_repeat, void, env, i32)
DEF_HELPER_1(mac_limit, i32, env)

DEF_HELPER_2(idle, noreturn, env, i32)
DEF_HELPER_1(idle_wait, noreturn, env)
DEF_HELPER_2(pwrdn, void, env, i32)
DEF_HELPER_1(diswdt, void, env)
DEF_HELPER_1(srvwdt, void, env)
DEF_HELPER_1(einit, void, env)
DEF_HELPER_1(srst, void, env)
