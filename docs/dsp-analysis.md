# DSP Analysis Specification

## Overview

This document specifies the digital signal processing algorithms used for audio analysis in LuminaMix. All algorithms are designed for real-time processing with deterministic execution time.

## Frequency Band Analysis

### FFT Configuration

```
FFT Size:        4096 samples (recommended)
Window Function: Hann (Hanning)
Hop Size:        1024 samples (75% overlap)
Sample Rate:     44100 Hz (normalized internally)

Frequency Resolution: fs / N = 44100 / 4096 ≈ 10.77 Hz
Time Resolution:      Hop / fs = 1024 / 44100 ≈ 23.2 ms
```

### Frequency Band Definitions

| Band | Name | Frequency Range | Bin Range (4096 FFT @ 44.1kHz) | Musical Content |
|------|------|-----------------|-------------------------------|-----------------|
| 0 | Sub-Bass | 20 - 60 Hz | 2 - 6 | Kick fundamental, sub bass |
| 1 | Bass | 60 - 250 Hz | 6 - 23 | Bass guitar, kick body |
| 2 | Low-Mid | 250 - 500 Hz | 23 - 46 | Snare body, vocals warmth |
| 3 | Mid | 500 - 2000 Hz | 46 - 185 | Vocals, guitars, keys |
| 4 | Upper-Mid | 2000 - 4000 Hz | 185 - 371 | Vocal presence, snare crack |
| 5 | Presence | 4000 - 6000 Hz | 371 - 557 | Clarity, definition |
| 6 | Brilliance | 6000 - 12000 Hz | 557 - 1114 | Air, cymbals |
| 7 | Ultra-High | 12000 - 20000 Hz | 1114 - 1856 | Sparkle, harmonics |

### Band Energy Calculation

```
For each band b with bin range [k_start, k_end]:

E_b = (1 / (k_end - k_start + 1)) * Σ |X[k]|²    for k = k_start to k_end

Where:
    X[k] = FFT bin k (complex)
    |X[k]|² = Re(X[k])² + Im(X[k])²

Normalized energy (dB):
    E_b_dB = 10 * log10(E_b + ε)    where ε = 1e-10 (prevent log(0))

Perceptual scaling (optional A-weighting approximation):
    E_b_weighted = E_b * A_weight[b]

A_weight coefficients (approximate):
    [0.2, 0.5, 0.8, 1.0, 1.2, 1.1, 0.9, 0.7]
```

## Spectral Features

### Spectral Centroid

The "brightness" of the sound - weighted mean of frequencies.

```
SC = Σ(f[k] * |X[k]|) / Σ|X[k]|    for k = 1 to N/2

Where:
    f[k] = k * (fs / N)    (frequency of bin k)
    |X[k]| = magnitude of bin k

Normalized to 0-1 range:
    SC_norm = (SC - 20) / (fs/2 - 20)
```

### Spectral Flux

Measures spectral change between frames - useful for onset detection.

```
SF = Σ H(|X_t[k]| - |X_{t-1}[k]|)²    for k = 1 to N/2

Where:
    H(x) = max(0, x)    (half-wave rectifier, only positive changes)
    X_t = current frame FFT
    X_{t-1} = previous frame FFT

Normalized:
    SF_norm = SF / (N/2)
```

### Spectral Flatness

Measures "noisiness" vs "tonality" (0 = pure tone, 1 = white noise).

```
SF = (Π |X[k]|)^(2/N) / ((2/N) * Σ |X[k]|²)

Simplified (log domain):
    SF = exp((1/M) * Σ log(|X[k]| + ε)) / ((1/M) * Σ |X[k]|)

Where M = number of bins considered
```

### Spectral Rolloff

Frequency below which 85% (or 95%) of spectral energy is contained.

```
Find k_rolloff such that:
    Σ |X[k]|² (k=1 to k_rolloff) = 0.85 * Σ |X[k]|² (k=1 to N/2)

Rolloff_freq = k_rolloff * (fs / N)
```

## Envelope Following

### RMS Envelope

```
RMS = sqrt((1/N) * Σ x[n]²)    for n = 0 to N-1

Smoothed RMS with attack/release:
    if RMS > RMS_prev:
        RMS_smooth = α_attack * RMS + (1 - α_attack) * RMS_prev
    else:
        RMS_smooth = α_release * RMS + (1 - α_release) * RMS_prev

Where:
    α_attack = 1 - exp(-2.2 / (attack_ms * fs / 1000))
    α_release = 1 - exp(-2.2 / (release_ms * fs / 1000))

Recommended values:
    attack_ms = 5
    release_ms = 100
```

### Peak Envelope

```
Peak = max(|x[n]|)    for n in block

Smoothed with release:
    Peak_smooth = max(Peak, Peak_prev * decay_factor)

Where:
    decay_factor = exp(-1 / (release_ms * fs / 1000 / block_size))
```

## Transient Detection

### Energy-Based Onset Detection

```
1. Compute spectral flux SF[t] for each frame

2. Adaptive threshold:
    threshold[t] = median(SF[t-W : t]) + λ * MAD(SF[t-W : t])

    Where:
        W = window size (typically 10-20 frames)
        λ = sensitivity (typically 1.5 - 3.0)
        MAD = median absolute deviation

3. Peak picking:
    onset[t] = (SF[t] > threshold[t]) AND (SF[t] > SF[t-1]) AND (SF[t] > SF[t+1])
```

### High-Frequency Content (HFC)

Better for percussive transients.

```
HFC = Σ k² * |X[k]|²    for k = 1 to N/2

Derivative-based detection:
    dHFC = HFC[t] - HFC[t-1]
    onset = dHFC > threshold AND local_maximum(dHFC)
```

### Complex Domain Onset Detection

