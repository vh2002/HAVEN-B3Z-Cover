/* Motor-disconnected wall bench only. No generic relay or cover dispatch.
 * Included by haven_diag.c solely under HAVEN_B3Z_WALL_BENCH.
 * All output changes are made here after the shared arbiter.
 */
#include "haven_wall_arbiter.h"
#include "hal/gpio.h"
#include "hal/timer.h"
#include "hal/zigbee.h"
#include "zigbee/consts.h"
#ifdef HAVEN_B3Z_POSITION_BENCH
#include "haven_position.h"
#endif

static hw_arbiter wall;
static hal_gpio_pin_t wall_up_pin, wall_down_pin;
static bool wall_ready, raw_conflict, stable_conflict;
static uint8_t applied_mask;
static uint8_t commanded_motion;
static uint8_t cover_type;

#ifdef HAVEN_B3Z_POSITION_BENCH
/* Virtual stroke times only; not motor calibration. */
#define HP_BENCH_UP_MS 1500u
#define HP_BENCH_DOWN_MS 1800u
static hp_position position_model;
static uint8_t simulated_position = HP_UNKNOWN;
#ifdef HAVEN_B3Z_UI_BENCH
/* ZCL standard convention: 0 fully open, 100 fully closed, 255 unknown. */
static uint8_t zcl_lift_position = HP_UNKNOWN;
#endif
static uint8_t target_percent;
static bool target_active;

#ifdef HAVEN_B3Z_CALIBRATION_BENCH
/* Writable shadows are never used directly by the movement controller.
 * Only validated idle-time changes update the applied position model. */
static uint16_t config_up_ms = HP_BENCH_UP_MS;
static uint16_t config_down_ms = HP_BENCH_DOWN_MS;
static uint8_t reference_request;
static uint8_t calibration_result;
static uint32_t last_run_ms;
static uint8_t last_run_direction;
#define CAL_IDLE 0u
#define CAL_APPLIED 1u
#define CAL_BUSY 2u
#define CAL_INVALID 3u
#define CAL_UP_ATTR 0xff07
#define CAL_DOWN_ATTR 0xff08
#define CAL_REFERENCE_ATTR 0xff09
#define CAL_RESULT_ATTR 0xff0a
#define CAL_LAST_MS_ATTR 0xff0b
#define CAL_LAST_DIR_ATTR 0xff0c
#ifdef HAVEN_B3Z_SETTINGS_BENCH
#include "haven_settings.c"
#define CAL_STORAGE_ERROR 4u
#define CAL_SWITCH_REV_ATTR 0xff0d
#define CAL_MOTOR_REV_ATTR 0xff0e
#define CAL_STORAGE_ATTR 0xff0f
static uint8_t config_switch_reverse, config_motor_reverse;
static uint8_t storage_status;
static haven_settings applied_settings;
#endif
#endif

static void wall_publish_position(void) {
    uint8_t p = hp_percent(&position_model);
    if (p == simulated_position) return;
    simulated_position = p;
#ifdef HAVEN_B3Z_UI_BENCH
    zcl_lift_position = p <= 100u ? 100u - p : HP_UNKNOWN;
    hal_zigbee_notify_attribute_changed(1, ZCL_CLUSTER_WINDOW_COVERING,
        ZCL_ATTR_WINDOW_COVERING_CURRENT_POSITION_LIFT_PERCENTAGE);
#endif
    hal_zigbee_notify_attribute_changed(1, ZCL_CLUSTER_WINDOW_COVERING, 0xff06);
}
#endif

