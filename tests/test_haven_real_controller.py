"""Host-only combined real-time controller. No hardware or firmware output."""
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def test_real_controller(tmp_path):
    harness = tmp_path / "controller.c"
    harness.write_text(r"""
#include <assert.h>
#include "haven_real_controller.h"

static hr_controller r;
static hr_settings s = {.up_ms=24000,.down_ms=22000,.hard_limit_ms=30000};
static void step(uint32_t t, uint8_t raw, hw_cmd cmd, uint8_t out) {
    hrc_step(&r,t,raw,cmd,true);
    assert(hrc_output(&r)==out);
    assert(hrc_output(&r)!=3);
}
int main(void) {
    hrc_init(&r,0);
    step(1000,3,HW_UP,0);
    assert(!hrc_target(&r,1000,3,50));
    assert(!hrc_commission(&r,&s,1000,1));
    assert(hrc_commission(&r,&s,1000,3));
    step(1001,3,HW_IDLE,0);
    assert(!hrc_target(&r,1500,3,50));
    /* Unknown full command stays unknown; no physical feedback invented. */
    step(1500,3,HW_DOWN,2);
    step(23499,3,HW_DOWN,2);
    step(23500,3,HW_IDLE,0);
    assert(hp_percent(&r.position)==255);
    assert(hrc_reference(&r,0,3));
    assert(hrc_target(&r,23600,3,75));
    step(23999,3,HW_IDLE,0);
    step(24000,3,HW_IDLE,1);
    step(36000,3,HW_UP,1);
    assert(hp_percent(&r.position)==50);
    step(41999,3,HW_IDLE,1);
    step(42000,3,HW_IDLE,0);
    assert(hp_percent(&r.position)==75);
    assert(hrc_target(&r,42500,3,25));
    assert(hrc_output(&r)==2);
    step(48000,3,HW_STOP,0);
    assert(hp_percent(&r.position)==50);
    assert(hrc_target(&r,48010,3,100));
    step(48020,3,HW_STOP,0);
    step(49000,3,HW_IDLE,0);
    /* Both directions held is STOP, not a simultaneous output. */
    step(49010,1,HW_IDLE,1);
    step(49020,0,HW_UP,0);
    step(49030,3,HW_IDLE,0);
    step(49520,3,HW_IDLE,0);
    assert(hrc_reference(&r,0,3));
    step(50000,3,HW_UP,1);
    step(80000,3,HW_UP,0);
    assert(r.fault && hp_percent(&r.position)==255);
    step(81000,3,HW_DOWN,0);
    assert(!hrc_reference(&r,0,3));
    assert(hrc_commission(&r,&s,82000,3));
    step(82001,3,HW_IDLE,0);
    assert(hrc_reference(&r,100,3));
    /* A known endpoint request is a no-op; no relay pulse exposed. */
    step(82500,3,HW_UP,0);
    step(83000,3,HW_DOWN,2);
    step(83001,255,HW_IDLE,0);
    assert(hp_percent(&r.position)==255);
    return 0;
}
""")
    exe = tmp_path / "controller"
    subprocess.run(
        ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
         "-DHAVEN_HOST_REAL_TRAVEL=1", "-DHAVEN_B3Z_TIMING_BENCH=1",
         "-I", str(ROOT / "experiments"), str(harness),
         *[str(ROOT / "experiments" / name) for name in (
             "haven_real_controller.c", "haven_real_travel.c",
             "haven_wall_arbiter.c", "haven_position.c")],
         "-o", str(exe)], check=True,
    )
    subprocess.run([str(exe)], check=True)
