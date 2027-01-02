// Narrow ESP-IDF platform shim for the MeshBlood Heltec V4 companion firmware.
// It owns SDK setup and byte transports only: no MeshCore protocol, role,
// identity, packet or persistence policy lives here. All of that is Blood code.
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "sdkconfig.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_random.h"
#include "driver/usb_serial_jtag.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "nvs.h"

extern void meshblood_firmware_run(void);

static nvs_handle_t s_nvs;
static bool s_nvs_ready = false;
static bool s_usj_ready = false;

// Path -> NVS key. NVS keys are at most 15 characters; FNV-1a 64 gives a
// stable 60-bit key for the slash-separated MeshBlood file paths.
static uint64_t path_key(const uint8_t *p, uint32_t n)
{
    uint64_t h = 1469598103934665603ULL;
    for (uint32_t i = 0; i < n; i++) {
        h ^= (uint64_t)p[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static void key_text(uint64_t h, char out[16])
{
    static const char hex[] = "0123456789abcdef";
    for (int i = 0; i < 15; i++) {
        out[14 - i] = hex[(h >> (i * 4)) & 0xF];
    }
    out[15] = '\0';
}

int32_t mb_board_init(void)
{
    if (!s_nvs_ready) {
        esp_err_t err = nvs_flash_init();
        if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
            nvs_flash_erase();
            err = nvs_flash_init();
        }
        if (err == ESP_OK) {
            err = nvs_open("meshblood", NVS_READWRITE, &s_nvs);
        }
        s_nvs_ready = (err == ESP_OK);
    }

    if (!s_usj_ready) {
        usb_serial_jtag_driver_config_t cfg = USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
        cfg.tx_buffer_size = 1024;
        cfg.rx_buffer_size = 512;
        s_usj_ready = (usb_serial_jtag_driver_install(&cfg) == ESP_OK);
    }
    return (s_nvs_ready && s_usj_ready) ? 0 : -1;
}

uint32_t mb_reset_reason(void)
{
    return (uint32_t)esp_reset_reason();
}

uint32_t mb_millis(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

void mb_delay_ms(uint32_t ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms));
}

void mb_random(uint8_t *out, uint32_t len)
{
    if (out && len) esp_fill_random(out, len);
}

int32_t mb_serial_write(const uint8_t *data, uint32_t len)
{
    if (!data || !len) return 0;
    if (!s_usj_ready) return -1;
    int n = usb_serial_jtag_write_bytes(data, (size_t)len, pdMS_TO_TICKS(20));
    return (int32_t)n;
}

int32_t mb_serial_read(uint8_t *out, uint32_t cap)
{
    if (!out || !cap) return 0;
    if (!s_usj_ready) return -1;
    return (int32_t)usb_serial_jtag_read_bytes(out, cap, 0);
}

int32_t mb_serial_connected(void)
{
    return (s_usj_ready && usb_serial_jtag_is_connected()) ? 1 : 0;
}

int32_t mb_fs_read(const uint8_t *path, uint32_t path_len, uint8_t *out, uint32_t cap)
{
    if (!s_nvs_ready || !path || !out) return -1;
    char key[16];
    key_text(path_key(path, path_len), key);
    size_t len = 0;
    esp_err_t err = nvs_get_blob(s_nvs, key, NULL, &len);
    if (err != ESP_OK) return -1;
    if (len > cap) len = cap;
    err = nvs_get_blob(s_nvs, key, out, &len);
    return (err == ESP_OK) ? (int32_t)len : -1;
}

int32_t mb_fs_write(const uint8_t *path, uint32_t path_len, const uint8_t *data, uint32_t data_len)
{
    if (!s_nvs_ready || !path) return -1;
    char key[16];
    key_text(path_key(path, path_len), key);
    esp_err_t err = nvs_set_blob(s_nvs, key, data, data_len);
    if (err == ESP_OK) err = nvs_commit(s_nvs);
    return (err == ESP_OK) ? (int32_t)data_len : -1;
}

int32_t mb_fs_exists(const uint8_t *path, uint32_t path_len)
{
    if (!s_nvs_ready || !path) return -1;
    char key[16];
    key_text(path_key(path, path_len), key);
    size_t len = 0;
    return nvs_get_blob(s_nvs, key, NULL, &len) == ESP_OK ? 1 : 0;
}

int32_t mb_fs_remove(const uint8_t *path, uint32_t path_len)
{
    if (!s_nvs_ready || !path) return -1;
    char key[16];
    key_text(path_key(path, path_len), key);
    esp_err_t err = nvs_erase_key(s_nvs, key);
    if (err == ESP_ERR_NVS_NOT_FOUND) return 0;
    if (err == ESP_OK) err = nvs_commit(s_nvs);
    return (err == ESP_OK) ? 1 : -1;
}

int32_t mb_fs_clear(void)
{
    if (!s_nvs_ready) return -1;
    esp_err_t err = nvs_erase_all(s_nvs);
    if (err == ESP_OK) err = nvs_commit(s_nvs);
    return (err == ESP_OK) ? 0 : -1;
}

uint32_t mb_battery_mv(void)
{
    // Battery ADC binding is added with the Heltec peripheral slice; until
    // then the platform reports unknown rather than a fabricated voltage.
    return 0;
}

void mb_reboot(void)
{
    esp_restart();
}

void app_main(void)
{
    // Blood owns the role boot and loop; app_main only enters it.
    meshblood_firmware_run();
}
