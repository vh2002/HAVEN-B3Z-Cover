"""Exercise the actual RAM migration routine against a simulated NOR flash."""
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
TELINK = ROOT / "src/telink"
FACTORY = ROOT / "bin/_factory/telink/MODULE_GIRIER_TS0002.bin"

MOCK = r'''
#include <assert.h>
#include <setjmp.h>
#include <stdio.h>
#include <string.h>
#include "ota_reformating/ensure_ota_scheme.h"
#include "ota_reformating/ram_code_flash.h"

static unsigned char flash[0x100000], before[0x100000];
static jmp_buf reset;
static unsigned mid = 0x1460c8, writes, erases, fail_readback, published;
static unsigned size = 183396;
static void put32(unsigned addr, unsigned value) {
    for (unsigned i=0; i<4; i++) flash[addr+i]=(unsigned char)(value>>(8*i));
}
static unsigned get32(unsigned addr) {
    return (unsigned)flash[addr] | (unsigned)flash[addr+1]<<8 |
           (unsigned)flash[addr+2]<<16 | (unsigned)flash[addr+3]<<24;
}
void test_reset(void) { longjmp(reset, 1); }
unsigned int ram_code_flash_read_mid(void) { return mid; }
void ram_code_flash_read_page(unsigned long addr, unsigned long len, unsigned char *buf) {
    assert(addr+len<=sizeof(flash));
    memcpy(buf,flash+addr,len);
    if(fail_readback && addr==0x40100 && writes>1) buf[0]^=1;
}
void ram_code_flash_erase_sector(unsigned long addr) {
    assert(addr%4096==0 && addr+4096<=sizeof(flash));
    assert(addr>=0x40000 && addr<0x80000);
    memset(flash+addr,255,4096); erases++;
}
void ram_code_flash_write_page(unsigned long addr,unsigned long len,unsigned char *buf) {
    assert(addr+len<=sizeof(flash));
    if(addr==0x40008) {
        assert(len==4);
        for(unsigned i=0;i<((size+255)&~255u);i++)
            if(i<8 || i>=12) assert(flash[0x40000+i]==before[0x8000+i]);
        published++;
    }
    if(addr<0x40000) assert(published==1);
    for(unsigned long i=0;i<len;i++) flash[addr+i]&=buf[i];
    writes++;
}
void ram_code_flash_write_status(flash_status_typedef_e type,unsigned short data) {
    (void)type; (void)data;
}
static void init(unsigned source) {
    memcpy(flash,before,sizeof(flash));
    // Fixture is a real reference dump; replace only the mock installed image.
    memset(flash+0x8000,255,0x38000);
    for(unsigned i=0;i<size;i++) flash[source+i]=(unsigned char)(i*13u);
    put32(source+8,TL_START_UP_FLAG_WHOLE);
    put32(source+24,size);
    writes=erases=published=fail_readback=0;
    mid=0x1460c8;
}
static void run(void) {
    if(setjmp(reset)==0) { ensure_correct_ota_scheme(); assert(!"expected reset"); }
}
int main(int argc,char **argv) {
    assert(argc==2);
    FILE *f=fopen(argv[1],"rb"); assert(f);
    assert(fread(before,1,sizeof(before),f)==sizeof(before)); fclose(f);
    // Retain original factory sector and compare after successful migration.
    init(0x8000);
    unsigned char expected[0x30000];
    memcpy(expected,flash+0x8000,size);
    // The write mock compares against the staged source, not the original OTA.
    memcpy(before+0x8000,expected,size);
    run();
    assert(published==1 && erases>0);
    assert(get32(8)==0 && get32(0x8008)==0);
    assert(memcmp(expected,flash+0x40000,size)==0);
    assert(memcmp(before+0xf8000,flash+0xf8000,4096)==0);
    init(0x8000); mid=0x1360c8; run();
    assert(writes==0 && erases==0);
    init(0x20000); run();
    assert(writes==0 && erases==0);
    init(0x8000); fail_readback=1; run();
    assert(published==0 && get32(0x40008)==0xffffffff);
    assert(get32(0x8008)==TL_START_UP_FLAG_WHOLE);
    puts("HAVEN RAM migration mock checks passed");
    return 0;
}
'''

def test_haven_ram_migration(tmp_path):
    (tmp_path / "chip_8258").mkdir()
    (tmp_path / "chip_8258/flash.h").write_text(
        "#pragma once\ntypedef enum { FLASH_TYPE_8BIT_STATUS } flash_status_typedef_e;\n"
    )
    (tmp_path / "tl_common.h").write_text(
        "#pragma once\n#include <stdint.h>\n#include <stdbool.h>\n"
        "typedef uint32_t u32; typedef uint8_t u8;\n"
        "#define _attribute_ram_code_sec_\n"
        "#define FLASH_ADDR_OF_OTA_IMAGE 0x40000\n"
        "void test_reset(void) __attribute__((noreturn));\n"
        "#define SYSTEM_RESET() test_reset()\n"
    )
    src = tmp_path / "mock.c"
    src.write_text(MOCK)
    exe = tmp_path / "mock"
    subprocess.run(["cc", "-std=c99", "-Wall", "-Wextra", "-DHAVEN_B3Z_DIAG=1",
                    "-I", str(tmp_path), "-I", str(TELINK),
                    str(src), str(TELINK / "ota_reformating/ensure_ota_scheme.c"),
                    "-o", str(exe)], check=True)
    subprocess.run([str(exe), str(FACTORY)], check=True)
