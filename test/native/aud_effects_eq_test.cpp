// @license
// Copyright (c) Audanika. All Rights Reserved.
//
// Use of this source code is governed by terms that can be
// found in the LICENSE file in the root of this package.

// The native tests of the equalizer: the response of every type of band,
// measured with an impulse and with a sweep, against the published formulas
// and against the curve the package hands out, and what moves and switches
// leave in a sine.

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "aud_effects_response.hpp"

using namespace aud_effects_test;

namespace {

const double kRates[] = {44100.0, 48000.0, 96000.0};

// A band as the tests set it.
struct Band {
  int type;
  float frequency;
  float gain;
  float quality;
};

void setBand(Instance& node, int index, const Band& band) {
  const std::string n = std::to_string(index);
  node.set(("on" + n).c_str(), 1.0f);
  node.set(("type" + n).c_str(), static_cast<float>(band.type));
  node.set(("frequency" + n).c_str(), band.frequency);
  node.set(("gain" + n).c_str(), band.gain);
  node.set(("quality" + n).c_str(), band.quality);
}

// The gain of `bands` in a row at `hz`, after the published formulas.
double formula(const std::vector<Band>& bands, double rate, double hz) {
  double sum = 0;
  for (const Band& band : bands) {
    sum += cookbook(band.type, band.frequency, band.gain, band.quality, rate, hz);
  }
  return sum;
}

// The curve the package hands out for `bands`.
std::vector<float> curve(const std::vector<Band>& bands, double rate,
                         const std::vector<double>& at) {
  std::vector<float> values;
  for (const Band& band : bands) {
    values.insert(values.end(), {1.0f, static_cast<float>(band.type),
                                 band.frequency, band.gain, band.quality});
  }
  const std::vector<float> hz(at.begin(), at.end());
  std::vector<float> result(at.size());
  AUD_CHECK(aud_dsp_effects_eq_response(values.data(),
                                        static_cast<uint32_t>(values.size()), rate,
                                        hz.data(), static_cast<uint32_t>(hz.size()),
                                        result.data()) == AUD_OK);
  return result;
}

const std::vector<std::vector<Band>> kSettings = {
    {{kLowCut, 100.0f, 0.0f, 0.7071f}},
    {{kLowShelf, 250.0f, -12.0f, 0.7071f}},
    {{kPeak, 1000.0f, 12.0f, 3.0f}},
    {{kNotch, 2000.0f, 0.0f, 2.0f}},
    {{kHighShelf, 5000.0f, 9.0f, 0.7071f}},
    {{kHighCut, 12000.0f, 0.0f, 1.5f}},
    {{kLowShelf, 100.0f, 6.0f, 0.5f},
     {kPeak, 700.0f, -9.0f, 1.0f},
     {kPeak, 3000.0f, 18.0f, 10.0f},
     {kHighShelf, 15000.0f, -18.0f, 1.0f}},
};

}  // namespace

// ############################################################################
// The response

AUD_TEST(eq_follows_the_formulas_and_its_own_curve) {
  const std::vector<double> at = frequencies();
  double worst = 0;
  double worstCurve = 0;
  for (double rate : kRates) {
    for (const std::vector<Band>& bands : kSettings) {
      Instance node(AUD_DSP_EFFECTS_EQ_TYPE_ID, rate, 512);
      for (size_t b = 0; b < bands.size(); ++b) {
        setBand(node, static_cast<int>(b), bands[b]);
      }
      const Channels out = node.renderSignal(impulse(65536, 0, 0.1f));
      const std::vector<float> own = curve(bands, rate, at);
      for (size_t i = 0; i < at.size(); ++i) {
        const double expected = formula(bands, rate, at[i]);
        const double answer = measured(out[0], 0.1, at[i], rate);
        // Next to the middle of a notch a float ends before the filter.
        if (expected < -60.0) continue;
        worst = std::max(worst, std::fabs(answer - expected));
        worstCurve = std::max(worstCurve, std::fabs(answer - own[i]));
      }
    }
  }
  if (worst > 0.1 || worstCurve > 0.01) {
    std::printf("  %g dB off the formulas, %g dB off the curve\n", worst,
                worstCurve);
  }
  AUD_CHECK(worst <= 0.1);
  AUD_CHECK(worstCurve <= 0.01);
}