static void wall_apply(void) {
    uint8_t next = hw_output_mask(&wall);
    if (next == applied_mask) return;
    /* Never transition directly from one energized output to the other. */
    if (next > 2 || (applied_mask && next)) {
        hw_init(&wall, hal_millis());
#ifdef HAVEN_B3Z_SETTINGS_BENCH
        /* Preserve the configured mapping even on this defensive stop. */
        wall.switch_reverse = applied_settings.switch_reverse;
        wall.motor_reverse = applied_settings.motor_reverse;
#endif
        next = 0;
    }
    hal_gpio_clear(wall_up_pin);
    hal_gpio_clear(wall_down_pin);
    if (applied_mask) wall.off_since = hal_millis();
#ifdef HAVEN_B3Z_POSITION_BENCH
    if (applied_mask) {
        uint32_t off = wall.off_since;
        hw_cmd direction = position_model.moving;
        uint32_t elapsed = off - position_model.started;
        uint32_t travel = direction == HW_UP ? position_model.up_ms : position_model.down_ms;
        hp_end(&position_model, off);
#ifdef HAVEN_B3Z_CALIBRATION_BENCH
        last_run_ms = elapsed;
        last_run_direction = (uint8_t)direction;
#endif
        /* In the virtual bench only, a completed full commanded stroke
           is a simulated reference. This is not end-switch feedback. */
        if (!target_active && direction != HW_IDLE && elapsed >= travel)
            (void)hp_reference(&position_model, direction == HW_UP ? 100 : 0);
        target_active = false;
    }
#endif
    if (next == 1) hal_gpio_set(wall_up_pin);
    if (next == 2) hal_gpio_set(wall_down_pin);
    applied_mask = next;
    if (next) wall.started = hal_millis();
#ifdef HAVEN_B3Z_POSITION_BENCH
    if (next) hp_begin(&position_model, wall.moving, wall.started);
    wall_publish_position();
#endif
    commanded_motion = next ? (uint8_t)wall.moving : 0;
#ifdef HAVEN_B3Z_CALIBRATION_BENCH
    if (!next) {
        hal_zigbee_notify_attribute_changed(1, ZCL_CLUSTER_WINDOW_COVERING, CAL_LAST_MS_ATTR);
        hal_zigbee_notify_attribute_changed(1, ZCL_CLUSTER_WINDOW_COVERING, CAL_LAST_DIR_ATTR);
    }
#endif
    hal_zigbee_notify_attribute_changed(1, ZCL_CLUSTER_WINDOW_COVERING,
                                       ZCL_ATTR_WINDOW_COVERING_MOVING);
}

void haven_wall_init(void) {
    /* Input initialization already enforces the exact CRC-valid map and pins. */
    if (haven_input_raw_levels() > 3) return;
    wall_up_pin = hal_gpio_parse_pin("D2");
    wall_down_pin = hal_gpio_parse_pin("C3");
    if (wall_up_pin == HAL_INVALID_PIN || wall_down_pin == HAL_INVALID_PIN ||
        wall_up_pin == wall_down_pin) return;
    hal_gpio_clear(wall_up_pin);
    hal_gpio_clear(wall_down_pin);
    hal_gpio_init(wall_up_pin, 0, HAL_GPIO_PULL_NONE);
    hal_gpio_init(wall_down_pin, 0, HAL_GPIO_PULL_NONE);
    hw_init(&wall, hal_millis());
#ifdef HAVEN_B3Z_POSITION_BENCH
    (void)hp_init(&position_model, HP_BENCH_UP_MS, HP_BENCH_DOWN_MS);
    simulated_position = HP_UNKNOWN;
#ifdef HAVEN_B3Z_UI_BENCH
    zcl_lift_position = HP_UNKNOWN;
#endif
    target_active = false;
#ifdef HAVEN_B3Z_CALIBRATION_BENCH
    config_up_ms = HP_BENCH_UP_MS;
    config_down_ms = HP_BENCH_DOWN_MS;
    reference_request = CAL_IDLE;
    calibration_result = CAL_IDLE;
    last_run_ms = 0;
    last_run_direction = 0;
#ifdef HAVEN_B3Z_SETTINGS_BENCH
    applied_settings = (haven_settings){.up_ms = HP_BENCH_UP_MS, .down_ms = HP_BENCH_DOWN_MS};
    storage_status = settings_load(&applied_settings);
    config_up_ms = applied_settings.up_ms;
    config_down_ms = applied_settings.down_ms;
    config_switch_reverse = applied_settings.switch_reverse;
    config_motor_reverse = applied_settings.motor_reverse;
    (void)hp_init(&position_model, config_up_ms, config_down_ms);
    (void)hw_configure(&wall, applied_settings.switch_reverse, applied_settings.motor_reverse);
#endif
#endif
#endif
    wall_ready = true;
}

