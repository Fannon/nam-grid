#pragma once
#include <algorithm>
#include <array>
#include <cmath>

// Algorithm references: AudioDSPTools (MIT, Steven Atkinson) and LEAF's
// tCompressor (MIT, Jeff Snyder). Independent mono implementation; no LEAF runtime.
// See docs/module-implementation.md and ThirdPartyNotices.txt for provenance/notices.
enum class SlotEffect
{
  // Persistent IDs saved in projects and presets: append only. Never renumber,
  // reorder or reuse an ID; retire a module by leaving its ID unused.
  NAM = 0,
  NoiseGate = 1,
  SmoothComp = 2,
  PunchComp = 3,
  ToneEQ = 4,
  CutEQ = 5,
  CabinetIR = 6,
  ParametricEQ = 7,
  Boost = 8,
  SynthFilter = 9,
  AutoSwell = 10,
  DigitalDelay = 11,
  AnalogDelay = 12,
  TapeDelay = 13,
  RoomReverb = 14,
  PlateReverb = 15,
  CloudReverb = 16,
  Chorus = 17,
  Flanger = 18,
  Phaser = 19,
  Tremolo = 20,
  Vibrato = 21,
  Tape = 22,
  TubeBoost = 23,
  Utility = 24,
  SpringReverb = 25,
  Wah = 26,
  Rotary = 27,
  UniVibe = 28,
  Limiter = 29,
  Octaver = 30,
  Doubler = 31,
  ReverseDelay = 32,
  DualDelay = 33,
  Freeze = 34,
  Stutter = 35,
  Bitcrusher = 36,
  RingMod = 37,
  ShimmerReverb = 38,
  JunoChorus = 39,
  FrequencyShifter = 40,
  Distortion = 41,
  LoFiTape = 42,
  NoisePrint = 43,
  HallReverb = 44,
  MultiHeadDelay = 45,
  DiffusedDelay = 46,
  AirPlate = 47,
  AirHall = 48,
  GalacticSpace = 49,
  CosmicEcho = 50,
  OutboardChannel = 51,
  ConsoleColour = 52,
  ConsoleEQ = 53,
  ButterComp = 54,
  DigitalBlack = 55,
  PedalDrive = 56,
  PedalComp = 57,
  DynamicEQ = 58,
  TransientShaper = 59,
  HarmonicTremolo = 60,
  Multiband = 61,
  GraphicEQ = 62,
  Reserved63 = 63, // Retired unreleased monitor module; never reuse.
  PitchShift = 64,
  AIGate = 65,
  PedalDistortion = 66,
  SpaceTapeEcho = 67,
  BucketBrigade = 68,
  PitchDelay = 69,
  FeedbackFXDelay = 70,
  PatternDelay = 71,
  GranularDelay = 72,
  Granulator = 73,
  VolumePedal = 74,
  StereoModule = 75,
  OptoComp = 76,
  Last = OptoComp,
};
inline const char* SlotEffectName(SlotEffect effect)
{
  switch (effect)
  {
    case SlotEffect::DynamicEQ: return "Dynamic EQ";
    case SlotEffect::TransientShaper: return "Transient Shaper";
    case SlotEffect::HarmonicTremolo: return "Harmonic Tremolo";
    case SlotEffect::Multiband: return "Multiband Dynamics";
    case SlotEffect::GraphicEQ: return "Graphic EQ";
    case SlotEffect::PitchShift: return "Pitch Shift";
    case SlotEffect::NAM: return "NAM";
    case SlotEffect::NoiseGate: return "Noise Gate";
    case SlotEffect::SmoothComp: return "Smooth Compressor";
    case SlotEffect::PunchComp: return "Punch Compressor";
    case SlotEffect::ToneEQ: return "Guitar EQ";
    case SlotEffect::CutEQ: return "Cut EQ";
    case SlotEffect::CabinetIR: return "Cabinet IR";
    case SlotEffect::ParametricEQ: return "Parametric EQ";
    case SlotEffect::Boost: return "Boost";
    case SlotEffect::SynthFilter: return "Filter";
    case SlotEffect::AutoSwell: return "Auto Swell";
    case SlotEffect::SpaceTapeEcho: return "Space Tape Echo";
    case SlotEffect::BucketBrigade: return "Bucket Brigade";
    case SlotEffect::PitchDelay: return "Pitch Delay";
    case SlotEffect::FeedbackFXDelay: return "Feedback FX Delay";
    case SlotEffect::PatternDelay: return "Pattern Delay";
    case SlotEffect::GranularDelay: return "Granular Delay";
    case SlotEffect::Granulator: return "Granulator";
    case SlotEffect::VolumePedal: return "Volume Pedal";
    case SlotEffect::DigitalDelay: return "Digital Delay";
    case SlotEffect::AnalogDelay: return "Analog Echo";
    case SlotEffect::TapeDelay: return "Tape Echo";
    case SlotEffect::RoomReverb: return "Room";
    case SlotEffect::PlateReverb: return "Dense Plate";
    case SlotEffect::CloudReverb: return "Cloud";
    case SlotEffect::HallReverb: return "Hall";
    case SlotEffect::MultiHeadDelay: return "Multi-head Tape";
    case SlotEffect::DiffusedDelay: return "Diffused Delay";
    case SlotEffect::AirPlate: return "Airwindows Plate";
    case SlotEffect::AirHall: return "Airwindows Guitar Hall";
    case SlotEffect::GalacticSpace: return "Galactic Space";
    case SlotEffect::CosmicEcho: return "Cosmic Echo";
    case SlotEffect::OutboardChannel: return "Outboard Channel";
    case SlotEffect::ConsoleColour: return "Console Colour";
    case SlotEffect::ConsoleEQ: return "Console EQ";
    case SlotEffect::ButterComp: return "Butter Comp";
    case SlotEffect::DigitalBlack: return "Digital Black Gate";
    case SlotEffect::Chorus: return "Chorus";
    case SlotEffect::Flanger: return "Flanger";
    case SlotEffect::Phaser: return "Phaser";
    case SlotEffect::Tremolo: return "Auto Tremolo";
    case SlotEffect::Vibrato: return "Vibrato";
    case SlotEffect::Tape: return "Airwindows Tape";
    case SlotEffect::TubeBoost: return "Tube Boost";
    case SlotEffect::StereoModule: return "Stereo Module";
    case SlotEffect::OptoComp: return "Opto Compressor";
    case SlotEffect::Utility: return "Utility";
    case SlotEffect::SpringReverb: return "Spring Reverb";
    case SlotEffect::Wah: return "Wah";
    case SlotEffect::Rotary: return "Rotary";
    case SlotEffect::UniVibe: return "Uni-Vibe";
    case SlotEffect::Limiter: return "Peak Limiter";
    case SlotEffect::Octaver: return "Mono Octaver";
    case SlotEffect::Doubler: return "Stereo Doubler";
    case SlotEffect::ReverseDelay: return "Reverse Delay";
    case SlotEffect::DualDelay: return "Dual Delay";
    case SlotEffect::Freeze: return "Freeze / Hold";
    case SlotEffect::Stutter: return "Stutter";
    case SlotEffect::Bitcrusher: return "Bitcrusher";
    case SlotEffect::RingMod: return "Ring Modulator";
    case SlotEffect::ShimmerReverb: return "Shimmer";
    case SlotEffect::JunoChorus: return "Juno Chorus";
    case SlotEffect::FrequencyShifter: return "Frequency Shifter";
    case SlotEffect::Distortion: return "Distortion";
    case SlotEffect::PedalDrive: return "Pedal Drive";
    case SlotEffect::PedalDistortion: return "Pedal Distortion";
    case SlotEffect::PedalComp: return "Pedal Comp";
    case SlotEffect::LoFiTape: return "LoFi Tape Machine";
    case SlotEffect::NoisePrint: return "Noise Gate (Smart)";
    case SlotEffect::AIGate: return "Noise Gate (AI)";
    case SlotEffect::Reserved63: break;
  }
  return "Unknown";
}
inline const char* SlotEffectDisplayName(SlotEffect effect)
{
  // SlotEffectName also keys released preset directories and compatibility fixtures.
  if (effect == SlotEffect::DigitalBlack) return "Dark Gate";
  if (effect == SlotEffect::Tape) return "Tape";
  if (effect == SlotEffect::AirPlate) return "Pedal Plate";
  if (effect == SlotEffect::AirHall) return "Guitar Hall";
  if (effect == SlotEffect::GalacticSpace) return "Space Reverb";
  return effect == SlotEffect::ShimmerReverb ? "Shimmer Reverb" : SlotEffectName(effect);
}
inline bool IsValidSlotEffect(SlotEffect effect)
{ return effect >= SlotEffect::NAM && effect <= SlotEffect::Last && effect != SlotEffect::Reserved63; }
struct DynamicsControls
{
  double gateThreshold = -55., gateRelease = 120., gateRange = 60.;
  double compThreshold = -18., compRelease = 120., compMakeup = 0.;
  double compAttack = 8., compMix = 100., punchAttack = 25.;
  double gateAttack = 0;
  double gateHold = 0;
  double gateHysteresis = 3;
  double smoothRatio = 2.5;
  double punchRatio = 4;
  double optoRatio = 3.;
  double detectorCut = 0;
  int gateMode = 0; // Natural = 0, Tight = 1
};

