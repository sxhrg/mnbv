/**
 * HaLa Audio Effects Implementation
 * Core effects: EQ, Compressor, Reverb
 */

#include "audio_effects.h"
#include "dsp.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* Biquad filter state */
typedef struct {
    double b0, b1, b2, a1, a2;
    double x1, x2, y1, y2;
} biquad_state_t;

/* Equalizer structure */
struct hala_equalizer {
    uint32_t sample_rate;
    uint16_t channels;
    int num_bands;
    hala_eq_band_t* bands;
    biquad_state_t** filters;  /* [num_bands][channels] */
};

/* Design biquad coefficients for EQ */
static void design_eq_filter(biquad_state_t* filter, hala_eq_type_t type,
                             double freq, double gain_db, double q, double sr) {
    double w0 = 2.0 * M_PI * freq / sr;
    double cos_w0 = cos(w0);
    double sin_w0 = sin(w0);
    double alpha = sin_w0 / (2.0 * q);
    double A = pow(10.0, gain_db / 40.0);

    double b0, b1, b2, a0, a1, a2;

    switch (type) {
        case HALA_EQ_LOWPASS:
            b0 = (1.0 - cos_w0) / 2.0;
            b1 = 1.0 - cos_w0;
            b2 = (1.0 - cos_w0) / 2.0;
            a0 = 1.0 + alpha;
            a1 = -2.0 * cos_w0;
            a2 = 1.0 - alpha;
            break;

        case HALA_EQ_HIGHPASS:
            b0 = (1.0 + cos_w0) / 2.0;
            b1 = -(1.0 + cos_w0);
            b2 = (1.0 + cos_w0) / 2.0;
            a0 = 1.0 + alpha;
            a1 = -2.0 * cos_w0;
            a2 = 1.0 - alpha;
            break;

        case HALA_EQ_BANDPASS:
            b0 = alpha;
            b1 = 0.0;
            b2 = -alpha;
            a0 = 1.0 + alpha;
            a1 = -2.0 * cos_w0;
            a2 = 1.0 - alpha;
            break;

        case HALA_EQ_NOTCH:
            b0 = 1.0;
            b1 = -2.0 * cos_w0;
            b2 = 1.0;
            a0 = 1.0 + alpha;
            a1 = -2.0 * cos_w0;
            a2 = 1.0 - alpha;
            break;

        case HALA_EQ_PEAK: {
            double alpha_A = alpha * A;
            double alpha_div_A = alpha / A;
            b0 = 1.0 + alpha_A;
            b1 = -2.0 * cos_w0;
            b2 = 1.0 - alpha_A;
            a0 = 1.0 + alpha_div_A;
            a1 = -2.0 * cos_w0;
            a2 = 1.0 - alpha_div_A;
            break;
        }

        case HALA_EQ_LOWSHELF: {
            double sqrt_A = sqrt(A);
            double two_sqrt_A_alpha = 2.0 * sqrt_A * alpha;
            b0 = A * ((A + 1.0) - (A - 1.0) * cos_w0 + two_sqrt_A_alpha);
            b1 = 2.0 * A * ((A - 1.0) - (A + 1.0) * cos_w0);
            b2 = A * ((A + 1.0) - (A - 1.0) * cos_w0 - two_sqrt_A_alpha);
            a0 = (A + 1.0) + (A - 1.0) * cos_w0 + two_sqrt_A_alpha;
            a1 = -2.0 * ((A - 1.0) + (A + 1.0) * cos_w0);
            a2 = (A + 1.0) + (A - 1.0) * cos_w0 - two_sqrt_A_alpha;
            break;
        }

        case HALA_EQ_HIGHSHELF: {
            double sqrt_A = sqrt(A);
            double two_sqrt_A_alpha = 2.0 * sqrt_A * alpha;
            b0 = A * ((A + 1.0) + (A - 1.0) * cos_w0 + two_sqrt_A_alpha);
            b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cos_w0);
            b2 = A * ((A + 1.0) + (A - 1.0) * cos_w0 - two_sqrt_A_alpha);
            a0 = (A + 1.0) - (A - 1.0) * cos_w0 + two_sqrt_A_alpha;
            a1 = 2.0 * ((A - 1.0) - (A + 1.0) * cos_w0);
            a2 = (A + 1.0) - (A - 1.0) * cos_w0 - two_sqrt_A_alpha;
            break;
        }

        default:
            b0 = 1.0; b1 = 0.0; b2 = 0.0;
            a0 = 1.0; a1 = 0.0; a2 = 0.0;
    }

    filter->b0 = b0 / a0;
    filter->b1 = b1 / a0;
    filter->b2 = b2 / a0;
    filter->a1 = a1 / a0;
    filter->a2 = a2 / a0;
    filter->x1 = filter->x2 = filter->y1 = filter->y2 = 0.0;
}

