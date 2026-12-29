/**
 * @file    ultrasonic.h
 * @brief   HC-SR04 driver using timer input capture (one instance per sensor).
 *
 * Assumptions (set these up in CubeMX):
 *  - The echo pin is on a timer channel configured as Input Capture (direct mode),
 *    with the capture interrupt enabled.
 *  - The timer ticks at 1 MHz (1 us per tick). Set PSC = timer_clock_MHz - 1.
 *  - The trigger pin is a GPIO output. With the BC547 inverter on the trigger
 *    line, the MCU pin idles HIGH and pulses LOW (pass GPIO_PIN_SET as idle level).
 *    With a non-inverting level shifter, idle LOW (GPIO_PIN_RESET).
 *  - Wait at least ~60 ms between triggers of the same sensor, and do not
 *    trigger two sensors at the same time (acoustic crosstalk).
 */

#ifndef ULTRASONIC_H
#define ULTRASONIC_H

#include "main.h"
#include <stdint.h>
#include "app_freertos.h"
//#include "cmsis_os2.h"

/* Tunable limits */
#define ULTRASONIC_TIMEOUT_MS     45U     /* a bit longer than the ~38 ms max echo */
#define ULTRASONIC_TRIG_US        12U     /* trigger pulse width, about 10-12 us   */
#define ULTRASONIC_MIN_US         100U    /* below this: too close or noise        */
#define ULTRASONIC_MAX_US         25000U  /* above this: nothing in range (~4 m)   */
#define ULTRASONIC_DEFAULT_TEMP_X10  188  /* 20.0 C, used when no sensor is fitted */

typedef enum {
    ULTRASONIC_OK = 0,
    ULTRASONIC_NO_OBJECT,     /* echo too long: nothing in range                  */
    ULTRASONIC_TOO_CLOSE,     /* echo too short                                   */
    ULTRASONIC_NO_RESPONSE,   /* no echo edge at all: sensor missing or unpowered */
    ULTRASONIC_ECHO_STUCK     /* echo went high but never fell within the timeout */
} ultrasonic_status_t;

typedef struct {
    /* Configuration (set by ultrasonic_init) */
    TIM_HandleTypeDef *htim;
    uint32_t           channel;      /* TIM_CHANNEL_1..4 */
    GPIO_TypeDef      *trig_port;
    uint16_t           trig_pin;
    GPIO_PinState      trig_idle;    /* level when not pulsing */
    osSemaphoreId_t  done_sem;

    /* State shared with the capture interrupt */
    volatile uint8_t   waiting_fall;
    volatile uint8_t   echo_done;
    volatile uint16_t  t_rise;
    volatile uint16_t  echo_us;
} ultrasonic_t;

/**
 * Configure the sensor struct, put the trigger pin at its idle level, and start
 * input capture with interrupts on the given timer channel.
 */
HAL_StatusTypeDef ultrasonic_init(ultrasonic_t *s,
                                  TIM_HandleTypeDef *htim,
                                  uint32_t channel,
                                  GPIO_TypeDef *trig_port,
                                  uint16_t trig_pin,
                                  GPIO_PinState trig_idle,
								  osSemaphoreId_t echo_fin);

/**
 * Take one blocking measurement. On ULTRASONIC_OK, *width_us holds the echo
 * pulse width in microseconds. Blocks for up to ULTRASONIC_TIMEOUT_MS.
 */
ultrasonic_status_t ultrasonic_measure(ultrasonic_t *s, uint16_t *width_us);

/**
 * Call this from HAL_TIM_IC_CaptureCallback() for every sensor. It ignores
 * callbacks that belong to a different timer or channel.
 */
void ultrasonic_on_capture(ultrasonic_t *s, TIM_HandleTypeDef *htim);

/**
 * Convert an echo width to millimetres, using the speed of sound at the given
 * air temperature in tenths of a degree C (e.g. 235 = 23.5 C).
 * speed of sound (m/s) = 331.3 + 0.606 * T(C)
 */
uint32_t ultrasonic_us_to_mm(uint16_t echo_us, int32_t temp_c_x10);

const char *ultrasonic_status_str(ultrasonic_status_t st);

#endif /* ULTRASONIC_H */