static bool wall_step(hw_cmd remote) {
    if (!wall_ready) return false;
    haven_input_poll();
    uint8_t raw = haven_input_raw_levels();
    bool confirmed = haven_input_confirmed(raw);
    uint32_t now = hal_millis();
    bool accepted = false;
#ifdef HAVEN_B3Z_SETTINGS_BENCH
    if (storage_status == SETTINGS_FAULT) {
        hw_step_guarded(&wall, now, 255, HW_STOP, false);
        wall_apply();
        target_active = false;
        return remote == HW_STOP;
    }
#endif
#ifdef HAVEN_B3Z_POSITION_BENCH
    hp_update(&position_model, now);
    if (target_active && wall.moving != HW_IDLE && hp_reached(&position_model, target_percent))
        remote = HW_STOP;
#endif
    if (raw > 3 || (remote == HW_STOP && (!confirmed || raw == 0))) {
        /* STOP during uncertain input/conflict requires rearming by release. */
        hw_step_guarded(&wall, now, 255, HW_STOP, false);
        raw_conflict = stable_conflict = false;
    } else if (raw == 0) {
        /* Raw conflict trips without waiting for the debounce window. */
        raw_conflict = true;
        if (confirmed) stable_conflict = true;
        hw_step_guarded(&wall, now, 0, HW_IDLE, false);
    } else if (raw_conflict) {
        if (confirmed && stable_conflict) {
            raw_conflict = stable_conflict = false;
            hw_step_guarded(&wall, now, raw, remote == HW_STOP ? HW_STOP : HW_IDLE, true);
        } else if (confirmed && raw == 3) {
            /* Unconfirmed dual input: do not create a release-to-run command. */
            raw_conflict = stable_conflict = false;
            hw_step_guarded(&wall, now, 255, HW_STOP, false);
        } else {
            hw_step_guarded(&wall, now, 0, HW_IDLE, false);
        }
    } else if (!confirmed) {
        /* Keep the last accepted snapshot; inhibit energizing during transitions. */
        uint8_t previous_raw = wall.armed ? (wall.previous ^ 3u) : 255u;
        hw_step_guarded(&wall, now, previous_raw, remote == HW_STOP ? HW_STOP : HW_IDLE, false);
        /* A STOP on an uncertain input is handled above, not queued. */
    } else {
        accepted = wall.armed && !wall.conflict;
        hw_step_guarded(&wall, now, raw, remote, true);
    }
    wall_apply();
#ifdef HAVEN_B3Z_POSITION_BENCH
    if (wall.moving == HW_IDLE && wall.pending == HW_IDLE) target_active = false;
    wall_publish_position();
#endif
    return remote == HW_STOP || accepted;
}

void haven_wall_poll(void) {
    (void)wall_step(HW_IDLE);
}

static hal_zigbee_cmd_result_t wall_command(uint8_t endpoint, uint16_t cluster,
                                            uint8_t command, void *payload,
                                            uint16_t length) {
#ifndef HAVEN_B3Z_POSITION_BENCH
    (void)payload;
    (void)length;
#endif
    if (endpoint != 1 || cluster != ZCL_CLUSTER_WINDOW_COVERING)
        return HAL_ZIGBEE_CMD_SKIPPED;
    hw_cmd request;
    switch (command) {
    case ZCL_CMD_WINDOW_COVERING_UP_OPEN: request = HW_UP; break;
    case ZCL_CMD_WINDOW_COVERING_DOWN_CLOSE: request = HW_DOWN; break;
    case ZCL_CMD_WINDOW_COVERING_STOP: request = HW_STOP; break;
    case ZCL_CMD_WINDOW_COVERING_GO_TO_LIFT_PERCENTAGE:
#ifdef HAVEN_B3Z_POSITION_BENCH
    {
        if (!payload || length != 1) return HAL_ZIGBEE_MALFORMED_COMMAND;
        uint8_t target = *(uint8_t *)payload;
        if (target > 100) return HAL_ZIGBEE_INVALID_VALUE;
#ifdef HAVEN_B3Z_UI_BENCH
        /* Standard ZCL closing percentage; internal model is opening percentage. */
        target = 100u - target;
#endif
        /* For this isolated trial, accept targets only from stable released
           idle. No replacing an active or queued movement. */
        if (!wall_ready || !wall.armed || wall.moving != HW_IDLE ||
            wall.pending != HW_IDLE || raw_conflict || target_active ||
            haven_input_raw_levels() != 3 || !haven_input_confirmed(3))
            return HAL_ZIGBEE_ACTION_DENIED;
        uint32_t duration;
        if (!hp_plan(&position_model, target, &request, &duration))
            return HAL_ZIGBEE_ACTION_DENIED;
        if (request == HW_IDLE) return HAL_ZIGBEE_CMD_PROCESSED;
        if (duration > RUN_MS) return HAL_ZIGBEE_ACTION_DENIED;
        target_percent = target;
        target_active = true;
        if (!wall_step(request) || (wall.moving == HW_IDLE && wall.pending == HW_IDLE)) {
            target_active = false;
            return HAL_ZIGBEE_ACTION_DENIED;
        }
        return HAL_ZIGBEE_CMD_PROCESSED;
    }
#else
        return HAL_ZIGBEE_ACTION_DENIED;
#endif
    default: return HAL_ZIGBEE_CMD_SKIPPED;
    }
#ifdef HAVEN_B3Z_POSITION_BENCH
    /* STOP always available. New remote direction commands cannot silently
       replace the target with a full pulse; stop first for this trial. */
    if (target_active && request != HW_STOP) return HAL_ZIGBEE_ACTION_DENIED;
#endif
    return wall_step(request) ? HAL_ZIGBEE_CMD_PROCESSED : HAL_ZIGBEE_ACTION_DENIED;
}

