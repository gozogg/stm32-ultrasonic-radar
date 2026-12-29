/**
 * @file    ultrasonic.c
 * @brief   HC-SR04 driver using timer input capture. See ultrasonic.h.
 */

#include "ultrasonic.h"
#include "app_freertos.h"

/* ---- helpers: map a TIM_CHANNEL_x to its interrupt, flag and active-channel ---- */

static uint32_t channel_it(uint32_t ch)
{
    switch (ch) {
    case TIM_CHANNEL_1: return TIM_IT_CC1;
    case TIM_CHANNEL_2: return TIM_IT_CC2;
    case TIM_CHANNEL_3: return TIM_IT_CC3;
    default:            return TIM_IT_CC4;
    }
}

static uint32_t channel_flag(uint32_t ch)
{
    switch (ch) {
    case TIM_CHANNEL_1: return TIM_FLAG_CC1;
    case TIM_CHANNEL_2: return TIM_FLAG_CC2;
    case TIM_CHANNEL_3: return TIM_FLAG_CC3;
    default:            return TIM_FLAG_CC4;
    }
}

static HAL_TIM_ActiveChannel channel_active(uint32_t ch)
{
    switch (ch) {
    case TIM_CHANNEL_1: return HAL_TIM_ACTIVE_CHANNEL_1;
    case TIM_CHANNEL_2: return HAL_TIM_ACTIVE_CHANNEL_2;
    case TIM_CHANNEL_3: return HAL_TIM_ACTIVE_CHANNEL_3;
    default:            return HAL_TIM_ACTIVE_CHANNEL_4;
    }
}

/* ---- internal state handling ---- */

/* Put the capture channel and state flags back to a known state. Called before
 * every measurement and after every timeout, so a half-finished capture can
 * never leave the channel armed for the wrong edge. */
static void echo_reset(ultrasonic_t *s)
{
    __HAL_TIM_DISABLE_IT(s->htim, channel_it(s->channel));
    __HAL_TIM_SET_CAPTUREPOLARITY(s->htim, s->channel,
                                  TIM_INPUTCHANNELPOLARITY_RISING);
    s->waiting_fall = 0;
    s->echo_done    = 0;
    __HAL_TIM_CLEAR_FLAG(s->htim, channel_flag(s->channel));
    __HAL_TIM_ENABLE_IT(s->htim, channel_it(s->channel));
}

/* Generate the trigger pulse. Timed with the sensor's own 1 MHz timer counter,
 * so the timer must already be running (ultrasonic_init starts it). */
static void trigger_pulse(ultrasonic_t *s)
{
    GPIO_PinState active = (s->trig_idle == GPIO_PIN_SET) ? GPIO_PIN_RESET
                                                          : GPIO_PIN_SET;

    HAL_GPIO_WritePin(s->trig_port, s->trig_pin, active);
    uint16_t start = (uint16_t)__HAL_TIM_GET_COUNTER(s->htim);
    while ((uint16_t)(__HAL_TIM_GET_COUNTER(s->htim) - start) < ULTRASONIC_TRIG_US) {
        /* busy-wait about 10-12 us */
    }
    HAL_GPIO_WritePin(s->trig_port, s->trig_pin, s->trig_idle);
}

/* ---- public API ---- */

HAL_StatusTypeDef ultrasonic_init(ultrasonic_t *s,
                                  TIM_HandleTypeDef *htim,
                                  uint32_t channel,
                                  GPIO_TypeDef *trig_port,
                                  uint16_t trig_pin,
                                  GPIO_PinState trig_idle,
								  osSemaphoreId_t echo_fin)
{
    s->htim      = htim;
    s->channel   = channel;
    s->trig_port = trig_port;
    s->trig_pin  = trig_pin;
    s->trig_idle = trig_idle;

    s->waiting_fall = 0;
    s->echo_done    = 0;
    s->t_rise       = 0;
    s->echo_us      = 0;
    s->done_sem = echo_fin;
    if (s->done_sem == NULL) {
        return HAL_ERROR;
    }

    HAL_GPIO_WritePin(trig_port, trig_pin, trig_idle);

    return HAL_TIM_IC_Start_IT(htim, channel);
}

void ultrasonic_on_capture(ultrasonic_t *s, TIM_HandleTypeDef *htim)
{
    /* Ignore callbacks that belong to another timer or another channel */
    if (htim != s->htim || htim->Channel != channel_active(s->channel)) {
        return;
    }

    uint16_t v = (uint16_t)HAL_TIM_ReadCapturedValue(htim, s->channel);

    if (!s->waiting_fall) {
        /* Rising edge: remember the time, then look for the falling edge */
        s->t_rise = v;
        __HAL_TIM_SET_CAPTUREPOLARITY(htim, s->channel,
                                      TIM_INPUTCHANNELPOLARITY_FALLING);
        s->waiting_fall = 1;
    } else {
        /* Falling edge: width = difference (16-bit math handles wraparound) */
        s->echo_us = (uint16_t)(v - s->t_rise);
        __HAL_TIM_SET_CAPTUREPOLARITY(htim, s->channel,
                                      TIM_INPUTCHANNELPOLARITY_RISING);
        s->waiting_fall = 0;
        s->echo_done    = 1;
        osSemaphoreRelease(s->done_sem);
    }
}

ultrasonic_status_t ultrasonic_measure(ultrasonic_t *s, uint16_t *width_us)
{
    echo_reset(s);          /* always start from a known state */
    while (osSemaphoreAcquire(s->done_sem, 0) == osOK) { }   /* drain stale tokens */
    trigger_pulse(s);

    uint32_t t0 = HAL_GetTick();
//    while (!s->echo_done) {
    	if (osSemaphoreAcquire(s->done_sem, ULTRASONIC_TIMEOUT_MS) != osOK) {
            uint8_t started = s->waiting_fall;  /* did the echo ever rise? */
            echo_reset(s);                      /* clean up the half-finished capture */
            return started ? ULTRASONIC_ECHO_STUCK : ULTRASONIC_NO_RESPONSE;
        }
//    }

    uint16_t w = s->echo_us;
    if (w > ULTRASONIC_MAX_US) return ULTRASONIC_NO_OBJECT;
    if (w < ULTRASONIC_MIN_US) return ULTRASONIC_TOO_CLOSE;

    *width_us = w;
    return ULTRASONIC_OK;
}

uint32_t ultrasonic_us_to_mm(uint16_t echo_us, int32_t temp_c_x10)
{
    /* speed of sound in m/s x100: 331.3 + 0.606*T  ->  33130 + 6.06*T_x10 */
    int32_t c_x100 = 33130 + (606 * temp_c_x10) / 100;

    /* distance (mm) = echo_us * c(m/s) / 2000, with c = c_x100 / 100 */
    uint64_t num = (uint64_t)echo_us * (uint64_t)c_x100;
    return (uint32_t)((num + 100000ULL) / 200000ULL);   /* rounded */
}

const char *ultrasonic_status_str(ultrasonic_status_t st)
{
    switch (st) {
    case ULTRASONIC_OK:          return "ok";
    case ULTRASONIC_NO_OBJECT:   return "no object";
    case ULTRASONIC_TOO_CLOSE:   return "too close";
    case ULTRASONIC_NO_RESPONSE: return "not responding";
    case ULTRASONIC_ECHO_STUCK:  return "echo stuck";
    default:                     return "unknown";
    }
}
