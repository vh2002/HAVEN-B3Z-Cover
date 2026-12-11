"""Exercise v140 Telink symbolic adapter with no output or NVM implementation."""
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def test_real_shadow_adapter(tmp_path):
    source_dir = tmp_path / "src" / "telink"
    source_dir.mkdir(parents=True)
    for name in ("haven_diag.c", "haven_diag.h"):
        shutil.copyfile(ROOT / "src" / "telink" / name, source_dir / name)
    experiment = tmp_path / "experiments"
    experiment.mkdir()
    for name in ("haven_wall_arbiter.h", "haven_wall_arbiter.c", "haven_position.h", "haven_position.c", "haven_real_travel.h", "haven_real_travel.c", "haven_real_controller.h", "haven_real_controller.c", "haven_real_shadow.c"):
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
#define HAVEN_B3Z_REAL_SHADOW 1
#include "src/telink/haven_diag.c"

static uint32_t now;
static uint8_t raw=3;
uint32_t hal_millis(void) { return now; }
hal_gpio_pin_t hal_gpio_parse_pin(const char *s) {
    if (!strcmp(s,"C2")) return 0x204;
    if (!strcmp(s,"B5")) return 0x120;
    return HAL_INVALID_PIN;
}
void hal_gpio_init(hal_gpio_pin_t pin, uint8_t input, hal_gpio_pull_t pull) {
    assert(input && pull==HAL_GPIO_PULL_NONE);
    assert(pin==0x204 || pin==0x120);
}
uint8_t hal_gpio_read(hal_gpio_pin_t pin) {
    assert(pin==0x204 || pin==0x120);
    return pin==0x204 ? raw&1u : (raw>>1)&1u;
}
/* Intentionally no hal_gpio_set/clear or hal_nvm_* symbols. Linking
   the physical output adapter or writing flash must fail this test. */
void hal_zigbee_notify_attribute_changed(uint8_t ep, uint16_t cluster, uint16_t attr) {
    assert(ep==1 && cluster==0x0102 && (attr==8 || (attr>=RS_UP && attr<=RS_FAULT)));
}
static void step(uint32_t t,uint8_t r,uint8_t expected) {
    now=t; raw=r;
    haven_input_poll();
    haven_wall_poll();
    assert(mask==expected && mask!=3);
}
static hal_zigbee_cluster clusters[1];
static hal_zigbee_endpoint ep={.endpoint=1,.clusters=clusters};
static hal_zigbee_cmd_result_t cmd(uint8_t c,void *p,uint16_t n) {
    return clusters[0].cmd_callback(1,0x0102,c,p,n);
}
static void write8(uint16_t attr,uint8_t val) {
    for(unsigned i=0;i<clusters[0].attribute_count;i++) {
        hal_zigbee_attribute *a=&clusters[0].attributes[i];
        if(a->attribute_id==attr) {
            assert(a->flag==ATTR_WRITABLE);
            *a->value=val;
            haven_wall_calibration_attr_written(1,attr);
            return;
        }
    }
    assert(0);
}
static void write32(uint16_t attr,uint32_t val) {
    for(unsigned i=0;i<clusters[0].attribute_count;i++) {
        hal_zigbee_attribute *a=&clusters[0].attributes[i];
        if(a->attribute_id==attr) {
            assert(a->flag==ATTR_WRITABLE);
            memcpy(a->value,&val,4);
            haven_wall_calibration_attr_written(1,attr);
            return;
        }
    }
    assert(0);
}
int main(void) {
    fixture.flash_size=1048576u;
    int valid[]={13,11,1,1,10,5};
    for(unsigned i=0;i<6;i++)fixture.gpio.value[i]=valid[i];
    haven_diag_collect(); haven_input_init(); haven_wall_init();
    haven_wall_add_to_endpoint(&ep);
    assert(ep.cluster_count==1 && clusters[0].attribute_count==13);
    step(20,3,0); step(40,3,0); step(60,3,0); step(80,3,0);
    assert(!commissioned && lift==255);
    assert(cmd(0,NULL,0)==HAL_ZIGBEE_ACTION_DENIED);
    write32(RS_UP,72000); write32(RS_DOWN,84000);
    write32(RS_LIMIT,80000);
    write8(RS_APPLY,1);
    assert(result==3 && !commissioned && !mask);
    write32(RS_LIMIT,100000);
    write8(RS_APPLY,1);
    assert(result==1 && commissioned && !mask && !apply_request);
    step(600,3,0);
    uint8_t target=25; /* ZCL 25 = 75% open */
    assert(cmd(5,&target,1)==HAL_ZIGBEE_ACTION_DENIED);
    write8(RS_REFERENCE,1);
    assert(result==1 && lift==100 && !ref_request);
    assert(cmd(5,&target,1)==HAL_ZIGBEE_CMD_PROCESSED && mask==1);
    step(36600,3,1); assert(lift==50);
    write32(RS_UP,60000);
    write8(RS_APPLY,1);
    assert(result==2 && sim.settings.up_ms==72000);
    assert(cmd(0,NULL,0)==HAL_ZIGBEE_ACTION_DENIED);
    step(54599,3,1);
    step(54600,3,0); assert(lift==25);
    step(55100,3,0);
    assert(cmd(1,NULL,0)==HAL_ZIGBEE_CMD_PROCESSED && mask==2);
    step(55200,0,0); /* unconfirmed conflict, no automatic restart */
    step(55220,1,0); step(55240,1,0); step(55260,1,0);
    step(56000,1,0);
    step(56020,3,0); step(56040,3,0); step(56060,3,0); step(56080,3,0);
    write8(RS_REFERENCE,1);
    assert(lift==100);
    assert(cmd(0,NULL,0)==HAL_ZIGBEE_CMD_PROCESSED && mask==1);
    step(156080,3,0); assert(fault && lift==255);
    assert(cmd(0,NULL,0)==HAL_ZIGBEE_ACTION_DENIED);
    haven_wall_init();
    assert(!commissioned && !mask && lift==255 && !staged_up);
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
