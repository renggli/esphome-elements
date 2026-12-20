#pragma once

#include <bit>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace esphome::elements {

/// Fast `sin(x)` approximation in `float` (max error < 5e-6).
inline float fast_sin(float x) {
  constexpr float kPi = std::numbers::pi_v<float>;
  constexpr float kHalfPi = 0.5f * kPi;
  constexpr float kTwoPi = 2.0f * kPi;
  constexpr float kInvTwoPi = 1.0f / kTwoPi;

  const float cycles = std::floor(x * kInvTwoPi + 0.25f);
  float t = x - cycles * kTwoPi;
  if (t > kHalfPi) {
    t = kPi - t;
  }
  const float t2 = t * t;
  return t * (1.0f + t2 * (-0.16666667f +
                           t2 * (0.008333334f +
                                 t2 * (-0.0001984127f + t2 * 2.755732e-6f))));
}

/// Fast `cos(x)` approximation in `float` (max error < 5e-6).
inline float fast_cos(float x) {
  return fast_sin(x + 0.5f * std::numbers::pi_v<float>);
}

/// Fast `atan2(y, x)` approximation in `float` (max error < 0.005 rad).
inline float fast_atan2(float y, float x) {
  if (x == 0.0f && y == 0.0f) return 0.0f;
  constexpr float kPi = std::numbers::pi_v<float>;
  constexpr float kHalfPi = 0.5f * kPi;
  const float ax = std::abs(x);
  const float ay = std::abs(y);
  float a;
  if (ax >= ay) {
    const float z = ay / ax;
    a = z / (1.0f + 0.28125f * z * z);
  } else {
    const float z = ax / ay;
    a = kHalfPi - z / (1.0f + 0.28125f * z * z);
  }
  if (x < 0.0f) {
    a = kPi - a;
  }
  return y < 0.0f ? -a : a;
}

/// Fast `exp(-x)` approximation for `x >= 0` (returns 1 for `x <= 0`, 0 for
/// `x >= 12`; max relative error < 0.1%).
inline float fast_exp_neg(float x) {
  if (std::isnan(x)) return x;
  if (x <= 0.0f) return 1.0f;
  if (x >= 12.0f) return 0.0f;
  const float p = x * 1.44269504f;  // x / ln(2)
  const int k = static_cast<int>(p);
  const float f = p - static_cast<float>(k);
  const float pow2_neg_k =
      std::bit_cast<float>(static_cast<uint32_t>(127 - k) << 23);
  const float pow2_neg_f =
      1.0f +
      f * (-0.69314718f +
           f * (0.24022651f +
                f * (-0.05550411f + f * (0.00961813f - f * 0.00133336f))));
  return pow2_neg_k * pow2_neg_f;
}

/// Fast inverse square root `1 / sqrt(x)` using IEEE-754 bit manipulation and
/// one Newton-Raphson step (returns 0 for `x <= 0`; max rel error < 0.18%).
inline float fast_rsqrt(float x) {
  if (x <= 0.0f) return 0.0f;
  uint32_t i = std::bit_cast<uint32_t>(x);
  i = 0x5f375a86u - (i >> 1);
  float y = std::bit_cast<float>(i);
  y = y * (1.5f - 0.5f * x * y * y);
  return y;
}

/// Fast base-2 logarithm `log2(x)` in `float` (returns 0 for non-positive or
/// non-finite inputs; exact at powers of 2, max abs error < 0.0003 for normal
/// floats).
inline float fast_log2(float x) {
  if (!(x > 0.0f) || !std::isfinite(x)) return 0.0f;
  const uint32_t bits = std::bit_cast<uint32_t>(x);
  const uint32_t exp_bits = bits >> 23;
  if (exp_bits == 0u) return std::log2(x);
  const float exp = static_cast<float>(static_cast<int32_t>(exp_bits) - 127);
  const float m = std::bit_cast<float>((bits & 0x007FFFFFu) | 0x3F800000u);
  const float u = (m - 1.0f) / (m + 1.0f);
  const float u2 = u * u;
  return exp + 2.88539008f * u * (1.0f + u2 * (0.33333334f + u2 * 0.2024f));
}

}  // namespace esphome::elements
