#include "ackermann.h"
#include "main.h"
#include "tim.h"
#include <math.h>
#include <stddef.h>

/* 舵机使用的独立定时器：TIM10_CH1 -> PF6(AF3)，原工程未占用 */
TIM_HandleTypeDef htim10;

float ackermann_steer_deg = 0.0f;
static float ackermann_pulse_us = (float)SERVO_PWM_NEUTRAL_US;

static float clampf(float v, float lo, float hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static void Ackermann_ServoWriteUs(float pulse_us)
{
    if (pulse_us < (float)SERVO_PWM_MIN_US) pulse_us = (float)SERVO_PWM_MIN_US;
    if (pulse_us > (float)SERVO_PWM_MAX_US) pulse_us = (float)SERVO_PWM_MAX_US;
    ackermann_pulse_us = pulse_us;
    __HAL_TIM_SET_COMPARE(&htim10, TIM_CHANNEL_1, (uint32_t)(pulse_us + 0.5f));
}

void Ackermann_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    TIM_OC_InitTypeDef sConfigOC = {0};

    __HAL_RCC_GPIOF_CLK_ENABLE();
    __HAL_RCC_TIM10_CLK_ENABLE();

    /* PF6 ------> TIM10_CH1 */
    GPIO_InitStruct.Pin = GPIO_PIN_6;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF3_TIM10;
    HAL_GPIO_Init(GPIOF, &GPIO_InitStruct);

    /* TIM10 时钟 168 MHz 时，PSC=167 -> 1 MHz，计数 1 us；ARR=19999 -> 20 ms */
    uint32_t tim_clk = HAL_RCC_GetPCLK2Freq();
    if (HAL_RCC_GetHCLKFreq() != HAL_RCC_GetPCLK2Freq())
    {
        tim_clk *= 2U; /* APB2 分频不为1时，定时器时钟为 PCLK2*2 */
    }

    htim10.Instance = TIM10;
    htim10.Init.Prescaler = (uint32_t)(tim_clk / 1000000U) - 1U;
    htim10.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim10.Init.Period = 20000U - 1U;
    htim10.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim10.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    if (HAL_TIM_PWM_Init(&htim10) != HAL_OK)
    {
        Error_Handler();
    }

    sConfigOC.OCMode = TIM_OCMODE_PWM1;
    sConfigOC.Pulse = (uint32_t)(SERVO_PWM_NEUTRAL_US);
    sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
    sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
    if (HAL_TIM_PWM_ConfigChannel(&htim10, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
    {
        Error_Handler();
    }

    Ackermann_ServoWriteUs((float)SERVO_PWM_NEUTRAL_US);
    HAL_TIM_PWM_Start(&htim10, TIM_CHANNEL_1);
    ackermann_steer_deg = 0.0f;
}

void Ackermann_SetSteeringAngle(float deg)
{
    deg = clampf(deg, -ACKERMANN_MAX_STEER_DEG, ACKERMANN_MAX_STEER_DEG);
    ackermann_steer_deg = deg;
    float pulse = (float)SERVO_PWM_NEUTRAL_US + SERVO_DIRECTION * deg * SERVO_US_PER_DEG;
    Ackermann_ServoWriteUs(pulse);
}

void Ackermann_GetWheelTargets(int32_t base_pwm, int32_t *left_target, int32_t *right_target)
{
    if (left_target == NULL || right_target == NULL)
    {
        return;
    }

#if ACKERMANN_DIFF_ENABLE
    float deg = ackermann_steer_deg;
    if (fabsf(deg) < 0.05f)
    {
        *left_target = base_pwm;
        *right_target = base_pwm;
        return;
    }

    float rad = fabsf(deg) * 3.14159265f / 180.0f;
    float tan_v = tanf(rad);
    float R = ACKERMANN_WHEELBASE_M / tan_v; /* 简化单车模型转弯半径 */
    float min_R = 0.5f * ACKERMANN_TRACK_M + 0.001f;
    if (R < min_R)
    {
        R = min_R;
    }

    float inner = (R - 0.5f * ACKERMANN_TRACK_M) / R; /* 内侧后轮 */
    float outer = (R + 0.5f * ACKERMANN_TRACK_M) / R; /* 外侧后轮 */
    float l, r;
    if (deg > 0.0f)
    {
        /* 左转：左后轮为内侧，右后轮为外侧 */
        l = (float)base_pwm * inner;
        r = (float)base_pwm * outer;
    }
    else
    {
        l = (float)base_pwm * outer;
        r = (float)base_pwm * inner;
    }

    int32_t il = (int32_t)(l + 0.5f);
    int32_t ir = (int32_t)(r + 0.5f);
    if (il >  400) il =  400;
    if (il < -400) il = -400;
    if (ir >  400) ir =  400;
    if (ir < -400) ir = -400;
    *left_target  = il;
    *right_target = ir;
#else
    *left_target = base_pwm;
    *right_target = base_pwm;
#endif
}
