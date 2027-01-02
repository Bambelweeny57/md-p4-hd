// There is no public data sheet. What the registers do, and the values for its PLLs, are known from the drivers of Linux
// (lontium-lt8912b.c) and Adafruit (Adafruit_LT8912B, after Espressif's)
#include "hdmi.h"
#include <stdio.h>
#include <string.h>
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

enum { MAIN, DSI, PACKETS, BANKS, EDID = 0x50, WAIT_MS = 50 };
typedef struct { uint8_t reg, v; } set_t;

static const char *TAG = "hdmi";
static i2c_master_dev_handle_t bank[BANKS];
static i2c_master_bus_handle_t the_bus;
static SemaphoreHandle_t busy;          // the game's core changes the timing, the ui task looks for the chip and the TV
static hdmi_timing_t now;
static bool there;                      // it answers, and is set up
static int tv = -1;

esp_err_t hdmi_write(int b, uint8_t reg, uint8_t v)
{
    if (b < 0 || b >= BANKS || !bank[b]) return ESP_ERR_INVALID_STATE;
    return i2c_master_transmit(bank[b], (const uint8_t[]){ reg, v }, 2, WAIT_MS);
}

esp_err_t hdmi_read(int b, uint8_t reg, uint8_t *v)
{
    if (b < 0 || b >= BANKS || !bank[b]) return ESP_ERR_INVALID_STATE;
    return i2c_master_transmit_receive(bank[b], &reg, 1, v, 1, WAIT_MS);
}

static esp_err_t write_all(int b, const set_t *s, int n)
{
    for (int i = 0; i < n; i++) ESP_RETURN_ON_ERROR(hdmi_write(b, s[i].reg, s[i].v), TAG, "0x%02x, register %02x", 0x48 + b, s[i].reg);
    return ESP_OK;
}
#define WRITE(b, ...) ESP_RETURN_ON_ERROR(write_all(b, (const set_t[]){ __VA_ARGS__ }, \
    sizeof((const set_t[]){ __VA_ARGS__ }) / sizeof(set_t)), TAG, "setup")

static esp_err_t change(int b, uint8_t reg, uint8_t mask, uint8_t v)
{
    uint8_t old;
    ESP_RETURN_ON_ERROR(hdmi_read(b, reg, &old), TAG, "read");
    return hdmi_write(b, reg, (old & ~mask) | v);
}

static esp_err_t start(void)            // what does not depend on the timing
{
    WRITE(MAIN, { 0x02, 0xf7 }, { 0x08, 0xff }, { 0x09, 0xff }, { 0x0a, 0xff }, { 0x0b, 0x7c }, { 0x0c, 0xff },     // clocks on
        { 0x31, 0xe1 }, { 0x32, 0xe1 }, { 0x33, 0x0c }, { 0x37, 0x00 }, { 0x38, 0x22 }, { 0x60, 0x82 },             // transmitter, still off
        { 0x39, 0x45 }, { 0x3a, 0x00 }, { 0x3b, 0x00 },
        { 0x44, 0x31 }, { 0x55, 0x44 }, { 0x57, 0x01 }, { 0x5a, 0x02 },             // HDMI PLL
        { 0x3e, 0xd6 }, { 0x3f, 0xd4 }, { 0x41, 0x3c });                            // DSI receiver
    WRITE(DSI, { 0x10, 0x01 }, { 0x11, 0x10 },              // termination; settling time
        { 0x13, 0x02 }, { 0x14, 0x00 }, { 0x15, 0x00 },     // two lanes, not swapped
        { 0x1a, 0x03 }, { 0x1b, 0x03 });
    // The pixel clock is made anew, and follows how full the FIFO is: where it starts, the FIFO's levels, and how it is steered
    WRITE(DSI, { 0x4e, 0x93 }, { 0x4f, 0x3e }, { 0x50, 0x29 }, { 0x51, 0x80 }, { 0x1e, 0x4f },
        { 0x1f, 0x5e }, { 0x20, 0x01 }, { 0x21, 0x2c }, { 0x22, 0x01 }, { 0x23, 0xfa }, { 0x24, 0x00 }, { 0x25, 0xc8 }, { 0x26, 0x00 },
        { 0x27, 0x5e }, { 0x28, 0x01 }, { 0x29, 0x2c }, { 0x2a, 0x01 }, { 0x2b, 0xfa }, { 0x2c, 0x00 }, { 0x2d, 0xc8 }, { 0x2e, 0x00 },
        { 0x42, 0x64 }, { 0x43, 0x00 }, { 0x44, 0x04 }, { 0x45, 0x00 }, { 0x46, 0x59 }, { 0x47, 0x00 }, { 0x48, 0xf2 }, { 0x49, 0x06 },
        { 0x4a, 0x00 }, { 0x4b, 0x72 }, { 0x4c, 0x45 }, { 0x4d, 0x00 }, { 0x52, 0x08 }, { 0x53, 0x00 }, { 0x54, 0xb2 }, { 0x55, 0x00 },
        { 0x56, 0xe4 }, { 0x57, 0x0d }, { 0x58, 0x00 }, { 0x59, 0xe4 }, { 0x5a, 0x8a }, { 0x5b, 0x00 }, { 0x5c, 0x34 }, { 0x51, 0x00 });
    return ESP_OK;
}

