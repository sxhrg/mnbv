/**
 * HaLa Audio Module - Unit Tests
 *
 * Basic tests for audio I/O, processing, and analysis
 */

#include "audio_io.h"
#include "audio_resample.h"
#include "audio_effects.h"
#include "audio_analysis.h"
#include "audio_spatial.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <assert.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* Test audio buffer creation */
static void test_buffer_creation(void) {
    printf("Testing buffer creation...\n");

    hala_audio_buffer_t* buffer = hala_audio_buffer_create(
        44100, 2, 1024, HALA_AUDIO_SAMPLE_F64
    );

    assert(buffer != NULL);
    assert(buffer->metadata.sample_rate == 44100);
    assert(buffer->metadata.channels == 2);
    assert(buffer->metadata.num_frames == 1024);

    hala_audio_buffer_free(buffer);
    printf("  PASSED\n");
}

/* Test tone generation */
static void test_tone_generation(void) {
    printf("Testing tone generation...\n");

    hala_audio_buffer_t* buffer = hala_audio_buffer_create(
        44100, 1, 44100, HALA_AUDIO_SAMPLE_F64
    );
    assert(buffer != NULL);

    /* Generate 440 Hz sine wave */
    double* data = (double*)buffer->data->data;
    for (uint64_t i = 0; i < buffer->metadata.num_frames; i++) {
        data[i] = sin(2.0 * M_PI * 440.0 * i / 44100.0);
    }

    /* Verify RMS is approximately 0.707 */
    double rms = hala_audio_measure_rms(buffer);
    assert(fabs(rms - 0.707) < 0.01);

    hala_audio_buffer_free(buffer);
    printf("  PASSED\n");
}

/* Test resampling */
static void test_resampling(void) {
    printf("Testing resampling...\n");

    hala_audio_buffer_t* buffer = hala_audio_buffer_create(
        44100, 1, 44100, HALA_AUDIO_SAMPLE_F64
    );
    assert(buffer != NULL);

    /* Generate test signal */
    double* data = (double*)buffer->data->data;
    for (uint64_t i = 0; i < buffer->metadata.num_frames; i++) {
        data[i] = sin(2.0 * M_PI * 440.0 * i / 44100.0);
    }

    /* Resample to 48000 Hz */
    hala_audio_buffer_t* resampled = hala_audio_resample(
        buffer, 48000, HALA_RESAMPLE_QUALITY_MEDIUM
    );

    assert(resampled != NULL);
    assert(resampled->metadata.sample_rate == 48000);
    assert(resampled->metadata.num_frames > 0);

    hala_audio_buffer_free(buffer);
    hala_audio_buffer_free(resampled);
    printf("  PASSED\n");
}

/* Test equalizer */
static void test_equalizer(void) {
    printf("Testing equalizer...\n");

    hala_audio_buffer_t* buffer = hala_audio_buffer_create(
        44100, 2, 44100, HALA_AUDIO_SAMPLE_F64
    );
    assert(buffer != NULL);

    /* Generate test signal */
    double* data = (double*)buffer->data->data;
    for (uint64_t i = 0; i < buffer->metadata.num_frames; i++) {
        data[i] = sin(2.0 * M_PI * 440.0 * i / 44100.0);
        data[buffer->metadata.num_frames + i] = data[i];
    }

    /* Create 3-band EQ */
    hala_eq_band_t bands[3] = {
        { HALA_EQ_LOWSHELF, 100.0, 3.0, 0.707 },
        { HALA_EQ_PEAK, 1000.0, -6.0, 1.0 },
        { HALA_EQ_HIGHSHELF, 8000.0, 3.0, 0.707 }
    };

    hala_equalizer_t* eq = hala_equalizer_create(44100, 2, bands, 3);
    assert(eq != NULL);

    hala_audio_buffer_t* processed = hala_equalizer_process(eq, buffer);
    assert(processed != NULL);

    hala_equalizer_free(eq);
    hala_audio_buffer_free(buffer);
    hala_audio_buffer_free(processed);
    printf("  PASSED\n");
}

/* Test compressor */
static void test_compressor(void) {
    printf("Testing compressor...\n");

    hala_audio_buffer_t* buffer = hala_audio_buffer_create(
        44100, 2, 44100, HALA_AUDIO_SAMPLE_F64
    );
    assert(buffer != NULL);

    /* Generate test signal with varying amplitude */
    double* data = (double*)buffer->data->data;
    for (uint64_t i = 0; i < buffer->metadata.num_frames; i++) {
        double envelope = 0.5 + 0.5 * sin(2.0 * M_PI * 2.0 * i / 44100.0);
        data[i] = envelope * sin(2.0 * M_PI * 440.0 * i / 44100.0);
        data[buffer->metadata.num_frames + i] = data[i];
    }

    hala_compressor_params_t params = {
        .threshold_db = -20.0,
        .ratio = 4.0,
        .attack_ms = 5.0,
        .release_ms = 50.0,
        .knee_db = 2.0,
        .makeup_gain_db = 6.0
    };

    hala_compressor_t* comp = hala_compressor_create(44100, 2, &params);
    assert(comp != NULL);

    hala_audio_buffer_t* compressed = hala_compressor_process(comp, buffer);
    assert(compressed != NULL);

    hala_compressor_free(comp);
    hala_audio_buffer_free(buffer);
    hala_audio_buffer_free(compressed);
    printf("  PASSED\n");
}

