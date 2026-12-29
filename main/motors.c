#include "motors.h"

#include <stdatomic.h>
#include <stdbool.h>
#include <stdlib.h>

#include "driver/ledc.h"
#include "esp_check.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define PWM_HZ          20000 /* above hearing */
#define PWM_RESOLUTION  LEDC_TIMER_10_BIT
#define PWM_FULL        1024
#define TICK_MS         20
#define RAMP_STEP       8 /* % per tick: 0 to 100 % in about a quarter second */

typedef struct {
    int in1, in2; /* GPIOs; LEDC channels are ch and ch + 1 */
    ledc_channel_t ch;
    bool reversed;
    int power;
} motor_t;

static motor_t s_left = {
    .in1 = CONFIG_TANK_PIN_LEFT_IN1,
    .in2 = CONFIG_TANK_PIN_LEFT_IN2,
    .ch = LEDC_CHANNEL_0,
#if CONFIG_TANK_LEFT_REVERSED
    .reversed = true,
#endif
};
static motor_t s_right = {
    .in1 = CONFIG_TANK_PIN_RIGHT_IN1,
    .in2 = CONFIG_TANK_PIN_RIGHT_IN2,
    .ch = LEDC_CHANNEL_2,
#if CONFIG_TANK_RIGHT_REVERSED
    .reversed = true,
#endif
};

static atomic_int s_target_left, s_target_right, s_load;
static atomic_uint s_last_command_ms;

static uint32_t now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static int clamp(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static void set_duty(ledc_channel_t ch, uint32_t duty)
{
    ESP_ERROR_CHECK(ledc_set_duty(LEDC_LOW_SPEED_MODE, ch, duty));
    ESP_ERROR_CHECK(ledc_update_duty(LEDC_LOW_SPEED_MODE, ch));
}

/* DRV8833 slow decay: one input is held high while the other is PWMed low, which
 * gives much better low-speed control than fast decay. Both low = coast. */
static void motor_apply(const motor_t *m)
{
    uint32_t in1 = 0, in2 = 0;
    if (m->power != 0) {
        const int min = CONFIG_TANK_MOTOR_MIN_DUTY;
        int percent = min + abs(m->power) * (100 - min) / 100;
        uint32_t pwm = PWM_FULL - PWM_FULL * percent / 100;
        bool forward = (m->power > 0) != m->reversed;
        in1 = forward ? PWM_FULL : pwm;
        in2 = forward ? pwm : PWM_FULL;
    }
    set_duty(m->ch, in1);
    set_duty(m->ch + 1, in2);
}

static void motor_step(motor_t *m, int target)
{
    int next = m->power + clamp(target - m->power, -RAMP_STEP, RAMP_STEP);
    if (next != m->power) {
        m->power = next;
        motor_apply(m);
    }
}

static void motors_task(void *arg)
{
    TickType_t wake = xTaskGetTickCount();
    for (;;) {
        bool stale = now_ms() - atomic_load(&s_last_command_ms) > CONFIG_TANK_FAILSAFE_MS;
        motor_step(&s_left, stale ? 0 : atomic_load(&s_target_left));
        motor_step(&s_right, stale ? 0 : atomic_load(&s_target_right));

        int l = abs(s_left.power), r = abs(s_right.power);
        atomic_store(&s_load, l > r ? l : r);
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(TICK_MS));
    }
}

static void motor_attach(const motor_t *m)
{
    const int pins[2] = {m->in1, m->in2};
    for (int i = 0; i < 2; i++) {
        const ledc_channel_config_t cfg = {
            .gpio_num = pins[i],
            .speed_mode = LEDC_LOW_SPEED_MODE,
            .channel = m->ch + i,
            .timer_sel = LEDC_TIMER_0,
            .duty = 0,
        };
        ESP_ERROR_CHECK(ledc_channel_config(&cfg));
    }
}

void motors_init(void)
{
    const ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = PWM_RESOLUTION,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = PWM_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer));
    motor_attach(&s_left);
    motor_attach(&s_right);

    ESP_ERROR_CHECK(xTaskCreate(motors_task, "motors", 3072, NULL, 10, NULL) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}

void motors_set(int left, int right)
{
    atomic_store(&s_target_left, clamp(left, -100, 100));
    atomic_store(&s_target_right, clamp(right, -100, 100));
    atomic_store(&s_last_command_ms, now_ms());
}

int motors_load(void)
{
    return atomic_load(&s_load);
}