static esp_err_t timing(const hdmi_timing_t *t)
{
    const int across = t->width + t->h_front + t->h_sync + t->h_back, down = t->height + t->v_front + t->v_sync + t->v_back;
    WRITE(DSI, { 0x18, t->h_sync }, { 0x19, t->v_sync }, { 0x1c, t->width & 0xff }, { 0x1d, t->width >> 8 }, { 0x2f, 0x0c },
        { 0x34, across & 0xff }, { 0x35, across >> 8 }, { 0x36, down & 0xff }, { 0x37, down >> 8 },
        { 0x38, t->v_back & 0xff }, { 0x39, t->v_back >> 8 }, { 0x3a, t->v_front & 0xff }, { 0x3b, t->v_front >> 8 },
        { 0x3c, t->h_back & 0xff }, { 0x3d, t->h_back >> 8 }, { 0x3e, t->h_front & 0xff }, { 0x3f, t->h_front >> 8 });
    ESP_RETURN_ON_ERROR(change(MAIN, 0xab, 3, 3), TAG, "polarity");         // both syncs positive
    // The AVI infoframe: RGB, 16:9, and the number of the video mode. All its bytes add up to 0
    // 0x10: the next byte counts; 2: made to be shown whole, without cutting the edges off (not every TV listens)
    const uint8_t rgb = 0x12, wide = 0x28;
    WRITE(PACKETS, { 0x43, (uint8_t)-(0x82 + 0x02 + 0x0d + rgb + wide + t->vic) }, { 0x44, rgb }, { 0x45, wide }, { 0x46, 0 }, { 0x47, t->vic },
        { 0x48, 0 }, { 0x49, 0 }, { 0x4a, 0 }, { 0x4b, 0 }, { 0x4c, 0 }, { 0x4d, 0 }, { 0x4e, 0 }, { 0x4f, 0 }, { 0x50, 0 });
    // The receiver and the clock begin afresh
    WRITE(MAIN, { 0x03, 0x7f });
    vTaskDelay(pdMS_TO_TICKS(10));
    WRITE(MAIN, { 0x03, 0xff }, { 0x05, 0xfb });
    vTaskDelay(pdMS_TO_TICKS(10));
    WRITE(MAIN, { 0x05, 0xff });
    return ESP_OK;
}

static esp_err_t configure(const hdmi_timing_t *t)
{
    ESP_RETURN_ON_ERROR(start(), TAG, "start");
    ESP_RETURN_ON_ERROR(timing(t), TAG, "timing");
    WRITE(MAIN, { 0x44, 0x30 }, { 0x51, 0x05 }, { 0x50, 0x24 }, { 0x51, 0x2d }, { 0x52, 0x04 }, { 0x69, 0x0e }, { 0x69, 0x8e }, { 0x6a, 0x00 },
        { 0x6c, 0xb8 }, { 0x6b, 0x51 }, { 0x04, 0xfb }, { 0x04, 0xff },             // the core's PLL
        { 0x7f, 0x00 }, { 0xa8, 0x13 }, { 0x44, 0x31 });                            // no scaler, no LVDS
    ESP_RETURN_ON_ERROR(hdmi_sound(true), TAG, "sound");      // without its wires it is silence
    ESP_RETURN_ON_ERROR(change(MAIN, 0xb2, 1, 1), TAG, "HDMI");                     // not DVI
    return change(MAIN, 0x33, 2, 2);                                                // transmitter on
}

esp_err_t hdmi_sound(bool on)
{
    if (on) WRITE(PACKETS, { 0x3c, 0x41 }, { 0x06, 0x08 }, { 0x07, 0xf0 }, { 0x34, 0xd2 }, { 0x0f, 0x2b });
    else WRITE(PACKETS, { 0x06, 0x00 }, { 0x07, 0x00 }, { 0x34, 0x52 }, { 0x3c, 0x40 });
    return ESP_OK;
}

void hdmi_set_timing(const hdmi_timing_t *t)
{
    if (!busy) return;
    xSemaphoreTake(busy, portMAX_DELAY);
    now = *t;
    if (there && timing(t) != ESP_OK) ESP_LOGE(TAG, "the timing was not taken");
    xSemaphoreGive(busy);
}

static bool read_block(i2c_master_dev_handle_t rom, int n, uint8_t *e)
{
    const uint8_t at = n * 128;
    uint8_t sum = 0;
    if (i2c_master_transmit_receive(rom, &at, 1, e, 128, WAIT_MS) != ESP_OK) return false;
    for (int i = 0; i < 128; i++) sum += e[i];
    return !sum;
}