Most accurate but computationally expensive.

```
For each bin k:
    predicted_phase[k] = 2 * phase[t-1][k] - phase[t-2][k]
    predicted_magnitude[k] = magnitude[t-1][k]

    target[k] = predicted_magnitude[k] * exp(j * predicted_phase[k])

    deviation[k] = |X[t][k] - target[k]|

CD = Σ deviation[k]    for k = 1 to N/2
```

## BPM Detection

### Autocorrelation Method

```
1. Compute onset detection function ODF[t]

2. Compute autocorrelation:
    R[lag] = Σ ODF[t] * ODF[t + lag]    for t = 0 to N - lag

3. Find peaks in R[lag] for lag corresponding to 60-200 BPM:
    lag_min = 60 * fs / (200 * hop_size)    // 200 BPM
    lag_max = 60 * fs / (60 * hop_size)     // 60 BPM

4. BPM = 60 * fs / (best_lag * hop_size)
```

### Beat Phase Tracking

```
Given BPM, track phase within beat cycle:

beat_period_samples = 60 * fs / BPM
phase = (sample_position % beat_period_samples) / beat_period_samples

phase ∈ [0, 1) where:
    0.0 = beat onset
    0.25 = second 16th note
    0.5 = offbeat
    0.75 = third 16th note
```

### Tempo Stability

```
stability = 1 - (σ_bpm / μ_bpm)

Where:
    σ_bpm = standard deviation of recent BPM estimates
    μ_bpm = mean of recent BPM estimates

Window: last 8-16 bars
```

## Harmonic Analysis

### Pitch Detection (Autocorrelation)

```
1. Apply low-pass filter (< 2000 Hz)

2. Compute autocorrelation of filtered signal:
    R[lag] = Σ x[n] * x[n + lag]

3. Find first significant peak after lag = fs / max_freq
    (max_freq typically 1000 Hz, so min_lag = 44 samples @ 44.1kHz)

4. Fundamental frequency:
    f0 = fs / peak_lag
```

### Chroma Features

12-element vector representing pitch class energy (C, C#, D, ... B).

```
For each FFT bin k:
    freq = k * (fs / N)

    if freq > 0:
        pitch = 12 * log2(freq / 440) + 69    // MIDI note number
        chroma_bin = round(pitch) % 12
        chroma[chroma_bin] += |X[k]|²

Normalize:
    chroma = chroma / max(chroma)
```

### Chord Detection (Simplified)

```
Major chord template: [1, 0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0]  // root, M3, P5
Minor chord template: [1, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0]  // root, m3, P5

For each root note r (0-11):
    rotate template by r positions
    correlation = dot_product(chroma, rotated_template)

Best match: argmax(correlation) → chord root and quality
```

### Dissonance Estimation

```
Based on roughness model (Plomp-Levelt):

For all pairs of spectral peaks (f1, f2) where f1 < f2:
    s = 0.24 / (0.021 * min(f1, f2) + 19)    // critical bandwidth factor
    x = (f2 - f1) / (s * min(f1, f2))
    roughness = exp(-3.5 * x) - exp(-5.75 * x)

Total dissonance = Σ (a1 * a2 * roughness)

Where a1, a2 = amplitudes of the two peaks
```

## Implementation Constants

```cpp
namespace DSPConstants {
    // FFT
    constexpr int FFT_SIZE = 4096;
    constexpr int HOP_SIZE = 1024;
    constexpr float WINDOW_CORRECTION = 2.0f;  // Hann window amplitude correction

    // Envelope
    constexpr float ATTACK_MS = 5.0f;
    constexpr float RELEASE_MS = 100.0f;

    // Onset detection
    constexpr int ONSET_MEDIAN_WINDOW = 15;
    constexpr float ONSET_THRESHOLD_MULTIPLIER = 2.0f;
    constexpr float ONSET_MIN_INTERVAL_MS = 50.0f;

    // BPM
    constexpr float BPM_MIN = 60.0f;
    constexpr float BPM_MAX = 200.0f;
    constexpr float BPM_SMOOTHING = 0.9f;

    // Spectral
    constexpr float SPECTRAL_FLUX_THRESHOLD = 0.1f;
    constexpr float CENTROID_SMOOTHING = 0.8f;

    // Numerical
    constexpr float EPSILON = 1e-10f;
    constexpr float DB_FLOOR = -96.0f;
}
```

## Performance Optimization

### SIMD Vectorization

```cpp
// Example: Vectorized magnitude calculation (AVX2)
void computeMagnitudes(const float* real, const float* imag, float* mag, int count) {
    for (int i = 0; i < count; i += 8) {
        __m256 re = _mm256_load_ps(&real[i]);
        __m256 im = _mm256_load_ps(&imag[i]);
        __m256 re_sq = _mm256_mul_ps(re, re);
        __m256 im_sq = _mm256_mul_ps(im, im);
        __m256 sum = _mm256_add_ps(re_sq, im_sq);
        __m256 result = _mm256_sqrt_ps(sum);
        _mm256_store_ps(&mag[i], result);
    }
}
```

### FFT Library Choice

| Library | Pros | Cons |
|---------|------|------|
| FFTW | Fastest, adaptive | GPL license, large |
| Kiss FFT | BSD license, simple | Slower than FFTW |
| pffft | Fast, permissive license | Less documentation |
| Intel IPP | Very fast | Commercial license |
| **Recommended: pffft** | Good balance | - |

### Memory Layout

```cpp
// Cache-friendly interleaved format
struct AnalysisFrame {
    alignas(32) float bandEnergy[8];
    alignas(32) float chroma[12];
    float centroid;
    float flux;
    float rms;
    float bpm;
    float phase;
    uint32_t onsetFlags;
    // Pad to cache line (64 bytes)
};
```
