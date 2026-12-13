#pragma once
#include "SlotTimeEffects.h"
#include "SlotCreativeDelays.h"
#include "SpaceTapeTransport.h"
#include <cassert>
#include <cmath>
#include <limits>
#include <utility>
#include <vector>

inline void TestTapeEchoTransport()
{
  {
    grid_fx::TapeReadHead head;
    const double invalid = std::numeric_limits<double>::quiet_NaN();
    assert(head.Tick(-5.) == 1.);
    assert(head.Tick(4800.) == 1.875);
    assert(head.Tick(invalid) == 1.875);
    assert(head.Tick(std::numeric_limits<double>::infinity()) == 1.875);
    assert(head.Tick(4800.) == 2.75);
    head.Reset();
    assert(head.Tick(invalid) == 1.);
    assert(head.Tick(4800.) == 4800.);
  }

  // On both wet channels a quadrature input measures signed playback speed.
  // Read a tone already in the loop so silence or an output fade cannot pass.
  for (double rate : {48000., 96000.})
    for (const auto& [from, to] : {std::pair{200., 900.}, std::pair{900., 200.}})
      for (bool multiHead : {false, true})
        for (double motion : {0., 100.})
        {
          const double phaseStep = 2. * grid_fx::pi * 137. / rate;
          const int change = static_cast<int>(1.1 * rate);
          const int frames = change + static_cast<int>(1.2 * rate);
          std::vector<double> left(frames), right(frames);
          for (int i = 0; i < frames; ++i)
          {
            left[i] = .1 * std::sin(i * phaseStep);
            right[i] = .1 * std::cos(i * phaseStep);
          }
          UtilityControls c;
          c.delay = {from, 0., 12000., 0., 100.};
          c.delayMotion = .7 * motion;
          c.tapeHeads = 0; // Single, last head only.
          if (multiHead)
          {
            SlotMultiHeadDelay delay;
            delay.Reset(rate);
            delay.Process(left.data(), right.data(), change, c);
            c.delay[0] = to;
            c.delayMotion = motion;
            delay.Process(left.data() + change, right.data() + change, frames - change, c);
          }
          else
          {
            SlotDelay delay, rightDelay;
            delay.Reset(rate);
            rightDelay.Reset(rate);
            delay.Process(left.data(), change, SlotEffect::TapeDelay, c, &rightDelay, right.data());
            c.delay[0] = to;
            c.delayMotion = motion;
            delay.Process(left.data() + change, frames - change, SlotEffect::TapeDelay, c,
                          &rightDelay, right.data() + change);
          }
          const int steadyFrames = static_cast<int>(.05 * rate);
          double steadySpeed = 0.;
          for (int i = change; i < frames; ++i)
          {
            const double dot = left[i] * left[i-1] + right[i] * right[i-1];
            const double turn = left[i] * right[i-1] - right[i] * left[i-1];
            const double speed = std::atan2(turn, dot) / phaseStep;
            assert(dot > .004 && speed > .09 && speed < 2.1);
            // Keep the Doppler bend and arrive at the new Time with normal speed.
            if (i == change + 128)
              assert(to > from ? speed < .2 : speed > 1.8);
            if (i >= frames - steadyFrames)
              steadySpeed += speed;
          }
          if (motion == 0.) assert(std::abs(steadySpeed / steadyFrames - 1.) < .001);
        }

  // Space Tape already models the motor. The final delay trajectory still has
  // to bound the combined motor and modulation, including the 8 s sync range.
  expanded_delay::TapeTransport transport;
  for (double rate : {48000., 96000.})
    for (const auto& [from, to] : {std::pair{5., 8000.}, std::pair{8000., 5.}})
    {
      transport.Reset(rate);
      transport.Tick(from, 0.);
      assert(transport.Tap() == from * .001 * rate); // Reuse across positions and sample rates.
      for (int i = 0; i < 2048; ++i)
      {
        const double previous = transport.Tap();
        transport.Tick(to, 1.);
        const double speed = 1. + previous - transport.Tap();
        assert(speed >= .124 && speed <= 2.001);
        assert(to > from ? speed < .2 : speed > 1.8);
      }
    }
}
