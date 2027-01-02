#include "display.h"
#include "board.h"
#include "hdmi.h"
#include <math.h>
#include <string.h>
#include "driver/ppa.h"
#include "esp_attr.h"
#include "esp_check.h"
#include "esp_clk_tree.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_panel_ops.h"
#include "esp_ldo_regulator.h"
#include "esp_log.h"
#include "esp_private/esp_clk_tree_common.h"
#include "esp_timer.h"
#include "hal/mipi_dsi_brg_ll.h"
#include "hal/mipi_dsi_host_ll.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

// 720p as every TV knows it (CTA-861): 1650 x 750 at 60 Hz, 1980 x 750 at 50 Hz, 74.25 MHz. The pixel clock is the chip's audio
// PLL, which can be set finely: a little slower than 74.25 MHz, and the refresh is the Mega Drive's own
#define H_SYNC      40
#define H_BACK      220
#define H_FRONT     110
#define H_FRONT_PAL 440
#define V_SYNC      5
#define V_BACK      20
#define V_FRONT     5
#define H_TOTAL(pal) (VIEW_W + H_SYNC + H_BACK + ((pal) ? H_FRONT_PAL : H_FRONT))
#define V_TOTAL     (VIEW_H + V_SYNC + V_BACK + V_FRONT)
#define HZ_NTSC     59.9227
#define HZ_PAL      49.7015
#define LANE_MBPS   1000            // RGB888 on 2 lanes needs 890
#define BUFFERS     3
#define FB_BYTES    (VIEW_W * VIEW_H * 2)

static const char *TAG = "display";
static esp_lcd_panel_handle_t panel;
static ppa_client_handle_t ppa, ppa_fill;
static bool pal;
static uint32_t pixel_hz;
static uint16_t *fb[BUFFERS];
static uint32_t layouts[BUFFERS];
static int back = 1;
static SemaphoreHandle_t refreshed;
static volatile display_stats_t stats;

static bool IRAM_ATTR on_vsync(esp_lcd_panel_handle_t p, esp_lcd_dpi_panel_event_data_t *e, void *ctx)
{
    const int64_t now = esp_timer_get_time();
    const uint32_t us = now - stats.last_us;
    if (stats.frames && us < stats.min_us) stats.min_us = us;
    if (stats.frames && us > stats.max_us) stats.max_us = us;
    stats.last_us = now;
    stats.frames++;
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(refreshed, &woken);
    return woken;
}

double display_nominal_hz(void) { return (double)pixel_hz / (H_TOTAL(pal) * V_TOTAL); }

void display_get_stats(display_stats_t *s)
{
    *s = stats;
    stats.min_us = UINT32_MAX;
    stats.max_us = 0;
}

static esp_err_t set_clock(void)
{
    const uint32_t want = lround((pal ? HZ_PAL : HZ_NTSC) * H_TOTAL(pal) * V_TOTAL);
    ESP_RETURN_ON_ERROR(esp_clk_tree_apll_freq_set(want, &pixel_hz), TAG, "pixel clock");
    ESP_LOGI(TAG, "pixel clock %lu Hz (wanted %lu): %.4f Hz", (unsigned long)pixel_hz, (unsigned long)want, display_nominal_hz());
    return ESP_OK;
}

esp_err_t display_init(void)
{
    refreshed = xSemaphoreCreateBinary();
    stats.min_us = UINT32_MAX;
    esp_clk_tree_apll_acquire();
    ESP_RETURN_ON_ERROR(set_clock(), TAG, "clock");

    esp_ldo_channel_handle_t ldo;
    const esp_ldo_channel_config_t ldo_cfg = { .chan_id = LDO_DSI, .voltage_mv = 2500 };
    ESP_RETURN_ON_ERROR(esp_ldo_acquire_channel(&ldo_cfg, &ldo), TAG, "LDO");
    esp_lcd_dsi_bus_handle_t bus;
    const esp_lcd_dsi_bus_config_t bus_cfg = { .bus_id = 0, .num_data_lanes = 2, .lane_bit_rate_mbps = LANE_MBPS };
    ESP_RETURN_ON_ERROR(esp_lcd_new_dsi_bus(&bus_cfg, &bus), TAG, "DSI bus");
    // No packet to end each transmission: the LT8912B takes its 4 bytes for pixels, and every line comes 1 1/3 pixels further right
    mipi_dsi_host_ll_enable_tx_eotp(MIPI_DSI_LL_GET_HOST(0), false, false);
    const esp_lcd_dpi_panel_config_t cfg = {
        .dpi_clk_src = MIPI_DSI_DPI_CLK_SRC_APLL,
        .dpi_clock_freq_mhz = pixel_hz / 1e6f,
        .in_color_format = LCD_COLOR_FMT_RGB565,
        .out_color_format = LCD_COLOR_FMT_RGB888,
        .num_fbs = BUFFERS,
        .video_timing = {
            .h_size = VIEW_W, .v_size = VIEW_H,
            .hsync_pulse_width = H_SYNC, .hsync_back_porch = H_BACK, .hsync_front_porch = H_FRONT,
            .vsync_pulse_width = V_SYNC, .vsync_back_porch = V_BACK, .vsync_front_porch = V_FRONT,
        },
        .flags.disable_frame_ack = true,        // the LT8912B sends nothing back
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_dpi(bus, &cfg, &panel), TAG, "DPI");
    esp_clk_tree_apll_release();        // the panel holds it now. With two holders it could not be changed for 50 Hz
    ESP_RETURN_ON_ERROR(esp_lcd_panel_init(panel), TAG, "start");
    ESP_RETURN_ON_ERROR(esp_lcd_dpi_panel_get_frame_buffer(panel, BUFFERS, (void **)&fb[0], (void **)&fb[1], (void **)&fb[2]),
                        TAG, "frame buffers");
    const esp_lcd_dpi_panel_event_callbacks_t cbs = { .on_vsync = on_vsync };
    ESP_RETURN_ON_ERROR(esp_lcd_dpi_panel_register_event_callbacks(panel, &cbs, NULL), TAG, "callback");

    const ppa_client_config_t srm = { .oper_type = PPA_OPERATION_SRM }, fill = { .oper_type = PPA_OPERATION_FILL };
    ESP_RETURN_ON_ERROR(ppa_register_client(&srm, &ppa), TAG, "PPA");
    return ppa_register_client(&fill, &ppa_fill);
}

