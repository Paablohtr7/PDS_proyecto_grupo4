#pragma once
#include <stddef.h>
#include <stdint.h>
typedef int esp_err_t; typedef void* i2s_chan_handle_t; typedef int gpio_num_t;
#define I2S_GPIO_UNUSED (-1)
#define I2S_NUM_AUTO (-1)
enum { I2S_ROLE_MASTER = 0, I2S_DATA_BIT_WIDTH_32BIT = 32, I2S_SLOT_MODE_STEREO = 2 };
typedef struct { int id; int role; uint32_t dma_desc_num; uint32_t dma_frame_num; bool auto_clear; } i2s_chan_config_t;
#define I2S_CHANNEL_DEFAULT_CONFIG(n, r) { n, r, 6, 240, false }
typedef struct { uint32_t sample_rate_hz; int mclk_multiple; } i2s_std_clk_config_t;
typedef struct { int bits; int mode; } i2s_std_slot_config_t;
typedef struct { gpio_num_t mclk, bclk, ws, dout, din; struct { bool mclk_inv, bclk_inv, ws_inv; } invert_flags; } i2s_std_gpio_config_t;
typedef struct { i2s_std_clk_config_t clk_cfg; i2s_std_slot_config_t slot_cfg; i2s_std_gpio_config_t gpio_cfg; } i2s_std_config_t;
#define I2S_STD_CLK_DEFAULT_CONFIG(f) { f, 256 }
#define I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(b, m) { b, m }
esp_err_t i2s_new_channel(const i2s_chan_config_t*, i2s_chan_handle_t*, i2s_chan_handle_t*);
esp_err_t i2s_channel_init_std_mode(i2s_chan_handle_t, const i2s_std_config_t*);
esp_err_t i2s_channel_enable(i2s_chan_handle_t);
esp_err_t i2s_channel_read(i2s_chan_handle_t, void*, size_t, size_t*, uint32_t);
esp_err_t i2s_channel_write(i2s_chan_handle_t, const void*, size_t, size_t*, uint32_t);