#ifdef HAVEN_B3Z_CALIBRATION_BENCH
/* SDK writes the attribute storage before notifying the application.
 * Rejected values must be restored. Application result and readback,
 * not a transport-level write response, determine acceptance. */
void haven_wall_calibration_attr_written(uint8_t endpoint, uint16_t attr) {
    if (endpoint != 1) return;
    if (attr != CAL_UP_ATTR && attr != CAL_DOWN_ATTR && attr != CAL_REFERENCE_ATTR
#ifdef HAVEN_B3Z_SETTINGS_BENCH
        && attr != CAL_SWITCH_REV_ATTR && attr != CAL_MOTOR_REV_ATTR
#endif
        ) return;
    uint16_t requested = attr == CAL_UP_ATTR ? config_up_ms : config_down_ms;
    uint8_t ref = reference_request;
    bool can_configure = wall.armed;
#ifdef HAVEN_B3Z_SETTINGS_BENCH
    /* Permit explicit repair after a failed NVM read, but never movement. */
    can_configure = can_configure || storage_status == SETTINGS_FAULT;
#endif
    bool released_idle = wall_ready && can_configure && !wall.conflict &&
                         !raw_conflict && !applied_mask && !target_active &&
                         wall.moving == HW_IDLE && wall.pending == HW_IDLE &&
                         position_model.moving == HW_IDLE &&
                         haven_input_raw_levels() == 3 && haven_input_confirmed(3);
    if (!released_idle) {
        calibration_result = CAL_BUSY;
    } else if (attr == CAL_REFERENCE_ATTR) {
#ifdef HAVEN_B3Z_SETTINGS_BENCH
        if (storage_status == SETTINGS_FAULT) {
            calibration_result = CAL_STORAGE_ERROR;
        } else
#endif
        if (ref == 1 || ref == 2) {
            calibration_result = hp_reference(&position_model, ref == 1 ? 0 : 100)
                ? CAL_APPLIED : CAL_INVALID;
        } else if (ref == 3) {
            position_model.known = false;
            position_model.started_known = false;
            calibration_result = CAL_APPLIED;
        } else {
            calibration_result = CAL_INVALID;
        }
#ifdef HAVEN_B3Z_SETTINGS_BENCH
    } else {
        haven_settings candidate = applied_settings;
        bool valid = true;
        if (attr == CAL_UP_ATTR) candidate.up_ms = requested;
        if (attr == CAL_DOWN_ATTR) candidate.down_ms = requested;
        if (attr == CAL_SWITCH_REV_ATTR) {
            valid = config_switch_reverse <= 1u;
            candidate.switch_reverse = config_switch_reverse != 0;
        }
        if (attr == CAL_MOTOR_REV_ATTR) {
            valid = config_motor_reverse <= 1u;
            candidate.motor_reverse = config_motor_reverse != 0;
        }
        bool travel_changed = candidate.up_ms != applied_settings.up_ms ||
                              candidate.down_ms != applied_settings.down_ms;
        bool motor_changed = candidate.motor_reverse != applied_settings.motor_reverse;
        bool switch_changed = candidate.switch_reverse != applied_settings.switch_reverse;
        bool changed = travel_changed || motor_changed || switch_changed;
        bool recovering = storage_status == SETTINGS_FAULT;
        if (!valid || !settings_valid(&candidate)) {
            calibration_result = CAL_INVALID;
        } else if ((changed || storage_status != SETTINGS_STORED) && !settings_save(&candidate)) {
            /* The flash outcome may be uncertain. Do not apply a new mapping
               or accept further motion until an explicit verified repair. */
            storage_status = SETTINGS_FAULT;
            calibration_result = CAL_STORAGE_ERROR;
            position_model.known = false;
            position_model.started_known = false;
            (void)hw_configure(&wall, applied_settings.switch_reverse, applied_settings.motor_reverse);
        } else {
            applied_settings = candidate;
            storage_status = SETTINGS_STORED;
            if (travel_changed || motor_changed || recovering)
                (void)hp_init(&position_model, candidate.up_ms, candidate.down_ms);
            if (motor_changed || switch_changed || recovering)
                (void)hw_configure(&wall, candidate.switch_reverse, candidate.motor_reverse);
            calibration_result = CAL_APPLIED;
        }
        hal_zigbee_notify_attribute_changed(1, ZCL_CLUSTER_WINDOW_COVERING, CAL_STORAGE_ATTR);
#else
    } else if (requested < 100u || requested > RUN_MS) {
        calibration_result = CAL_INVALID;
    } else {
        uint32_t up = attr == CAL_UP_ATTR ? requested : position_model.up_ms;
        uint32_t down = attr == CAL_DOWN_ATTR ? requested : position_model.down_ms;
        /* A changed duration invalidates the previous estimate; an identical
           write is idempotent and preserves the estimate. No relay action. */
        if (up != position_model.up_ms || down != position_model.down_ms)
            (void)hp_init(&position_model, up, down);
        calibration_result = CAL_APPLIED;
#endif
    }
    /* Restore only the addressed shadow. This also handles independent
       writes in a multi-attribute ZCL frame without trusting other shadows. */
    if (attr == CAL_UP_ATTR) config_up_ms = (uint16_t)position_model.up_ms;
    if (attr == CAL_DOWN_ATTR) config_down_ms = (uint16_t)position_model.down_ms;
    if (attr == CAL_REFERENCE_ATTR) reference_request = CAL_IDLE;
#ifdef HAVEN_B3Z_SETTINGS_BENCH
    if (attr == CAL_SWITCH_REV_ATTR) config_switch_reverse = applied_settings.switch_reverse;
    if (attr == CAL_MOTOR_REV_ATTR) config_motor_reverse = applied_settings.motor_reverse;
#endif
    wall_publish_position();
    hal_zigbee_notify_attribute_changed(1, ZCL_CLUSTER_WINDOW_COVERING, attr);
    hal_zigbee_notify_attribute_changed(1, ZCL_CLUSTER_WINDOW_COVERING, CAL_RESULT_ATTR);
}
#endif

