/**
 * @file    filter.h
 * @brief   Median filter with outlier rejection for distance samples (mm).
 *
 * Pure C with no HAL dependency, so it can be compiled and unit-tested on a PC.
 *
 * How it works:
 *  1. Samples go into a small circular window (FILTER_WINDOW samples).
 *  2. Once the window holds FILTER_MIN_HISTORY samples, each new sample is
 *     compared with the window's current median. If it differs by more than
 *     max_dev_mm it is rejected as an outlier and not stored.
 *  3. If reject_limit outliers arrive in a row, the data is treated as a real
 *     change (the object moved), and the window is re-seeded with the new value.
 *  4. The output is always the median of the window.
 */

#ifndef FILTER_H
#define FILTER_H

#include <stdint.h>

#define FILTER_WINDOW        5U   /* must be >= 3 */
#define FILTER_MIN_HISTORY   3U   /* samples needed before outlier checks start */

typedef enum {
    FILTER_ACCEPTED = 0,   /* sample stored in the window                    */
    FILTER_REJECTED,       /* sample discarded as an outlier                 */
    FILTER_RESET           /* repeated outliers: window re-seeded with sample */
} filter_result_t;

typedef struct {
    uint16_t buf[FILTER_WINDOW];
    uint8_t  count;         /* valid samples in buf       */
    uint8_t  head;          /* next write position        */
    uint8_t  reject_run;    /* consecutive rejected samples */
    uint16_t max_dev_mm;    /* outlier threshold          */
    uint8_t  reject_limit;  /* rejects in a row before a reset (use >= 1) */
} dist_filter_t;

/** Prepare a filter. Typical start: max_dev_mm = 50, reject_limit = 3. */
void filter_init(dist_filter_t *f, uint16_t max_dev_mm, uint8_t reject_limit);

/**
 * Feed one valid distance sample. *out_mm is always set to the filter's current
 * median (the previous median if the sample was rejected).
 */
filter_result_t filter_update(dist_filter_t *f, uint16_t sample_mm, uint16_t *out_mm);

/** Forget all history, for example when the servo moves to a new angle. */
void filter_reset(dist_filter_t *f);

/** Median of n values (n <= FILTER_WINDOW). Even n averages the middle two. */
uint16_t filter_median(const uint16_t *v, uint8_t n);

#endif /* FILTER_H */