AUD_TEST(eq_follows_the_formulas_under_a_sweep) {
  // One second from 10 Hz to 23 kHz, then room for the filters to ring out.
  std::vector<float> sweep(65536, 0.0f);
  const double span = std::log(2300.0);
  for (size_t i = 0; i < 48000; ++i) {
    const double t = static_cast<double>(i) / 48000.0;
    const double fade = std::min(1.0, std::min(t, 1.0 - t) / 0.01);
    sweep[i] = static_cast<float>(
        0.1 * fade * std::sin(2 * kPi * 10.0 * (std::exp(t * span) - 1) / span));
  }
  double worst = 0;
  for (const std::vector<Band>& bands : kSettings) {
    Instance node(AUD_DSP_EFFECTS_EQ_TYPE_ID);
    for (size_t b = 0; b < bands.size(); ++b) {
      setBand(node, static_cast<int>(b), bands[b]);
    }
    const Channels out = node.renderSignal(sweep);
    for (double hz : frequencies()) {
      const double expected = formula(bands, kRate, hz);
      if (expected < -60.0) continue;
      const double answer =
          measured(out[0], 1.0, hz, kRate) - measured(sweep, 1.0, hz, kRate);
      worst = std::max(worst, std::fabs(answer - expected));
    }
  }
  if (worst > 0.1) std::printf("  %g dB off\n", worst);
  AUD_CHECK(worst <= 0.1);
}

AUD_TEST(eq_hands_out_a_curve_only_for_what_it_understands) {
  const float at[] = {1000.0f};
  float result[] = {7.0f};
  std::vector<float> values = {1.0f, 2.0f, 1000.0f, 6.0f, 1.0f,
                               0.0f, 2.0f, 1000.0f, 6.0f, 1.0f};
  const auto ask = [&](uint32_t count, double rate) {
    return aud_dsp_effects_eq_response(values.data(), count, rate, at, 1, result);
  };
  // The band that is off counts for nothing; no band at all is flat.
  AUD_CHECK(ask(10, kRate) == AUD_OK);
  AUD_CHECK_NEAR(result[0], 6.0, 1e-4);
  AUD_CHECK(ask(0, kRate) == AUD_OK);
  AUD_CHECK(result[0] == 0.0f);
  // Values out of range count like those of the node.
  values[3] = 100.0f;
  AUD_CHECK(ask(5, kRate) == AUD_OK);
  AUD_CHECK_NEAR(result[0], 18.0, 1e-4);
  // The middle of a notch ends at -200 dB.
  values[1] = 3.0f;
  AUD_CHECK(ask(5, kRate) == AUD_OK);
  AUD_CHECK(result[0] >= -200.0f && result[0] < -100.0f);
  AUD_CHECK(ask(4, kRate) == AUD_ERROR_INVALID_ARGUMENT);
  AUD_CHECK(ask(45, kRate) == AUD_ERROR_INVALID_ARGUMENT);
  AUD_CHECK(ask(5, 0.0) == AUD_ERROR_INVALID_ARGUMENT);
  AUD_CHECK(ask(5, std::nan("")) == AUD_ERROR_INVALID_ARGUMENT);
  AUD_CHECK(aud_dsp_effects_eq_response(nullptr, 0, kRate, at, 1, result) ==
            AUD_ERROR_INVALID_ARGUMENT);
  AUD_CHECK(aud_dsp_effects_eq_response(values.data(), 5, kRate, nullptr, 1,
                                        result) == AUD_ERROR_INVALID_ARGUMENT);
  AUD_CHECK(aud_dsp_effects_eq_response(values.data(), 5, kRate, at, 1,
                                        nullptr) == AUD_ERROR_INVALID_ARGUMENT);
}

// ############################################################################
// Rendering

AUD_TEST(eq_changes_nothing_while_every_band_is_off) {
  const Channels in = {chord(9600, 0.5f), chord(9600, 0.5f, kRate, 0.9)};
  Instance node(AUD_DSP_EFFECTS_EQ_TYPE_ID);
  AUD_CHECK(largestDifference(node.render(in, {1, 33, 256}), in) == 0.0);
  AUD_CHECK(node.tail() == 0 && node.latency() == 0);
}

AUD_TEST(eq_rings_as_long_as_its_bands) {
  for (const std::vector<Band>& bands : kSettings) {
    Instance node(AUD_DSP_EFFECTS_EQ_TYPE_ID);
    for (size_t b = 0; b < bands.size(); ++b) {
      setBand(node, static_cast<int>(b), bands[b]);
    }
    const uint32_t tail = node.tail();
    AUD_CHECK(tail > 0 && tail < 48000);
    const Channels out = node.renderSignal(impulse(tail + 24000, 0, 0.1f));
    AUD_CHECK(peak(out[0], tail + 1) <= 1e-3f * peak(out[0]));
  }
}

