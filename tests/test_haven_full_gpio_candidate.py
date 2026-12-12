"""Exercise the isolated full GPIO candidate with mocked GPIO and NVM, never a motor."""
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def test_full_gpio_candidate(tmp_path):
    source_dir = tmp_path / "src" / "telink"
    source_dir.mkdir(parents=True)
    for name in ("haven_diag.c", "haven_diag.h"):
        shutil.copyfile(ROOT / "src" / "telink" / name, source_dir / name)
    experiment = tmp_path / "experiments"
    experiment.mkdir()
    for name in ("haven_wall_arbiter.h", "haven_wall_arbiter.c", "haven_position.h", "haven_position.c", "haven_real_travel.h", "haven_real_travel.c", "haven_real_controller.h", "haven_real_controller.c", "haven_real_output.h", "haven_real_output.c", "haven_real_shadow.c", "haven_real_gpio_bench.c"):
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
#define HAVEN_B3Z_REAL_PERSIST 1
#define HAVEN_B3Z_FULL_TRAVEL_TEST 1
#define HAVEN_B3Z_FULL_GPIO_CANDIDATE 1
#include "src/telink/haven_diag.c"

static uint32_t now;
static uint8_t raw=3, pins, configured;
static uint32_t last_off;
static unsigned starts;
uint32_t hal_millis(void) { return now; }
hal_gpio_pin_t hal_gpio_parse_pin(const char *s) {
    if (!strcmp(s,"C2")) return 0x204;
    if (!strcmp(s,"B5")) return 0x120;
    if (!strcmp(s,"D2")) return 1;
    if (!strcmp(s,"C3")) return 2;
    return HAL_INVALID_PIN;
}
void hal_gpio_init(hal_gpio_pin_t pin, uint8_t input, hal_gpio_pull_t pull) {
    assert(pull==HAL_GPIO_PULL_NONE);
    if (input) assert(pin==0x204 || pin==0x120);
    else {assert((pin==1 || pin==2) && !pins); configured |= pin;}
}
uint8_t hal_gpio_read(hal_gpio_pin_t pin) {
    assert(pin==0x204 || pin==0x120);
    return pin==0x204 ? raw&1u : (raw>>1)&1u;
}
void hal_gpio_clear(hal_gpio_pin_t pin) {
    assert(pin==1 || pin==2);
    if(pins & pin) last_off=now;
    pins &= (uint8_t)~pin;
}
void hal_gpio_set(hal_gpio_pin_t pin) {
    assert(configured==3 && !pins && (pin==1 || pin==2));
    assert(now-last_off>=1000);
    pins=pin;
    ++starts;
}
/* Dedicated NVM item only. */
static bool present, fail_read, fail_write, corrupt_readback;
static unsigned writes;
static uint8_t nv[HR_RECORD_SIZE];
hal_nvm_status_t hal_nvm_read(uint8_t item,uint16_t size,uint8_t *data) {
    assert(item==NV_ITEM_HAVEN_B3Z_FULL_GPIO_SETTINGS && size==HR_RECORD_SIZE);
    assert(mask==0);
    if(fail_read) return HAL_NVM_ERROR;
    if(!present) return HAL_NVM_NOT_FOUND;
    memcpy(data,nv,size);
    if(corrupt_readback) data[4]^=1;
    return HAL_NVM_SUCCESS;
}
hal_nvm_status_t hal_nvm_write(uint8_t item,uint16_t size,uint8_t *data) {
    assert(item==NV_ITEM_HAVEN_B3Z_FULL_GPIO_SETTINGS && size==HR_RECORD_SIZE);
    assert(mask==0);
    ++writes;
    if(fail_write) return HAL_NVM_ERROR;
    memcpy(nv,data,size);
    present=true;
    return HAL_NVM_SUCCESS;
}
void hal_zigbee_notify_attribute_changed(uint8_t ep, uint16_t cluster, uint16_t attr) {
    assert(ep==1 && cluster==0x0102 && (attr==8 || (attr>=RS_UP && attr<=RS_OUTPUT_FAULT)));
}
static void step(uint32_t t,uint8_t r,uint8_t expected) {
    now=t; raw=r;
    haven_input_poll();
    haven_wall_poll();
    assert(mask==expected && pins==expected && pins!=3);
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
    assert(configured==3 && !pins && ready && !commissioned);
    step(20,3,0); step(40,3,0); step(60,3,0); step(80,3,0);
    write32(RS_UP,72000); write32(RS_DOWN,84000); write32(RS_LIMIT,100000);
    write8(RS_APPLY,1);
    assert(result==1 && commissioned && !pins && writes==1);
    step(1080,3,0);
    write8(RS_REFERENCE,1);
    assert(cmd(0,NULL,0)==HAL_ZIGBEE_CMD_PROCESSED && pins==1);
    step(3080,3,1);
    step(73079,3,1);
    step(73080,3,0);
    assert(last_ms==72000 && last_direction==HW_UP && lift==0 && !fault);
    assert(cmd(1,NULL,0)==HAL_ZIGBEE_CMD_PROCESSED && !pins);
    step(74079,3,0);
    step(74080,3,2);
    step(158079,3,2);
    step(158080,3,0);
    assert(last_ms==84000 && last_direction==HW_DOWN && lift==100 && !fault);
    step(159080,3,0);
    uint8_t target=50;
    assert(cmd(5,&target,1)==HAL_ZIGBEE_CMD_PROCESSED && pins==1);
    step(195079,3,1);
    step(195080,3,0);
    assert(last_ms==36000 && lift==50 && !fault);
    step(196080,3,0);
    assert(cmd(1,NULL,0)==HAL_ZIGBEE_CMD_PROCESSED && pins==2);
    step(199080,3,2);
    assert(cmd(2,NULL,0)==HAL_ZIGBEE_CMD_PROCESSED && !pins && last_ms==3000);
    step(200080,3,0);
    assert(cmd(0,NULL,0)==HAL_ZIGBEE_CMD_PROCESSED && pins==1);
    step(300080,3,0);
    assert(output_fault && fault && lift==255 && !pins);
    assert(cmd(1,NULL,0)==HAL_ZIGBEE_ACTION_DENIED);
    haven_wall_init();
    assert(commissioned && staged_up==72000 && staged_down==84000 && lift==255 && !pins);
    assert(!sim.arbiter.armed && !output_fault && !last_ms && writes==1);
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
