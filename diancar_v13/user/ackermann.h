#ifndef __ACKERMANN_H__
#define __ACKERMANN_H__

#include <stdint.h>

/* ===================== R5 阿克曼底盘与舵机标定 =====================
 * 舵机：PF6 -> TIM10_CH1，50 Hz PWM，脉宽 500~2500 us（180° 舵机）。
 * 几何参数参考 R5 手册：轴距 H、轮距 W；实际装车后请用尺子复核。
 * 舵机中位/方向/每度脉宽必须上电空载标定后再落地运行。
 */
#ifndef ACKERMANN_WHEELBASE_M
#define ACKERMANN_WHEELBASE_M       0.112f   /* H: 前后轴距(m) */
#endif
#ifndef ACKERMANN_TRACK_M
#define ACKERMANN_TRACK_M           0.164f   /* W: 后轮轮距(m) */
#endif
#ifndef ACKERMANN_MAX_STEER_DEG
#define ACKERMANN_MAX_STEER_DEG     15.0f    /* 简化单车模型最大前轮转角(°) */
#endif
#ifndef ACKERMANN_DIFF_ENABLE
#define ACKERMANN_DIFF_ENABLE       1        /* 1=后轮电子差速, 0=两后轮同速 */
#endif

#ifndef SERVO_PWM_NEUTRAL_US
#define SERVO_PWM_NEUTRAL_US        1500U    /* 舵机中位脉宽(us)，先调这个 */
#endif
#ifndef SERVO_PWM_MIN_US
#define SERVO_PWM_MIN_US            500U
#endif
#ifndef SERVO_PWM_MAX_US
#define SERVO_PWM_MAX_US            2500U
#endif
#ifndef SERVO_DIRECTION
#define SERVO_DIRECTION             1.0f     /* 正角度方向反了就改成 -1.0f */
#endif
#ifndef SERVO_US_PER_DEG
#define SERVO_US_PER_DEG            11.111f  /* 180°舵机：2000us/180°=11.111us/° */
#endif

extern float ackermann_steer_deg;   /* 当前指令转角，左转为正，单位：度 */

void Ackermann_Init(void);
void Ackermann_SetSteeringAngle(float deg);
void Ackermann_GetWheelTargets(int32_t base_pwm, int32_t *left_target, int32_t *right_target);

#endif /* __ACKERMANN_H__ */
