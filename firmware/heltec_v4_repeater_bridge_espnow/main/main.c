// Narrow ESP-IDF platform shim for the MeshBlood Heltec V4 ESP-NOW bridge repeater firmware.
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
#include "esp_rom_sys.h"
#include "driver/usb_serial_jtag.h"
#include "driver/gpio.h"
#include "driver/rtc_io.h"
#include "esp_sleep.h"
#include "driver/spi_master.h"
#include "driver/i2c_master.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_now.h"
#include "lwip/sockets.h"
#include <fcntl.h>
#include <errno.h>
#include "esp_adc/adc_oneshot.h"
#include "driver/temperature_sensor.h"
#include <sys/time.h>
#include <time.h>
#include "esp_attr.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "nvs.h"

extern void meshblood_repeater_espnow_firmware_run(void);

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

// ESP-NOW bridge (Wi-Fi station + esp_now): byte transport for the ESPNowBridge.
// One receive ring filled by the ESP-NOW callback and drained by mb_espnow_recv.
#define MB_ESPNOW_RING 8
#define MB_ESPNOW_MAX_FRAME 250
static bool s_espnow_ready = false;
static uint8_t s_espnow_rx[MB_ESPNOW_RING][MB_ESPNOW_MAX_FRAME];
static uint16_t s_espnow_rx_len[MB_ESPNOW_RING];
static volatile uint16_t s_espnow_rx_head = 0;
static volatile uint16_t s_espnow_rx_tail = 0;

static void mb_espnow_recv_cb(const esp_now_recv_info_t *info, const uint8_t *data, int len)
{
    (void)info;
    if (len <= 0 || len > MB_ESPNOW_MAX_FRAME) return;
    uint16_t next = (uint16_t)((s_espnow_rx_head + 1u) % MB_ESPNOW_RING);
    if (next == s_espnow_rx_tail) return;   /* ring full: drop */
    memcpy(s_espnow_rx[s_espnow_rx_head], data, (size_t)len);
    s_espnow_rx_len[s_espnow_rx_head] = (uint16_t)len;
    s_espnow_rx_head = next;
}

static void mb_espnow_send_cb(const esp_now_send_info_t *tx_info, esp_now_send_status_t status)
{
    (void)tx_info;
    (void)status;
}

int32_t mb_espnow_begin(uint32_t channel)
{
    if (s_espnow_ready) return 0;
    esp_err_t err = esp_netif_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return (int32_t)err;
    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return (int32_t)err;
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    err = esp_wifi_init(&cfg);
    if (err != ESP_OK) return (int32_t)err;
    esp_wifi_set_storage(WIFI_STORAGE_RAM);
    err = esp_wifi_set_mode(WIFI_MODE_STA);
    if (err != ESP_OK) return (int32_t)err;
    err = esp_wifi_start();
    if (err != ESP_OK) return (int32_t)err;
    err = esp_wifi_set_channel((uint8_t)channel, WIFI_SECOND_CHAN_NONE);
    if (err != ESP_OK) return (int32_t)err;
    err = esp_now_init();
    if (err != ESP_OK) return (int32_t)err;
    esp_now_register_recv_cb(mb_espnow_recv_cb);
    esp_now_register_send_cb(mb_espnow_send_cb);
    esp_now_peer_info_t peer = { 0 };
    memset(peer.peer_addr, 0xFF, ESP_NOW_ETH_ALEN);
    peer.channel = (uint8_t)channel;
    peer.encrypt = false;
    err = esp_now_add_peer(&peer);
    if (err != ESP_OK) return (int32_t)err;
    s_espnow_ready = true;
    return 0;
}

int32_t mb_espnow_end(void)
{
    if (!s_espnow_ready) return 0;
    uint8_t bcast[ESP_NOW_ETH_ALEN] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
    esp_now_del_peer(bcast);
    esp_now_unregister_recv_cb();
    esp_now_unregister_send_cb();
    esp_now_deinit();
    esp_wifi_stop();
    esp_wifi_deinit();
    s_espnow_ready = false;
    s_espnow_rx_head = 0;
    s_espnow_rx_tail = 0;
    return 0;
}

int32_t mb_espnow_send(const uint8_t *data, uint32_t len)
{
    if (!s_espnow_ready) return -1;
    uint8_t bcast[ESP_NOW_ETH_ALEN] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
    return (int32_t)esp_now_send(bcast, data, len);
}

