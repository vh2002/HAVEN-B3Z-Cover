"""Exercise the hardware-independent output boundary using mock I/O."""
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def test_real_output_boundary(tmp_path):
    harness = tmp_path / "output.c"
    harness.write_text(r"""
#include <assert.h>
#include "haven_real_output.h"

static uint32_t now, last_off;
static uint8_t pins;
static unsigned starts;
static uint32_t set_delay=2, clear_delay=3, idle_clear_delay;
static void clear(void *ctx) {
    (void)ctx;
    if(pins) {
        pins=0;
        now+=clear_delay;
        last_off=now;
    } else now+=idle_clear_delay;
}
static void set(void *ctx,uint8_t mask) {
    (void)ctx;
    assert(!pins && (mask==1 || mask==2));
    assert(now-last_off>=500);
    pins=mask;
    now+=set_delay;
    starts++;
}
static uint32_t ms(void *ctx) {(void)ctx;return now;}
static hr_controller r;
static hr_output o;
static hr_settings s={.up_ms=24000,.down_ms=22000,.hard_limit_ms=30000};
static void step(uint32_t t,hw_cmd cmd,uint8_t expected) {
    now=t;
    hrc_step(&r,now,3,cmd,true);
    assert(hro_apply(&o,&r));
    assert(pins==expected && pins!=3);
}
int main(void) {
    hrc_init(&r,0);
    hro_init(&o,(hr_output_io){.clear_both=clear,.set_one=set,.millis=ms});
    assert(hrc_commission(&r,&s,0,3));
    step(1,HW_IDLE,0);
    step(500,HW_UP,1);
    assert(o.on_since==502 && r.deadline.started==502 && r.position.started==502);
    assert(o.guard_since==500 && o.guard_limit_ms==30000);
    step(1000,HW_UP,1);
    assert(starts==1 && r.deadline.started==502);
    step(12000,HW_DOWN,0);
    assert(o.off_since==12003 && r.arbiter.off_since==12003 && o.last_run_ms==11501);
    step(12502,HW_IDLE,0);
    step(12503,HW_IDLE,2);
    assert(o.on_since==12505);
    step(34504,HW_IDLE,2);
    step(34505,HW_IDLE,0);
    assert(o.off_since==34508);
    assert(hp_percent(&r.position)==255);
    assert(hrc_reference(&r,0,3));
    now=35008;
    assert(hrc_target(&r,now,3,50));
    assert(hro_apply(&o,&r) && pins==1);
    step(41010,HW_STOP,0);
    assert(hp_percent(&r.position)==25);
    step(41513,HW_UP,1);
    /* Independently handle the planned deadline without controller poll. */
    now=o.on_since+r.deadline.planned_ms;
    assert(hro_apply(&o,&r) && !pins && !o.fault && !r.deadline.active);
    assert(hp_percent(&r.position)==100 && !r.arbiter.armed);
    uint32_t stopped=o.off_since;
    step(stopped+1,HW_IDLE,0);
    step(stopped+500,HW_DOWN,2);
    /* Independently detect hard expiry even if controller step was omitted. */
    now=o.guard_since+s.hard_limit_ms;
    assert(!hro_apply(&o,&r) && !pins && o.fault && r.fault);
    assert(hp_percent(&r.position)==255);
    assert(!r.deadline.active && r.arbiter.pending==HW_IDLE);
    assert(hrc_commission(&r,&s,now,3));
    hrc_step(&r,now+600,3,HW_UP,true);
    assert(!hro_apply(&o,&r) && !pins); /* latched output fault */
    /* A delayed OFF callback crossing the bound must latch a fault. */
    now=100000; pins=0; last_off=now;
    hrc_init(&r,now);
    hro_init(&o,(hr_output_io){.clear_both=clear,.set_one=set,.millis=ms});
    assert(hrc_commission(&r,&s,now,3));
    step(100001,HW_IDLE,0);
    step(100500,HW_UP,1);
    now=o.guard_since+o.guard_limit_ms-1;
    hrc_step(&r,now,3,HW_STOP,true);
    assert(!hro_apply(&o,&r) && !pins && o.fault && r.fault);
    /* A stalled ON callback must not create a fresh guard on return. */
    now=200000; last_off=now;
    hrc_init(&r,now);
    hro_init(&o,(hr_output_io){.clear_both=clear,.set_one=set,.millis=ms});
    assert(hrc_commission(&r,&s,now,3));
    step(200001,HW_IDLE,0);
    set_delay=30000;
    now=200500; hrc_step(&r,now,3,HW_UP,true);
    assert(!hro_apply(&o,&r) && !pins && o.fault && r.fault);
    /* Pre-start clear delay consumes the planned authorization window. */
    now=300000; last_off=now; set_delay=2;
    hrc_init(&r,now);
    hro_init(&o,(hr_output_io){.clear_both=clear,.set_one=set,.millis=ms});
    assert(hrc_commission(&r,&s,now,3));
    step(300001,HW_IDLE,0);
    unsigned before=starts;
    idle_clear_delay=24000;
    now=300500; hrc_step(&r,now,3,HW_UP,true);
    assert(!hro_apply(&o,&r) && !pins && starts==before && o.fault);
    return 0;
}
""")
    exe = tmp_path / "output"
    subprocess.run(
        ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
         "-DHAVEN_HOST_REAL_TRAVEL=1", "-DHAVEN_B3Z_TIMING_BENCH=1",
         "-I", str(ROOT / "experiments"), str(harness),
         *[str(ROOT / "experiments" / name) for name in (
             "haven_real_output.c", "haven_real_controller.c", "haven_real_travel.c",
             "haven_wall_arbiter.c", "haven_position.c")],
         "-o", str(exe)], check=True,
    )
    subprocess.run([str(exe)], check=True)
