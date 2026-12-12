#include "config_nv.h"
#include "hal/nvm.h"
#include "hal/printf_selector.h"
#include "nvm_items.h"
#include <string.h>

#ifdef HAL_SILABS
#include "silabs_config.h"
#endif

#ifndef STRINGIFY
#define _STRINGIFY(x)    #x
#define STRINGIFY(x)     _STRINGIFY(x)
#endif

#ifndef DEFAULT_CONFIG
const char default_config_data[] = "unknown;TS0012-CUSTOM;";
#else
const char default_config_data[] = STRINGIFY(DEFAULT_CONFIG);
#endif

device_config_str_t device_config_str;

void device_config_write_to_nv() {
    printf("Writing config to nv: %s\r\n", device_config_str.data);
    hal_nvm_status_t st = 0;

    printf("Size: %d\r\n", (int)sizeof(device_config_str));
    st = hal_nvm_write(NV_ITEM_DEVICE_CONFIG, sizeof(device_config_str),
                       (uint8_t *)&device_config_str);

    if (st != HAL_NVM_SUCCESS) {
        printf(
            "Failed to write DEVICE_CONFIG_DATA to NV, status: %d. (bytes: %d)\r\n",
            st, device_config_str.size);
    } else {
        printf("success!\r\n");
    }
}

void device_config_read_from_nv() {
#ifdef HAVEN_B3Z_DIAG
    /* Ignore every stored pin assignment in diagnostic mode. */
#ifdef HAVEN_B3Z_COVER_RC
    const char diag_config[] = "aaifmpuq;HAVEN-B3Z-COVER;";
#elif defined(HAVEN_B3Z_FULL_GPIO_CANDIDATE)
    const char diag_config[] = "aaifmpuq;HAVEN-B3Z-FULL-GPIO;";
#elif defined(HAVEN_B3Z_FULL_TRAVEL_TEST)
    const char diag_config[] = "aaifmpuq;HAVEN-B3Z-FULL-TEST;";
#elif defined(HAVEN_B3Z_REAL_GPIO_BENCH)
    const char diag_config[] = "aaifmpuq;HAVEN-B3Z-REAL-GPIO-TEST;";
#elif defined(HAVEN_B3Z_REAL_PERSIST)
    const char diag_config[] = "aaifmpuq;HAVEN-B3Z-REAL-SET-SIM;";
#elif defined(HAVEN_B3Z_REAL_SHADOW)
    const char diag_config[] = "aaifmpuq;HAVEN-B3Z-REAL-SIM;";
#elif defined(HAVEN_B3Z_UI_BENCH)
    const char diag_config[] = "aaifmpuq;HAVEN-B3Z-UI-TEST;";
#elif defined(HAVEN_B3Z_SETTINGS_BENCH)
    const char diag_config[] = "aaifmpuq;HAVEN-B3Z-SET-TEST;";
#elif defined(HAVEN_B3Z_CALIBRATION_BENCH)
    const char diag_config[] = "aaifmpuq;HAVEN-B3Z-CAL-TEST;";
#elif defined(HAVEN_B3Z_POSITION_BENCH)
    const char diag_config[] = "aaifmpuq;HAVEN-B3Z-POS-TEST;";
#elif defined(HAVEN_B3Z_WALL_BENCH)
    const char diag_config[] = "aaifmpuq;HAVEN-B3Z-WALL-TEST;";
#elif defined(HAVEN_B3Z_INPUT_PROBE)
    const char diag_config[] = "aaifmpuq;HAVEN-B3Z-INPUT-TEST;";
#else
    const char diag_config[] = "aaifmpuq;HAVEN-B3Z-DIAG;";
#endif
    memset(&device_config_str, 0, sizeof(device_config_str));
    memcpy(device_config_str.data, diag_config, sizeof(diag_config));
    device_config_str.size = sizeof(diag_config) - 1;
    return;
#elif defined(HAVEN_B3Z_COVER_BENCH)
    /* Lock the isolated bench profile; never restore arbitrary stored GPIOs. */
    const char bench_config[] = "aaifmpuq;HAVEN-B3Z-COVER-TEST;CD2C3;";
    memset(&device_config_str, 0, sizeof(device_config_str));
    memcpy(device_config_str.data, bench_config, sizeof(bench_config));
    device_config_str.size = sizeof(bench_config) - 1;
    return;
#else
    hal_nvm_status_t st = 0;

    st = hal_nvm_read(NV_ITEM_DEVICE_CONFIG, sizeof(device_config_str),
                      (uint8_t *)&device_config_str);

    if (st != HAL_NVM_SUCCESS) {
        printf("Failed to read NV_ITEM_DEVICE_CONFIG, using default config "
               "instead, status: %d. (bytes: %d)\r\n",
               st, device_config_str.size);
        memcpy(device_config_str.data, default_config_data,
               sizeof(default_config_data));
        device_config_str.size = strlen((const char *)default_config_data);
    }

    printf("Using config: %d chars from\r\n%s\r\n", device_config_str.size,
           device_config_str.data);
#endif
}
