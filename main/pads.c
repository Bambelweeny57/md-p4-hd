#include "pads.h"
#include "board.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define SETTLE_US   12000               // switches bounce for some ms
#define TH_US       6                   // for the pad to answer, at 3.3 V and through its cable

static const char *TAG = "pads";
static const uint8_t lines[2][6] = { PINS_PAD_1, PINS_PAD_2 };      // up, down, left, right, TL, TR
static const struct { uint8_t pin; uint16_t bit; } switches[] = {
    { PIN_SWITCH_MENU, BUTTON_MENU }, { PIN_SWITCH_RESET, BUTTON_RESET },
    { PIN_SWITCH_QUIETER, BUTTON_QUIETER }, { PIN_SWITCH_LOUDER, BUTTON_LOUDER },
};
#define SWITCHES (int)(sizeof switches / sizeof *switches)

static uint64_t inputs(void)
{
    uint64_t all = 0;
    for (int i = 0; i < 12; i++) all |= 1ull << lines[i / 6][i % 6];
    for (int i = 0; i < SWITCHES; i++) all |= 1ull << switches[i].pin;
    return all;
}

void pads_init(void)
{
    const gpio_config_t in = { .pin_bit_mask = inputs(), .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE };
    const gpio_config_t th = { .pin_bit_mask = 1ull << PIN_PADS_TH, .mode = GPIO_MODE_OUTPUT };
    ESP_ERROR_CHECK(gpio_config(&in));
    ESP_ERROR_CHECK(gpio_config(&th));
    gpio_set_level(PIN_PADS_TH, 1);
    vTaskDelay(pdMS_TO_TICKS(3));
    for (int pin = 0; pin < 64; pin++)
        if (inputs() >> pin & 1 && !gpio_get_level(pin)) ESP_LOGW(TAG, "GPIO%d is low: pressed, or wired wrongly?", pin);
}

void pads_read(pad_t pads[2])
{
    // No other task in between: if the sound or the picture held this up for 1.5 ms, the pad would forget its count half way,
    // and pass for one with three buttons
    vTaskSuspendAll();
    for (int step = 0; step < 8; step++) {
        gpio_set_level(PIN_PADS_TH, !(step & 1));
        esp_rom_delay_us(TH_US);
        for (int n = 0; n < 2; n++) {
            uint8_t v = 0;
            for (int i = 0; i < 6; i++) v |= gpio_get_level(lines[n][i]) << i;
            pads[n].in[step] = v;
        }
    }
    gpio_set_level(PIN_PADS_TH, 1);
    xTaskResumeAll();
    pad_decode(&pads[0]);
    pad_decode(&pads[1]);
}

// A change counts at once, so that nothing is added to the delay; then that switch is left alone while it bounces
uint32_t switches_read(void)
{
    static uint32_t down;
    static int64_t changed[SWITCHES];
    const int64_t now = esp_timer_get_time();
    for (int i = 0; i < SWITCHES; i++) {
        const uint32_t is = gpio_get_level(switches[i].pin) ? 0 : switches[i].bit;
        if (is == (down & switches[i].bit) || now - changed[i] < SETTLE_US) continue;
        down ^= switches[i].bit;
        changed[i] = now;
    }
    return down;
}

const char *pads_wire(int pin, int ms)
{
    if (pin < 0 || pin > 63 || !(inputs() >> pin & 1)) return "nothing is read from that pin";
    if (!gpio_get_level(pin)) return "it is low already";
    gpio_set_pull_mode(pin, GPIO_PULLDOWN_ONLY);
    vTaskDelay(pdMS_TO_TICKS(ms));
    const bool low = !gpio_get_level(pin);
    gpio_set_pull_mode(pin, GPIO_PULLUP_ONLY);
    return low ? NULL : "it stays high";
}