/* Process sample through biquad */
static inline double biquad_process(biquad_state_t* f, double x) {
    double y = f->b0 * x + f->b1 * f->x1 + f->b2 * f->x2
               - f->a1 * f->y1 - f->a2 * f->y2;
    f->x2 = f->x1; f->x1 = x;
    f->y2 = f->y1; f->y1 = y;
    return y;
}

HALA_EXPORT hala_equalizer_t* hala_equalizer_create(
    uint32_t sample_rate, uint16_t channels,
    const hala_eq_band_t* bands, int num_bands
) {
    if (!bands || num_bands <= 0 || channels == 0) return NULL;

    hala_equalizer_t* eq = (hala_equalizer_t*)calloc(1, sizeof(hala_equalizer_t));
    if (!eq) return NULL;

    eq->sample_rate = sample_rate;
    eq->channels = channels;
    eq->num_bands = num_bands;

    eq->bands = (hala_eq_band_t*)malloc(num_bands * sizeof(hala_eq_band_t));
    if (!eq->bands) { free(eq); return NULL; }
    memcpy(eq->bands, bands, num_bands * sizeof(hala_eq_band_t));

    eq->filters = (biquad_state_t**)calloc(num_bands, sizeof(biquad_state_t*));
    if (!eq->filters) { free(eq->bands); free(eq); return NULL; }

    for (int i = 0; i < num_bands; i++) {
        eq->filters[i] = (biquad_state_t*)calloc(channels, sizeof(biquad_state_t));
        if (!eq->filters[i]) {
            for (int j = 0; j < i; j++) free(eq->filters[j]);
            free(eq->filters); free(eq->bands); free(eq);
            return NULL;
        }
        for (uint16_t ch = 0; ch < channels; ch++) {
            design_eq_filter(&eq->filters[i][ch], bands[i].type,
                           bands[i].frequency, bands[i].gain_db,
                           bands[i].q_factor, sample_rate);
        }
    }

    return eq;
}

HALA_EXPORT void hala_equalizer_free(hala_equalizer_t* eq) {
    if (!eq) return;
    if (eq->filters) {
        for (int i = 0; i < eq->num_bands; i++) {
            if (eq->filters[i]) free(eq->filters[i]);
        }
        free(eq->filters);
    }
    if (eq->bands) free(eq->bands);
    free(eq);
}

HALA_EXPORT hala_audio_buffer_t* hala_equalizer_process(
    hala_equalizer_t* eq, const hala_audio_buffer_t* input
) {
    if (!eq || !input) return NULL;

    hala_audio_buffer_t* output = hala_audio_buffer_clone(input);
    if (!output) return NULL;

    double* data = (double*)output->data->data;

    for (uint16_t ch = 0; ch < eq->channels; ch++) {
        double* ch_data = data + ch * input->metadata.num_frames;
        for (uint64_t i = 0; i < input->metadata.num_frames; i++) {
            double sample = ch_data[i];
            for (int band = 0; band < eq->num_bands; band++) {
                sample = biquad_process(&eq->filters[band][ch], sample);
            }
            ch_data[i] = sample;
        }
    }

    return output;
}

/* Compressor structure */
struct hala_compressor {
    uint32_t sample_rate;
    uint16_t channels;
    hala_compressor_params_t params;
    double* envelope;  /* Per-channel envelope */
    double attack_coeff;
    double release_coeff;
};

