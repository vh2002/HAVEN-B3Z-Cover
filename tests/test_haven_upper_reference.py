"""Host-only combined real-time controller. No hardware or firmware output."""
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def test_upper_reference(tmp_path):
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
static void reset(uint32_t t) {
    hrc_init(&r,t);
    assert(hrc_commission(&r,&s,t,3));
    step(t+1,3,HW_IDLE,0);
    assert(hp_percent(&r.position)==255);
}
int main(void) {
    reset(0);
    step(1000,3,HW_IDLE,0);
    step(2000,3,HW_DOWN,1);
    step(25999,3,HW_IDLE,1);
    step(26000,3,HW_IDLE,0);
    assert(hp_percent(&r.position)==100);
    step(27000,3,HW_IDLE,0); /* no replay */
    assert(hrc_target(&r,28000,3,50));
    assert(hrc_output(&r)==2);
    step(39000,3,HW_IDLE,0);
    assert(hp_percent(&r.position)==50);
    reset(40000);
    assert(hrc_target(&r,41000,3,25));
    assert(hrc_output(&r)==1);
    step(65000,3,HW_STOP,0); /* STOP wins even at deadline */
    assert(hp_percent(&r.position)==255);
    step(66000,3,HW_UP,1);
    step(90000,3,HW_IDLE,0);
    assert(hp_percent(&r.position)==100);
    reset(100000);
    step(101000,2,HW_IDLE,1); /* physical DOWN requests upper reference */
    step(101020,3,HW_IDLE,1);
    step(102000,2,HW_IDLE,0); /* second press stops */
    assert(hp_percent(&r.position)==255);
    step(102020,3,HW_IDLE,0);
    step(103000,2,HW_IDLE,1);
    step(127000,0,HW_IDLE,0); /* conflict on deadline */
    assert(hp_percent(&r.position)==255);
    step(127020,3,HW_IDLE,0);
    reset(130000);
    step(131000,3,HW_UP,1);
    step(132000,255,HW_IDLE,0);
    assert(hp_percent(&r.position)==255);
    reset(140000);
    step(141000,3,HW_UP,1);
    step(171000,3,HW_IDLE,0); /* hard timeout */
    assert(r.fault && hp_percent(&r.position)==255);
    reset(180000);
    step(181000,3,HW_UP,1);
    reset(182000); /* interrupted power / reboot */
    step(184000,3,HW_IDLE,0);
    assert(hp_percent(&r.position)==255);
    return 0;
}
""")
    exe = tmp_path / "controller"
    subprocess.run(
        ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
         "-DHAVEN_HOST_REAL_TRAVEL=1", "-DHAVEN_B3Z_TIMING_BENCH=1", "-DHAVEN_B3Z_FULL_TRAVEL_TEST=1", "-DHAVEN_B3Z_AUTO_REFERENCE=1",
         "-I", str(ROOT / "experiments"), str(harness),
         *[str(ROOT / "experiments" / name) for name in (
             "haven_real_controller.c", "haven_real_travel.c",
             "haven_wall_arbiter.c", "haven_position.c")],
         "-o", str(exe)], check=True,
    )
    subprocess.run([str(exe)], check=True)
