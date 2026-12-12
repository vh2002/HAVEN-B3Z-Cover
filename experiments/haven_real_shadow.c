/* v140 target integration. Symbolic by default; only the separately
 * selected GPIO bench and full GPIO candidate bind physical pins.
 * The full GPIO candidate is compile-only, not an accepted motor release. */
#include "haven_real_controller.h"
#include "hal/timer.h"
#include "hal/zigbee.h"
#include "zigbee/consts.h"

#define RS_UP 0xff20
#define RS_DOWN 0xff21
#define RS_LIMIT 0xff22
#define RS_SWITCH 0xff23
#define RS_MOTOR 0xff24
#define RS_APPLY 0xff25
#define RS_REFERENCE 0xff26
#define RS_RESULT 0xff27
#define RS_MASK 0xff28
#define RS_COMMISSIONED 0xff29
#define RS_FAULT 0xff2a
#ifdef HAVEN_B3Z_REAL_PERSIST
#include "hal/nvm.h"
#include "device_config/nvm_items.h"
#if defined(HAVEN_B3Z_FULL_GPIO_CANDIDATE)
#if !defined(HAVEN_B3Z_FULL_TRAVEL_TEST) || defined(HAVEN_B3Z_REAL_GPIO_BENCH)
#error Full GPIO candidate requires full-travel timing and excludes capped GPIO bench
#endif
#define REAL_SETTINGS_ITEM NV_ITEM_HAVEN_B3Z_FULL_GPIO_SETTINGS
#elif defined(HAVEN_B3Z_FULL_TRAVEL_TEST)
#ifdef HAVEN_B3Z_REAL_GPIO_BENCH
#error Full-travel qualification excludes capped GPIO bench
#endif
#define REAL_SETTINGS_ITEM NV_ITEM_HAVEN_B3Z_FULL_TEST_SETTINGS
#else
#define REAL_SETTINGS_ITEM NV_ITEM_HAVEN_B3Z_REAL_SETTINGS
#endif
#define RS_STORAGE 0xff2b
#define RS_APPLIED_UP 0xff2c
#define RS_APPLIED_DOWN 0xff2d
#define RS_APPLIED_LIMIT 0xff2e
#define RS_APPLIED_SWITCH 0xff2f
#define RS_APPLIED_MOTOR 0xff30
#define RS_DIRTY 0xff31
#define RS_LAST_MS 0xff32
#define RS_LAST_DIR 0xff33
#define RS_OUTPUT_FAULT 0xff34
#include "haven_real_output.h"
static hr_output output;
static uint8_t output_mask, last_direction, output_fault;
static uint32_t last_ms;
#if defined(HAVEN_B3Z_REAL_GPIO_BENCH) || defined(HAVEN_B3Z_FULL_GPIO_CANDIDATE)
#include "haven_real_gpio_bench.c"
#endif
static uint32_t applied_up, applied_down, applied_limit;
static uint8_t applied_switch, applied_motor, dirty;
#define RS_STORAGE_EMPTY 0u
#define RS_STORAGE_STORED 1u
#define RS_STORAGE_FAULT 2u
#define RS_RESULT_STORAGE 4u
static uint8_t storage;
#endif

static hr_controller sim;
static uint32_t staged_up, staged_down, staged_limit;
static uint8_t staged_switch, staged_motor, apply_request, ref_request;
static uint8_t result, mask, commissioned, fault, lift = HP_UNKNOWN;
static bool ready;
#ifdef HAVEN_B3Z_REAL_PERSIST
static void output_clear(void *ctx) {
    (void)ctx;
#if defined(HAVEN_B3Z_REAL_GPIO_BENCH) || defined(HAVEN_B3Z_FULL_GPIO_CANDIDATE)
    real_gpio_clear();
#endif
    output_mask = 0;
}
static void output_set(void *ctx, uint8_t next) {
    (void)ctx;
#if defined(HAVEN_B3Z_REAL_GPIO_BENCH) || defined(HAVEN_B3Z_FULL_GPIO_CANDIDATE)
    real_gpio_set(next);
#endif
    output_mask = next;
}
static uint32_t output_clock(void *ctx) {
    (void)ctx;
    return hal_millis();
}
static void update_output(void) {
    /* The boundary owns the immutable guard, including the 2 s physical
       ceiling in the GPIO bench. No deadline is extended by a write. */
    (void)hro_apply(&output, &sim);
}
#endif