int32_t mb_espnow_recv(uint8_t *out, uint32_t cap)
{
    if (!s_espnow_ready) return -1;
    if (s_espnow_rx_tail == s_espnow_rx_head) return -1;
    uint16_t len = s_espnow_rx_len[s_espnow_rx_tail];
    if (len > cap) {
        s_espnow_rx_tail = (uint16_t)((s_espnow_rx_tail + 1u) % MB_ESPNOW_RING);
        return -1;
    }
    memcpy(out, s_espnow_rx[s_espnow_rx_tail], len);
    s_espnow_rx_tail = (uint16_t)((s_espnow_rx_tail + 1u) % MB_ESPNOW_RING);
    return (int32_t)len;
}

// I2C master (OLED SSD1306): one bus and one device handle per boot.
static i2c_master_bus_handle_t s_i2c_bus = NULL;
static i2c_master_dev_handle_t s_i2c_dev = NULL;
static uint16_t s_i2c_addr = 0;

int32_t mb_i2c_init(uint32_t sda, uint32_t scl, uint32_t hz, uint32_t addr)
{
    if (s_i2c_dev) return 0;
    i2c_master_bus_config_t bus_cfg = { 0 };
    bus_cfg.i2c_port = -1;
    bus_cfg.sda_io_num = (gpio_num_t)sda;
    bus_cfg.scl_io_num = (gpio_num_t)scl;
    bus_cfg.clk_source = I2C_CLK_SRC_DEFAULT;
    bus_cfg.glitch_ignore_cnt = 7;
    bus_cfg.flags.enable_internal_pullup = 1;
    esp_err_t bus_err = i2c_new_master_bus(&bus_cfg, &s_i2c_bus);
    if (bus_err != ESP_OK) return (int32_t)bus_err;
    i2c_device_config_t dev_cfg = { 0 };
    dev_cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    dev_cfg.device_address = (uint16_t)addr;
    dev_cfg.scl_speed_hz = hz;
    esp_err_t dev_err = i2c_master_bus_add_device(s_i2c_bus, &dev_cfg, &s_i2c_dev);
    if (dev_err != ESP_OK) return (int32_t)dev_err;
    s_i2c_addr = (uint16_t)addr;
    return 0;
}

int32_t mb_i2c_probe(void)
{
    if (!s_i2c_bus) return -1;
    return (int32_t)i2c_master_probe(s_i2c_bus, s_i2c_addr, 50);
}

int32_t mb_i2c_write(const uint8_t *data, uint32_t len)
{
    if (!s_i2c_dev) return -1;
    esp_err_t err = i2c_master_transmit(s_i2c_dev, data, len, 100);
    for (int attempt = 0; attempt < 2 && err != ESP_OK; attempt++) {
        // A failed transfer can leave the bus in a state where the next one times
        // out; reset the bus (like a Clock-stretch recovery) then retry, matching
        // the Arduino Wire path which never checked endTransmission's result.
        i2c_master_bus_reset(s_i2c_bus);
        vTaskDelay(pdMS_TO_TICKS(5));
        err = i2c_master_transmit(s_i2c_dev, data, len, 100);
    }
    return (int32_t)err;
}

// Wi-Fi station + TCP server for the companion Wi-Fi transport (SerialWifiInterface).
// Events are queued as 1 = STA disconnected, 2 = STA got IP; mb_tcp_* expose one
// non-blocking listening socket and one current client.
#define MB_WIFI_EV_RING 8
static bool s_wifi_started = false;
static esp_netif_t *s_wifi_netif = NULL;
static volatile uint8_t s_wifi_ev[MB_WIFI_EV_RING];
static volatile uint16_t s_wifi_ev_head = 0;
static volatile uint16_t s_wifi_ev_tail = 0;
static volatile bool s_wifi_got_ip_flag = false;
static int s_tcp_listen_fd = -1;
static int s_tcp_client_fd = -1;

static void mb_wifi_push_event(uint8_t ev)
{
    uint16_t next = (uint16_t)((s_wifi_ev_head + 1u) % MB_WIFI_EV_RING);
    if (next == s_wifi_ev_tail) return;
    s_wifi_ev[s_wifi_ev_head] = ev;
    s_wifi_ev_head = next;
}