// What the TV says of itself. Needs the DDC switch of Adafruit's board on
static void read_edid(void)
{
    const i2c_device_config_t dev = { .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = EDID, .scl_speed_hz = 100000 };
    i2c_master_dev_handle_t rom;
    uint8_t e[128];
    if (i2c_master_bus_add_device(the_bus, &dev, &rom) != ESP_OK) return;
    if (!read_block(rom, 0, e) || memcmp(e, "\0\xff\xff\xff\xff\xff\xff\0", 8)) {
        ESP_LOGW(TAG, "no EDID from the TV (is the DDC switch on?)");
    } else {
        char name[14] = "?";
        for (int at = 54; at < 126; at += 18)
            if (!e[at] && !e[at + 1] && e[at + 3] == 0xfc) {
                memcpy(name, e + at + 5, 13);
                name[strcspn(name, "\n")] = 0;
            }
        ESP_LOGI(TAG, "TV \"%s\", likes %d x %d, %d kHz", name, e[56] | (e[58] & 0xf0) << 4, e[59] | (e[61] & 0xf0) << 4, (e[54] | e[55] << 8) * 10);
        if (e[126] && read_block(rom, 1, e) && e[0] == 2) {
            bool p60 = false, p50 = false, hdmi = false;
            for (int at = 4; at < e[2] && at < 127; at += 1 + (e[at] & 31)) {
                const int kind = e[at] >> 5, n = e[at] & 31;
                if (kind == 3 && n >= 3 && e[at + 1] == 0x03 && e[at + 2] == 0x0c && e[at + 3] == 0x00) hdmi = true;
                for (int i = 1; kind == 2 && i <= n && at + i < 127; i++) {
                    p60 |= (e[at + i] & 127) == 4;
                    p50 |= (e[at + i] & 127) == 19;
                }
            }
            ESP_LOGI(TAG, "720p at 60 Hz: %s, at 50 Hz: %s; HDMI: %s; sound: %s", p60 ? "yes" : "no", p50 ? "yes" : "no",
                     hdmi ? "yes" : "no", e[3] & 0x40 ? "yes" : "no");
        }
    }
    i2c_master_bus_rm_device(rom);
}

static bool answers(int address) { return i2c_master_probe(the_bus, address, 20) == ESP_OK; }

static esp_err_t set_up(void)
{
    for (int i = 0; i < BANKS; i++) {
        ESP_RETURN_ON_FALSE(answers(0x48 + i), ESP_ERR_NOT_FOUND, TAG, "no LT8912B at 0x%02x", 0x48 + i);
        const i2c_device_config_t dev = { .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = 0x48 + i, .scl_speed_hz = 100000 };
        if (!bank[i]) ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(the_bus, &dev, &bank[i]), TAG, "add");
    }
    uint8_t id[2] = { 0 };
    hdmi_read(MAIN, 0x00, &id[0]);
    hdmi_read(MAIN, 0x01, &id[1]);
    ESP_LOGI(TAG, "LT8912B, says %02x %02x", id[0], id[1]);
    read_edid();
    ESP_RETURN_ON_ERROR(configure(&now), TAG, "configure");
    there = true;
    tv = -1;
    return ESP_OK;
}

esp_err_t hdmi_init(i2c_master_bus_handle_t bus, const hdmi_timing_t *t)
{
    the_bus = bus;
    now = *t;
    busy = xSemaphoreCreateMutex();
    ESP_RETURN_ON_FALSE(busy, ESP_ERR_NO_MEM, TAG, "memory");
    char found[128] = "";
    for (int a = 8, n = 0; a < 0x78 && n < (int)sizeof found - 4; a++)
        if (answers(a)) n += sprintf(found + n, " %02x", a);
    ESP_LOGI(TAG, "on the I2C bus:%s", found);
    return set_up();
}

void hdmi_poll(void)
{
    static int seen = -1;
    if (!busy) return;
    xSemaphoreTake(busy, portMAX_DELAY);
    uint8_t v;
    if (!there) {                       // plugged in later, perhaps
        const int found = answers(0x48) | answers(EDID) << 1;
        if (found != seen) ESP_LOGI(TAG, "I2C: LT8912B %s, TV's EDID %s", found & 1 ? "answers" : "silent", found & 2 ? "answers" : "silent");
        seen = found;
        if (found & 1) set_up();
    } else if (hdmi_read(MAIN, 0xc1, &v) != ESP_OK) {
        ESP_LOGW(TAG, "the LT8912B is gone");
        there = false;
        seen = -1;
    } else if (v >> 7 != tv) {
        tv = v >> 7;
        ESP_LOGI(TAG, "%s", tv ? "a TV is connected" : "no TV connected");
    }
    xSemaphoreGive(busy);
}
