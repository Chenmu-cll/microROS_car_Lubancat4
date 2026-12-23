//
// Created by qwe15 on 2025/9/17.
//
#include "PID.h"

//-----------------------------------------------------------速度环------------------------------------------------------------------------------------------------
SpeedPID_t PID_left;
SpeedPID_t PID_right;

int16_t encoder_left = 0;
int16_t encoder_right = 0;

void speed_pid_init(SpeedPID_t *pid, float Kp, float Ki, float Kd, int16_t output_max) {
    pid->Kp = Kp;
    pid->Ki = Ki;
    pid->Kd = Kd;
    pid->target_speed = 0;
    pid->current_speed = 0;
    pid->err = 0;
    pid->err_last = 0;
    pid->err_sum = 0;
    pid->output = 0;
    pid->output_max = output_max;
}

void SpeedPID_Calculate(SpeedPID_t *pid, int16_t real_speed)
{
    pid->current_speed = real_speed;
    pid->err = pid->target_speed - pid->current_speed;

    if (real_speed == 0 && pid->target_speed != 0) {
        pid->err_sum = 0;
    }
    if ((pid->err > 0 && pid->err_last < 0) || (pid->err < 0 && pid->err_last > 0))
        pid->err_sum = 0;

    int16_t sep_threshold = pid->output_max / 3;
    if (sep_threshold < 10) sep_threshold = 10;
    if (pid->err < sep_threshold && pid->err > -sep_threshold)
    {
        pid->err_sum += pid->err;
    }
    else
    {
        pid->err_sum = 0;
    }
    if (pid->err_sum >  80) pid->err_sum =  80;
    if (pid->err_sum < -80) pid->err_sum = -80;

    int16_t err_difference = pid->err - pid->err_last;
    pid->output = (int16_t)(pid->Kp * pid->err + pid->Ki * pid->err_sum + pid->Kd * err_difference);
    if (pid->output > pid->output_max) {
        pid->output = pid->output_max;
    } else if (pid->output < -pid->output_max) {
        pid->output = -pid->output_max;
    }
    pid->err_last = pid->err;
}

void SpeedPID_5ms(void)
{
    /* no-op */
}