static void mb_wifi_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    (void)data;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        s_wifi_got_ip_flag = false;
        mb_wifi_push_event(1u);
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        s_wifi_got_ip_flag = true;
        mb_wifi_push_event(2u);
    }
}

int32_t mb_wifi_start(const char *ssid, const char *pwd)
{
    if (!s_wifi_started) {
        esp_err_t err = esp_netif_init();
        if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return (int32_t)err;
        err = esp_event_loop_create_default();
        if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return (int32_t)err;
        s_wifi_netif = esp_netif_create_default_wifi_sta();
        if (!s_wifi_netif) return -2;
        wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
        err = esp_wifi_init(&cfg);
        if (err != ESP_OK) return (int32_t)err;
        esp_wifi_set_storage(WIFI_STORAGE_RAM);
        esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, mb_wifi_event_handler, NULL);
        esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, mb_wifi_event_handler, NULL);
        err = esp_wifi_set_mode(WIFI_MODE_STA);
        if (err != ESP_OK) return (int32_t)err;
        err = esp_wifi_start();
        if (err != ESP_OK) return (int32_t)err;
        s_wifi_started = true;
    }
    wifi_config_t wc;
    memset(&wc, 0, sizeof(wc));
    size_t sl = strlen(ssid);
    if (sl > sizeof(wc.sta.ssid)) sl = sizeof(wc.sta.ssid);
    memcpy(wc.sta.ssid, ssid, sl);
    size_t pl = strlen(pwd);
    if (pl > sizeof(wc.sta.password)) pl = sizeof(wc.sta.password);
    memcpy(wc.sta.password, pwd, pl);
    wc.sta.threshold.authmode = pl > 0 ? WIFI_AUTH_WPA_PSK : WIFI_AUTH_OPEN;
    esp_err_t err = esp_wifi_set_config(WIFI_IF_STA, &wc);
    if (err != ESP_OK) return (int32_t)err;
    s_wifi_got_ip_flag = false;
    return (int32_t)esp_wifi_connect();
}

int32_t mb_wifi_disconnect(void)
{
    if (!s_wifi_started) return 0;
    return (int32_t)esp_wifi_disconnect();
}

int32_t mb_wifi_reconnect(void)
{
    if (!s_wifi_started) return -1;
    esp_wifi_disconnect();
    return (int32_t)esp_wifi_connect();
}

int32_t mb_wifi_take_event(void)
{
    if (s_wifi_ev_tail == s_wifi_ev_head) return 0;
    uint8_t ev = s_wifi_ev[s_wifi_ev_tail];
    s_wifi_ev_tail = (uint16_t)((s_wifi_ev_tail + 1u) % MB_WIFI_EV_RING);
    return (int32_t)ev;
}

int32_t mb_wifi_got_ip(void)
{
    return s_wifi_got_ip_flag ? 1 : 0;
}

int32_t mb_wifi_ip(uint8_t *out, uint32_t cap)
{
    if (!s_wifi_netif) return -1;
    esp_netif_ip_info_t info;
    memset(&info, 0, sizeof(info));
    if (esp_netif_get_ip_info(s_wifi_netif, &info) != ESP_OK) return -1;
    if (info.ip.addr == 0) return -1;
    char buf[20];
    snprintf(buf, sizeof(buf), IPSTR, IP2STR(&info.ip));
    size_t n = strlen(buf);
    if (n + 1u > cap) return -1;
    memcpy(out, buf, n + 1u);
    return (int32_t)n;
}

int32_t mb_tcp_listen(uint32_t port)
{
    if (s_tcp_listen_fd >= 0) return 0;
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    int on = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));
    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port = htons((uint16_t)port);
    sa.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(fd, (struct sockaddr *)&sa, sizeof(sa)) != 0) { close(fd); return -2; }
    if (listen(fd, 1) != 0) { close(fd); return -3; }
    int fl = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, fl | O_NONBLOCK);
    s_tcp_listen_fd = fd;
    return 0;
}

int32_t mb_tcp_poll_client(void)
{
    if (s_tcp_listen_fd < 0) return 0;
    struct sockaddr_in ca;
    socklen_t clen = sizeof(ca);
    int c = accept(s_tcp_listen_fd, (struct sockaddr *)&ca, &clen);
    if (c < 0) return 0;
    if (s_tcp_client_fd >= 0) {
        close(s_tcp_client_fd);
        s_tcp_client_fd = -1;
    }
    int fl = fcntl(c, F_GETFL, 0);
    fcntl(c, F_SETFL, fl | O_NONBLOCK);
    s_tcp_client_fd = c;
    return 1;
}