AUD_TEST(eq_moves_a_gain_without_a_step) {
  // From -18 to 18 dB in 50 ms, on the frequency of the sine.
  const Channels in(2, sine(440.0, 24000, 0.1f));
  Instance node(AUD_DSP_EFFECTS_EQ_TYPE_ID);
  setBand(node, 0, {kPeak, 440.0f, -18.0f, 1.0f});
  const Channels out = node.render(
      in, {}, false, {paramEvent(node.type, "gain0", 18.0f, 2400, 9001)});
  const double loudest = std::pow(10.0, 18.0 / 20.0) * largestBend(in[0]);
  const double largest = largestBend(out[0], 8000);
  if (largest > loudest + 1e-3) std::printf("  bends by %g over %g\n", largest, loudest);
  AUD_CHECK(largest <= loudest + 1e-3);
  AUD_CHECK_NEAR(peak(out[0], 20000), 0.1 * std::pow(10.0, 18.0 / 20.0), 0.01);
  AUD_CHECK(peak(out[0], 6000, 9000) < 0.02f);
}

AUD_TEST(eq_switches_bands_and_types_without_a_click) {
  const Channels in(2, sine(110.0, 36000, 0.1f));
  const double loudest = 4.0 * largestBend(in[0]);  // 12 dB of gain
  struct Case {
    const char* id;
    float to;
    float back;
  };
  for (const Case& test : {Case{"on0", 0.0f, 1.0f}, Case{"type0", 0.0f, 2.0f},
                           Case{"type0", 5.0f, 3.0f}}) {
    Instance node(AUD_DSP_EFFECTS_EQ_TYPE_ID);
    setBand(node, 0, {kPeak, 150.0f, 12.0f, 1.0f});
    const Channels out =
        node.render(in, {}, false,
                    {paramEvent(node.type, test.id, test.to, 0, 12001),
                     paramEvent(node.type, test.id, test.back, 0, 24001)});
    const double largest = largestBend(out[0], 11000);
    if (largest > loudest + 1e-4) {
      std::printf("  %s to %g bends by %g over %g\n", test.id, test.to, largest,
                  loudest);
    }
    AUD_CHECK(largest <= loudest + 1e-4);
  }
}

AUD_TEST(eq_renders_all_bands_at_every_block_size) {
  const Channels in = {chord(24000, 0.05f), chord(24000, 0.05f, kRate, 0.9)};
  const auto fill = [](Instance& node) {
    for (int b = 0; b < AUD_EQ_NUM_BANDS; ++b) {
      setBand(node, b, {b % 6, 60.0f * static_cast<float>(1 << b), 6.0f, 1.0f});
    }
  };
  Instance whole(AUD_DSP_EFFECTS_EQ_TYPE_ID, kRate, 512);
  Instance odd(AUD_DSP_EFFECTS_EQ_TYPE_ID, kRate, 512);
  fill(whole);
  fill(odd);
  const Channels a = whole.render(in);
  const Channels b = odd.render(in, {1, 2, 17, 100, 255, 512});
  AUD_CHECK(allFinite(a));
  AUD_CHECK(largestDifference(a, b) <= 1e-6);
}

AUD_TEST(filters_forget_a_sample_that_is_no_number) {
  std::vector<float> broken = chord(4800, 0.25f);
  broken[1000] = std::nanf("");
  broken[2000] = INFINITY;
  const std::vector<float> whole = chord(4800, 0.25f);
  Instance eq(AUD_DSP_EFFECTS_EQ_TYPE_ID);
  for (int band = 0; band < AUD_EQ_NUM_BANDS; ++band) {
    setBand(eq, band, {band % 6, 1000.0f, 3.0f, 1.0f});
  }
  Instance utility(AUD_DSP_EFFECTS_UTILITY_TYPE_ID);
  utility.set("low_cut_on", 1.0f);
  utility.set("high_cut_on", 1.0f);
  Instance saturation(AUD_DSP_EFFECTS_SATURATION_TYPE_ID);
  for (Instance* node : {&eq, &utility, &saturation}) {
    node->renderSignal(broken);
    const Channels out = node->renderSignal(whole);
    AUD_CHECK(allFinite(out));
    AUD_CHECK(peak(out[0]) > 0.001f);
  }
}