void haven_wall_add_to_endpoint(hal_zigbee_endpoint *endpoint) {
    static hal_zigbee_attribute attrs[] = {
        {ZCL_ATTR_WINDOW_COVERING_TYPE, ZCL_DATA_TYPE_ENUM8, ATTR_READONLY, 1, &cover_type},
        {ZCL_ATTR_WINDOW_COVERING_MOVING, ZCL_DATA_TYPE_ENUM8, ATTR_READONLY, 1, &commanded_motion},
#ifdef HAVEN_B3Z_POSITION_BENCH
        {0xff06, ZCL_DATA_TYPE_UINT8, ATTR_READONLY, 1, &simulated_position},
#ifdef HAVEN_B3Z_UI_BENCH
        {ZCL_ATTR_WINDOW_COVERING_CURRENT_POSITION_LIFT_PERCENTAGE,
         ZCL_DATA_TYPE_UINT8, ATTR_READONLY, 1, &zcl_lift_position},
#endif
#ifdef HAVEN_B3Z_CALIBRATION_BENCH
        {CAL_UP_ATTR, ZCL_DATA_TYPE_UINT16, ATTR_WRITABLE, 2, (uint8_t *)&config_up_ms},
        {CAL_DOWN_ATTR, ZCL_DATA_TYPE_UINT16, ATTR_WRITABLE, 2, (uint8_t *)&config_down_ms},
        {CAL_REFERENCE_ATTR, ZCL_DATA_TYPE_ENUM8, ATTR_WRITABLE, 1, &reference_request},
        {CAL_RESULT_ATTR, ZCL_DATA_TYPE_ENUM8, ATTR_READONLY, 1, &calibration_result},
        {CAL_LAST_MS_ATTR, ZCL_DATA_TYPE_UINT32, ATTR_READONLY, 4, (uint8_t *)&last_run_ms},
        {CAL_LAST_DIR_ATTR, ZCL_DATA_TYPE_ENUM8, ATTR_READONLY, 1, &last_run_direction},
#ifdef HAVEN_B3Z_SETTINGS_BENCH
        {CAL_SWITCH_REV_ATTR, ZCL_DATA_TYPE_ENUM8, ATTR_WRITABLE, 1, &config_switch_reverse},
        {CAL_MOTOR_REV_ATTR, ZCL_DATA_TYPE_ENUM8, ATTR_WRITABLE, 1, &config_motor_reverse},
        {CAL_STORAGE_ATTR, ZCL_DATA_TYPE_ENUM8, ATTR_READONLY, 1, &storage_status},
#endif
#endif
#endif
    };
    endpoint->clusters[endpoint->cluster_count++] = (hal_zigbee_cluster){
        .cluster_id = ZCL_CLUSTER_WINDOW_COVERING,
        .is_server = 1,
        .attribute_count = sizeof(attrs) / sizeof(attrs[0]),
        .attributes = attrs,
        .cmd_callback = wall_command,
    };
}
