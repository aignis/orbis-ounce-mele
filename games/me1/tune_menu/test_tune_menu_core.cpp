#include "tune_menu_core.h"
#include "tune_menu_bridge.h"

static int test_mode = 1;
extern "C" int o2o_get_docked_mode() { return test_mode; }
extern "C" void me1_tune_present_tick(uint64_t, double, double, double, double, double, double);
#include "me1_system_settings_table.h"

#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <unistd.h>

using namespace tune_menu;

namespace {

bool near(double a, double b, double eps = 1e-4) {
    return std::fabs(a - b) <= eps;
}

std::string read_text_file(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    assert(in.good());
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

TuneMenuCore make_sample_menu(const std::string& cfg_path, const std::string& flag_path) {
    MenuConfig cfg;
    cfg.config_path = cfg_path;
    cfg.manual_flag_path = flag_path;
    cfg.heartbeat_interval_s = 30.0;
    cfg.telemetry_window_s = 10.0;
    cfg.moving_avg_window_s = 2.0;

    TuneMenuCore menu(cfg);
    menu.add_section({"gpu", "GPU"});
    menu.add_section({"cpu", "CPU"});

    SettingDesc dyn_res;
    dyn_res.key = "gpu.dyn_res";
    dyn_res.section_id = "gpu";
    dyn_res.label = "Dynamic Res";
    dyn_res.description = "Scale internal resolution";
    dyn_res.kind = SettingKind::Bool;
    dyn_res.hot_apply = true;
    dyn_res.original_value = SettingValue::make_bool(false);
    dyn_res.quality_value = SettingValue::make_bool(true);
    dyn_res.has_quality_value = true;
    dyn_res.performance_value = SettingValue::make_bool(true);
    dyn_res.current_value = dyn_res.original_value;
    menu.add_setting(dyn_res);

    SettingDesc scale;
    scale.key = "gpu.res_scale";
    scale.section_id = "gpu";
    scale.label = "Res Scale";
    scale.description = "Internal render scale";
    scale.kind = SettingKind::Float;
    scale.hot_apply = true;
    scale.float_min = 0.50f;
    scale.float_max = 1.00f;
    scale.float_step = 0.10f;
    scale.float_unit = "x";
    scale.original_value = SettingValue::make_float(1.00f);
    scale.quality_value = SettingValue::make_float(0.90f);
    scale.has_quality_value = true;
    scale.balanced_value = SettingValue::make_float(0.80f);
    scale.has_balanced_value = true;
    scale.performance_value = SettingValue::make_float(0.70f);
    scale.current_value = scale.original_value;
    menu.add_setting(scale);

    SettingDesc sched;
    sched.key = "cpu.sched_mode";
    sched.section_id = "cpu";
    sched.label = "Scheduler";
    sched.description = "Job scheduling mode";
    sched.kind = SettingKind::Enum;
    sched.hot_apply = false;
    sched.enum_options = {
        {0, "Balanced"},
        {1, "Throughput"},
        {2, "LowLatency"},
    };
    sched.original_value = SettingValue::make_enum(0);
    sched.performance_value = SettingValue::make_enum(1);
    sched.current_value = sched.original_value;
    menu.add_setting(sched);

    menu.capture_boot_values();
    return menu;
}

void test_navigation_and_editing() {
    auto menu = make_sample_menu("/tmp/tm_nav_unused.cfg", "/tmp/tm_nav_unused.flag");
    assert(!menu.is_open());
    assert(!menu.captures_input());

    // Buttons ignored while closed
    menu.update_input(Btn_R | Btn_A | Btn_X, 0.1);
    menu.update_input(Btn_None, 0.2);
    assert(menu.active_section_index() == 0);
    assert(menu.active_preset() == PresetKind::Original);

    // Open with L3+R3; holding combo across frames must not flicker or switch tabs
    menu.update_input(Btn_StickL | Btn_StickR, 0.3);
    assert(menu.is_open());
    assert(menu.captures_input());
    assert(menu.active_section_index() == 0);
    menu.update_input(Btn_StickL | Btn_StickR, 0.4);
    assert(menu.is_open());
    assert(menu.active_section_index() == 0);
    menu.update_input(Btn_None, 0.5);

    // D-Pad navigation in GPU section (2 items)
    assert(menu.active_setting()->key == "gpu.dyn_res");
    menu.update_input(Btn_DpadDown, 0.6);
    assert(menu.active_setting()->key == "gpu.res_scale");
    menu.update_input(Btn_None, 0.7);

    // Float DpadLeft steps down by 0.10 (1.0 -> 0.9 -> 0.8), DpadRight steps up
    menu.update_input(Btn_DpadLeft, 0.8);
    assert(near(menu.find_setting("gpu.res_scale")->current_value.f, 0.90f));
    // Auto-repeat after 0.40s
    menu.update_input(Btn_DpadLeft, 1.25);
    assert(near(menu.find_setting("gpu.res_scale")->current_value.f, 0.80f));
    menu.update_input(Btn_None, 1.3);
    menu.update_input(Btn_DpadRight, 1.4);
    assert(near(menu.find_setting("gpu.res_scale")->current_value.f, 0.90f));
    menu.update_input(Btn_None, 1.5);

    // Y restores current item to Original
    menu.update_input(Btn_Y, 1.6);
    assert(near(menu.find_setting("gpu.res_scale")->current_value.f, 1.00f));
    menu.update_input(Btn_None, 1.7);

    // A toggles Bool when back on item 0
    menu.update_input(Btn_DpadUp, 1.8);
    assert(menu.active_setting()->key == "gpu.dyn_res");
    menu.update_input(Btn_None, 1.9);
    menu.update_input(Btn_A, 2.0);
    assert(menu.find_setting("gpu.dyn_res")->current_value.b == true);
    menu.update_input(Btn_None, 2.1);

    // R switches to CPU tab, check !hot_apply reload tracking
    menu.update_input(Btn_R, 2.2);
    assert(menu.active_section_index() == 1);
    assert(menu.active_setting()->key == "cpu.sched_mode");
    assert(!menu.needs_reload());
    menu.update_input(Btn_None, 2.3);

    // A cycles Enum (0 -> 1 -> 2 -> 0)
    menu.update_input(Btn_A, 2.4);
    assert(menu.find_setting("cpu.sched_mode")->current_value.i == 1);
    assert(menu.needs_reload());
    assert(menu.pending_reload_count() == 1);
    menu.update_input(Btn_None, 2.5);
    menu.update_input(Btn_A, 2.6);
    assert(menu.find_setting("cpu.sched_mode")->current_value.i == 2);
    menu.update_input(Btn_None, 2.7);
    menu.update_input(Btn_A, 2.8);
    assert(menu.find_setting("cpu.sched_mode")->current_value.i == 0);
    assert(!menu.needs_reload());
    menu.update_input(Btn_None, 2.9);

    // L wraps back to GPU tab
    menu.update_input(Btn_L, 3.0);
    assert(menu.active_section_index() == 0);
    menu.update_input(Btn_None, 3.1);

    // Close with L3+R3
    menu.update_input(Btn_StickL | Btn_StickR, 3.2);
    assert(!menu.is_open());
    assert(!menu.captures_input());
}

void test_presets() {
    auto menu = make_sample_menu("/tmp/tm_preset_unused.cfg", "/tmp/tm_preset_unused.flag");
    assert(menu.active_preset() == PresetKind::Original);
    assert(menu.diff_from_original_count() == 0);

    // Open and press X: Original -> Quality
    menu.set_open(true);
    menu.update_input(Btn_X, 1.0);
    menu.update_input(Btn_None, 1.1);
    assert(menu.active_preset() == PresetKind::Quality);
    assert(menu.diff_from_original_count() == 2);
    assert(menu.find_setting("gpu.dyn_res")->current_value.b == true);
    assert(near(menu.find_setting("gpu.res_scale")->current_value.f, 0.90f));
    assert(menu.find_setting("cpu.sched_mode")->current_value.i == 0);

    // Modify a preset value -> Custom.
    menu.set_value("gpu.dyn_res", SettingValue::make_bool(false), 1.2);
    assert(menu.active_preset() == PresetKind::Custom);
    assert(menu.diff_from_original_count() == 1);

    // Cycle X: Custom -> Original -> Quality -> Custom (restores custom snapshot!)
    menu.update_input(Btn_X, 1.3);
    menu.update_input(Btn_None, 1.4);
    assert(menu.active_preset() == PresetKind::Original);
    assert(menu.diff_from_original_count() == 0);

    menu.update_input(Btn_X, 1.5);
    menu.update_input(Btn_None, 1.6);
    assert(menu.active_preset() == PresetKind::Quality);

    menu.update_input(Btn_X, 1.7);
    menu.update_input(Btn_None, 1.8);
    assert(menu.active_preset() == PresetKind::Balanced);
    assert(near(menu.find_setting("gpu.res_scale")->current_value.f, 0.80f));
    menu.set_value("gpu.dyn_res", SettingValue::make_bool(true), 1.9);
    assert(menu.active_preset() == PresetKind::Custom);
    assert(menu.find_setting("gpu.dyn_res")->current_value.b == true);
    assert(menu.find_setting("cpu.sched_mode")->current_value.i == 0);
}

void test_persistence_and_heartbeat() {
    const std::string dir = "/tmp/tm_test_" + std::to_string(static_cast<long>(::getpid()));
    const std::string cfg_path = dir + "/sub/tune.cfg";
    const std::string flag_path = dir + "/tanda/manual.flag";

    std::remove(cfg_path.c_str());
    std::remove(flag_path.c_str());

    auto menu = make_sample_menu(cfg_path, flag_path);
    bool found = true;
    assert(!menu.load_config("", &found));
    assert(!found);

    // Mutate and save
    assert(menu.set_value("gpu.dyn_res", SettingValue::make_bool(true)));
    assert(menu.set_value("gpu.res_scale", SettingValue::make_float(0.60f)));
    assert(menu.set_value("cpu.sched_mode", SettingValue::make_enum(2)));
    assert(menu.config_dirty());
    assert(menu.save_config());
    assert(!menu.config_dirty());

    // Append unknown/comment lines to verify tolerant parsing
    {
        std::ofstream extra(cfg_path, std::ios::app);
        extra << "# comment line\nunknown.key=123\nbad_no_equals\n";
    }

    auto reloaded = make_sample_menu(cfg_path, flag_path);
    found = false;
    assert(reloaded.load_config("", &found));
    assert(found);
    assert(reloaded.find_setting("gpu.dyn_res")->current_value.b == true);
    assert(near(reloaded.find_setting("gpu.res_scale")->current_value.f, 0.60f));
    assert(reloaded.find_setting("cpu.sched_mode")->current_value.i == 2);
    assert(!reloaded.needs_reload());
    assert(reloaded.active_preset() == PresetKind::Custom);

    // Heartbeat tests: immediate on first tick, throttled <30s, rewritten >=30s
    assert(menu.tick_heartbeat(1734100000, 10.0));
    assert(menu.heartbeat_written());
    assert(read_text_file(flag_path) == "utc=1734100000\nuptime_s=10\n");

    assert(!menu.tick_heartbeat(1734100020, 30.0));
    assert(read_text_file(flag_path) == "utc=1734100000\nuptime_s=10\n");

    assert(menu.tick_heartbeat(1734100030, 40.0));
    assert(read_text_file(flag_path) == "utc=1734100030\nuptime_s=40\n");

    assert(menu.clear_heartbeat());
    assert(!menu.heartbeat_written());

    std::remove(cfg_path.c_str());
    std::remove(flag_path.c_str());
}

void test_telemetry_and_deltas() {
    auto menu = make_sample_menu("/tmp/tm_tel_unused.cfg", "/tmp/tm_tel_unused.flag");

    // Push 12 seconds of samples at 10 Hz (t = 0.1 .. 12.0) under Original preset
    // Steady baseline: 40.0 ms, 1200 draws, cpu_main=15.0, cpu_cp=10.0, gpu=25.0
    for (int i = 1; i <= 120; ++i) {
        const double t = i * 0.1;
        menu.push_telemetry({t, 40.0f, 1200, 15.0f, 10.0f, 25.0f});
    }

    // 10s window at t=12.0 covers [2.0, 12.0] -> 101 samples
    const auto win = menu.telemetry_window();
    assert(win.size() == 101);
    assert(near(win.front().time_s, 2.0));
    assert(near(win.back().time_s, 12.0));

    // 2s moving average at t=12.0 covers (10.0, 12.0] -> 20 samples
    const auto avg = menu.moving_average(2.0);
    assert(avg.sample_count == 20);
    assert(near(avg.avg_ms, 40.0));
    assert(near(avg.avg_draws, 1200.0));
    assert(near(avg.avg_cpu_main_ms, 15.0));
    assert(near(avg.avg_cpu_cp_ms, 10.0));
    assert(near(avg.avg_gpu_ms, 25.0));

    // Original baseline auto-captured while steady under Original preset
    assert(menu.has_original_baseline());
    assert(near(menu.original_baseline().avg_ms, 40.0));

    // Toggle a setting at t=12.0 -> amber marker created, after_ready is false
    menu.set_open(true);
    menu.update_input(Btn_A, 12.0);
    menu.update_input(Btn_None, 12.05);
    const ChangeMarker* marker = menu.latest_change_marker();
    assert(marker != nullptr);
    assert(marker->key == "gpu.dyn_res");
    assert(near(marker->time_s, 12.0));
    assert(!marker->after_ready);
    assert(near(marker->before_2s.avg_ms, 40.0));

    // Push 1.5s of improved samples (30.0 ms, 900 draws, cpu_main=12.0, cpu_cp=8.0, gpu=18.0)
    for (int i = 1; i <= 15; ++i) {
        const double t = 12.0 + i * 0.1;
        menu.push_telemetry({t, 30.0f, 900, 12.0f, 8.0f, 18.0f});
    }
    assert(!menu.latest_change_marker()->after_ready);

    // Push remaining 0.5s up to t=14.0 -> completes 2s post-change window
    for (int i = 16; i <= 20; ++i) {
        const double t = 12.0 + i * 0.1;
        menu.push_telemetry({t, 30.0f, 900, 12.0f, 8.0f, 18.0f});
    }

    marker = menu.latest_change_marker();
    assert(marker != nullptr);
    assert(marker->after_ready);
    assert(marker->after_2s.sample_count == 20);
    assert(near(marker->after_2s.avg_ms, 30.0));
    assert(near(marker->delta.ms, -10.0));
    assert(near(marker->delta.draws, -300.0));
    assert(near(marker->delta.cpu_main_ms, -3.0));
    assert(near(marker->delta.cpu_cp_ms, -2.0));
    assert(near(marker->delta.gpu_ms, -7.0));

    // Delta vs Original baseline matches too
    const auto d_orig = menu.delta_vs_original();
    assert(near(d_orig.ms, -10.0));
    assert(near(d_orig.gpu_ms, -7.0));

    // Visible markers within 10s window
    assert(menu.visible_change_markers(14.0).size() == 1);
    assert(menu.visible_change_markers(25.0).empty());
}

void test_baseline_skips_cold_start_until_scene_stabilizes() {
    auto menu = make_sample_menu("/tmp/tm_cold_unused.cfg", "/tmp/tm_cold_unused.flag");

    // 5 seconds of cold start / loading (draws == 1) must NOT lock Original baseline
    for (int i = 1; i <= 50; ++i) {
        const double t = i * 0.1;
        menu.push_telemetry({t, 34.3f, 1, 2.0f, 1.0f, 1.0f});
    }
    assert(!menu.has_original_baseline());

    // Entering scene (draws == 1735): first 1.5s still mixes with cold-start samples in 2s window
    for (int i = 1; i <= 15; ++i) {
        const double t = 5.0 + i * 0.1;
        menu.push_telemetry({t, 56.8f, 1735, 16.0f, 12.0f, 28.0f});
    }
    assert(!menu.has_original_baseline());

    // Once a full 2s window contains only in-scene samples (draws >= 100), baseline locks cleanly
    for (int i = 16; i <= 21; ++i) {
        const double t = 5.0 + i * 0.1;
        menu.push_telemetry({t, 56.8f, 1735, 16.0f, 12.0f, 28.0f});
    }
    assert(menu.has_original_baseline());
    assert(near(menu.original_baseline().avg_ms, 56.8, 1e-3));
    assert(near(menu.original_baseline().avg_draws, 1735.0));

    const auto d_orig = menu.delta_vs_original();
    assert(near(d_orig.ms, 0.0, 1e-3));
    assert(near(d_orig.draws, 0.0, 1e-3));
}

void test_me1_table_queue_and_hot_cfg() {
    std::array<uint8_t, kFSystemSettingsDataSize> guest_buf{};
    me1_set_guest_override(guest_buf.data(), guest_buf.size());
    me1_clear_pending_writes();

    const std::string hot_cfg = "/tmp/test_me1_tune_hot.cfg";
    std::remove(hot_cfg.c_str());

    MenuConfig cfg;
    TuneMenuCore menu(cfg);
    me1_register_system_settings(menu);

    assert(menu.sections().size() == 4);
    assert(menu.settings().size() == 20);
    assert(me1_system_settings_count() == 36);
    for (size_t i = 0; i < menu.sections().size(); ++i) {
        const size_t n = menu.setting_indices_for_section(i).size();
        assert(n > 0 && n <= 10);
    }

    // Wire on_change to enqueue (never direct-write from input thread, T4665)
    menu.set_on_change([](const SettingDesc& changed) {
        me1_enqueue_setting_write(changed.key, changed.current_value);
    });

    // Apply edits before present flush: guest_buf must still be untouched zeroes
    assert(menu.set_value("DynamicShadows", SettingValue::make_bool(false), 1.0));
    assert(menu.set_value("MaxShadowResolution", SettingValue::make_enum(512), 1.0));
    // DynamicShadows and MaxShadowResolution changed from Original -> 2 pending writes
    assert(me1_pending_write_count() == 2);

    // Enqueue FoliageDrawRadiusMultiplier via explicit float edit & verify untouched guest RAM before flush
    assert(menu.set_value("FoliageDrawRadiusMultiplier", SettingValue::make_float(0.75f), 1.0));
    assert(me1_pending_write_count() == 3);

    int32_t raw_max_shadow = -1;
    std::memcpy(&raw_max_shadow, guest_buf.data() + 0x3f8u, 4);
    assert(raw_max_shadow == 0);  // NOT written before flip/present hook!

    // Coalescing check: changing MaxShadowResolution again keeps count == 3
    assert(menu.set_value("MaxShadowResolution", SettingValue::make_enum(256), 1.1));
    assert(me1_pending_write_count() == 3);

    // Flush atomically at present boundary pub_seq=42
    const size_t flushed = me1_flush_pending_writes(42);
    assert(flushed == 3);
    assert(me1_pending_write_count() == 0);

    uint32_t dyn_shadow_guest = 99;
    std::memcpy(&dyn_shadow_guest, guest_buf.data() + 0x3e4u, 4);
    assert(dyn_shadow_guest == 0);
    std::memcpy(&raw_max_shadow, guest_buf.data() + 0x3f8u, 4);
    assert(raw_max_shadow == 256);
    float foliage_guest = 0.0f;
    std::memcpy(&foliage_guest, guest_buf.data() + 0x3acu, 4);
    assert(near(foliage_guest, 0.75));

    uint64_t applied_pub = 0;
    uint64_t gen = 0;
    assert(me1_lookup_applied_pub("MaxShadowResolution", applied_pub, gen));
    assert(applied_pub == 42);

    // Save and reload /me1/tune-hot.cfg
    assert(me1_save_hot_config(menu, hot_cfg));
    TuneMenuCore reloaded(cfg);
    me1_register_system_settings(reloaded);
    me1_clear_pending_writes();
    assert(me1_load_hot_config(reloaded, hot_cfg));
    const SettingDesc* mr = reloaded.find_setting("MaxShadowResolution");
    assert(mr != nullptr && mr->current_value.i == 256);
    assert(me1_pending_write_count() >= 3);

    std::remove(hot_cfg.c_str());
    me1_clear_pending_writes();
    me1_set_guest_override(nullptr, 0);
}

void test_me1_fixed_resolution() {
    std::array<uint8_t, kFSystemSettingsDataSize> guest{};
    me1_set_guest_override(guest.data(), guest.size());
    me1_clear_pending_writes();
    me1_dynres_reset_state_for_test();
    TuneMenuCore menu(MenuConfig{});
    me1_register_system_settings(menu);
    menu.apply_preset(PresetKind::Performance);
    assert(menu.find_setting("sw2.fps_limit")->current_value.i == 60);
    assert(menu.find_setting("DynResFixedPct")->current_value.f == 66.67f);
    assert(menu.find_setting("DynResUseFixedScale")->current_value.b == true);
    me1_enqueue_modified_settings(menu);
    me1_flush_pending_writes(1);
    SettingValue value{};
    assert(me1_read_guest_setting("DynResUseFixedScale", value) && value.b);
    assert(!me1_dynres_is_auto_mode());
    for (float pct : {50.f, 66.67f, 75.f, 99.98f, 100.f}) {
        me1_enqueue_setting_write("DynResFixedPct", SettingValue::make_float(pct));
        assert(me1_flush_pending_writes(2) == 1);
        assert(me1_read_guest_setting("DynResFixedPct", value));
        assert(value.f == (pct >= 99.95f ? 100.f : pct));
        uint64_t pub = 0, generation = 0;
        assert(me1_lookup_applied_pub("DynResFixedPct", pub, generation) && pub == 2);
    }
    // Lower/upper clamp on fixed percentage
    me1_enqueue_setting_write("DynResFixedPct", SettingValue::make_float(20.f));
    assert(me1_flush_pending_writes(3) == 1);
    assert(me1_read_guest_setting("DynResFixedPct", value) && value.f == 50.f);
    for (size_t i = 0x3b8; i < 0x3c0; ++i) assert(guest[i] == 0);
    // Feed must not write in fixed mode
    me1_dynres_set_sec_per_cycle_override(1e-6);
    me1_dynres_feed_tick(40.0, 4);
    uint32_t feed_raw = 99;
    std::memcpy(&feed_raw, guest.data() + kDynResHostFeedCyclesOffset, 4);
    assert(feed_raw == 0);
    me1_set_guest_override(nullptr, 0);
}

void test_me1_original_auto_dynres() {
    std::array<uint8_t, kFSystemSettingsDataSize> guest{};
    me1_set_guest_override(guest.data(), guest.size());
    me1_clear_pending_writes();
    me1_dynres_reset_state_for_test();

    TuneMenuCore menu(MenuConfig{});
    me1_register_system_settings(menu);
    assert(menu.active_preset() == PresetKind::Original);
    assert(menu.find_setting("DynResUseFixedScale")->current_value.b == false);
    // Float step 8.33 from 50.0 snaps 100.0 to 99.98 inside TuneMenuCore;
    // me1_enqueue_setting_write snaps >=99.95 back to exact 100.0 in guest RAM.
    assert(menu.find_setting("DynResFixedPct")->current_value.f >= 99.95f);

    me1_enqueue_modified_settings(menu);
    me1_flush_pending_writes(10);

    SettingValue v{};
    assert(me1_read_guest_setting("DynResEnabled", v) && v.b);
    assert(me1_read_guest_setting("DynResUseFixedScale", v) && !v.b);
    assert(me1_read_guest_setting("DynResFixedPct", v) && v.f == 100.0f);
    assert(me1_dynres_is_auto_mode());

    auto read_f32 = [&](uint32_t off) {
        float out = 0.0f;
        std::memcpy(&out, guest.data() + off, 4);
        return out;
    };
    assert(near(read_f32(kDynResCurMinPctOffset), 56.0));
    assert(near(read_f32(kDynResCurMaxPctOffset), 100.0));
    assert(near(read_f32(kDynResMinPctPerfOffset), 56.0));
    assert(near(read_f32(kDynResMaxPctPerfOffset), 100.0));
    assert(near(read_f32(kDynResMinPctQualOffset), 56.0));
    assert(near(read_f32(kDynResMaxPctQualOffset), 100.0));
    assert(near(read_f32(kDynResTargetMsOffset), 33.333, 1e-2));
    for (size_t i = 0x3b8; i < 0x3c0; ++i) assert(guest[i] == 0);

    // Target tracks sw2.fps_limit when no file override is present
    me1_enqueue_setting_write("sw2.fps_limit", SettingValue::make_enum(40));
    me1_flush_pending_writes(11);
    assert(near(read_f32(kDynResTargetMsOffset), 25.0, 1e-2));
    me1_enqueue_setting_write("sw2.fps_limit", SettingValue::make_enum(60));
    me1_flush_pending_writes(12);
    assert(near(read_f32(kDynResTargetMsOffset), 16.667, 1e-2));
    me1_enqueue_setting_write("sw2.fps_limit", SettingValue::make_enum(0));
    me1_flush_pending_writes(13);
    assert(near(read_f32(kDynResTargetMsOffset), 33.333, 1e-2));

    // Host feed writes smoothed cycles to 0x277032c (+0x584) and clamps huge spikes
    me1_dynres_set_sec_per_cycle_override(1e-6);  // 1 ms = 1000 cycles
    me1_dynres_feed_tick(40.0, 20);
    uint32_t cycles = 0;
    std::memcpy(&cycles, guest.data() + kDynResHostFeedCyclesOffset, 4);
    assert(cycles == 40000u);
    me1_dynres_feed_tick(500.0, 21);  // clamped to 100ms -> ema = 0.75*40 + 0.25*100 = 55ms
    std::memcpy(&cycles, guest.data() + kDynResHostFeedCyclesOffset, 4);
    assert(cycles == 55000u);
    me1_dynres_feed_tick(0.0, 22);    // ignored
    std::memcpy(&cycles, guest.data() + kDynResHostFeedCyclesOffset, 4);
    assert(cycles == 55000u);

    // File config override with hard clamps (min_pct=20 -> >=56.0 -> eff >=50.4%)
    const std::string dcfg = "/tmp/test_tune_dynres.cfg";
    {
        std::ofstream f(dcfg);
        f << "target_fps=40\nmin_pct=20\nmax_pct=95\nwait_frames=5\nhysteresis_pct=3.0\n";
    }
    assert(me1_load_dynres_config(dcfg));
    me1_enqueue_modified_settings(menu);
    me1_flush_pending_writes(23);
    assert(near(read_f32(kDynResCurMinPctOffset), 56.0, 1e-2));
    assert(near(read_f32(kDynResCurMaxPctOffset), 95.0, 1e-2));
    assert(near(read_f32(kDynResTargetMsOffset), 25.0, 1e-2));
    int32_t wait_f = 0;
    std::memcpy(&wait_f, guest.data() + kDynResWaitFramesOffset, 4);
    assert(wait_f == 5);
    assert(near(read_f32(kDynResHysteresisPctOffset), 3.0, 1e-2));
    std::remove(dcfg.c_str());

    // Switching Ligero -> Original keeps Ligero fixed and restores Original auto
    me1_dynres_reset_state_for_test();
    menu.apply_preset(PresetKind::Performance);
    me1_enqueue_modified_settings(menu);
    me1_flush_pending_writes(24);
    assert(me1_read_guest_setting("DynResUseFixedScale", v) && v.b);
    assert(me1_read_guest_setting("DynResFixedPct", v) && near(v.f, 66.67));
    assert(!me1_dynres_is_auto_mode());

    menu.apply_preset(PresetKind::Portatil);
    me1_enqueue_modified_settings(menu);
    me1_flush_pending_writes(25);
    assert(me1_read_guest_setting("DynResUseFixedScale", v) && v.b);
    assert(me1_read_guest_setting("DynResFixedPct", v) && near(v.f, 66.67));
    assert(!me1_dynres_is_auto_mode());

    menu.apply_preset(PresetKind::Original);
    me1_enqueue_modified_settings(menu);
    me1_flush_pending_writes(26);
    assert(me1_read_guest_setting("DynResUseFixedScale", v) && !v.b);
    assert(me1_dynres_is_auto_mode());
    assert(near(read_f32(kDynResCurMinPctOffset), 56.0));
    assert(near(read_f32(kDynResCurMaxPctOffset), 100.0));

    // Simulate UE3 (0x16c65c7..0x16c666a) resetting target/min/max after load:
    // me1_dynres_feed_tick must detect and re-sync them automatically.
    const float bad_target = 16.667f;
    const float bad_bound = 100.0f;
    std::memcpy(guest.data() + kDynResTargetMsOffset, &bad_target, 4);
    std::memcpy(guest.data() + kDynResCurMinPctOffset, &bad_bound, 4);
    std::memcpy(guest.data() + kDynResCurMaxPctOffset, &bad_bound, 4);
    me1_dynres_set_sec_per_cycle_override(1e-6);
    me1_dynres_feed_tick(20.0, 27);
    assert(near(read_f32(kDynResTargetMsOffset), 33.333, 1e-2));
    assert(near(read_f32(kDynResCurMinPctOffset), 56.0, 1e-2));
    assert(near(read_f32(kDynResCurMaxPctOffset), 100.0, 1e-2));

    // Enqueueing Original overwrites stale non-original guest RAM values
    const int32_t stale_aniso = 1;
    std::memcpy(guest.data() + 0x3a0u, &stale_aniso, 4);
    me1_enqueue_modified_settings(menu);
    me1_flush_pending_writes(28);
    assert(me1_read_guest_setting("MaxAnisotropy", v) && v.i == 2);

    me1_clear_pending_writes();
    me1_dynres_reset_state_for_test();
    me1_set_guest_override(nullptr, 0);

    // Language detection + cfg override + UI EN/ES rule
    me1_set_system_lang_override_for_test(3);   // ES-ES
    assert(me1_resolve_lang_orbis("/tmp/no_such_lang.cfg") == 3);
    assert(me1_effective_ui_lang_is_es() == 1);
    me1_set_system_lang_override_for_test(20);  // ES-419
    assert(me1_effective_ui_lang_is_es() == 1);
    me1_set_system_lang_override_for_test(2);   // FR -> UI English
    assert(me1_resolve_lang_orbis("/tmp/no_such_lang.cfg") == 2);
    assert(me1_effective_ui_lang_is_es() == 0);
    me1_set_system_lang_override_for_test(1);   // EN-US -> UI English
    assert(me1_effective_ui_lang_is_es() == 0);
    const std::string lcfg = "/tmp/test_me1_lang.cfg";
    {
        std::ofstream f(lcfg);
        f << "es\n";
    }
    assert(me1_resolve_lang_orbis(lcfg) == 3);
    {
        std::ofstream f(lcfg);
        f << "fr\n";
    }
    assert(me1_resolve_lang_orbis(lcfg) == 2);
    {
        std::ofstream f(lcfg);
        f << "auto\n";
    }
    assert(me1_resolve_lang_orbis(lcfg) == 1);
    std::remove(lcfg.c_str());
    me1_set_system_lang_override_for_test(-1);
}

void test_me1_profiles() {
    TuneMenuCore menu(MenuConfig{});
    me1_register_system_settings(menu);
    struct Expected { PresetKind profile; int fps; float pct; bool fixed; };
    const Expected profiles[] = {
        {PresetKind::Original, 0, 100.0f, false},
        {PresetKind::Quality, 30, 100.0f, true},
        {PresetKind::Balanced, 40, 83.33f, true},
        {PresetKind::Performance, 60, 66.67f, true},
        {PresetKind::Handheld, 40, 66.67f, true},
    };
    for (const auto& expected : profiles) {
        menu.apply_preset(expected.profile);
        assert(menu.active_preset() == expected.profile);
        assert(menu.find_setting("sw2.fps_limit")->current_value.i == expected.fps);
        assert(near(menu.find_setting("DynResFixedPct")->current_value.f, expected.pct));
        assert(menu.find_setting("DynResUseFixedScale")->current_value.b == expected.fixed);
    }
    assert(menu.set_value("sw2.fps_limit", SettingValue::make_enum(30)));
    assert(menu.active_preset() == PresetKind::Custom);
}

void test_me1_sweep_controller() {
    std::array<uint8_t, kFSystemSettingsDataSize> guest_buf{};
    me1_set_guest_override(guest_buf.data(), guest_buf.size());
    me1_clear_pending_writes();

    const std::string flag_path = "/tmp/test_tune_sweep.flag";
    const std::string out_path = "/tmp/test_tune_sweep.txt";
    const std::string hot_path = "/tmp/test_tune_sweep_hot.cfg";
    std::remove(flag_path.c_str());
    std::remove(out_path.c_str());
    std::remove(hot_path.c_str());

    uint32_t init_dyn = 1;
    std::memcpy(guest_buf.data() + 0x3e4u, &init_dyn, 4);

    MenuConfig cfg;
    cfg.moving_avg_window_s = 0.5;
    TuneMenuCore menu(cfg);
    me1_register_system_settings(menu);
    menu.set_on_change([](const SettingDesc& changed) {
        me1_enqueue_setting_write(changed.key, changed.current_value);
    });

    // Without flag (and force_enable=false), sweep must remain disabled
    Me1SweepController sweep;
    Me1SweepConfig scfg;
    scfg.sweep_flag_path = flag_path;
    scfg.sweep_output_path = out_path;
    scfg.hot_cfg_path = hot_path;
    sweep.init(scfg);
    assert(!sweep.is_active());

    // Now test active sweep (using short windows so unit test finishes rapidly)
    {
        std::ofstream f(flag_path);
        f << "1\n";
    }
    scfg.force_enable = true;
    scfg.scene_stabilize_s = 0.2;
    scfg.candidate_duration_s = 0.2;
    scfg.restore_settle_s = 0.1;
    scfg.baseline_window_s = 0.15;
    scfg.min_samples = 3;
    sweep.init(scfg);
    assert(sweep.is_active());

    uint64_t pub = 100;
    double now = 1.0;
    for (int step = 0; step < 2000 && !sweep.is_finished(); ++step) {
        ++pub;
        now += 0.05;
        (void)me1_flush_pending_writes(pub);

        SettingValue lenv{};
        const bool dyn_off = me1_read_guest_setting("LightEnvironmentShadows", lenv) && !lenv.b;
        const double ms = dyn_off ? 70.0 : 90.0;
        const double draws = dyn_off ? 1200.0 : 1800.0;
        menu.push_telemetry({now, static_cast<float>(ms), static_cast<uint32_t>(draws), 15.0f, 10.0f, 30.0f});
        sweep.tick(menu, now, draws, ms, pub);
    }

    assert(sweep.is_finished());
    assert(!sweep.is_active());
    assert(sweep.results().size() == 26);
    assert(sweep.results()[0].key == sweep.results()[25].key);
    assert(sweep.results()[0].key != sweep.results()[13].key);
    for (size_t i = 0; i + 1 < sweep.results().size(); ++i) {
        assert(sweep.results()[i].ms_despues == sweep.results()[i + 1].ms_antes);
        assert(sweep.results()[i].draws_despues == sweep.results()[i + 1].draws_antes);
    }

    const std::string report = read_text_file(out_path);
    assert(report.find("pasada=1") != std::string::npos);
    assert(report.find("pasada=2") != std::string::npos);
    assert(report.find("clave=DynamicShadows") != std::string::npos);
    assert(report.find("pub=") != std::string::npos);
    assert(report.find("draws_antes=") != std::string::npos);
    assert(report.find("draws_durante=") != std::string::npos);
    assert(report.find("draws_despues=") != std::string::npos);
    assert(report.find("ms_antes=90.00") != std::string::npos);
    assert(report.find("ms_durante=70.00") != std::string::npos);
    assert(report.find("ms_despues=90.00") != std::string::npos);

    const std::string hot_saved = read_text_file(hot_path);
    assert(hot_saved.find("LightEnvironmentShadows=false") != std::string::npos);

    std::remove(flag_path.c_str());
    std::remove(out_path.c_str());
    std::remove(hot_path.c_str());
    me1_clear_pending_writes();
    me1_set_guest_override(nullptr, 0);
}

}  // namespace

static void test_bridge_refresh_and_modes() {
    char dir[] = "/tmp/o2o-bridge-XXXXXX";
    assert(mkdtemp(dir));
    const auto base = std::string(dir) + "/tune";
    tune_menu_bridge_init((base + ".cfg").c_str(), (base + ".flag").c_str());
    tune_menu_bridge_set_hud_only(true);
    TuneMenuUiSnapshot first{}, next{};
    me1_tune_present_tick(1, 10, 20, 100, 4, 3, 5);
    assert(tune_menu_bridge_snapshot(&first, 10));
    assert(first.active_preset == TUNE_MENU_PRESET_ORIGINAL && first.has_avg);
    assert(std::string(first.active_profile) == "Original");
    for (int i = 1; i < 60; ++i) {
        const double t = 10 + i / 60.0;
        me1_tune_present_tick(i + 1, t, 30, 200, 8, 4, 6);
        tune_menu_bridge_input(0, t);
        assert(tune_menu_bridge_snapshot(&next, t));
        assert(next.revision == first.revision && next.now_s == first.now_s);
        assert(next.avg_ms == first.avg_ms && next.avg_fps == first.avg_fps);
        assert(next.point_count == first.point_count);
        assert(!std::memcmp(next.points, first.points, sizeof(first.points)));
    }
    me1_tune_present_tick(61, 11, 30, 200, 8, 4, 6);
    assert(tune_menu_bridge_snapshot(&next, 11));
    assert(next.avg_ms > first.avg_ms && next.now_s == 11);
    test_mode = 0;
    me1_tune_present_tick(62, 11.1, 30, 200, 8, 4, 6);
    assert(tune_menu_bridge_snapshot(&next, 11.1));
    assert(next.active_preset == TUNE_MENU_PRESET_HANDHELD);
    assert(std::string(next.active_profile) == "Handheld");
    test_mode = 1;
    me1_tune_present_tick(63, 11.2, 30, 200, 8, 4, 6);
    assert(tune_menu_bridge_snapshot(&next, 11.2));
    assert(next.active_preset == TUNE_MENU_PRESET_ORIGINAL);
    // Saving a favorite is explicit; temporary edits only update tune.cfg.
    assert(tune_menu_bridge_save_favorite(true));
    const std::string docked_saved = read_text_file(base + "-docked.cfg");
    tune_menu_bridge_input(TUNE_MENU_BTN_STICK_L | TUNE_MENU_BTN_STICK_R, 11.25);
    tune_menu_bridge_input(0, 11.26);
    tune_menu_bridge_input(TUNE_MENU_BTN_X, 11.27); // Original -> Quality
    tune_menu_bridge_input(0, 11.28);
    assert(tune_menu_bridge_save_favorite(false));
    const std::string handheld_saved = read_text_file(base + "-handheld.cfg");
    assert(docked_saved != handheld_saved);
    tune_menu_bridge_input(TUNE_MENU_BTN_X, 11.29); // temporary change
    tune_menu_bridge_input(0, 11.30);
    assert(read_text_file(base + "-docked.cfg") == docked_saved);
    assert(read_text_file(base + "-handheld.cfg") == handheld_saved);
    tune_menu_bridge_restore_defaults();
    assert(tune_menu_bridge_snapshot(&next, 11.31));
    assert(next.active_preset == TUNE_MENU_PRESET_ORIGINAL);

    test_mode = 0;
    me1_tune_present_tick(64, 11.4, 30, 200, 8, 4, 6);
    assert(tune_menu_bridge_snapshot(&next, 11.3));
    assert(next.active_preset == TUNE_MENU_PRESET_QUALITY);
    tune_menu_bridge_restore_defaults();
    assert(tune_menu_bridge_snapshot(&next, 11.45));
    assert(next.active_preset == TUNE_MENU_PRESET_HANDHELD);
    test_mode = 1;
    me1_tune_present_tick(65, 11.5, 30, 200, 8, 4, 6);
    assert(tune_menu_bridge_snapshot(&next, 11.4));
    assert(next.active_preset == TUNE_MENU_PRESET_ORIGINAL);
    std::remove((base + "-handheld.cfg").c_str());
    std::remove((base + "-docked.cfg").c_str());
    std::remove((base + ".cfg").c_str());
    std::remove((base + ".flag").c_str());
    rmdir(dir);
}

int main() {
    test_bridge_refresh_and_modes();
    test_navigation_and_editing();
    test_presets();
    test_persistence_and_heartbeat();
    test_telemetry_and_deltas();
    test_baseline_skips_cold_start_until_scene_stabilizes();
    test_me1_table_queue_and_hot_cfg();
    test_me1_fixed_resolution();
    test_me1_profiles();
    test_me1_original_auto_dynres();
    test_me1_sweep_controller();
    std::printf("test_tune_menu_core: ALL PASSED\n");
    return 0;
}