/* Test spectrum analysis */
static void test_spectrum_analysis(void) {
    printf("Testing spectrum analysis...\n");

    hala_audio_buffer_t* buffer = hala_audio_buffer_create(
        44100, 1, 44100, HALA_AUDIO_SAMPLE_F64
    );
    assert(buffer != NULL);

    /* Generate 440 Hz tone */
    double* data = (double*)buffer->data->data;
    for (uint64_t i = 0; i < buffer->metadata.num_frames; i++) {
        data[i] = sin(2.0 * M_PI * 440.0 * i / 44100.0);
    }

    hala_spectrum_t* spectrum = hala_audio_compute_spectrum(
        buffer, 2048, 512, "hann"
    );

    assert(spectrum != NULL);
    assert(spectrum->num_frames > 0);
    assert(spectrum->num_bins == 1025);

    /* Find peak frequency (should be around 440 Hz) */
    double max_mag = 0.0;
    uint32_t max_bin = 0;
    for (uint32_t i = 0; i < spectrum->num_bins; i++) {
        if (spectrum->magnitudes[i] > max_mag) {
            max_mag = spectrum->magnitudes[i];
            max_bin = i;
        }
    }

    double peak_freq = spectrum->frequencies[max_bin];
    assert(fabs(peak_freq - 440.0) < 50.0);  /* Within 50 Hz */

    hala_spectrum_free(spectrum);
    hala_audio_buffer_free(buffer);
    printf("  PASSED\n");
}

/* Test loudness measurement */
static void test_loudness_measurement(void) {
    printf("Testing loudness measurement...\n");

    hala_audio_buffer_t* buffer = hala_audio_buffer_create(
        44100, 2, 44100, HALA_AUDIO_SAMPLE_F64
    );
    assert(buffer != NULL);

    /* Generate test signal */
    double* data = (double*)buffer->data->data;
    for (uint64_t i = 0; i < buffer->metadata.num_frames * 2; i++) {
        data[i] = 0.5 * sin(2.0 * M_PI * 440.0 * i / 44100.0);
    }

    hala_loudness_result_t loudness = hala_audio_measure_loudness(buffer);
    assert(loudness.integrated_loudness < 0.0);  /* Should be negative dB */

    double rms = hala_audio_measure_rms(buffer);
    assert(rms > 0.0 && rms < 1.0);

    double peak = hala_audio_measure_peak(buffer);
    assert(peak > 0.0 && peak <= 1.0);

    hala_audio_buffer_free(buffer);
    printf("  PASSED\n");
}

/* Test stereo processing */
static void test_stereo_processing(void) {
    printf("Testing stereo processing...\n");

    hala_audio_buffer_t* mono = hala_audio_buffer_create(
        44100, 1, 1024, HALA_AUDIO_SAMPLE_F64
    );
    assert(mono != NULL);

    /* Generate test signal */
    double* data = (double*)mono->data->data;
    for (uint64_t i = 0; i < mono->metadata.num_frames; i++) {
        data[i] = sin(2.0 * M_PI * 440.0 * i / 44100.0);
    }

    /* Test mono to stereo */
    hala_audio_buffer_t* stereo = hala_audio_mono_to_stereo(mono);
    assert(stereo != NULL);
    assert(stereo->metadata.channels == 2);

    /* Test stereo width */
    hala_audio_buffer_t* wide = hala_audio_stereo_width(stereo, 1.5);
    assert(wide != NULL);

    /* Test panning */
    hala_audio_buffer_t* panned = hala_audio_pan_stereo(mono, 0.5);
    assert(panned != NULL);
    assert(panned->metadata.channels == 2);

    hala_audio_buffer_free(mono);
    hala_audio_buffer_free(stereo);
    hala_audio_buffer_free(wide);
    hala_audio_buffer_free(panned);
    printf("  PASSED\n");
}

/* Test spatial audio */
static void test_spatial_audio(void) {
    printf("Testing spatial audio...\n");

    hala_audio_buffer_t* mono = hala_audio_buffer_create(
        44100, 1, 1024, HALA_AUDIO_SAMPLE_F64
    );
    assert(mono != NULL);

    /* Generate test signal */
    double* data = (double*)mono->data->data;
    for (uint64_t i = 0; i < mono->metadata.num_frames; i++) {
        data[i] = sin(2.0 * M_PI * 440.0 * i / 44100.0);
    }

    /* Test 3D panning */
    hala_spherical_position_t pos = { .azimuth = 45.0, .elevation = 0.0, .distance = 2.0 };
    hala_audio_buffer_t* panned = hala_audio_pan_3d(mono, &pos, HALA_CHANNEL_LAYOUT_STEREO);
    assert(panned != NULL);

    /* Test distance attenuation */
    hala_audio_buffer_t* attenuated = hala_audio_apply_distance_attenuation(
        mono, 5.0, 1.0, 1.0
    );
    assert(attenuated != NULL);

    /* Test coordinate conversion */
    hala_position_3d_t cart = { .x = 1.0, .y = 1.0, .z = 0.0 };
    hala_spherical_position_t sph = hala_cartesian_to_spherical(&cart);
    assert(sph.distance > 0.0);

    hala_audio_buffer_free(mono);
    hala_audio_buffer_free(panned);
    hala_audio_buffer_free(attenuated);
    printf("  PASSED\n");
}

/* Main test runner */
int main(void) {
    printf("=== HaLa Audio Module Tests ===\n\n");

    test_buffer_creation();
    test_tone_generation();
    test_resampling();
    test_equalizer();
    test_compressor();
    test_spectrum_analysis();
    test_loudness_measurement();
    test_stereo_processing();
    test_spatial_audio();

    printf("\n=== All tests passed! ===\n");
    return 0;
}