int32_t mb_tcp_read(uint8_t *out, uint32_t cap)
{
    if (s_tcp_client_fd < 0) return -1;
    int n = recv(s_tcp_client_fd, out, cap, 0);
    if (n > 0) return n;
    if (n == 0) {
        close(s_tcp_client_fd);
        s_tcp_client_fd = -1;
        return -1;
    }
    if (errno == EAGAIN || errno == EWOULDBLOCK) return 0;
    close(s_tcp_client_fd);
    s_tcp_client_fd = -1;
    return -1;
}

int32_t mb_tcp_write(const uint8_t *data, uint32_t len)
{
    if (s_tcp_client_fd < 0) return -1;
    int n = send(s_tcp_client_fd, data, len, 0);
    if (n < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) return 0;
        return -1;
    }
    return n;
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
    // Legacy stub: battery voltage comes from mb_adc_battery_raw() averaged
    // and scaled in Blood (heltec_v4_batt_mv), matching HeltecV4Board.
    return 0;
}

// HeltecV4Board::getBattMilliVolts ADC front end: 10-bit ADC1 channel 0
// (PIN_VBAT_READ = GPIO1), eight samples averaged. The divider control pin
// (PIN_ADC_CTRL) is driven by the Blood shell around this call.
static adc_oneshot_unit_handle_t s_adc1 = NULL;
static bool s_adc1_ready = false;

static void adc_battery_init(void)
{
    if (s_adc1_ready) return;
    adc_oneshot_unit_init_cfg_t unit = { 0 };
    unit.unit_id = ADC_UNIT_1;
    if (adc_oneshot_new_unit(&unit, &s_adc1) != ESP_OK) return;
    adc_oneshot_chan_cfg_t ch = { 0 };
    ch.atten = ADC_ATTEN_DB_12;
    // ESP32-S3 RTC ADCs run at 12 bits; Arduino's analogReadResolution(10)
    // right-shifts each sample by (12 - 10) before returning it.
    ch.bitwidth = ADC_BITWIDTH_12;
    if (adc_oneshot_config_channel(s_adc1, ADC_CHANNEL_0, &ch) != ESP_OK) return;
    s_adc1_ready = true;
}

uint32_t mb_adc_battery_raw(void)
{
    adc_battery_init();
    if (!s_adc1_ready) return 0u;
    uint32_t raw = 0u;
    int i;
    for (i = 0; i < 8; i++) {
        int v = 0;
        if (adc_oneshot_read(s_adc1, ADC_CHANNEL_0, &v) == ESP_OK) raw += ((uint32_t)v >> 2);
    }
    return raw / 8u;
}

void mb_reboot(void)
{
    esp_restart();
}

// --- Board-level GPIO / SPI primitives (SX1262 driver in Blood) ---
// No radio protocol here: the shim only moves bytes and sets pin levels.

static spi_device_handle_t s_spi = NULL;
static bool s_spi_ready = false;

int32_t mb_gpio_mode(uint32_t pin, uint32_t mode)
{
    if (pin > 48u) return -1;
    gpio_config_t cfg = { 0 };
    cfg.pin_bit_mask = (1ULL << pin);
    cfg.mode = (mode == 1u) ? GPIO_MODE_OUTPUT : GPIO_MODE_INPUT;
    cfg.pull_up_en = (mode == 2u) ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE;
    cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
    cfg.intr_type = GPIO_INTR_DISABLE;
    return (gpio_config(&cfg) == ESP_OK) ? 0 : -1;
}

void mb_gpio_write(uint32_t pin, uint32_t level)
{
    if (pin <= 48u) gpio_set_level((gpio_num_t)pin, level ? 1 : 0);
}

int32_t mb_gpio_read(uint32_t pin)
{
    if (pin > 48u) return -1;
    return (int32_t)gpio_get_level((gpio_num_t)pin);
}

void mb_delay_us(uint32_t us)
{
    esp_rom_delay_us(us);
}

