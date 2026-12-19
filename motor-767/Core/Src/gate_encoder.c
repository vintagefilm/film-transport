#include "gate_encoder.h"
#include "main.h"

extern TIM_HandleTypeDef htim3;

/* TIM3 CNT is 16-bit. Unwrap with (int16_t)(now - prev) so a wrap
 * between two samples is a small signed delta, not a 65536 jump.
 * Call this with interrupts masked: the Z EXTI and the main loop
 * both update the same prev/pos pair. */
static volatile uint16_t enc_prev;
static volatile int32_t enc_pos;
static volatile uint32_t enc_z_count;
static volatile int32_t enc_last_z_pos;
static volatile int32_t enc_prev_z_pos;
static volatile int32_t enc_counts_per_rev;
static volatile uint8_t enc_have_z;

static int32_t rpm_x100;
static int32_t rpm_pos;
static uint32_t rpm_ms;

static uint32_t encoder_lock(void)
{
  uint32_t primask = __get_PRIMASK();
  __disable_irq();
  return primask;
}

static void encoder_unlock(uint32_t primask)
{
  if (primask == 0u) {
    __enable_irq();
  }
}

static void encoder_unwrap_locked(void)
{
  uint16_t now = (uint16_t)__HAL_TIM_GET_COUNTER(&htim3);
  int16_t delta = (int16_t)(now - enc_prev);

  enc_pos += (int32_t)delta;
  enc_prev = now;
}

static void encoder_update_rpm(uint32_t now_ms)
{
  uint32_t dt = now_ms - rpm_ms;
  int32_t pos;
  int32_t delta;

  if (dt < 100u) {
    return;
  }

  pos = gate_encoder_pos();
  delta = pos - rpm_pos;
  /* rpm_x100 = (delta / 10000) / (dt_ms / 1000) * 60 * 100
   *          = delta * 600 / dt_ms */
  rpm_x100 = (delta * 600) / (int32_t)dt;
  rpm_pos = pos;
  rpm_ms = now_ms;
}

void gate_encoder_init(void)
{
  uint32_t primask;

  if (HAL_TIM_Encoder_Start(&htim3, TIM_CHANNEL_ALL) != HAL_OK) {
    Error_Handler();
  }

  primask = encoder_lock();
  __HAL_TIM_SET_COUNTER(&htim3, 0);
  enc_prev = 0;
  enc_pos = 0;
  enc_z_count = 0;
  enc_last_z_pos = 0;
  enc_prev_z_pos = 0;
  enc_counts_per_rev = 0;
  enc_have_z = 0;
  encoder_unlock(primask);

  rpm_x100 = 0;
  rpm_pos = 0;
  rpm_ms = HAL_GetTick();
}

void gate_encoder_poll(void)
{
  uint32_t primask = encoder_lock();
  encoder_unwrap_locked();
  encoder_unlock(primask);
  encoder_update_rpm(HAL_GetTick());
}

void gate_encoder_zero(void)
{
  uint32_t primask = encoder_lock();

  encoder_unwrap_locked();
  __HAL_TIM_SET_COUNTER(&htim3, 0);
  enc_prev = 0;
  enc_pos = 0;
  enc_z_count = 0;
  enc_last_z_pos = 0;
  enc_prev_z_pos = 0;
  enc_counts_per_rev = 0;
  enc_have_z = 0;
  rpm_pos = 0;
  rpm_x100 = 0;
  rpm_ms = HAL_GetTick();
  encoder_unlock(primask);
}

int32_t gate_encoder_pos(void)
{
  uint32_t primask = encoder_lock();
  int32_t pos;

  encoder_unwrap_locked();
  pos = enc_pos;
  encoder_unlock(primask);
  return pos;
}

uint16_t gate_encoder_raw_cnt(void)
{
  return (uint16_t)__HAL_TIM_GET_COUNTER(&htim3);
}

uint32_t gate_encoder_z_count(void)
{
  return enc_z_count;
}

int32_t gate_encoder_last_z_pos(void)
{
  return enc_last_z_pos;
}

int32_t gate_encoder_counts_per_rev(void)
{
  return enc_counts_per_rev;
}

int32_t gate_encoder_rpm_x100(void)
{
  gate_encoder_poll();
  return rpm_x100;
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  uint32_t primask;

  if (GPIO_Pin != ENC1_Z_Pin) {
    return;
  }

  /* Already in the EXTI ISR. Mask again so a nested path cannot
   * apply the same 16-bit delta twice, then snapshot the unwrapped
   * position at this index pulse. */
  primask = encoder_lock();
  encoder_unwrap_locked();
  enc_z_count++;
  if (enc_have_z) {
    enc_counts_per_rev = enc_pos - enc_prev_z_pos;
  }
  enc_prev_z_pos = enc_pos;
  enc_last_z_pos = enc_pos;
  enc_have_z = 1u;
  encoder_unlock(primask);
}
