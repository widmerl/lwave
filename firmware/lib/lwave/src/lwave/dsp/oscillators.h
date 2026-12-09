// L-wave firmware — oscillator waveforms.
// All take a phase t in 0..1 and the phase increment dt (frequency / sample rate).
// Saw and pulse use PolyBLEP, the triangle PolyBLAMP to suppress aliasing.
#pragma once
#include "lwave/dsp/basics.h"

namespace lw {

/// PolyBLEP correction for a unit step at phase 0.
inline float polyBlep(float t, float dt) {
  if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
  if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
  return 0.0f;
}

/// Band-limited rising saw, -1..1.
inline float oscSaw(float t, float dt) { return 2.0f * t - 1.0f - polyBlep(t, dt); }

/// Band-limited pulse with positive width w (0..1), DC removed so its level
/// stays centred. At w = 0 or 1 the wave disappears (silence).
inline float oscPulse(float t, float dt, float w) {
  if (w <= dt || w >= 1.0f - dt) return 0.0f;
  float y = (t < w) ? 1.0f : -1.0f;
  y += polyBlep(t, dt);
  y -= polyBlep(wrap01(t - w + 1.0f), dt);
  return y - (2.0f * w - 1.0f);
}

/// PolyBLAMP correction for a corner (a jump in slope) at phase 0: a small
/// bump, to be scaled by the slope change per sample.
inline float polyBlamp(float t, float dt) {
  if (t < dt) { float x = 1.0f - t / dt; return x * x * x * (1.0f / 6.0f); }
  if (t > 1.0f - dt) { float x = (t - 1.0f) / dt + 1.0f; return x * x * x * (1.0f / 6.0f); }
  return 0.0f;
}

/// Shape of the skewed triangle and bent sine for one control block: skew w
/// (0..1, 0.5 = symmetric) kept at least kSkewMinCycles samples away from the
/// ends, so the steep side never gets shorter than that.
struct OscSkew {
  static constexpr float kSkewMinCycles = 2.0f;
  float w = 0.5f, iw = 2.0f, iw1 = 2.0f, corner = 8.0f;
  /// skew 0..1; dt = the largest phase step in use (the highest copy).
  void set(float skew, float dt) {
    float lim = kSkewMinCycles * dt;
    if (lim > 0.5f) lim = 0.5f;
    w = skew < lim ? lim : (skew > 1.0f - lim ? 1.0f - lim : skew);
    iw = 1.0f / w;
    iw1 = 1.0f / (1.0f - w);
    corner = 2.0f * iw * iw1;  // slope change at each corner, per unit phase
  }
};

/// Band-limited triangle, -1..1, falling over the first w of the cycle and
/// rising over the rest (w = 0.5: symmetric; towards 0 or 1 it becomes a saw).
/// The two corners are smoothed with PolyBLAMP.
inline float oscTri(float t, float dt, const OscSkew& k) {
  float y, tw = t - k.w;  // tw: phase since the trough, 0..1
  if (tw < 0.0f) { y = 1.0f - 2.0f * t * k.iw; tw += 1.0f; }
  else y = -1.0f + 2.0f * tw * k.iw1;
  // Trough at w (slope rises), peak at 0 (slope falls).
  const float b = polyBlamp(tw, dt) - polyBlamp(t, dt);
  return b != 0.0f ? y + k.corner * dt * b : y;
}

/// Sine, -1..1.
inline float oscSine(float t) { return fastSin01(t); }

/// Sine with a bent phase (phase distortion): the fall from the peak to the
/// trough takes w of the cycle, the rise the rest. w = 0.5 is a pure sine;
/// towards 0 it turns saw-like (slow rise, fast fall). The bends sit at the
/// peak and trough, where the sine is flat, so it stays smooth.
inline float oscSineBent(float t, const OscSkew& k) {
  float u = t - 0.25f;  // phase from the peak
  if (u < 0.0f) u += 1.0f;
  float v = u < k.w ? 0.5f * u * k.iw : 0.5f + 0.5f * (u - k.w) * k.iw1;
  v += 0.25f;
  if (v >= 1.0f) v -= 1.0f;
  return fastSin01(v);
}

}  // namespace lw
