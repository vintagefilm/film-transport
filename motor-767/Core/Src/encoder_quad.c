#include "encoder_quad.h"
#include "main.h"

extern TIM_HandleTypeDef htim3;
extern TIM_HandleTypeDef htim4;
extern TIM_HandleTypeDef htim8;

typedef struct {
  TIM_HandleTypeDef *htim;
  uint16_t z_pin;
  const char *label;
  volatile uint16_t prev;
  volatile int32_t pos;
  gate_z_t z;
  int32_t rpm_x100;
  int32_t rpm_pos;
  uint32_t rpm_ms;
} encoder_quad_t;

/* TIM CNT is 16-bit. Unwrap with (int16_t)(now - prev) so a wrap
 * between two samples is a small signed delta, not a 65536 jump.
 * Call this with interrupts masked: the Z EXTI and the main loop
 * both update the same prev/pos pair. */
static encoder_quad_t encoders[ENCODER_QUAD_COUNT];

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

static encoder_quad_t *encoder_at(uint8_t index)
{
  if (index < 1u || index > ENCODER_QUAD_COUNT) {
    return 0;
  }
  return &encoders[index - 1u];
}

static void encoder_unwrap_locked(encoder_quad_t *enc)
{
  uint16_t now = (uint16_t)__HAL_TIM_GET_COUNTER(enc->htim);
  int16_t delta = (int16_t)(now - enc->prev);

  enc->pos += (int32_t)delta;
  enc->prev = now;
}

static void encoder_update_rpm(encoder_quad_t *enc, uint32_t now_ms)
{
  uint32_t dt = now_ms - enc->rpm_ms;
  int32_t delta;

  if (dt < 100u) {
    return;
  }

  delta = enc->pos - enc->rpm_pos;
  /* rpm_x100 = (delta / 10000) / (dt_ms / 1000) * 60 * 100
   *          = delta * 600 / dt_ms */
  enc->rpm_x100 = (delta * 600) / (int32_t)dt;
  enc->rpm_pos = enc->pos;
  enc->rpm_ms = now_ms;
}

static void encoder_bind(void)
{
  encoders[0].htim = &htim3;
  encoders[0].z_pin = ENC1_Z_Pin;
  encoders[0].label = "ENC1 (gate)";
  encoders[1].htim = &htim4;
  encoders[1].z_pin = ENC2_Z_Pin;
  encoders[1].label = "ENC2 (dancer1)";
  encoders[2].htim = &htim8;
  encoders[2].z_pin = ENC3_Z_Pin;
  encoders[2].label = "ENC3 (dancer2)";
}

static void encoder_reset_locked(encoder_quad_t *enc, uint32_t now_ms)
{
  encoder_unwrap_locked(enc);
  __HAL_TIM_SET_COUNTER(enc->htim, 0);
  enc->prev = 0;
  enc->pos = 0;
  gate_z_init(&enc->z);
  enc->rpm_pos = 0;
  enc->rpm_x100 = 0;
  enc->rpm_ms = now_ms;
}

void encoder_quad_init(void)
{
  uint8_t i;
  uint32_t primask;
  uint32_t now_ms;

  encoder_bind();
  for (i = 0; i < ENCODER_QUAD_COUNT; i++) {
    if (HAL_TIM_Encoder_Start(encoders[i].htim, TIM_CHANNEL_ALL) != HAL_OK) {
      Error_Handler();
    }
  }

  now_ms = HAL_GetTick();
  primask = encoder_lock();
  for (i = 0; i < ENCODER_QUAD_COUNT; i++) {
    __HAL_TIM_SET_COUNTER(encoders[i].htim, 0);
    encoders[i].prev = 0;
    encoders[i].pos = 0;
    gate_z_init(&encoders[i].z);
    encoders[i].rpm_x100 = 0;
    encoders[i].rpm_pos = 0;
    encoders[i].rpm_ms = now_ms;
  }
  encoder_unlock(primask);
}

void encoder_quad_poll(void)
{
  uint8_t i;
  uint32_t primask = encoder_lock();
  uint32_t now_ms;

  for (i = 0; i < ENCODER_QUAD_COUNT; i++) {
    encoder_unwrap_locked(&encoders[i]);
  }

  /* rpm uses pos, rpm_pos and rpm_ms. Keep that update inside the same
   * lock: MotionTask and ConsoleTask both poll. */
  now_ms = HAL_GetTick();
  for (i = 0; i < ENCODER_QUAD_COUNT; i++) {
    encoder_update_rpm(&encoders[i], now_ms);
  }
  encoder_unlock(primask);
}

void encoder_quad_zero(uint8_t index)
{
  uint8_t i;
  uint32_t primask = encoder_lock();
  uint32_t now_ms = HAL_GetTick();

  if (index == 0u) {
    for (i = 0; i < ENCODER_QUAD_COUNT; i++) {
      encoder_reset_locked(&encoders[i], now_ms);
    }
  } else {
    encoder_quad_t *enc = encoder_at(index);
    if (enc != 0) {
      encoder_reset_locked(enc, now_ms);
    }
  }
  encoder_unlock(primask);
}

const char *encoder_quad_label(uint8_t index)
{
  encoder_quad_t *enc = encoder_at(index);
  if (enc == 0) {
    return "";
  }
  return enc->label;
}

int32_t encoder_quad_pos(uint8_t index)
{
  encoder_quad_t *enc = encoder_at(index);
  uint32_t primask;
  int32_t pos;

  if (enc == 0) {
    return 0;
  }
  primask = encoder_lock();
  encoder_unwrap_locked(enc);
  pos = enc->pos;
  encoder_unlock(primask);
  return pos;
}

uint16_t encoder_quad_raw_cnt(uint8_t index)
{
  encoder_quad_t *enc = encoder_at(index);
  if (enc == 0) {
    return 0;
  }
  return (uint16_t)__HAL_TIM_GET_COUNTER(enc->htim);
}

uint32_t encoder_quad_z_count(uint8_t index)
{
  encoder_quad_t *enc = encoder_at(index);
  if (enc == 0) {
    return 0;
  }
  return enc->z.z_count;
}

int32_t encoder_quad_last_z_pos(uint8_t index)
{
  encoder_quad_t *enc = encoder_at(index);
  if (enc == 0) {
    return 0;
  }
  return enc->z.last_z_pos;
}

int32_t encoder_quad_counts_per_rev(uint8_t index)
{
  encoder_quad_t *enc = encoder_at(index);
  if (enc == 0) {
    return 0;
  }
  return enc->z.counts_per_rev;
}

int32_t encoder_quad_rpm_x100(uint8_t index)
{
  encoder_quad_t *enc = encoder_at(index);
  if (enc == 0) {
    return 0;
  }
  encoder_quad_poll();
  return enc->rpm_x100;
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  uint8_t i;
  uint32_t primask;

  encoder_bind();
  for (i = 0; i < ENCODER_QUAD_COUNT; i++) {
    if (encoders[i].z_pin != GPIO_Pin) {
      continue;
    }
    if (encoders[i].htim == 0 || encoders[i].htim->Instance == 0) {
      return;
    }

    /* Already in the EXTI ISR. Mask again so a nested path cannot
     * apply the same 16-bit delta twice, then snapshot the unwrapped
     * position at this index pulse. Z pins have no timer filter, so
     * gate_z_on_edge ignores ringing closer than 500 counts. */
    primask = encoder_lock();
    encoder_unwrap_locked(&encoders[i]);
    (void)gate_z_on_edge(&encoders[i].z, encoders[i].pos);
    encoder_unlock(primask);
    return;
  }
}
