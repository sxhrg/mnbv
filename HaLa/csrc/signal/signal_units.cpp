#define HALA_BUILDING
#include "hala_signal_object.h"

#include <math.h>
#include <string.h>
#include <ctype.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* -------------------------------------------------------------------------
 * Internal helpers
 * ---------------------------------------------------------------------- */

static void str_tolower(const char* src, char* dst, int max_len) {
    int i = 0;
    while (src[i] && i < max_len - 1) {
        dst[i] = (char)tolower((unsigned char)src[i]);
        i++;
    }
    dst[i] = '\0';
}

/* -------------------------------------------------------------------------
 * Unit card construction
 * ---------------------------------------------------------------------- */

extern "C" {

HALA_EXPORT hala_unit_card_t hala_unit_card_default(void) {
    hala_unit_card_t card;
    card.amp_unit   = HALA_UNIT_AMP_NORMALIZED;
    card.time_unit  = HALA_UNIT_TIME_SECOND;
    card.freq_unit  = HALA_UNIT_FREQ_HZ;
    card.amp_scale  = 1.0;
    card.amp_offset = 0.0;
    card.time_scale = 1.0;
    card.freq_scale = 1.0;
    card.custom_amp_label[0]  = '\0';
    card.custom_time_label[0] = '\0';
    card.custom_freq_label[0] = '\0';
    return card;
}

HALA_EXPORT hala_unit_card_t hala_unit_card_create(hala_amp_unit_t amp,
                                                    hala_time_unit_t time_u,
                                                    hala_freq_unit_t freq_u) {
    hala_unit_card_t card = hala_unit_card_default();
    card.amp_unit  = amp;
    card.time_unit = time_u;
    card.freq_unit = freq_u;

    /* amp_scale: factor to convert this unit's linear value to normalized */
    switch (amp) {
        case HALA_UNIT_AMP_NORMALIZED: card.amp_scale = 1.0;    break;
        case HALA_UNIT_AMP_VOLT:       card.amp_scale = 1.0;    break;
        case HALA_UNIT_AMP_PASCAL:     card.amp_scale = 1.0;    break;
        case HALA_UNIT_AMP_AMPERE:     card.amp_scale = 1.0;    break;
        case HALA_UNIT_AMP_DB:         card.amp_scale = 1.0;    break;
        case HALA_UNIT_AMP_DBFS:       card.amp_scale = 1.0;    break;
        case HALA_UNIT_AMP_DBSPL:      card.amp_scale = 1.0;    break;
        case HALA_UNIT_AMP_CUSTOM:     card.amp_scale = 1.0;    break;
    }

    /* time_scale: factor to convert this unit to seconds */
    switch (time_u) {
        case HALA_UNIT_TIME_SECOND:      card.time_scale = 1.0;       break;
        case HALA_UNIT_TIME_MILLISECOND: card.time_scale = 1e-3;      break;
        case HALA_UNIT_TIME_MICROSECOND: card.time_scale = 1e-6;      break;
        case HALA_UNIT_TIME_SAMPLE:      card.time_scale = 1.0;       break;
    }

    /* freq_scale: factor to convert this unit to Hz */
    switch (freq_u) {
        case HALA_UNIT_FREQ_HZ:   card.freq_scale = 1.0;          break;
        case HALA_UNIT_FREQ_KHZ:  card.freq_scale = 1e3;          break;
        case HALA_UNIT_FREQ_MHZ:  card.freq_scale = 1e6;          break;
        case HALA_UNIT_FREQ_RADS: card.freq_scale = 1.0 / (2.0 * M_PI); break;
    }

    return card;
}

/* -------------------------------------------------------------------------
 * dB utility functions
 * ---------------------------------------------------------------------- */

HALA_EXPORT double hala_db_to_linear(double db) {
    return pow(10.0, db / 20.0);
}

HALA_EXPORT double hala_linear_to_db(double linear) {
    if (linear < 0.0) linear = -linear;
    if (linear == 0.0) return -INFINITY;
    return 20.0 * log10(linear);
}

HALA_EXPORT double hala_db_to_power(double db) {
    return pow(10.0, db / 10.0);
}

HALA_EXPORT double hala_power_to_db(double power) {
    if (power < 0.0) return NAN;
    if (power == 0.0) return -INFINITY;
    return 10.0 * log10(power);
}

HALA_EXPORT double hala_dbfs(double value) {
    if (value < 0.0) value = -value;
    if (value == 0.0) return -INFINITY;
    return 20.0 * log10(value);   /* ref = 1.0 full scale */
}

HALA_EXPORT double hala_dbspl(double pascal_value) {
    if (pascal_value < 0.0) pascal_value = -pascal_value;
    if (pascal_value == 0.0) return -INFINITY;
    return 20.0 * log10(pascal_value / 20e-6);
}

/* -------------------------------------------------------------------------
 * Amplitude unit conversion
 *
 * Strategy: convert everything through a common "linear magnitude" domain.
 * For linear units (Normalized, Volt, Pascal, Ampere) the value IS the
 * linear magnitude (they share the same numeric scale — the physical
 * interpretation differs but the numeric conversion is 1:1).
 * For dB-family units we convert to/from linear via the appropriate ref.
 *
 *   dB   : ref = 1.0  (generic dB re 1)
 *   dBFS : ref = 1.0  (full scale)
 *   dBSPL: ref = 20e-6 Pa
 * ---------------------------------------------------------------------- */

static double amp_to_linear(double value, hala_amp_unit_t unit) {
    switch (unit) {
        case HALA_UNIT_AMP_NORMALIZED:
        case HALA_UNIT_AMP_VOLT:
        case HALA_UNIT_AMP_PASCAL:
        case HALA_UNIT_AMP_AMPERE:
        case HALA_UNIT_AMP_CUSTOM:
            return value;

        case HALA_UNIT_AMP_DB:
        case HALA_UNIT_AMP_DBFS:
            return hala_db_to_linear(value);   /* ref = 1.0 */

        case HALA_UNIT_AMP_DBSPL:
            return hala_db_to_linear(value) * 20e-6;
    }
    return value;
}

static double linear_to_amp(double linear, hala_amp_unit_t unit) {
    switch (unit) {
        case HALA_UNIT_AMP_NORMALIZED:
        case HALA_UNIT_AMP_VOLT:
        case HALA_UNIT_AMP_PASCAL:
        case HALA_UNIT_AMP_AMPERE:
        case HALA_UNIT_AMP_CUSTOM:
            return linear;

        case HALA_UNIT_AMP_DB:
        case HALA_UNIT_AMP_DBFS:
            return hala_linear_to_db(linear);

        case HALA_UNIT_AMP_DBSPL:
            return hala_dbspl(linear);
    }
    return linear;
}

HALA_EXPORT double hala_unit_convert_amplitude(double value,
                                                hala_amp_unit_t from,
                                                hala_amp_unit_t to) {
    if (from == to) return value;
    double linear = amp_to_linear(value, from);
    return linear_to_amp(linear, to);
}

/* -------------------------------------------------------------------------
 * Time unit conversion
 * ---------------------------------------------------------------------- */

HALA_EXPORT double hala_unit_convert_time(double value,
                                           hala_time_unit_t from,
                                           hala_time_unit_t to,
                                           double sample_rate) {
    if (from == to) return value;

    /* Convert to seconds first */
    double seconds;
    switch (from) {
        case HALA_UNIT_TIME_SECOND:      seconds = value;                break;
        case HALA_UNIT_TIME_MILLISECOND: seconds = value * 1e-3;         break;
        case HALA_UNIT_TIME_MICROSECOND: seconds = value * 1e-6;         break;
        case HALA_UNIT_TIME_SAMPLE:
            seconds = (sample_rate > 0.0) ? value / sample_rate : 0.0;
            break;
        default: seconds = value; break;
    }

    /* Convert seconds to target */
    switch (to) {
        case HALA_UNIT_TIME_SECOND:      return seconds;
        case HALA_UNIT_TIME_MILLISECOND: return seconds * 1e3;
        case HALA_UNIT_TIME_MICROSECOND: return seconds * 1e6;
        case HALA_UNIT_TIME_SAMPLE:
            return (sample_rate > 0.0) ? seconds * sample_rate : 0.0;
        default: return seconds;
    }
}

/* -------------------------------------------------------------------------
 * Frequency unit conversion
 * ---------------------------------------------------------------------- */

HALA_EXPORT double hala_unit_convert_freq(double value,
                                           hala_freq_unit_t from,
                                           hala_freq_unit_t to) {
    if (from == to) return value;

    /* Convert to Hz first */
    double hz;
    switch (from) {
        case HALA_UNIT_FREQ_HZ:   hz = value;                    break;
        case HALA_UNIT_FREQ_KHZ:  hz = value * 1e3;              break;
        case HALA_UNIT_FREQ_MHZ:  hz = value * 1e6;              break;
        case HALA_UNIT_FREQ_RADS: hz = value / (2.0 * M_PI);     break;
        default: hz = value; break;
    }

    /* Convert Hz to target */
    switch (to) {
        case HALA_UNIT_FREQ_HZ:   return hz;
        case HALA_UNIT_FREQ_KHZ:  return hz * 1e-3;
        case HALA_UNIT_FREQ_MHZ:  return hz * 1e-6;
        case HALA_UNIT_FREQ_RADS: return hz * 2.0 * M_PI;
        default: return hz;
    }
}

/* -------------------------------------------------------------------------
 * Unit name strings
 * ---------------------------------------------------------------------- */

HALA_EXPORT const char* hala_unit_amp_name(hala_amp_unit_t unit) {
    switch (unit) {
        case HALA_UNIT_AMP_NORMALIZED: return "normalized";
        case HALA_UNIT_AMP_VOLT:       return "V";
        case HALA_UNIT_AMP_PASCAL:     return "Pa";
        case HALA_UNIT_AMP_DB:         return "dB";
        case HALA_UNIT_AMP_DBFS:       return "dBFS";
        case HALA_UNIT_AMP_DBSPL:      return "dBSPL";
        case HALA_UNIT_AMP_AMPERE:     return "A";
        case HALA_UNIT_AMP_CUSTOM:     return "custom";
        default:                       return "unknown";
    }
}

HALA_EXPORT const char* hala_unit_time_name(hala_time_unit_t unit) {
    switch (unit) {
        case HALA_UNIT_TIME_SECOND:      return "s";
        case HALA_UNIT_TIME_MILLISECOND: return "ms";
        case HALA_UNIT_TIME_MICROSECOND: return "us";
        case HALA_UNIT_TIME_SAMPLE:      return "samples";
        default:                         return "unknown";
    }
}

HALA_EXPORT const char* hala_unit_freq_name(hala_freq_unit_t unit) {
    switch (unit) {
        case HALA_UNIT_FREQ_HZ:   return "Hz";
        case HALA_UNIT_FREQ_KHZ:  return "kHz";
        case HALA_UNIT_FREQ_MHZ:  return "MHz";
        case HALA_UNIT_FREQ_RADS: return "rad/s";
        default:                  return "unknown";
    }
}

/* -------------------------------------------------------------------------
 * Parse unit from string (case-insensitive)
 * ---------------------------------------------------------------------- */

HALA_EXPORT hala_amp_unit_t hala_unit_amp_from_string(const char* str) {
    if (!str) return HALA_UNIT_AMP_NORMALIZED;
    char buf[64];
    str_tolower(str, buf, (int)sizeof(buf));

    if (strcmp(buf, "normalized") == 0 || strcmp(buf, "norm") == 0 || strcmp(buf, "linear") == 0)
        return HALA_UNIT_AMP_NORMALIZED;
    if (strcmp(buf, "v") == 0 || strcmp(buf, "volt") == 0 || strcmp(buf, "volts") == 0)
        return HALA_UNIT_AMP_VOLT;
    if (strcmp(buf, "pa") == 0 || strcmp(buf, "pascal") == 0 || strcmp(buf, "pascals") == 0)
        return HALA_UNIT_AMP_PASCAL;
    if (strcmp(buf, "db") == 0 || strcmp(buf, "decibel") == 0 || strcmp(buf, "decibels") == 0)
        return HALA_UNIT_AMP_DB;
    if (strcmp(buf, "dbfs") == 0 || strcmp(buf, "db fs") == 0 || strcmp(buf, "db_fs") == 0)
        return HALA_UNIT_AMP_DBFS;
    if (strcmp(buf, "dbspl") == 0 || strcmp(buf, "db spl") == 0 || strcmp(buf, "db_spl") == 0)
        return HALA_UNIT_AMP_DBSPL;
    if (strcmp(buf, "a") == 0 || strcmp(buf, "ampere") == 0 || strcmp(buf, "amperes") == 0 || strcmp(buf, "amp") == 0)
        return HALA_UNIT_AMP_AMPERE;
    if (strcmp(buf, "custom") == 0)
        return HALA_UNIT_AMP_CUSTOM;

    return HALA_UNIT_AMP_NORMALIZED; /* default fallback */
}

HALA_EXPORT hala_time_unit_t hala_unit_time_from_string(const char* str) {
    if (!str) return HALA_UNIT_TIME_SECOND;
    char buf[64];
    str_tolower(str, buf, (int)sizeof(buf));

    if (strcmp(buf, "s") == 0 || strcmp(buf, "sec") == 0 || strcmp(buf, "second") == 0 || strcmp(buf, "seconds") == 0)
        return HALA_UNIT_TIME_SECOND;
    if (strcmp(buf, "ms") == 0 || strcmp(buf, "millisecond") == 0 || strcmp(buf, "milliseconds") == 0 || strcmp(buf, "msec") == 0)
        return HALA_UNIT_TIME_MILLISECOND;
    if (strcmp(buf, "us") == 0 || strcmp(buf, "microsecond") == 0 || strcmp(buf, "microseconds") == 0 || strcmp(buf, "usec") == 0)
        return HALA_UNIT_TIME_MICROSECOND;
    if (strcmp(buf, "samples") == 0 || strcmp(buf, "sample") == 0 || strcmp(buf, "smp") == 0)
        return HALA_UNIT_TIME_SAMPLE;

    return HALA_UNIT_TIME_SECOND;
}

HALA_EXPORT hala_freq_unit_t hala_unit_freq_from_string(const char* str) {
    if (!str) return HALA_UNIT_FREQ_HZ;
    char buf[64];
    str_tolower(str, buf, (int)sizeof(buf));

    if (strcmp(buf, "hz") == 0 || strcmp(buf, "hertz") == 0)
        return HALA_UNIT_FREQ_HZ;
    if (strcmp(buf, "khz") == 0 || strcmp(buf, "kilohertz") == 0)
        return HALA_UNIT_FREQ_KHZ;
    if (strcmp(buf, "mhz") == 0 || strcmp(buf, "megahertz") == 0)
        return HALA_UNIT_FREQ_MHZ;
    if (strcmp(buf, "rad/s") == 0 || strcmp(buf, "rads") == 0 || strcmp(buf, "rad") == 0 || strcmp(buf, "radians") == 0)
        return HALA_UNIT_FREQ_RADS;

    return HALA_UNIT_FREQ_HZ;
}

} /* extern "C" */