int32_t mb_spi_init(uint32_t sclk, uint32_t mosi, uint32_t miso, uint32_t cs, uint32_t hz)
{
    if (s_spi_ready) return 0;
    spi_bus_config_t bus = { 0 };
    bus.mosi_io_num = (int)mosi;
    bus.miso_io_num = (int)miso;
    bus.sclk_io_num = (int)sclk;
    bus.quadwp_io_num = -1;
    bus.quadhd_io_num = -1;
    bus.max_transfer_sz = 320;
    if (spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_DISABLED) != ESP_OK) return -1;
    spi_device_interface_config_t dev = { 0 };
    dev.clock_speed_hz = (int)hz;
    dev.mode = 0;
    dev.spics_io_num = (int)cs;
    dev.queue_size = 1;
    if (spi_bus_add_device(SPI2_HOST, &dev, &s_spi) != ESP_OK) return -1;
    s_spi_ready = true;
    return 0;
}

int32_t mb_spi_xfer(const uint8_t *tx, uint8_t *rx, uint32_t len)
{
    if (!s_spi_ready || tx == NULL || rx == NULL || len == 0u || len > 320u) return -1;
    spi_transaction_t t = { 0 };
    t.length = (size_t)len * 8u;
    t.tx_buffer = tx;
    t.rx_buffer = rx;
    if (spi_device_polling_transmit(s_spi, &t) != ESP_OK) return -1;
    return (int32_t)len;
}

// ESP32RTCClock equivalent (ESP32Board.h): system time restored from RTC
// NOINIT memory after non-deep-sleep resets, else the upstream seed 1 Mar 2026.
#define MB_RTC_BACKUP_MAGIC 0xAA55CC33u
#define MB_RTC_TIME_MIN     1772323200u
RTC_NOINIT_ATTR static uint32_t s_rtc_backup_time;
RTC_NOINIT_ATTR static uint32_t s_rtc_backup_magic;

void mb_rtc_begin(void)
{
    esp_reset_reason_t reason = esp_reset_reason();
    if (reason == ESP_RST_DEEPSLEEP) return;  // ESP-IDF preserves system time across deep sleep
    struct timeval tv;
    if (s_rtc_backup_magic == MB_RTC_BACKUP_MAGIC && s_rtc_backup_time > MB_RTC_TIME_MIN) {
        tv.tv_sec = (time_t)s_rtc_backup_time;
    } else {
        tv.tv_sec = (time_t)MB_RTC_TIME_MIN;
    }
    tv.tv_usec = 0;
    settimeofday(&tv, NULL);
}

uint32_t mb_rtc_get(void)
{
    time_t now;
    time(&now);
    return (uint32_t)now;
}

void mb_rtc_set(uint32_t epoch)
{
    struct timeval tv;
    tv.tv_sec = (time_t)epoch;
    tv.tv_usec = 0;
    settimeofday(&tv, NULL);
    s_rtc_backup_time = epoch;
    s_rtc_backup_magic = MB_RTC_BACKUP_MAGIC;
}

void mb_rtc_tick(void)
{
    time_t now;
    time(&now);
    if (now > (time_t)MB_RTC_TIME_MIN && (uint32_t)now != s_rtc_backup_time) {
        s_rtc_backup_time = (uint32_t)now;
        s_rtc_backup_magic = MB_RTC_BACKUP_MAGIC;
    }
}

static temperature_sensor_handle_t s_tsens = NULL;

int32_t mb_mcu_temp_c10(void)
{
    if (s_tsens == NULL) {
        temperature_sensor_config_t cfg = TEMPERATURE_SENSOR_CONFIG_DEFAULT(-10, 80);
        if (temperature_sensor_install(&cfg, &s_tsens) != ESP_OK) {
            s_tsens = NULL;
            return 0;
        }
        if (temperature_sensor_enable(s_tsens) != ESP_OK) {
            s_tsens = NULL;
            return 0;
        }
    }
    float c = 0.0f;
    if (temperature_sensor_get_celsius(s_tsens, &c) != ESP_OK) return 0;
    return (int32_t)(c * 10.0f);
}

void app_main(void)
{
    // Blood owns the role boot and loop; app_main only enters it.
    meshblood_repeater_espnow_firmware_run();
}

// HeltecV4Board::powerOff + ESP32Board::powerOff: drop the VFEM PA rail
// (P_LORA_PA_POWER = 7) and hold it, then enter deep sleep with no wakeup.
void mb_power_off(void)
{
    gpio_set_level((gpio_num_t)7, 0);
    rtc_gpio_hold_en((gpio_num_t)7);
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    esp_deep_sleep_start();
}
