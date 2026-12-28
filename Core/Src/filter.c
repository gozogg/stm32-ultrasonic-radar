/**
 * @file    filter.c
 * @brief   Median filter with outlier rejection. See filter.h.
 */

#include "filter.h"

uint16_t filter_median(const uint16_t *v, uint8_t n)
{
    uint16_t tmp[FILTER_WINDOW];

    if (n == 0) {
        return 0;
    }
    if (n > FILTER_WINDOW) {
        n = FILTER_WINDOW;
    }

    for (uint8_t i = 0; i < n; i++) {
        tmp[i] = v[i];
    }

    /* Insertion sort: fine for a handful of samples */
    for (uint8_t i = 1; i < n; i++) {
        uint16_t key = tmp[i];
        int8_t j = (int8_t)i - 1;
        while (j >= 0 && tmp[j] > key) {
            tmp[j + 1] = tmp[j];
            j--;
        }
        tmp[j + 1] = key;
    }

    if (n & 1U) {
        return tmp[n / 2];
    }
    return (uint16_t)(((uint32_t)tmp[n / 2 - 1] + tmp[n / 2]) / 2U);
}

static void push(dist_filter_t *f, uint16_t x)
{
    f->buf[f->head] = x;
    f->head = (uint8_t)((f->head + 1U) % FILTER_WINDOW);
    if (f->count < FILTER_WINDOW) {
        f->count++;
    }
}

void filter_reset(dist_filter_t *f)
{
    f->count      = 0;
    f->head       = 0;
    f->reject_run = 0;
}

void filter_init(dist_filter_t *f, uint16_t max_dev_mm, uint8_t reject_limit)
{
    f->max_dev_mm   = max_dev_mm;
    f->reject_limit = reject_limit;
    filter_reset(f);
}

filter_result_t filter_update(dist_filter_t *f, uint16_t sample_mm, uint16_t *out_mm)
{
    if (f->count >= FILTER_MIN_HISTORY) {
        uint16_t med = filter_median(f->buf, f->count);
        uint16_t dev = (sample_mm > med) ? (uint16_t)(sample_mm - med)
                                         : (uint16_t)(med - sample_mm);

        if (dev > f->max_dev_mm) {
            f->reject_run++;

            if (f->reject_run >= f->reject_limit) {
                /* Repeated "outliers" are really a new distance: start over */
                filter_reset(f);
                push(f, sample_mm);
                *out_mm = sample_mm;
                return FILTER_RESET;
            }

            *out_mm = med;          /* keep reporting the old median */
            return FILTER_REJECTED;
        }
    }

    f->reject_run = 0;
    push(f, sample_mm);
    *out_mm = filter_median(f->buf, f->count);
    return FILTER_ACCEPTED;
}