HALA_EXPORT hala_compressor_t* hala_compressor_create(
    uint32_t sample_rate, uint16_t channels,
    const hala_compressor_params_t* params
) {
    if (!params || channels == 0) return NULL;

    hala_compressor_t* comp = (hala_compressor_t*)calloc(1, sizeof(hala_compressor_t));
    if (!comp) return NULL;

    comp->sample_rate = sample_rate;
    comp->channels = channels;
    comp->params = *params;

    comp->envelope = (double*)calloc(channels, sizeof(double));
    if (!comp->envelope) { free(comp); return NULL; }

    comp->attack_coeff = exp(-1.0 / (sample_rate * params->attack_ms / 1000.0));
    comp->release_coeff = exp(-1.0 / (sample_rate * params->release_ms / 1000.0));

    return comp;
}

HALA_EXPORT void hala_compressor_free(hala_compressor_t* comp) {
    if (!comp) return;
    if (comp->envelope) free(comp->envelope);
    free(comp);
}

HALA_EXPORT hala_audio_buffer_t* hala_compressor_process(
    hala_compressor_t* comp, const hala_audio_buffer_t* input
) {
    if (!comp || !input) return NULL;

    hala_audio_buffer_t* output = hala_audio_buffer_clone(input);
    if (!output) return NULL;

    double* data = (double*)output->data->data;
    double threshold = pow(10.0, comp->params.threshold_db / 20.0);
    double makeup_gain = pow(10.0, comp->params.makeup_gain_db / 20.0);

    for (uint16_t ch = 0; ch < comp->channels; ch++) {
        double* ch_data = data + ch * input->metadata.num_frames;
        double env = comp->envelope[ch];

        for (uint64_t i = 0; i < input->metadata.num_frames; i++) {
            double in_sample = ch_data[i];
            double in_level = fabs(in_sample);

            /* Envelope follower */
            double coeff = (in_level > env) ? comp->attack_coeff : comp->release_coeff;
            env = in_level + coeff * (env - in_level);

            /* Compute gain reduction */
            double gain = 1.0;
            if (env > threshold) {
                double over_db = 20.0 * log10(env / threshold);
                double gain_reduction_db = over_db * (1.0 - 1.0 / comp->params.ratio);
                gain = pow(10.0, -gain_reduction_db / 20.0);
            }

            ch_data[i] = in_sample * gain * makeup_gain;
        }

        comp->envelope[ch] = env;
    }

    return output;
}

/* Reverb - Freeverb algorithm */
#define NUM_COMBS 8
#define NUM_ALLPASSES 4

typedef struct {
    double* buffer;
    int size;
    int pos;
} comb_filter_t;

typedef struct {
    double* buffer;
    int size;
    int pos;
} allpass_filter_t;

struct hala_reverb {
    uint32_t sample_rate;
    uint16_t channels;
    hala_reverb_params_t params;
    comb_filter_t combs[NUM_COMBS][2];
    allpass_filter_t allpasses[NUM_ALLPASSES][2];
};

static const int comb_tunings[NUM_COMBS] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};
static const int allpass_tunings[NUM_ALLPASSES] = {556, 441, 341, 225};

HALA_EXPORT hala_reverb_t* hala_reverb_create(
    uint32_t sample_rate, uint16_t channels,
    const hala_reverb_params_t* params
) {
    if (!params || channels > 2) return NULL;

    hala_reverb_t* rev = (hala_reverb_t*)calloc(1, sizeof(hala_reverb_t));
    if (!rev) return NULL;

    rev->sample_rate = sample_rate;
    rev->channels = channels;
    rev->params = *params;

    double scale = sample_rate / 44100.0;

    for (int i = 0; i < NUM_COMBS; i++) {
        for (int ch = 0; ch < 2; ch++) {
            int size = (int)(comb_tunings[i] * scale);
            if (ch == 1) size += (int)(scale * 23);  /* Stereo spread */
            rev->combs[i][ch].size = size;
            rev->combs[i][ch].buffer = (double*)calloc(size, sizeof(double));
            rev->combs[i][ch].pos = 0;
        }
    }

    for (int i = 0; i < NUM_ALLPASSES; i++) {
        for (int ch = 0; ch < 2; ch++) {
            int size = (int)(allpass_tunings[i] * scale);
            if (ch == 1) size += (int)(scale * 23);
            rev->allpasses[i][ch].size = size;
            rev->allpasses[i][ch].buffer = (double*)calloc(size, sizeof(double));
            rev->allpasses[i][ch].pos = 0;
        }
    }

    return rev;
}

