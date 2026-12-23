/**
  ******************************************************************************
  * @file    microros_app.c
  * @brief   micro-ROS node for diancar_v13 on FreeRTOS.
  *
  *          Transport: USART1 (PA9/PA10) interrupt mode, 115200 8N1.
  *          Topics:
  *            /microROS_int32         MCU->PC std_msgs/Int32, yaw * 100 (deg)
  *            /microROS_encoder_left  MCU->PC std_msgs/Int32, encoder pulses/20ms
  *            /microROS_encoder_right MCU->PC std_msgs/Int32, encoder pulses/20ms
  *            /microROS_cmd           PC->MCU std_msgs/Int32, 0=stop, 1..400=base PWM
  *            /microROS_steer         PC->MCU std_msgs/Int32, steering angle (deg, left positive)
  *
  *          Motor control: when a positive command arrives the motor control
  *          loop enables the motors in normal mode with the requested base PWM.
  *          Command 0 stops the motors and resets the acceleration state machine.
  *          Steering commands are clamped to Ackermann max angle and written to the
  *          PF6 TIM10_CH1 servo by the 20 ms control loop.
  ******************************************************************************
  */

#include <rcl/rcl.h>
#include <rcl/error_handling.h>
#include <rclc/rclc.h>
#include <rclc/executor.h>
#include <rcutils/allocator.h>
#include <uxr/client/transport.h>
#include <rmw_microxrcedds_c/config.h>
#include <rmw_microros/rmw_microros.h>

#include <std_msgs/msg/int32.h>

#include "main.h"
#include "cmsis_os.h"
#include "microros_app.h"
#include "PID.h"
#include "jy_read.h"
#include "tb6612.h"

/* ---- provided by micro_ros_stm32cubemx_utils/extra_sources ---------------- */
bool   cubemx_transport_open(struct uxrCustomTransport *transport);
bool   cubemx_transport_close(struct uxrCustomTransport *transport);
size_t cubemx_transport_write(struct uxrCustomTransport *transport,
                              const uint8_t *buf, size_t len, uint8_t *err);
size_t cubemx_transport_read(struct uxrCustomTransport *transport,
                             uint8_t *buf, size_t len, int timeout, uint8_t *err);

void *microros_allocate(size_t size, void *state);
void  microros_deallocate(void *pointer, void *state);
void *microros_reallocate(void *pointer, size_t size, void *state);
void *microros_zero_allocate(size_t number_of_elements, size_t size_of_element, void *state);

/* ---- application constants ------------------------------------------------ */
#define MICROROS_NODE_NAME        "stm32f407_node"
#define MICROROS_YAW_TOPIC        "microROS_int32"
#define MICROROS_CMD_TOPIC        "microROS_cmd"
#define MICROROS_STEER_TOPIC      "microROS_steer"
#define MICROROS_ENC_LEFT_TOPIC   "microROS_encoder_left"
#define MICROROS_ENC_RIGHT_TOPIC  "microROS_encoder_right"
#define MICROROS_EXECUTORS        3U
#define MICROROS_PERIOD_MS        100U

typedef struct
{
  rcl_publisher_t        pub_yaw;
  rcl_publisher_t        pub_enc_left;
  rcl_publisher_t        pub_enc_right;
  rcl_subscription_t     subscription;
  rcl_subscription_t     subscription_steer;
  rclc_executor_t        executor;
  rclc_support_t         support;
  rcl_node_t             node;
  std_msgs__msg__Int32   yaw_msg;
  std_msgs__msg__Int32   enc_left_msg;
  std_msgs__msg__Int32   enc_right_msg;
  std_msgs__msg__Int32   sub_msg;
  std_msgs__msg__Int32   steer_msg;
} microros_ctx_t;

static microros_ctx_t ctx;

/* ---- subscription callback ------------------------------------------------ */
static void microros_subscription_cb(const void *msgin)
{
  const std_msgs__msg__Int32 *msg = (const std_msgs__msg__Int32 *)msgin;
  if (msg != NULL)
  {
    /* Safe: only stores a pending value; the 20 ms control loop applies it. */
    Motor_SubmitRosCommand(msg->data);
  }
}

static void microros_steer_cb(const void *msgin)
{
  const std_msgs__msg__Int32 *msg = (const std_msgs__msg__Int32 *)msgin;
  if (msg != NULL)
  {
    Motor_SubmitRosSteer(msg->data);
  }
}

/* ---- helpers -------------------------------------------------------------- */
static void microros_publish(void)
{
  ctx.yaw_msg.data      = (int32_t)(fAngle[2] * 100.0f);
  ctx.enc_left_msg.data = (int32_t)encoder_left;
  ctx.enc_right_msg.data = (int32_t)encoder_right;
  (void)rcl_publish(&ctx.pub_yaw, &ctx.yaw_msg, NULL);
  (void)rcl_publish(&ctx.pub_enc_left, &ctx.enc_left_msg, NULL);
  (void)rcl_publish(&ctx.pub_enc_right, &ctx.enc_right_msg, NULL);
}