class SlotDynamics
{
public:
  void Reset(double rate)
  {
    mRate = std::max(1., rate);
    mSmooth = Coefficient(5.);
    mCompRmsRelease = Coefficient(15.);
    mCompPeakDecay = Coefficient(25.);
    mCompPeakHold = .004 * mRate;
    mPunchSlowCoeff = Coefficient(200.);
    mGatePeakDecay = Coefficient(15.);
    mGatePeakHold = .003 * mRate;
    mGateLpfCoeff = std::exp(-6.283185307179586 * std::min(5000., .45 * mRate) / mRate);
    mGateHpfCoeffs.SetHighPass(100., mRate);
    for (auto& s : mCompHpf) s = {};
    for (auto& s : mGateHpf) s = {};
    mGateLowL = mGateLowR = 0.;
    mPower = mPeak = mPeakHold = mReduction = mFast = mSlow = mHold = 0.;
    mPeakDB = -240.;
    mMinimumMonitorGain = 1.;
    mMakeupDB = 0.; mMakeupGain = 1.;
    mGateReductionDB = 0.; mGateGain = 1.; mGateLinear = 1.;
    mLastGateTarget = mLastGateAmount = -1.; mGateTargetLinear = 1.;
    mCompReductionDB = 0.; mCompReductionGain = 1.;
    mLastReleaseMs = mLastOpenMs = mLastDetectorCut = -1.;
    mLastReleaseOpto = false;
    mClose = mFastClose = mSlowCoeff = mOpenCoeff = 0.;
    mGateAttackStep = mGateReleaseStepDB = 0.;
    mOpen = false;
    mFirst = true;
  }
  // Positive gain reduction in dB; quadratic soft knee joins both straight lines.
  static double CompressionDB(double level, double threshold, double ratio, double knee)
  {
    const double over = level - threshold, slope = 1. - 1. / ratio;
    if (over <= -knee * .5)
      return 0.;
    if (over >= knee * .5)
      return slope * over;
    const double x = over + knee * .5;
    return slope * x * x / (2. * knee);
  }
  // Settled steady-sine gain reduction for a given input peak dBFS (used by the transfer display).
  static double SteadyToneReductionDB(SlotEffect effect, double peakDB, double threshold, double ratio)
  {
    const bool punch = effect == SlotEffect::PunchComp;
    const bool opto = effect == SlotEffect::OptoComp;
    // SmoothComp and OptoComp track true RMS (-3.01 dB below a sine's peak); PunchComp tracks peak.
    const double detected = punch ? peakDB : peakDB - 3.010299956639812;
    return CompressionDB(detected, threshold, ratio, punch ? 3. : opto ? 12. : 9.);
  }
  void Process(double* samples, int frames, SlotEffect effect, const DynamicsControls& controls,
               double* beforeMakeup = nullptr, double* right = nullptr, double* rightBeforeMakeup = nullptr)
  {
    mMinimumMonitorGain = 1.;
    const bool gate = effect == SlotEffect::NoiseGate;
    const bool tight = controls.gateMode == 1;
    const bool punch = effect == SlotEffect::PunchComp;
    const bool opto = effect == SlotEffect::OptoComp;
    const double threshold =
      std::clamp(gate ? controls.gateThreshold : controls.compThreshold, gate ? -90. : -48., gate ? -10. : 0.);
    const double amount = std::clamp(gate ? controls.gateRange : controls.compMakeup, 0., gate ? 80. : 18.);
    const double release =
      std::clamp(gate ? controls.gateRelease : controls.compRelease, gate ? 20. : 40., gate ? 500. : 600.);
    if (release != mLastReleaseMs || opto != mLastReleaseOpto)
    {
      mLastReleaseMs = release;
      mLastReleaseOpto = opto;
      mClose = Coefficient(release);
      mFastClose = Coefficient(.55 * release);
      // Opto memory recovers far slower than SmoothComp's, giving the long
      // program-dependent release tail after loud passages.
      mSlowCoeff = Coefficient(opto ? std::clamp(6. * release, 300., 2500.) : std::clamp(2.5 * release, 180., 650.));
      mGateReleaseStepDB = 60. / std::max(1., release * .001 * mRate);
    }
    const double close = mClose;
    const double attack = std::clamp(punch ? controls.punchAttack : controls.compAttack, .5, 50.);
    const double mix = std::clamp(controls.compMix * .01, 0., 1.);
    // The optical cell attacks deliberately slowly (program-dependent sensing):
    // the dial still spans musical values but is scaled well above SmoothComp.
    const double openMs = gate ? (controls.gateAttack > 0. ? controls.gateAttack : tight ? .3 : 1.5)
                               : opto ? std::clamp(5. + attack * 2.3, 5., 120.) : attack;
    if (openMs != mLastOpenMs)
    {
      mLastOpenMs = openMs;
      mOpenCoeff = Coefficient(openMs);
      mGateAttackStep = 1. / std::max(1., openMs * .001 * mRate);
    }
    const double open = mOpenCoeff;
    // Keep fast peak catching through 1 ms, then ease in the pick accent.
    const double pickAccent = (1. - open) * .35 * std::clamp((attack - 1.) / 5., 0., 1.);
    const double hold = mRate * (controls.gateHold > 0. ? controls.gateHold * .001 : tight ? .015 : .04);
    const double detectorCut = std::clamp(controls.detectorCut, 0., 500.);
    if (detectorCut != mLastDetectorCut)
    {
      if (mLastDetectorCut <= 0. && detectorCut > 0.)
        for (auto& s : mCompHpf) s = {};
      mLastDetectorCut = detectorCut;
      if (detectorCut > 0.)
        mCompHpfCoeffs.SetHighPass(detectorCut, mRate);
    }
    const double ratio = std::clamp(punch ? controls.punchRatio : opto ? controls.optoRatio : controls.smoothRatio, 1., 20.);
    const double knee = punch ? 3. : opto ? 12. : 9.;
    if (mFirst)
    {
      mRatio = ratio; mHysteresis = std::clamp(controls.gateHysteresis, 0., 12.);
      mThreshold = threshold;
      mAmount = amount;
      mReduction = mFast = mSlow = gate ? amount : 0.;
      mGateLinear = gate ? (amount >= 79.9 ? 0. : std::pow(10., -amount * .05)) : 1.;
      mMix = mix;
      mFirst = false;
    }
    for (int i = 0; i < frames; ++i)
    {
      mThreshold = Smooth(mThreshold, threshold, mSmooth);
      mAmount = Smooth(mAmount, amount, mSmooth);
      mRatio = Smooth(mRatio, ratio, mSmooth);
      mHysteresis = Smooth(mHysteresis, std::clamp(controls.gateHysteresis, 0., 12.), mSmooth);
      double level = -240.;
      if (gate)
      {
        const double hpL = mGateHpf[0].Tick(samples[i], mGateHpfCoeffs);
        mGateLowL = Smooth(mGateLowL, hpL, mGateLpfCoeff);
        double magnitude = std::abs(mGateLowL);
        if (right)
        {
          const double hpR = mGateHpf[1].Tick(right[i], mGateHpfCoeffs);
          mGateLowR = Smooth(mGateLowR, hpR, mGateLpfCoeff);
          magnitude = std::max(magnitude, std::abs(mGateLowR));
        }
        level = PeakLevel(magnitude, mGatePeakHold, mGatePeakDecay);
      }
      else
      {
        const double detL = detectorCut > 0. ? mCompHpf[0].Tick(samples[i], mCompHpfCoeffs) : samples[i];
        const double detR = right ? (detectorCut > 0. ? mCompHpf[1].Tick(right[i], mCompHpfCoeffs) : right[i]) : detL;
        if (punch)
        {
          const double magnitude = right ? std::max(std::abs(detL), std::abs(detR)) : std::abs(detL);
          level = PeakLevel(magnitude, mCompPeakHold, mCompPeakDecay);
        }
        else
        {
          const double power = right ? std::max(detL * detL, detR * detR) : detL * detL;
          mPower = Smooth(mPower, power, mCompRmsRelease);
          level = mPower <= 1.e-24 ? -240. : 10. * std::log10(mPower);
        }
      }
      double target;
      if (gate)
      {
        if (level >= mThreshold)
        {
          mOpen = true;
          mHold = hold;
        }
        else if (level < mThreshold - mHysteresis)
        {
          mHold = std::max(0., mHold - 1.);
          if (mHold == 0.)
            mOpen = false;
        }
        // Natural expands gradually (2:1); Tight closes to the selected depth.
        target = mOpen ? 0. : tight ? mAmount : std::min(mAmount, std::max(0., mThreshold - level));
      }
      else
        target = CompressionDB(level, mThreshold, mRatio, knee);
      if (gate)
      {
        if (target != mLastGateTarget || mAmount != mLastGateAmount)
        {
          mLastGateTarget = target;
          mLastGateAmount = mAmount;
          mGateTargetLinear = (target >= 79.9 && mAmount >= 79.9) ? 0. : std::pow(10., -target * .05);
        }
        if (mGateTargetLinear > mGateLinear)
        {
          mGateLinear = std::min(mGateTargetLinear, mGateLinear + mGateAttackStep);
          mReduction = mGateLinear >= 1. ? 0. : (mGateLinear <= 1.e-4 ? 80. : -20. * std::log10(mGateLinear));
        }
        else if (mGateTargetLinear < mGateLinear)
        {
          mReduction = std::min(target, mReduction + mGateReleaseStepDB);
          if (mReduction >= 79.9 && mAmount >= 79.9)
            mGateLinear = 0.;
          else
          {
            if (mReduction != mGateReductionDB)
            {
              mGateReductionDB = mReduction;
              mGateGain = std::pow(10., -mReduction * .05);
            }
            mGateLinear = mGateGain;
          }
        }
      }
      else if (punch)
      {
        mSlow = Smooth(mSlow, target, mPunchSlowCoeff);
        double coeff = open;
        if (target <= mFast)
        {
          const double crest = std::clamp((mFast - mSlow) / std::max(1., mFast), 0., 1.);
          coeff = close + crest * (mFastClose - close);
        }
        else
        {
          // A fresh pick opens a large gap between requested and actual
          // reduction. Ease into the attack, then catch the body at the
          // selected speed. Small changes and the steady curve stay intact.
          const double onset = std::min(1., (target - mFast) / 12.);
          coeff += pickAccent * onset;
        }
        mFast = Smooth(mFast, target, coeff);
        mReduction = mFast;
      }
      else if (opto)
      {
        // Dual-release optical memory: a fast envelope recovers promptly while a
        // slow one remembers loud program material for seconds. Both converge
        // to the same target in steady state, so the blend stays calibrated.
        mFast = Smooth(mFast, target, target > mFast ? open : mFastClose);
        mSlow = Smooth(mSlow, target, mSlowCoeff);
        // The faster envelope leads the attack; the slow memory takes over
        // the release, so loud passages let go in two audible stages.
        mReduction = std::max(mFast, mSlow);
      }
      else
      {
        mFast = Smooth(mFast, target, target > mFast ? open : close);
        // The optical memory builds under held chords. It stays below the
        // main envelope until release, leaving short picks free to recover.
        mSlow = Smooth(mSlow, .56 * target, mSlowCoeff);
        const double width = std::min(.5, std::min(mSlow, mFast));
        const double overlap = std::max(0., width - std::abs(mFast - mSlow));
        mReduction = std::max(mFast, mSlow) + (width > 0. ? .25 * overlap * overlap / width : 0.);
      }
      mMix = Smooth(mMix, mix, mSmooth);
      double gain, reduced;
      if (gate)
        reduced = gain = mGateLinear;
      else
      {
        constexpr double dbToNatural = 0.1151292546497022842; // ln(10) / 20
        // Cache the smoothed makeup, not the target: its existing 5 ms dB ramp
        // must keep following automation sample by sample. Settled makeup needs
        // no conversion, and audio/metering share one reduction exponential.
        if (mAmount != mMakeupDB)
        {
          mMakeupDB = mAmount;
          mMakeupGain = std::exp(mMakeupDB * dbToNatural);
        }
        double reductionGain;
        if (mReduction == 0.)
          reductionGain = 1.;
        else
        {
          if (mReduction != mCompReductionDB)
          {
            mCompReductionDB = mReduction;
            mCompReductionGain = std::exp(-mReduction * dbToNatural);
          }
          reductionGain = mCompReductionGain;
        }
        gain = mMakeupGain * reductionGain;
        reduced = 1. + mMix * (reductionGain - 1.);
      }
      mMinimumMonitorGain = std::min(mMinimumMonitorGain,reduced);
      const double applied = gate ? gain : 1. + mMix * (gain - 1.);
      if (beforeMakeup) beforeMakeup[i] = samples[i] * reduced;
      samples[i] *= applied;
      if (right)
      {
        if (rightBeforeMakeup) rightBeforeMakeup[i] = right[i] * reduced;
        right[i] *= applied;
      }
    }
  }
  double PeakReduction() const { return -20.*std::log10(std::max(1.e-12,mMinimumMonitorGain)); }

private:
  // Gate and Punch hold the detector peak for several milliseconds.
  // Keep the exact dB value until that peak changes, even across blocks.
  double PeakLevel(double magnitude, double hold, double decay)
  {
    const double previous = mPeak;
    if (magnitude >= mPeak) { mPeak = magnitude; mPeakHold = hold; }
    else if (mPeakHold > 0.) mPeakHold = std::max(0., mPeakHold - 1.);
    else mPeak = Smooth(mPeak, magnitude, decay);
    if (mPeak != previous)
      mPeakDB = mPeak <= 1.e-12 ? -240. : 20. * std::log10(mPeak);
    return mPeakDB;
  }
  // Second-order TPT Butterworth high-pass for sidechain filtering.
  struct HpfCoeffs
  {
    double a1 = 1., a2 = 0., a3 = 0.;
    void SetHighPass(double hz, double rate)
    {
      constexpr double kSqrt2 = 1.4142135623730950488;
      const double g = std::tan(3.14159265358979323846 * std::min(hz, .45 * rate) / rate);
      a1 = 1. / (1. + g * (g + kSqrt2));
      a2 = g * a1;
      a3 = g * a2;
    }
  };
  struct HpfState
  {
    double s1 = 0., s2 = 0.;
    double Tick(double input, const HpfCoeffs& c)
    {
      constexpr double kSqrt2 = 1.4142135623730950488;
      const double v3 = input - s2;
      const double v1 = c.a1 * s1 + c.a2 * v3;
      const double v2 = s2 + c.a2 * s1 + c.a3 * v3;
      s1 = Smooth(2. * v1 - s1, 0., 1.);
      s2 = Smooth(2. * v2 - s2, 0., 1.);
      return input - kSqrt2 * v1 - v2;
    }
  };
  double Coefficient(double ms) const { return std::exp(-1. / (.001 * ms * mRate)); }
  static double Smooth(double value, double target, double coefficient)
  {
    const double result = target + coefficient * (value - target);
    return std::abs(result) < 1.e-30 ? 0. : result;
  }
  HpfCoeffs mCompHpfCoeffs{}, mGateHpfCoeffs{};
  std::array<HpfState, 2> mCompHpf{}, mGateHpf{};
  double mRate = 48000., mSmooth = 0., mPeakDB = -240., mPower = 0., mPeak = 0., mPeakHold = 0.;
  double mReduction = 0., mFast = 0., mSlow = 0., mHold = 0.;
  double mThreshold = 0., mAmount = 0., mMix = 1.;
  double mGateLowL = 0., mGateLowR = 0., mRatio = 2.5, mHysteresis = 3.;
  double mMinimumMonitorGain = 1.;
  double mMakeupDB = 0., mMakeupGain = 1.;
  double mCompRmsRelease = 0., mCompPeakDecay = 0., mCompPeakHold = 0., mPunchSlowCoeff = 0.;
  double mGatePeakDecay = 0., mGatePeakHold = 0., mGateLpfCoeff = 0.;
  double mLastReleaseMs = -1., mLastOpenMs = -1., mLastDetectorCut = -1.;
  bool mLastReleaseOpto = false;
  double mClose = 0., mFastClose = 0., mSlowCoeff = 0., mOpenCoeff = 0.;
  double mGateAttackStep = 0., mGateReleaseStepDB = 0.;
  double mGateReductionDB = 0., mGateGain = 1., mGateLinear = 1.;
  double mLastGateTarget = -1., mLastGateAmount = -1., mGateTargetLinear = 1.;
  double mCompReductionDB = 0., mCompReductionGain = 1.;
  bool mOpen = false, mFirst = true;
};
