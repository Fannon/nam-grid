#pragma once
#include "SlotGraphicEQ.h"
#include "SlotDynamicEQ.h"
#include "dsp/PeakingEQ.h"

namespace eq_bandwidth_test
{
// Coherent tones and settled power measure the audio, rather than
// asserting coefficients or using the display response to predict itself.
template <class Processor>
inline double Measure(double rate, double hz, UtilityControls c, Processor& processor)
{
  processor.Reset(rate);
  std::array<double, 128> audio{};
  double inputPower = 0., outputPower = 0.;
  const int warmup = int(rate / 2), total = warmup + int(rate / 4);
  for (int position = 0; position < total;)
  {
    const int count = std::min(128, total - position);
    for (int i = 0; i < count; ++i) audio[i] = .2 * std::sin(2. * grid_fx::pi * hz * (position + i) / rate);
    processor.Process(audio.data(), nullptr, count, c);
    for (int i = 0; i < count; ++i) if (position + i >= warmup)
    {
      const double dry = .2 * std::sin(2. * grid_fx::pi * hz * (position + i) / rate);
      inputPower += dry * dry; outputPower += audio[i] * audio[i];
    }
    position += count;
  }
  return 10. * std::log10(outputPower / inputPower);
}

}

void TestEQBandwidth()
{
  using namespace eq_bandwidth_test;
  for (double rate : {44100., 48000., 96000., 192000.})
  {
    // Initial coefficients snap immediately on sample 0 after Reset without a 16-sample ramp.
    {
      SlotGraphicEQ init; init.Reset(rate);
      UtilityControls ic; ic.graphicEQ[6] = 15.;
      double x = 1.;
      init.Process(&x, nullptr, 1, ic);
      const double g = std::tan(grid_fx::pi * std::min(6400., .45 * rate) / rate);
      const auto coeff = grid_peaking::Coefficients::Make(g, 1. / graphic_eq::Q(0, 6), std::pow(10., 15. * .05));
      const double expected = 1. + coeff.mix * coeff.a2;
      assert(std::abs(x - expected) < 1.e-12);
    }
    for (int voicing = 0; voicing < 3; ++voicing)
      for (int band = 0; band < graphic_eq::kBands; ++band)
        for (double offset : {.7, 1., 1.4})
        {
          const double hz = 4. * std::round(graphic_eq::kCentres[voicing][band] * offset / 4.);
          if (hz >= .45 * rate) continue;
          UtilityControls c; c.graphicVoicing = voicing; c.graphicEQ[band] = 15.;
          SlotGraphicEQ fx;
          const double boost = Measure(rate, hz, c, fx);
          c.graphicEQ[band] = -15.;
          const double cut = Measure(rate, hz, c, fx);
          assert(std::abs(boost + cut) < .015); // equal cuts and boosts have reciprocal shapes
          std::array<double, graphic_eq::kBands + 2> settings{}; settings[band] = -15.;
          const double drawn = 20. * std::log10(graphic_eq::Magnitude(hz, voicing, settings, rate));
          assert(std::abs(cut - drawn) < .015); // including the high band near Nyquist
        }
    // Two neighbouring cuts produce one broad scoop, without a near-flat ridge
    // between deep band centres. The old fixed-denominator cuts miss this region.
    UtilityControls scoop; scoop.graphicEQ[2] = scoop.graphicEQ[3] = -15.;
    SlotGraphicEQ graphic;
    assert(Measure(rate, 568., scoop, graphic) < -14.5);

    for (double range : {6., 18.})
      for (double offset : {.61803398875, 1., 1.61803398875})
      {
        // At Q=1 the half-depth boundaries obey w - 1/w = +/-1,
        // at the same frequencies regardless of how much reduction is applied.
        const double hz = 4. * std::round(rate / grid_fx::pi *
          std::atan(offset * std::tan(grid_fx::pi * 800. / rate)) / 4.);
        UtilityControls c; c.dynamicEQ = {800., 1., -72., range, .2, 1000., 0., 100.};
        SlotDynamicEQ fx;
        const double cut = Measure(rate, hz, c, fx);
        assert(std::abs(cut + (offset == 1. ? range : range / 2.)) < .06);
        const auto response = grid_peaking::Response(hz, 800., 1., std::pow(10., -range * .05), rate);
        assert(std::abs(cut - 20. * std::log10(std::abs(response))) < .01);
      }
    for (double mix : {0., 25., 50., 100.})
    {
      UtilityControls c; c.dynamicEQ = {800., 1., -72., 18., .2, 1000., 0., mix};
      SlotDynamicEQ fx;
      const double cut = Measure(rate, 800., c, fx);
      assert(std::abs(cut + fx.Reduction()) < .01); // meter reports the actual blended centre attenuation
    }
    // Dynamic EQ Low shelf and High shelf audio responses match DynamicResponse across frequencies and Q.
    for (int shape : {1, 2})
      for (double hz : {80., 350., 1500., 6000.})
      {
        if (hz >= .4 * rate) continue;
        UtilityControls c; c.dynamicEQ = {1000., .9, -72., 12., .2, 1000., 0., 100.}; c.dynamicEQShape = shape;
        SlotDynamicEQ fx;
        const double measured = Measure(rate, hz, c, fx);
        const double expected = 20. * std::log10(std::abs(grid_peaking::DynamicResponse(hz, 1000., .9, std::pow(10., -12. * .05), rate, shape)));
        assert(std::abs(measured - expected) < .05);
      }
    // Same automation timestamps with whole vs one-sample processing. Extreme
    // voicing/gain/frequency/Q changes remain finite, stereo linked and bounded.
    SlotGraphicEQ whole, split; whole.Reset(rate); split.Reset(rate);
    SlotDynamicEQ dw, ds; dw.Reset(rate); ds.Reset(rate);
    std::array<double, 128> a{}, b{}, ar{}, br{};
    UtilityControls c;
    for (int block = 0; block < 160; ++block)
    {
      c.graphicVoicing = block / 5 % 3;
      for (int band = 0; band < graphic_eq::kBands; ++band) c.graphicEQ[band] = ((block / 7 + band) % 2 ? -15. : 15.);
      c.dynamicEQ = {block % 2 ? 20. : 20000., block % 2 ? .2 : 12., -60., 18., .2, 10., 0., 100.};
      c.dynamicEQShape = (block / 20) % 3;
      for (int i = 0; i < 128; ++i) { a[i] = b[i] = .001 * std::sin((block * 128 + i) * .11); ar[i] = br[i] = -a[i]; }
      whole.Process(a.data(), ar.data(), 128, c);
      for (int i = 0; i < 128; ++i) split.Process(b.data() + i, br.data() + i, 1, c);
      assert(a == b && ar == br);
      dw.Process(a.data(), ar.data(), 128, c);
      for (int i = 0; i < 128; ++i) ds.Process(b.data() + i, br.data() + i, 1, c);
      assert(a == b && ar == br);
      for (int i = 0; i < 128; ++i) assert(std::isfinite(a[i]) && a[i] == -ar[i] && std::abs(a[i]) < 1.);
    }
  }
  std::cout << "EQ bandwidth: reciprocal boosts/cuts, neighbouring scoops, deep dynamic cuts, digital response, mix metering and automation passed\n";
}
