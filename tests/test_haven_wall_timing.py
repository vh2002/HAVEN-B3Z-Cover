"""Exercise real sampling, arbiter and output adapter for the v135 timing trial."""
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def test_wall_timing_bench(tmp_path):
    source_dir = tmp_path / "src" / "telink"
    source_dir.mkdir(parents=True)
    for name in ("haven_diag.c", "haven_diag.h"):
        shutil.copyfile(ROOT / "src" / "telink" / name, source_dir / name)
    experiment = tmp_path / "experiments"
    experiment.mkdir()
    for name in ("haven_wall_arbiter.h", "haven_wall_arbiter.c", "haven_wall_bench.c"):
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
    assert(ep == 1 && cluster == 0x0102 && attr == 0xff00);
}
static void step(uint32_t t, uint8_t r, uint8_t expected) {
    now = t; raw = r;
    haven_input_poll();
    haven_wall_poll();
    assert(outputs == expected);
}
int main(void) {
    fixture.flash_size = 1048576u;
    int valid[] = {13, 11, 1, 1, 10, 5};
    for (unsigned i = 0; i < 6; ++i) fixture.gpio.value[i] = valid[i];
    haven_diag_collect();
    haven_input_init();
    haven_wall_init();
    step(20, 3, 0); step(40, 3, 0); step(60, 3, 0);
    assert(haven_input_levels == 255);
    step(80, 3, 0);
    assert(haven_input_levels == 3);
    step(1000, 3, 0);
    for (unsigned r = 1; r <= 2; ++r) {
        uint32_t t = 2000u + (r-1u)*4000u;
        uint32_t s1 = haven_input_s1_edges, s2 = haven_input_s2_edges;
        unsigned n = starts, m = stops;
        /* Short, two-sample press does not energize. */
        step(t, r, 0); step(t+20, r, 0);
        step(t+40, 3, 0); step(t+60, 3, 0);
        step(t+80, 3, 0); step(t+100, 3, 0);
        assert(starts == n && stops == m);
        assert(haven_input_s1_edges == s1 && haven_input_s2_edges == s2);
        /* Three samples still accept the press. Three released samples
           followed by a rebound must not rearm the button. */
        step(t+120, r, 0); step(t+140, r, 0); step(t+160, r, r);
        step(t+180, 3, r); step(t+200, 3, r); step(t+220, 3, r);
        step(t+240, r, r); step(t+260, r, r); step(t+280, r, r);
        assert(starts == n+1 && stops == m);
        assert(haven_input_levels == r);
        step(t+300, 3, r); step(t+320, 3, r);
        step(t+340, 3, r); step(t+360, 3, r);
        assert(haven_input_s1_edges == s1+(r==2 ? 2 : 0));
        assert(haven_input_s2_edges == s2+(r==1 ? 2 : 0));
        /* Opposite local press is STOP only, then new press queues. */
        uint8_t opposite = 3u-r;
        step(t+380, opposite, r); step(t+400, opposite, r);
        step(t+420, opposite, 0);
        step(t+440, 3, 0); step(t+460, 3, 0);
        step(t+480, 3, 0); step(t+500, 3, 0);
        step(t+520, opposite, 0); step(t+540, opposite, 0);
        step(t+560, opposite, 0);
        step(t+580, 3, 0); step(t+600, 3, 0);
        step(t+620, 3, 0); step(t+640, 3, 0);
        step(t+919, 3, 0); step(t+920, 3, opposite);
        step(t+2919, 3, opposite); step(t+2920, 3, 0);
        assert(starts == n+2 && stops == m+2);
    }
    /* Raw dual-low stops immediately; stable conflict release
       still respects the 500 ms interval; STOP cancels any queue. */
    step(10000, 1, 0); step(10020, 1, 0); step(10040, 1, 1);
    step(10041, 0, 0);
    step(10060, 0, 0); step(10080, 0, 0); step(10100, 0, 0);
    step(10120, 2, 0); step(10140, 2, 0); step(10160, 2, 0);
    step(10540, 2, 0); step(10541, 2, 2);
    now = 10560; assert(wall_step(HW_STOP)); assert(outputs == 0);
    step(12000, 2, 0);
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