static hdmi_timing_t tv_timing(void)
{
    return (hdmi_timing_t){ VIEW_W, pal ? H_FRONT_PAL : H_FRONT, H_SYNC, H_BACK, VIEW_H, V_FRONT, V_SYNC, V_BACK, pal ? 19 : 4 };
}

esp_err_t display_connect(i2c_master_bus_handle_t bus)
{
    const hdmi_timing_t t = tv_timing();
    return hdmi_init(bus, &t);
}

esp_err_t display_picture(const uint16_t *picture, int stride, int w, int h, int x, int y, int out_w, int out_h)
{
    const ppa_srm_oper_config_t op = {
        .in = { .buffer = picture, .pic_w = stride, .pic_h = h, .block_w = w, .block_h = h, .srm_cm = PPA_SRM_COLOR_MODE_RGB565 },
        .out = { .buffer = fb[back], .buffer_size = FB_BYTES, .pic_w = VIEW_W, .pic_h = VIEW_H,
                 .block_offset_x = x, .block_offset_y = y, .srm_cm = PPA_SRM_COLOR_MODE_RGB565 },
        .rotation_angle = PPA_SRM_ROTATION_ANGLE_0,
        .scale_x = (float)out_w / w, .scale_y = (float)out_h / h,
        .mode = PPA_TRANS_MODE_BLOCKING,
    };
    return ppa_do_scale_rotate_mirror(ppa, &op);
}

void display_layout(uint32_t layout)
{
    if (layouts[back] == layout) return;
    layouts[back] = layout;
    const ppa_fill_oper_config_t op = {
        .out = { .buffer = fb[back], .buffer_size = FB_BYTES, .pic_w = VIEW_W, .pic_h = VIEW_H, .fill_cm = PPA_FILL_COLOR_MODE_RGB565 },
        .fill_block_w = VIEW_W, .fill_block_h = VIEW_H,
        .fill_argb_color = { .a = 255, .r = 16, .g = 16, .b = 16 },         // black, for a TV
        .mode = PPA_TRANS_MODE_BLOCKING,
    };
    ppa_do_fill(ppa_fill, &op);
}

void display_set_pal(bool on)
{
    if (on == pal) return;
    pal = on;
    // The stream has to stand still meanwhile: if the clock changes under it, the picture stays shifted from then on.
    // The bridge stops at the end of a frame, and its DMA then waits with the start of the next
    dsi_host_dev_t *host = MIPI_DSI_LL_GET_HOST(0);
    dsi_brg_dev_t *bridge = MIPI_DSI_LL_GET_BRG(0);
    mipi_dsi_brg_ll_enable_dpi_output(bridge, false);
    mipi_dsi_brg_ll_update_dpi_config(bridge);
    vTaskDelay(pdMS_TO_TICKS(45));          // two frames
    mipi_dsi_host_ll_enable_video_mode(host, false);
    if (set_clock() != ESP_OK) ESP_LOGE(TAG, "the clock stays as it was");
    // The host counts in bytes of a lane, the bridge in pixels
    const double bytes = LANE_MBPS * 1e6 / 8 / pixel_hz;
    const int front = on ? H_FRONT_PAL : H_FRONT;
    const int sync = lround(H_SYNC * bytes), porch = lround(H_BACK * bytes), after = lround(front * bytes);
    const int all = lround(H_TOTAL(on) * bytes);
    mipi_dsi_host_ll_dpi_set_horizontal_timing(host, sync, porch, all - sync - porch - after, after);
    mipi_dsi_brg_ll_set_horizontal_timing(bridge, H_SYNC, H_BACK, VIEW_W, front);
    mipi_dsi_host_ll_enable_video_mode(host, true);
    mipi_dsi_brg_ll_enable_dpi_output(bridge, true);
    mipi_dsi_brg_ll_update_dpi_config(bridge);
    const hdmi_timing_t t = tv_timing();
    hdmi_set_timing(&t);
}

void display_read(uint16_t *view) { memcpy(view, fb[(back + BUFFERS - 1) % BUFFERS], FB_BYTES); }

void display_flip(void)
{
    // One line is enough: it chooses the buffer, and writes that line back from the cache
    esp_lcd_panel_draw_bitmap(panel, 0, 0, VIEW_W, 1, fb[back]);
    back = (back + 1) % BUFFERS;
    xSemaphoreTake(refreshed, pdMS_TO_TICKS(100));
}