static rcl_ret_t microros_create(rcl_allocator_t *allocator)
{
  rcl_ret_t rc;

  /* Wait for the micro-ROS agent before creating any entity. */
  do
  {
    if (rmw_uros_ping_agent(100, 1) == RCL_RET_OK)
    {
      break;
    }
    osDelay(500);
  } while (1);

  rc = rclc_support_init(&ctx.support, 0, NULL, allocator);
  if (rc != RCL_RET_OK) return rc;

  rc = rclc_node_init_default(&ctx.node, MICROROS_NODE_NAME, "", &ctx.support);
  if (rc != RCL_RET_OK) return rc;

  rc = rclc_publisher_init_default(&ctx.pub_yaw, &ctx.node,
                                   ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Int32),
                                   MICROROS_YAW_TOPIC);
  if (rc != RCL_RET_OK) return rc;

  rc = rclc_publisher_init_default(&ctx.pub_enc_left, &ctx.node,
                                   ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Int32),
                                   MICROROS_ENC_LEFT_TOPIC);
  if (rc != RCL_RET_OK) return rc;

  rc = rclc_publisher_init_default(&ctx.pub_enc_right, &ctx.node,
                                   ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Int32),
                                   MICROROS_ENC_RIGHT_TOPIC);
  if (rc != RCL_RET_OK) return rc;

  rc = rclc_subscription_init_default(&ctx.subscription, &ctx.node,
                                      ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Int32),
                                      MICROROS_CMD_TOPIC);
  if (rc != RCL_RET_OK) return rc;

  rc = rclc_subscription_init_default(&ctx.subscription_steer, &ctx.node,
                                      ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Int32),
                                      MICROROS_STEER_TOPIC);
  if (rc != RCL_RET_OK) return rc;

  rc = rclc_executor_init(&ctx.executor, &ctx.support.context,
                          MICROROS_EXECUTORS, allocator);
  if (rc != RCL_RET_OK) return rc;

  rc = rclc_executor_add_subscription(&ctx.executor, &ctx.subscription,
                                      &ctx.sub_msg, &microros_subscription_cb,
                                      ON_NEW_DATA);
  if (rc != RCL_RET_OK) return rc;

  rc = rclc_executor_add_subscription(&ctx.executor, &ctx.subscription_steer,
                                      &ctx.steer_msg, &microros_steer_cb,
                                      ON_NEW_DATA);
  return rc;
}

static void microros_destroy(void)
{
  (void)rclc_executor_fini(&ctx.executor);
  (void)rcl_subscription_fini(&ctx.subscription_steer, &ctx.node);
  (void)rcl_subscription_fini(&ctx.subscription, &ctx.node);
  (void)rcl_publisher_fini(&ctx.pub_enc_right, &ctx.node);
  (void)rcl_publisher_fini(&ctx.pub_enc_left, &ctx.node);
  (void)rcl_publisher_fini(&ctx.pub_yaw, &ctx.node);
  (void)rcl_node_fini(&ctx.node);
  (void)rclc_support_fini(&ctx.support);
}

/* ---- task entry ----------------------------------------------------------- */
void microros_app_entry(void)
{
  rcl_allocator_t allocator;
  rcl_allocator_t freertos_allocator = rcutils_get_zero_initialized_allocator();

  /* 1. Serial transport over USART1. */
  rmw_uros_set_custom_transport(true, (void *)&huart1,
                                cubemx_transport_open,
                                cubemx_transport_close,
                                cubemx_transport_write,
                                cubemx_transport_read);

  /* 2. Send every rcl/rclc allocation to the micro-ROS heap
        (custom_memory_manager.c, configTOTAL_HEAP_SIZE bytes). */
  freertos_allocator.allocate      = microros_allocate;
  freertos_allocator.deallocate    = microros_deallocate;
  freertos_allocator.reallocate    = microros_reallocate;
  freertos_allocator.zero_allocate = microros_zero_allocate;
  (void)rcutils_set_default_allocator(&freertos_allocator);
  allocator = rcl_get_default_allocator();

  /* 3. Supervised session: rebuild everything when the agent goes away. */
  for (;;)
  {
    if (microros_create(&allocator) != RCL_RET_OK)
    {
      microros_destroy();
      osDelay(500);
      continue;
    }

    uint32_t tick_pub  = osKernelGetTickCount();
    uint32_t tick_ping = tick_pub;

    for (;;)
    {
      rcl_ret_t rc = rclc_executor_spin_some(&ctx.executor, RCL_MS_TO_NS(MICROROS_PERIOD_MS));

      if (rc != RCL_RET_OK && rc != RCL_RET_TIMEOUT)
      {
        break; /* lost connection -> recreate the session */
      }

      uint32_t now = osKernelGetTickCount();
      if ((now - tick_pub) >= MICROROS_PERIOD_MS)
      {
        tick_pub = now;
        microros_publish();
      }
      if ((now - tick_ping) >= 1000U)
      {
        tick_ping = now;
        if (rmw_uros_ping_agent(100, 1) != RCL_RET_OK)
        {
          break;
        }
      }
    }

    microros_destroy();
    osDelay(500);
  }
}