static void notify(uint16_t attr) {
    hal_zigbee_notify_attribute_changed(1, ZCL_CLUSTER_WINDOW_COVERING, attr);
}
static void publish_byte(uint8_t *dst, uint8_t value, uint16_t attr) {
    if (*dst != value) {
        *dst = value;
        notify(attr);
    }
}
#ifdef HAVEN_B3Z_REAL_PERSIST
static void publish_u32(uint32_t *dst, uint32_t value, uint16_t attr) {
    if (*dst != value) {
        *dst = value;
        notify(attr);
    }
}
static void publish_config(void) {
    publish_u32(&applied_up, sim.commissioned ? sim.settings.up_ms : 0, RS_APPLIED_UP);
    publish_u32(&applied_down, sim.commissioned ? sim.settings.down_ms : 0, RS_APPLIED_DOWN);
    publish_u32(&applied_limit, sim.commissioned ? sim.settings.hard_limit_ms : 0, RS_APPLIED_LIMIT);
    publish_byte(&applied_switch, sim.commissioned ? sim.settings.switch_reverse : 255, RS_APPLIED_SWITCH);
    publish_byte(&applied_motor, sim.commissioned ? sim.settings.motor_reverse : 255, RS_APPLIED_MOTOR);
    publish_byte(&dirty, !sim.commissioned || staged_up != applied_up ||
        staged_down != applied_down || staged_limit != applied_limit ||
        staged_switch != applied_switch || staged_motor != applied_motor, RS_DIRTY);
}
#endif
static void publish(void) {
#ifdef HAVEN_B3Z_REAL_PERSIST
    if (ready) update_output();
#endif
    uint8_t p = hp_percent(&sim.position);
    publish_byte(&lift, p <= 100 ? 100u-p : HP_UNKNOWN,
                 ZCL_ATTR_WINDOW_COVERING_CURRENT_POSITION_LIFT_PERCENTAGE);
#ifdef HAVEN_B3Z_REAL_PERSIST
    publish_byte(&mask, output_mask, RS_MASK);
    publish_u32(&last_ms, output.last_run_ms, RS_LAST_MS);
    publish_byte(&last_direction, output.last_direction, RS_LAST_DIR);
    publish_byte(&output_fault, output.fault, RS_OUTPUT_FAULT);
#else
    publish_byte(&mask, hrc_output(&sim), RS_MASK);
#endif
    publish_byte(&commissioned, sim.commissioned, RS_COMMISSIONED);
    publish_byte(&fault, sim.fault, RS_FAULT);
#ifdef HAVEN_B3Z_REAL_PERSIST
    publish_config();
#endif
}
#ifdef HAVEN_B3Z_REAL_PERSIST
static bool same_settings(const hr_settings *a, const hr_settings *b) {
    return a->up_ms == b->up_ms && a->down_ms == b->down_ms &&
        a->hard_limit_ms == b->hard_limit_ms &&
        a->switch_reverse == b->switch_reverse && a->motor_reverse == b->motor_reverse;
}
static bool complete_settings(const hr_settings *s) {
    return hr_valid(s) && s->up_ms < s->hard_limit_ms && s->down_ms < s->hard_limit_ms;
}
static void storage_fault(void) {
    storage = RS_STORAGE_FAULT;
    hrc_init(&sim, hal_millis());
    sim.fault = true;
}
static bool save_settings(const hr_settings *s) {
    uint8_t record[HR_RECORD_SIZE], back[HR_RECORD_SIZE];
    if (!complete_settings(s) || !hr_encode(s, record)) return false;
    if (hal_nvm_write(REAL_SETTINGS_ITEM, HR_RECORD_SIZE, record) != HAL_NVM_SUCCESS ||
        hal_nvm_read(REAL_SETTINGS_ITEM, HR_RECORD_SIZE, back) != HAL_NVM_SUCCESS)
        return false;
    for (unsigned i = 0; i < HR_RECORD_SIZE; i++)
        if (record[i] != back[i]) return false;
    return true;
}
static void restore_settings(void) {
    uint8_t record[HR_RECORD_SIZE];
    hr_settings s;
    hal_nvm_status_t status = hal_nvm_read(REAL_SETTINGS_ITEM, HR_RECORD_SIZE, record);
    storage = RS_STORAGE_EMPTY;
    if (status == HAL_NVM_NOT_FOUND) return;
    if (status != HAL_NVM_SUCCESS || !hr_decode(record, &s) || !complete_settings(&s) ||
        !hrc_commission(&sim, &s, hal_millis(), 3)) {
        storage_fault();
        return;
    }
    /* Restore settings, never position or pending movement. The arbiter
       remains disarmed until the real input has a stable released sample. */
    staged_up = s.up_ms;
    staged_down = s.down_ms;
    staged_limit = s.hard_limit_ms;
    staged_switch = s.switch_reverse;
    staged_motor = s.motor_reverse;
    storage = RS_STORAGE_STORED;
}
static uint8_t apply_settings(const hr_settings *s) {
    if (output.fault) return 3;
    if (apply_request != 1 || staged_switch > 1 || staged_motor > 1 || !complete_settings(s))
        return 3;
    bool same = sim.commissioned && same_settings(&sim.settings, s);
    if (same && !sim.fault && storage == RS_STORAGE_STORED) return 1;
    bool preserve = sim.commissioned && !sim.fault && sim.position.known &&
        sim.settings.up_ms == s->up_ms && sim.settings.down_ms == s->down_ms &&
        sim.settings.motor_reverse == s->motor_reverse;
    uint16_t old_bp = sim.position.bp;
    if (!(same && storage == RS_STORAGE_STORED) && !save_settings(s)) {
        storage_fault();
        return RS_RESULT_STORAGE;
    }
    if (!hrc_commission(&sim, s, hal_millis(), 3)) {
        storage_fault();
        return RS_RESULT_STORAGE;
    }
    if (preserve) {
        sim.position.bp = old_bp;
        sim.position.known = true;
    }
    storage = RS_STORAGE_STORED;
    return 1;
}
#endif
void haven_wall_init(void) {
    hrc_init(&sim, hal_millis());
    staged_up = staged_down = staged_limit = 0;
    staged_switch = staged_motor = apply_request = ref_request = 0;
    result = mask = commissioned = fault = 0;
    lift = HP_UNKNOWN;
    ready = haven_input_raw_levels() <= 3;
#ifdef HAVEN_B3Z_REAL_PERSIST
    storage = RS_STORAGE_EMPTY;
    output_mask = last_direction = output_fault = 0;
    last_ms = 0;
#if defined(HAVEN_B3Z_REAL_GPIO_BENCH) || defined(HAVEN_B3Z_FULL_GPIO_CANDIDATE)
    if (ready) ready = real_gpio_init();
#endif
    if (ready) {
        hro_init(&output, (hr_output_io){.clear_both=output_clear,.set_one=output_set,.millis=output_clock});
        restore_settings();
    }
    commissioned = sim.commissioned;
    fault = sim.fault;
    applied_up = sim.commissioned ? sim.settings.up_ms : 0;
    applied_down = sim.commissioned ? sim.settings.down_ms : 0;
    applied_limit = sim.commissioned ? sim.settings.hard_limit_ms : 0;
    applied_switch = sim.commissioned ? sim.settings.switch_reverse : 255;
    applied_motor = sim.commissioned ? sim.settings.motor_reverse : 255;
    dirty = !sim.commissioned;
#endif
}
void haven_wall_poll(void) {
    if (!ready) return;
    uint8_t raw = haven_input_raw_levels();
    hrc_step(&sim, hal_millis(), raw, HW_IDLE, haven_input_confirmed(raw));
    publish();
}
static bool released_idle(void) {
    return ready && haven_input_raw_levels() == 3 && haven_input_confirmed(3) &&
        sim.arbiter.moving == HW_IDLE && sim.arbiter.pending == HW_IDLE &&
        !sim.deadline.active && !sim.target_active && !sim.arbiter.conflict
#ifdef HAVEN_B3Z_REAL_PERSIST
        && !output.applied
#endif
        ;
}
void haven_wall_calibration_attr_written(uint8_t endpoint, uint16_t attr) {
    if (endpoint != 1) return;
#ifdef HAVEN_B3Z_REAL_PERSIST
    if (attr >= RS_UP && attr <= RS_MOTOR) {
        publish_config();
        return;
    }
#endif
    if (attr != RS_APPLY && attr != RS_REFERENCE) return;
    /* Staging attributes never change applied settings or initiate motion.
       Explicit apply validates the complete tuple together. */
    if (!released_idle()) result = 2;
    else if (attr == RS_APPLY) {
        hr_settings s = {.up_ms=staged_up,.down_ms=staged_down,.hard_limit_ms=staged_limit,
            .switch_reverse=staged_switch!=0,.motor_reverse=staged_motor!=0};
#ifdef HAVEN_B3Z_REAL_PERSIST
        result = apply_settings(&s);
        notify(RS_STORAGE);
#else
        result = apply_request == 1 && staged_switch <= 1 && staged_motor <= 1 &&
            hrc_commission(&sim, &s, hal_millis(), 3) ? 1 : 3;
#endif
    } else {
        if (ref_request == 3)
            result = hrc_forget_reference(&sim, 3) ? 1 : 3;
        else
            result = (ref_request == 1 || ref_request == 2) &&
                hrc_reference(&sim, ref_request == 1 ? 0 : 100, 3) ? 1 : 3;
    }
    if (attr == RS_APPLY) apply_request = 0;
    else ref_request = 0;
    notify(attr);
    notify(RS_RESULT);
    publish();
}
static hal_zigbee_cmd_result_t shadow_command(uint8_t endpoint, uint16_t cluster,
    uint8_t command, void *payload, uint16_t length) {
    if (endpoint != 1 || cluster != ZCL_CLUSTER_WINDOW_COVERING)
        return HAL_ZIGBEE_CMD_SKIPPED;
    if (!ready) return HAL_ZIGBEE_ACTION_DENIED;
    uint8_t raw = haven_input_raw_levels();
    uint32_t now = hal_millis();
    if (command == ZCL_CMD_WINDOW_COVERING_STOP) {
        hrc_step(&sim, now, raw, HW_STOP, haven_input_confirmed(raw));
        publish();
        return HAL_ZIGBEE_CMD_PROCESSED;
    }
    if (!sim.commissioned || sim.fault || !sim.arbiter.armed || raw != 3 ||
        !haven_input_confirmed(3) || sim.target_active)
        return HAL_ZIGBEE_ACTION_DENIED;
    if (command == ZCL_CMD_WINDOW_COVERING_GO_TO_LIFT_PERCENTAGE) {
        if (!payload || length != 1) return HAL_ZIGBEE_MALFORMED_COMMAND;
        uint8_t p = *(uint8_t *)payload;
        if (p > 100) return HAL_ZIGBEE_INVALID_VALUE;
        if (!hrc_target(&sim, now, raw, 100u-p)) return HAL_ZIGBEE_ACTION_DENIED;
    } else if (command == ZCL_CMD_WINDOW_COVERING_UP_OPEN ||
               command == ZCL_CMD_WINDOW_COVERING_DOWN_CLOSE) {
        hrc_step(&sim, now, raw, command == ZCL_CMD_WINDOW_COVERING_UP_OPEN ?
            HW_UP : HW_DOWN, true);
    } else return HAL_ZIGBEE_CMD_SKIPPED;
    publish();
    return HAL_ZIGBEE_CMD_PROCESSED;
}
void haven_wall_add_to_endpoint(hal_zigbee_endpoint *endpoint) {
    static uint8_t type;
    static hal_zigbee_attribute attrs[] = {
        {ZCL_ATTR_WINDOW_COVERING_TYPE, ZCL_DATA_TYPE_ENUM8, ATTR_READONLY, 1, &type},
        {ZCL_ATTR_WINDOW_COVERING_CURRENT_POSITION_LIFT_PERCENTAGE, ZCL_DATA_TYPE_UINT8, ATTR_READONLY, 1, &lift},
        {RS_UP, ZCL_DATA_TYPE_UINT32, ATTR_WRITABLE, 4, (uint8_t *)&staged_up},
        {RS_DOWN, ZCL_DATA_TYPE_UINT32, ATTR_WRITABLE, 4, (uint8_t *)&staged_down},
        {RS_LIMIT, ZCL_DATA_TYPE_UINT32, ATTR_WRITABLE, 4, (uint8_t *)&staged_limit},
        {RS_SWITCH, ZCL_DATA_TYPE_ENUM8, ATTR_WRITABLE, 1, &staged_switch},
        {RS_MOTOR, ZCL_DATA_TYPE_ENUM8, ATTR_WRITABLE, 1, &staged_motor},
        {RS_APPLY, ZCL_DATA_TYPE_ENUM8, ATTR_WRITABLE, 1, &apply_request},
        {RS_REFERENCE, ZCL_DATA_TYPE_ENUM8, ATTR_WRITABLE, 1, &ref_request},
        {RS_RESULT, ZCL_DATA_TYPE_ENUM8, ATTR_READONLY, 1, &result},
        {RS_MASK, ZCL_DATA_TYPE_UINT8, ATTR_READONLY, 1, &mask},
        {RS_COMMISSIONED, ZCL_DATA_TYPE_UINT8, ATTR_READONLY, 1, &commissioned},
        {RS_FAULT, ZCL_DATA_TYPE_UINT8, ATTR_READONLY, 1, &fault},
#ifdef HAVEN_B3Z_REAL_PERSIST
        {RS_STORAGE, ZCL_DATA_TYPE_ENUM8, ATTR_READONLY, 1, &storage},
        {RS_APPLIED_UP, ZCL_DATA_TYPE_UINT32, ATTR_READONLY, 4, (uint8_t *)&applied_up},
        {RS_APPLIED_DOWN, ZCL_DATA_TYPE_UINT32, ATTR_READONLY, 4, (uint8_t *)&applied_down},
        {RS_APPLIED_LIMIT, ZCL_DATA_TYPE_UINT32, ATTR_READONLY, 4, (uint8_t *)&applied_limit},
        {RS_APPLIED_SWITCH, ZCL_DATA_TYPE_ENUM8, ATTR_READONLY, 1, &applied_switch},
        {RS_APPLIED_MOTOR, ZCL_DATA_TYPE_ENUM8, ATTR_READONLY, 1, &applied_motor},
        {RS_DIRTY, ZCL_DATA_TYPE_UINT8, ATTR_READONLY, 1, &dirty},
        {RS_LAST_MS, ZCL_DATA_TYPE_UINT32, ATTR_READONLY, 4, (uint8_t *)&last_ms},
        {RS_LAST_DIR, ZCL_DATA_TYPE_ENUM8, ATTR_READONLY, 1, &last_direction},
        {RS_OUTPUT_FAULT, ZCL_DATA_TYPE_UINT8, ATTR_READONLY, 1, &output_fault},
#endif
    };
    endpoint->clusters[endpoint->cluster_count++] = (hal_zigbee_cluster){
        .cluster_id = ZCL_CLUSTER_WINDOW_COVERING, .is_server = 1,
        .attribute_count = sizeof(attrs)/sizeof(attrs[0]), .attributes = attrs,
        .cmd_callback = shadow_command,
    };
}
