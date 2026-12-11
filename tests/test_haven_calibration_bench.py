"""Exercise v137 calibration writes and real virtual position adapter."""
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def test_virtual_calibration_bench(tmp_path):
    source_dir = tmp_path / "src" / "telink"
    source_dir.mkdir(parents=True)
    for name in ("haven_diag.c", "haven_diag.h"):
        shutil.copyfile(ROOT / "src" / "telink" / name, source_dir / name)
    experiment = tmp_path / "experiments"
    experiment.mkdir()
    for name in ("haven_wall_arbiter.h", "haven_wall_arbiter.c", "haven_wall_bench.c", "haven_position.h", "haven_position.c"):
        shutil.copyfile(ROOT / "experiments" / name, experiment / name)
    (experiment / "tuya_gpio_probe_telink.c").write_text(r"""
#include <stdint.h>
enum { RL1_PIN, RL2_PIN, RL1_LV, RL2_LV, I_BT1, I_BT2 };
struct haven_probe_report {
    uint32_t flash_size;
    struct { int value[19]; } gpio;
};
static struct haven_probe_report fixture;
static unsigned fixture_status;
static unsigned haven_telink_gpio_probe(struct haven_probe_report *report) {
    *report = fixture;
    return fixture_status;
}
""")
    harness = tmp_path / "harness.c"
    harness.write_text(r"""
#include <assert.h>
#include <stdint.h>
#include <string.h>
#define HAVEN_B3Z_INPUT_PROBE 1
#define HAVEN_B3Z_WALL_BENCH 1
#define HAVEN_B3Z_TIMING_BENCH 1
#define HAVEN_B3Z_POSITION_BENCH 1
#define HAVEN_B3Z_CALIBRATION_BENCH 1
#include "src/telink/haven_diag.c"

static uint32_t now, last_off;
static uint8_t raw = 3, outputs, configured;
static unsigned starts, stops;
uint32_t hal_millis(void) { return now; }
hal_gpio_pin_t hal_gpio_parse_pin(const char *s) {
    if (!strcmp(s, "C2")) return 0x204;
    if (!strcmp(s, "B5")) return 0x120;
    if (!strcmp(s, "D2")) return 1;
    if (!strcmp(s, "C3")) return 2;
    return HAL_INVALID_PIN;
}
void hal_gpio_init(hal_gpio_pin_t pin, uint8_t input, hal_gpio_pull_t pull) {
    assert(pull == HAL_GPIO_PULL_NONE);
    if (pin == 1 || pin == 2) {
        assert(!input && outputs == 0);
        configured |= pin;
    } else {
        assert(input && (pin == 0x204 || pin == 0x120));
    }
}
uint8_t hal_gpio_read(hal_gpio_pin_t pin) {
    assert(pin == 0x204 || pin == 0x120);
    return pin == 0x204 ? raw & 1u : (raw >> 1) & 1u;
}
void hal_gpio_clear(hal_gpio_pin_t pin) {
    assert(pin == 1 || pin == 2);
    if (outputs & pin) { ++stops; last_off = now; }
    outputs &= (uint8_t)~pin;
}
void hal_gpio_set(hal_gpio_pin_t pin) {
    assert(configured == 3 && outputs == 0);
    assert(pin == 1 || pin == 2);
    assert((uint32_t)(now - last_off) >= 500u);
    outputs |= pin;
    ++starts;
}
void hal_zigbee_notify_attribute_changed(uint8_t ep, uint16_t cluster, uint16_t attr) {
    assert(ep == 1 && cluster == 0x0102 && (attr == 0xff00 || (attr >= 0xff06 && attr <= 0xff0c)));
}
static void step(uint32_t t, uint8_t r, uint8_t expected) {
    now = t; raw = r;
    haven_input_poll();
    haven_wall_poll();
    assert(outputs == expected);
}
static hal_zigbee_cluster clusters[1];
static hal_zigbee_endpoint ep = {.endpoint=1, .clusters=clusters};
static hal_zigbee_cmd_result_t cmd(uint8_t command, void *p, uint16_t len) {
    return clusters[0].cmd_callback(1, 0x0102, command, p, len);
}
static hal_zigbee_cmd_result_t target(uint8_t p) {
    return cmd(5, &p, 1);
}
int main(void) {
    hp_position p;
    hw_cmd dir;
    uint32_t duration;
    assert(!hp_init(&p, 0, 1800));
    assert(!hp_init(&p, 1500, 180001));
    assert(hp_init(&p, 24000, 22000));
    assert(hp_percent(&p) == 255);
    assert(!hp_plan(&p, 50, &dir, &duration));
    hp_begin(&p, HW_UP, UINT32_MAX-100u);
    hp_end(&p, 25000);
    assert(hp_percent(&p) == 255);
    assert(hp_reference(&p, 0));
    assert(hp_plan(&p, 50, &dir, &duration) && dir == HW_UP && duration == 12000);
    hp_begin(&p, HW_UP, UINT32_MAX-100u);
    hp_update(&p, 11899u);
    assert(hp_percent(&p) == 50 && hp_reached(&p, 50));
    assert(!hp_reference(&p, 100));
    hp_end(&p, 11899u);
    assert(hp_plan(&p, 25, &dir, &duration) && dir == HW_DOWN && duration == 5500);
    hp_begin(&p, HW_DOWN, 12000);
    hp_end(&p, 17500);
    assert(hp_percent(&p) == 25);
    assert(!hp_plan(&p, 101, &dir, &duration));
    assert(hp_plan(&p, 25, &dir, &duration) && dir == HW_IDLE && duration == 0);

    fixture.flash_size = 1048576u;
    int valid[] = {13, 11, 1, 1, 10, 5};
    for (unsigned i = 0; i < 6; ++i) fixture.gpio.value[i] = valid[i];
    haven_diag_collect();
    haven_input_init();
    haven_wall_init();
    haven_wall_add_to_endpoint(&ep);
    assert(ep.cluster_count == 1 && clusters[0].attribute_count == 9);
    assert(clusters[0].attributes[2].attribute_id == 0xff06);
    assert(clusters[0].attributes[2].flag == ATTR_READONLY);
    step(20, 3, 0); step(40, 3, 0); step(60, 3, 0); step(80, 3, 0);
    step(500, 3, 0);
    assert(simulated_position == 255);
    assert(target(50) == HAL_ZIGBEE_ACTION_DENIED);
    assert(target(101) == HAL_ZIGBEE_INVALID_VALUE);
    assert(cmd(5, NULL, 0) == HAL_ZIGBEE_MALFORMED_COMMAND);
    assert(cmd(0, NULL, 0) == HAL_ZIGBEE_CMD_PROCESSED && outputs == 1);
    step(700, 3, 1); assert(simulated_position == 255);
    assert(cmd(2, NULL, 0) == HAL_ZIGBEE_CMD_PROCESSED && outputs == 0);
    assert(simulated_position == 255);
    step(1200, 3, 0);
    assert(cmd(1, NULL, 0) == HAL_ZIGBEE_CMD_PROCESSED && outputs == 2);
    step(3199, 3, 2); assert(simulated_position == 255);
    step(3200, 3, 0); assert(simulated_position == 0);
    /* Queue 50%, do not start before dead time. */
    assert(target(50) == HAL_ZIGBEE_CMD_PROCESSED && outputs == 0);
    assert(target(70) == HAL_ZIGBEE_ACTION_DENIED);
    step(3699, 3, 0); assert(simulated_position == 0);
    step(3700, 3, 1);
    step(4075, 3, 1); assert(simulated_position == 25);
    assert(cmd(1, NULL, 0) == HAL_ZIGBEE_ACTION_DENIED);
    step(4449, 3, 1);
    step(4450, 3, 0); assert(simulated_position == 50 && !target_active);
    /* Down uses separate 1800 ms travel calibration. */
    assert(target(25) == HAL_ZIGBEE_CMD_PROCESSED);
    step(4950, 3, 2);
    step(5399, 3, 2);
    step(5400, 3, 0); assert(simulated_position == 25);
    /* STOP cancels queued movement, including a target. */
    assert(target(75) == HAL_ZIGBEE_CMD_PROCESSED && outputs == 0);
    assert(cmd(2, NULL, 0) == HAL_ZIGBEE_CMD_PROCESSED);
    step(5900, 3, 0); assert(simulated_position == 25 && !target_active);
    assert(target(25) == HAL_ZIGBEE_CMD_PROCESSED && outputs == 0);
    assert(target(75) == HAL_ZIGBEE_CMD_PROCESSED && outputs == 1);
    /* Local press still stops target motion, and the estimate is not snapped. */
    step(6000, 2, 1); step(6020, 2, 1); step(6040, 2, 0);
    assert(!target_active && simulated_position == 34);
    step(6060, 3, 0); step(6080, 3, 0); step(6100, 3, 0); step(6120, 3, 0);
    step(6540, 3, 0);
    assert(target(70) == HAL_ZIGBEE_CMD_PROCESSED && outputs == 1);
    step(6541, 0, 0); /* raw conflict takes precedence */
    assert(!target_active);
    step(6560, 0, 0); step(6580, 0, 0); step(6600, 0, 0);
    step(6620, 3, 0); step(6640, 3, 0); step(6660, 3, 0); step(6680, 3, 0);
    step(7041, 3, 0);
    assert(!target_active);
    /* All original position tests passed above, now exercise config writes
       through the exact attribute backing storage, as the SDK does. */
    hal_zigbee_attribute *attrs = clusters[0].attributes;
    assert(attrs[3].attribute_id == CAL_UP_ATTR && attrs[3].flag == ATTR_WRITABLE);
    assert(attrs[4].attribute_id == CAL_DOWN_ATTR && attrs[4].flag == ATTR_WRITABLE);
    assert(attrs[5].attribute_id == CAL_REFERENCE_ATTR && attrs[5].flag == ATTR_WRITABLE);
    for (unsigned i = 6; i < 9; ++i) assert(attrs[i].flag == ATTR_READONLY);
    assert(config_up_ms == 1500 && config_down_ms == 1800);
    unsigned n = starts;
    *(uint16_t *)attrs[3].value = 1200;
    haven_wall_calibration_attr_written(1, CAL_UP_ATTR);
    assert(calibration_result == CAL_APPLIED && position_model.up_ms == 1200);
    assert(config_up_ms == 1200 && simulated_position == 255);
    *(uint16_t *)attrs[4].value = 1600;
    haven_wall_calibration_attr_written(1, CAL_DOWN_ATTR);
    assert(calibration_result == CAL_APPLIED && position_model.down_ms == 1600);
    *attrs[5].value = 1;
    haven_wall_calibration_attr_written(1, CAL_REFERENCE_ATTR);
    assert(calibration_result == CAL_APPLIED && reference_request == 0 && simulated_position == 0);
    assert(starts == n && outputs == 0);
    config_up_ms = 1200;
    haven_wall_calibration_attr_written(1, CAL_UP_ATTR);
    assert(calibration_result == CAL_APPLIED && simulated_position == 0);
    config_up_ms = 99;
    haven_wall_calibration_attr_written(1, CAL_UP_ATTR);
    assert(calibration_result == CAL_INVALID && config_up_ms == 1200);
    config_down_ms = 2001;
    haven_wall_calibration_attr_written(1, CAL_DOWN_ATTR);
    assert(calibration_result == CAL_INVALID && config_down_ms == 1600);
    reference_request = 4;
    haven_wall_calibration_attr_written(1, CAL_REFERENCE_ATTR);
    assert(calibration_result == CAL_INVALID && reference_request == 0);
    assert(simulated_position == 0 && starts == n);

    assert(target(50) == HAL_ZIGBEE_CMD_PROCESSED && outputs == 1);
    config_up_ms = 2000;
    haven_wall_calibration_attr_written(1, CAL_UP_ATTR);
    assert(calibration_result == CAL_BUSY && config_up_ms == 1200 && outputs == 1);
    reference_request = 2;
    haven_wall_calibration_attr_written(1, CAL_REFERENCE_ATTR);
    assert(calibration_result == CAL_BUSY && reference_request == 0 && outputs == 1);
    step(7640, 3, 1);
    step(7641, 3, 0);
    assert(simulated_position == 50 && last_run_ms == 600 && last_run_direction == HW_UP);
    assert(target(25) == HAL_ZIGBEE_CMD_PROCESSED && outputs == 0);
    config_down_ms = 1000;
    haven_wall_calibration_attr_written(1, CAL_DOWN_ATTR);
    assert(calibration_result == CAL_BUSY && config_down_ms == 1600);
    assert(cmd(2, NULL, 0) == HAL_ZIGBEE_CMD_PROCESSED);
    step(8141, 3, 0);
    assert(simulated_position == 50);
    assert(target(25) == HAL_ZIGBEE_CMD_PROCESSED && outputs == 2);
    step(8540, 3, 2);
    step(8541, 3, 0);
    assert(simulated_position == 25 && last_run_ms == 400 && last_run_direction == HW_DOWN);
    n = starts;
    raw = 1; /* unsettled, not a released idle state */
    reference_request = 2;
    haven_wall_calibration_attr_written(1, CAL_REFERENCE_ATTR);
    assert(calibration_result == CAL_BUSY && simulated_position == 25);
    raw = 3;
    reference_request = 2;
    haven_wall_calibration_attr_written(1, CAL_REFERENCE_ATTR);
    assert(calibration_result == CAL_APPLIED && simulated_position == 100);
    reference_request = 3;
    haven_wall_calibration_attr_written(1, CAL_REFERENCE_ATTR);
    assert(calibration_result == CAL_APPLIED && simulated_position == 255);
    assert(target(50) == HAL_ZIGBEE_ACTION_DENIED);
    assert(starts == n && outputs == 0);
    /* A reboot resets all virtual settings and leaves position unknown. */
    haven_wall_init();
    assert(config_up_ms == 1500 && config_down_ms == 1800);
    assert(simulated_position == 255 && !wall.armed && !outputs);
    assert(last_run_ms == 0 && last_run_direction == 0 && calibration_result == 0);
    return 0;
}
""")
    exe = tmp_path / "input_probe"
    subprocess.run(
        ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
         "-I", str(ROOT / "src"), str(harness), "-o", str(exe)],
        check=True,
    )
    subprocess.run([str(exe)], check=True)
