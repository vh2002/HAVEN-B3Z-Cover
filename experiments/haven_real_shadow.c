/* Compile-only symbolic v140 Telink adapter. No output GPIO or NVM calls.
 * The only output is a diagnostic byte, not relay actuation. */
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

static hr_controller sim;
static uint32_t staged_up, staged_down, staged_limit;
static uint8_t staged_switch, staged_motor, apply_request, ref_request;
static uint8_t result, mask, commissioned, fault, lift = HP_UNKNOWN;
static bool ready;

static void notify(uint16_t attr) {
    hal_zigbee_notify_attribute_changed(1, ZCL_CLUSTER_WINDOW_COVERING, attr);
}
static void publish_byte(uint8_t *dst, uint8_t value, uint16_t attr) {
    if (*dst != value) {
        *dst = value;
        notify(attr);
    }
}
static void publish(void) {
    uint8_t p = hp_percent(&sim.position);
    publish_byte(&lift, p <= 100 ? 100u-p : HP_UNKNOWN,
                 ZCL_ATTR_WINDOW_COVERING_CURRENT_POSITION_LIFT_PERCENTAGE);
    publish_byte(&mask, hrc_output(&sim), RS_MASK);
    publish_byte(&commissioned, sim.commissioned, RS_COMMISSIONED);
    publish_byte(&fault, sim.fault, RS_FAULT);
}
void haven_wall_init(void) {
    hrc_init(&sim, hal_millis());
    staged_up = staged_down = staged_limit = 0;
    staged_switch = staged_motor = apply_request = ref_request = 0;
    result = mask = commissioned = fault = 0;
    lift = HP_UNKNOWN;
    ready = haven_input_raw_levels() <= 3;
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
        !sim.deadline.active && !sim.target_active && !sim.arbiter.conflict;
}
void haven_wall_calibration_attr_written(uint8_t endpoint, uint16_t attr) {
    if (endpoint != 1 || (attr != RS_APPLY && attr != RS_REFERENCE)) return;
    /* Staging attributes never change applied settings or initiate motion.
       Explicit apply validates the complete tuple together. */
    if (!released_idle()) result = 2;
    else if (attr == RS_APPLY) {
        hr_settings s = {.up_ms=staged_up,.down_ms=staged_down,.hard_limit_ms=staged_limit,
            .switch_reverse=staged_switch!=0,.motor_reverse=staged_motor!=0};
        result = apply_request == 1 && staged_switch <= 1 && staged_motor <= 1 &&
            hrc_commission(&sim, &s, hal_millis(), 3) ? 1 : 3;
    } else {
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
    };
    endpoint->clusters[endpoint->cluster_count++] = (hal_zigbee_cluster){
        .cluster_id = ZCL_CLUSTER_WINDOW_COVERING, .is_server = 1,
        .attribute_count = sizeof(attrs)/sizeof(attrs[0]), .attributes = attrs,
        .cmd_callback = shadow_command,
    };
}
