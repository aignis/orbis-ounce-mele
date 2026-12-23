#include "o2o_tune_hooks.h"
#include "me1_system_settings_table.h"

namespace {

tune_menu::Me1SweepController g_me1_sweep;

bool me1_hook_flush_pending_writes(uint64_t pub_seq) {
    return tune_menu::me1_flush_pending_writes(pub_seq) > 0;
}

void me1_hook_load_extra_config() {
    (void)tune_menu::me1_load_dynres_config();
}

bool me1_hook_save_hot_config(const tune_menu::TuneMenuCore& core) {
    return tune_menu::me1_save_hot_config(core);
}

void me1_hook_sweep_init() {
    g_me1_sweep.init();
}

void me1_hook_sweep_tick(tune_menu::TuneMenuCore& core, uint64_t pub_seq,
                         double now_s, double ms, double draws) {
    g_me1_sweep.tick(core, now_s, draws, ms, pub_seq);
}

bool me1_hook_sweep_is_active() {
    return g_me1_sweep.is_active();
}

bool me1_hook_sweep_is_finished() {
    return g_me1_sweep.is_finished();
}

const tune_menu::O2oTuneGameHooks kMe1TuneHooks{
    &tune_menu::me1_register_system_settings,
    &tune_menu::me1_enqueue_setting_write,
    &tune_menu::me1_enqueue_modified_settings,
    &tune_menu::me1_clear_pending_writes,
    &me1_hook_flush_pending_writes,
    &me1_hook_load_extra_config,
    &tune_menu::me1_default_hot_cfg_path,
    &me1_hook_save_hot_config,
    &tune_menu::me1_dynres_feed_tick,
    &tune_menu::me1_effective_ui_lang_is_es,
    &tune_menu::me1_localize_ui_text,
    &me1_hook_sweep_init,
    &me1_hook_sweep_tick,
    &me1_hook_sweep_is_active,
    &me1_hook_sweep_is_finished,
};

}  // namespace

extern "C" const tune_menu::O2oTuneGameHooks* o2o_tune_get_game_hooks(void) {
    return &kMe1TuneHooks;
}

#ifndef O2O_APP_VERSION
#define O2O_APP_VERSION "0.2.5"
#endif
extern "C" const char* o2o_get_app_version(void) {
    return O2O_APP_VERSION;
}
