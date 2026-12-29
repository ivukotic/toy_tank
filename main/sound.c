#include "sound.h"

#include <stdatomic.h>

#include "driver/i2s_std.h"
#include "engine_synth.h"
#include "esp_check.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "motors.h"

#define BLOCK_SAMPLES 160 /* 10 ms */
#define DMA_BLOCKS    4

static atomic_bool s_on;
static i2s_chan_handle_t s_tx;

static void write_block(const int16_t *block)
{
    size_t written;
    ESP_ERROR_CHECK(i2s_channel_write(s_tx, block, BLOCK_SAMPLES * sizeof(int16_t), &written, portMAX_DELAY));
}

static void sound_task(void *arg)
{
    static engine_synth_t synth;
    static int16_t block[BLOCK_SAMPLES];
    const int volume = SYNTH_GAIN_MAX * CONFIG_TANK_VOLUME / 100;

    engine_synth_init(&synth);
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        if (!atomic_load(&s_on)) {
            continue;
        }

        ESP_ERROR_CHECK(i2s_channel_enable(s_tx));
        while (atomic_load(&s_on) || synth.gain > 0) {
            engine_synth_render(&synth, block, BLOCK_SAMPLES, motors_load(), atomic_load(&s_on) ? volume : 0);
            write_block(block);
        }
        /* The last block has faded to zero. Push it through the DMA buffers,
         * then stop the clocks, which puts the MAX98357A into shutdown. */
        for (int i = 0; i < BLOCK_SAMPLES; i++) {
            block[i] = 0;
        }
        for (int i = 0; i <= DMA_BLOCKS; i++) {
            write_block(block);
        }
        ESP_ERROR_CHECK(i2s_channel_disable(s_tx));
    }
}

static TaskHandle_t s_task;

void sound_init(void)
{
    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
    chan.dma_desc_num = DMA_BLOCKS;
    chan.dma_frame_num = BLOCK_SAMPLES;
    chan.auto_clear_after_cb = true; /* silence rather than a stutter on underrun */
    ESP_ERROR_CHECK(i2s_new_channel(&chan, &s_tx, NULL));

    const i2s_std_config_t std = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(SYNTH_SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = CONFIG_TANK_PIN_I2S_BCLK,
            .ws = CONFIG_TANK_PIN_I2S_LRC,
            .dout = CONFIG_TANK_PIN_I2S_DIN,
            .din = I2S_GPIO_UNUSED,
        },
    };
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(s_tx, &std));

    ESP_ERROR_CHECK(xTaskCreate(sound_task, "sound", 3072, NULL, 6, &s_task) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}

void sound_set(bool on)
{
    atomic_store(&s_on, on);
    if (on) {
        xTaskNotifyGive(s_task);
    }
}

bool sound_get(void)
{
    return atomic_load(&s_on);
}