HALA_EXPORT void hala_reverb_free(hala_reverb_t* rev) {
    if (!rev) return;
    for (int i = 0; i < NUM_COMBS; i++) {
        for (int ch = 0; ch < 2; ch++) {
            if (rev->combs[i][ch].buffer) free(rev->combs[i][ch].buffer);
        }
    }
    for (int i = 0; i < NUM_ALLPASSES; i++) {
        for (int ch = 0; ch < 2; ch++) {
            if (rev->allpasses[i][ch].buffer) free(rev->allpasses[i][ch].buffer);
        }
    }
    free(rev);
}

HALA_EXPORT hala_audio_buffer_t* hala_reverb_process(
    hala_reverb_t* rev, const hala_audio_buffer_t* input
) {
    if (!rev || !input) return NULL;

    hala_audio_buffer_t* output = hala_audio_buffer_clone(input);
    if (!output) return NULL;

    const double* in_data = (const double*)input->data->data;
    double* out_data = (double*)output->data->data;

    double damping = rev->params.damping;
    double feedback = rev->params.room_size;

    for (uint64_t i = 0; i < input->metadata.num_frames; i++) {
        for (uint16_t ch = 0; ch < rev->channels; ch++) {
            double in_sample = in_data[ch * input->metadata.num_frames + i];
            double wet = 0.0;

            /* Comb filters */
            for (int c = 0; c < NUM_COMBS; c++) {
                comb_filter_t* comb = &rev->combs[c][ch];
                double delayed = comb->buffer[comb->pos];
                double filtered = delayed * (1.0 - damping) + comb->buffer[(comb->pos + 1) % comb->size] * damping;
                comb->buffer[comb->pos] = in_sample + filtered * feedback;
                comb->pos = (comb->pos + 1) % comb->size;
                wet += delayed;
            }

            wet /= NUM_COMBS;

            /* Allpass filters */
            for (int a = 0; a < NUM_ALLPASSES; a++) {
                allpass_filter_t* ap = &rev->allpasses[a][ch];
                double delayed = ap->buffer[ap->pos];
                ap->buffer[ap->pos] = wet + delayed * 0.5;
                wet = delayed - wet * 0.5;
                ap->pos = (ap->pos + 1) % ap->size;
            }

            out_data[ch * input->metadata.num_frames + i] =
                in_sample * rev->params.dry_level + wet * rev->params.wet_level;
        }
    }

    return output;
}

/* Simple limiter */
HALA_EXPORT hala_audio_buffer_t* hala_audio_limiter(
    const hala_audio_buffer_t* buffer,
    double threshold_db, double release_ms
) {
    hala_compressor_params_t params = {
        .threshold_db = threshold_db,
        .ratio = 100.0,  /* Very high ratio for limiting */
        .attack_ms = 0.1,
        .release_ms = release_ms,
        .knee_db = 0.0,
        .makeup_gain_db = 0.0
    };

    hala_compressor_t* comp = hala_compressor_create(
        buffer->metadata.sample_rate,
        buffer->metadata.channels,
        &params
    );

    if (!comp) return NULL;

    hala_audio_buffer_t* result = hala_compressor_process(comp, buffer);
    hala_compressor_free(comp);

    return result;
}

/* Distortion */
HALA_EXPORT hala_audio_buffer_t* hala_audio_distortion(
    const hala_audio_buffer_t* buffer,
    hala_distortion_type_t type, double drive, double mix
) {
    if (!buffer) return NULL;

    hala_audio_buffer_t* output = hala_audio_buffer_clone(buffer);
    if (!output) return NULL;

    double* data = (double*)output->data->data;
    uint64_t total_samples = buffer->metadata.num_frames * buffer->metadata.channels;

    for (uint64_t i = 0; i < total_samples; i++) {
        double in = data[i] * drive;
        double out;

        switch (type) {
            case HALA_DISTORTION_SOFT_CLIP:
                out = tanh(in);
                break;
            case HALA_DISTORTION_HARD_CLIP:
                out = (in > 1.0) ? 1.0 : ((in < -1.0) ? -1.0 : in);
                break;
            case HALA_DISTORTION_FUZZ:
                out = (in > 0.0) ? 1.0 : -1.0;
                break;
            case HALA_DISTORTION_TUBE:
                out = in / (1.0 + fabs(in));
                break;
            default:
                out = in;
        }

        data[i] = data[i] * (1.0 - mix) + out * mix;
    }

    return output;
}
