/* Motor-disconnected wall bench only. No generic relay or cover dispatch.
 * Included by haven_diag.c solely under HAVEN_B3Z_WALL_BENCH.
 * All output changes are made here after the shared arbiter.
 */
#include "haven_wall_arbiter.h"
#include "hal/gpio.h"
#include "hal/timer.h"
#include "hal/zigbee.h"
#include "zigbee/consts.h"

static hw_arbiter wall;
static hal_gpio_pin_t wall_up_pin, wall_down_pin;
static bool wall_ready, raw_conflict, stable_conflict;
static uint8_t applied_mask;
static uint8_t commanded_motion;
static uint8_t cover_type;

static void wall_apply(void) {
    uint8_t next = hw_output_mask(&wall);
    if (next == applied_mask) return;
    /* Never transition directly from one energized output to the other. */
    if (next > 2 || (applied_mask && next)) {
        hw_init(&wall, hal_millis());
        next = 0;
    }
    hal_gpio_clear(wall_up_pin);
    hal_gpio_clear(wall_down_pin);
    if (applied_mask) wall.off_since = hal_millis();
    if (next == 1) hal_gpio_set(wall_up_pin);
    if (next == 2) hal_gpio_set(wall_down_pin);
    applied_mask = next;
    if (next) wall.started = hal_millis();
    commanded_motion = next ? (uint8_t)wall.moving : 0;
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
    wall_ready = true;
}

static bool wall_step(hw_cmd remote) {
    if (!wall_ready) return false;
    haven_input_poll();
    uint8_t raw = haven_input_raw_levels();
    bool confirmed = haven_input_confirmed(raw);
    uint32_t now = hal_millis();
    bool accepted = false;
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
    return remote == HW_STOP || accepted;
}

void haven_wall_poll(void) {
    (void)wall_step(HW_IDLE);
}

static hal_zigbee_cmd_result_t wall_command(uint8_t endpoint, uint16_t cluster,
                                            uint8_t command, void *payload,
                                            uint16_t length) {
    (void)payload;
    (void)length;
    if (endpoint != 1 || cluster != ZCL_CLUSTER_WINDOW_COVERING)
        return HAL_ZIGBEE_CMD_SKIPPED;
    hw_cmd request;
    switch (command) {
    case ZCL_CMD_WINDOW_COVERING_UP_OPEN: request = HW_UP; break;
    case ZCL_CMD_WINDOW_COVERING_DOWN_CLOSE: request = HW_DOWN; break;
    case ZCL_CMD_WINDOW_COVERING_STOP: request = HW_STOP; break;
    case ZCL_CMD_WINDOW_COVERING_GO_TO_LIFT_PERCENTAGE: return HAL_ZIGBEE_ACTION_DENIED;
    default: return HAL_ZIGBEE_CMD_SKIPPED;
    }
    return wall_step(request) ? HAL_ZIGBEE_CMD_PROCESSED : HAL_ZIGBEE_ACTION_DENIED;
}

void haven_wall_add_to_endpoint(hal_zigbee_endpoint *endpoint) {
    static hal_zigbee_attribute attrs[] = {
        {ZCL_ATTR_WINDOW_COVERING_TYPE, ZCL_DATA_TYPE_ENUM8, ATTR_READONLY, 1, &cover_type},
        {ZCL_ATTR_WINDOW_COVERING_MOVING, ZCL_DATA_TYPE_ENUM8, ATTR_READONLY, 1, &commanded_motion},
    };
    endpoint->clusters[endpoint->cluster_count++] = (hal_zigbee_cluster){
        .cluster_id = ZCL_CLUSTER_WINDOW_COVERING,
        .is_server = 1,
        .attribute_count = 2,
        .attributes = attrs,
        .cmd_callback = wall_command,
    };
}
