#pragma once
#include "ReverbPrimitives.h"
#include "../../EffectModes.h"
#include <memory>

// C++ adaptation of David Braun's MIT re.valhallaSupermassive reconstruction,
// faustlibraries fadc1f7da4a903de25554e538c7a454a2f130299, reverbs.lib.
// Design references: Sean Costello / Valhalla DSP. This is not Valhalla's DSP.
// Original modes: Gemini, Sagittarius, Virgo, Centaurus, Great Annihilator, Lyra.
// Aurora Hall is an original NAM Grid eight-loop diffused FDN; see COSMIC.md.
// See COSMIC.md and LICENSE.txt for attribution and adaptation differences.
namespace grid_cosmic
{
inline double Ratio(double warp)
{ warp = std::clamp(warp, 0., 1.); return 1. - warp*warp*warp/std::sqrt(8.); }
using Style = effect_modes::CosmicStyle;
// Original reflection spaces. The timing ratios are fractions of Time. The first
// stereo pair carries the wall reflections, three stereo allpasses spread the
// excitation, and the remaining eight lines form the late field. See COSMIC.md.
struct ReflectionSpace
{
  double wallTime, diffuserScale, tankScale;
  double earlyLevel, diffusedLevel, diffusionFloor;
  double decayScale; // Multiplies decay time at a given Feedback.
  double nearSend = 0.; // Portion of the far-wall send moved to the near wall.
};
inline constexpr ReflectionSpace reflectionSpaces[]{
  {.14, .55, .46, .32, .43, .46, 1.}, // Velvet Chamber
  {.32, .62, .42, .27, .52, .45, 2.45, .52}, // Solstice Hall
  {.55, 1.6, .75, .22, .16, .45, 2.}  // Mooncourt
};
inline bool IsReflectionSpace(int style)
{
  return style >= static_cast<int>(Style::VelvetChamber) && style <= static_cast<int>(Style::Mooncourt);
}
inline const ReflectionSpace& SpaceVoicing(int style)
{
  return reflectionSpaces[style-static_cast<int>(Style::VelvetChamber)];
}
// Time sets a reflection space's size. Walls and decay follow the square root of
// Time; diffusers and tail lines grow more slowly, so long settings keep a dense
// tail instead of separating into echoes. Both scales equal Time at 100 ms.
inline double SpaceWallMs(double milliseconds) { return 100.*std::sqrt(std::max(milliseconds, 1.)*.01); }
inline double SpaceLineMs(double milliseconds) { return 100.*std::pow(std::max(milliseconds, 1.)*.01, .35); }
inline bool IsFourLine(int style) { return style == static_cast<int>(Style::Virgo) || style == static_cast<int>(Style::Lyra); }
inline int LineCount(int style) { return IsFourLine(style) ? 4 : 16; }
inline int Exponent(int style, int line) { return IsFourLine(style) ? 4*line : line; }
inline double BaseSamples(double milliseconds, double warp, int style, int line, double rate)
{
  if (IsReflectionSpace(style))
  {
    const auto& space = SpaceVoicing(style);
    constexpr double diffusers[]{.031, .043, .067, .079, .113, .127};
    constexpr double loops[]{.37, .43, .51, .59, .67, .73, .83, .97};
    const double w = std::clamp(warp, 0., 1.);
    double ratio, scale = SpaceLineMs(milliseconds);
    if (line < 2) { ratio = space.wallTime * (1. + line*(.07+.21*w)); scale = SpaceWallMs(milliseconds); }
    else if (line < 8) ratio = space.diffuserScale * diffusers[line-2];
    else ratio = space.tankScale * (.35*(1.-w) + (.65+.35*w)*loops[line-8]);
    return (.001*scale*ratio + .0007)*rate;
  }
  if (style == static_cast<int>(Style::AuroraHall))
  {
    // A little unequal spacing remains at Warp 0, allowing Density to work
    // without first spreading identical delays. Seconds scale with host rate.
    constexpr double spacing[]{0., .101, .213, .327, .443, .557, .669, .781};
    constexpr double diffuser[]{.019, .029, .037, .043, .053, .061, .071, .083};
    const double ratio = line < 8 ? 1.-(.15+.85*std::clamp(warp,0.,1.))*spacing[line] : diffuser[line-8];
    return milliseconds*.001*rate*ratio + 33.*rate/48000.;
  }
  if (style == static_cast<int>(Style::PhotonPlate))
  {
    constexpr double input[]{.021,.031,.047,.061,.071,.089,.107,.127};
    constexpr double left[]{.17,.79,.27,1.}, right[]{.23,.89,.31,.93};
    const double w=std::clamp(warp,0.,1.);
    const double ratio=line<8 ? input[line]*(1.-.3*w*(line/2)/3.)
      : line<12 ? left[line-8] : left[line-12]+w*(right[line-12]-left[line-12]);
    return milliseconds*.001*rate*ratio + 33.*rate/48000.;
  }
  if (style >= static_cast<int>(Style::Pulsar))
  {
    const double w=std::clamp(warp,0.,1.);
    double ratio=1.;
    if (style == static_cast<int>(Style::Pulsar))
    {
      constexpr double ap[]{.007,.009,.011,.013,.015,.017,.019,.021};
      ratio=line<8 ? .25*(1.-.6*w*(line/2)/3.) : ap[line-8];
    }
    else
    {
      constexpr double spread[]{0.,.101,.213,.327,.443,.557,.669,.781};
      constexpr double early[]{.245,.213,.187,.163,.139,.117,.097,.079};
      ratio=line<8 ? 1.-(.2+.8*w)*spread[line] : early[line-8];
    }
    return milliseconds*.001*rate*ratio + 33.*rate/48000.;
  }
  return milliseconds*.001*rate*std::pow(Ratio(warp), Exponent(style, line)) + 33. + (style == static_cast<int>(Style::GreatAnnihilator) && line%4 == 0 ? 32. : 0.);
}

// Moving first-order Thiran read, preserving loop magnitude. The filled count
// allows O(1) logical clearing with no audio-thread allocation or large memset.
class Line
{
public:
  void Reset(double rate)
  {
    mCapacity=static_cast<size_t>(std::ceil(8.05*rate))+64;
    // Value-initialize on reset to pre-fault pages off the audio thread; Clear() stays O(1).
    mData = std::make_unique<float[]>(mCapacity); Clear();
    mMaximum = static_cast<double>(mCapacity-3);
  }
  // Passive output-only observation. It does not update the moving Thiran
  // state, so adding plate taps cannot change the recirculating signal.
  double ReadTap(double delay) const
  {
    delay = !(delay >= 1.) ? 1. : (delay > mMaximum ? mMaximum : delay);
    const auto whole=static_cast<size_t>(delay); const double fraction=delay-whole;
    const auto tap=[&](size_t offset) {
      if(offset>mFilled) return 0.;
      return static_cast<double>(mData[mIndex>=offset ? mIndex-offset : mCapacity-(offset-mIndex)]);
    };
    return tap(whole)+fraction*(tap(whole+1)-tap(whole));
  }
  void Clear() { mIndex = mFilled = 0; mPrevious = 0.; }
  double Tick(double input, double delay)
  {
    // NaN-safe clamp and signed/value forms are cheaper on MSVC x64 than reference-returning std::clamp.
    delay = !(delay >= 2.) ? 2. : (delay > mMaximum ? mMaximum : delay);
    const auto integer = static_cast<int64_t>(delay-.49999);
    const auto whole = static_cast<size_t>(integer);
    const double fraction = delay-static_cast<double>(integer), a = (1.-fraction)/(1.+fraction);
    const auto tap = [&](size_t offset) {
      if (offset > mFilled) return 0.;
      return static_cast<double>(mData[mIndex >= offset ? mIndex-offset : mCapacity-(offset-mIndex)]);
    };
    const double out = grid_fx::Flush(a*tap(whole)+tap(whole+1)-a*mPrevious);
    mData[mIndex] = static_cast<float>(grid_fx::Flush(input));
    if (++mIndex == mCapacity) mIndex = 0;
    mFilled = std::min(mFilled+1, mCapacity); mPrevious = out;
    return out;
  }
private:
  std::unique_ptr<float[]> mData;
  size_t mIndex = 0, mFilled = 0, mCapacity = 0;
  double mPrevious = 0., mMaximum = 0.;
};

class Core
{
public:
  using Stereo = grid_reverb::Stereo;
  using Quad = std::array<double,4>;
  void Reset(double rate)
  {
    mRate = rate;
    for (auto& line : mLines) line.Reset(rate);
    mLfoB = std::tan(grid_fx::pi*.25/rate); mLfoA = (mLfoB-1.)/(mLfoB+1.); mLfoB /= 1.+mLfoB;
    mPhaseStep = static_cast<uint32_t>(.3*1073741824./rate+.5);
    mHighPass = std::exp(-2.*grid_fx::pi*80./rate);
    mInputHP = std::exp(-2.*grid_fx::pi*60./rate);
    mLoopDC = std::exp(-2.*grid_fx::pi*20./rate);
    Clear();
  }
  void Clear()
  {
    for (auto& line : mLines) line.Clear();
    mFeedback = {}; mAPOutput = {}; mAPInput = {}; mDryPrevious = {};
    mFilterInput = {}; mFilterHigh = {}; mFilterLow = {};
    mInputHPIn = {}; mInputHPOut = {}; mLoopDCIn = {}; mLoopDCOut = {};
    mLfoPrevious = {}; mLfoValue = {}; mPhase = 0;
    mFinishDelay = {}; mFinishIndex = 0;
    mConfigured = false;
  }
  // `live` scales feedback and plate diffusion while a bypassed slot starts draining.
  void Configure(const std::array<double, 7>& values, int style, bool draining, double live = 1.)
  {
    style = std::clamp(style, 0, effect_modes::cosmicCount-1);
    if (mConfigured && style == mLastStyle && draining == mLastDraining && live == mLastLive && values == mLastValues)
      return;
    const bool styleChanged = !mConfigured || style != mLastStyle;
    mStyle = style;
    const double feedback = draining ? 0. : live == 1. ? values[2]*.01 : values[2]*.01*live;
    mGain = std::min(.9995, std::sqrt(feedback));
    mInjection = std::sqrt(std::min(1., .2/std::max(.000001, mGain)));
    mGlobalGain = feedback;
    mAllpass = .91*feedback; mFeedthrough = std::pow(mAllpass, style == static_cast<int>(Style::Centaurus) ? 4. : 8.);
    const double angle = grid_fx::pi*values[3]*.0025;
    mCos = std::cos(angle); mSin = std::sin(angle);
    mDensity = std::clamp(values[3]*.01, 0., 1.);
    if (style == static_cast<int>(Style::Nebula))
      mBloomLongOutput = mSin/mCos; // Keep the short tank's output at unity throughout the Density range.
    if (style == static_cast<int>(Style::PhotonPlate))
      mPlateDiffusion=draining ? std::array<double,3>{}
                     : std::array<double,3>{live*(.35+.4*mDensity),-live*(.3+.4*mDensity),live*(.2+.3*mDensity)};
    if (IsReflectionSpace(style))
    {
      const auto& space = SpaceVoicing(style);
      mSpaceDiffusion = (draining ? 0. : live)*(space.diffusionFloor + (.76-space.diffusionFloor)*mDensity);
      // Shorter tail lines recirculate more often; this keeps decay proportional to the wall
      // scale, then lengthens it for the larger spaces.
      mSpaceGain = std::pow(mGain, SpaceLineMs(values[0])/(SpaceWallMs(values[0])*space.decayScale));
      // Keep some late-field scattering even when the first reflections are discrete.
      const double scatter = grid_fx::pi*(.12+.13*mDensity);
      mCos = std::cos(scatter);
      mSin = std::sin(scatter);
    }
    mLowPass = std::exp(-2.*grid_fx::pi*std::min(.45*mRate, values[4])/mRate);
    mMotion = (500./48000.)*mRate*std::pow(values[5]*.01, 2.);
    for (int i = 0; i < LineCount(style); ++i)
    {
      mBase[i] = BaseSamples(values[0], values[1]*.01, style, i, mRate)-1.;
      if (styleChanged)
      {
        constexpr int quadrant[]{0,2,1,3,1,3,0,2,2,0,3,1,3,1,2,0};
        const double phase = style == static_cast<int>(Style::Gemini) ? 2.*grid_fx::pi*i/16.
                           : style == static_cast<int>(Style::Sagittarius) ? grid_fx::pi*(i/2)/4.+grid_fx::pi*(i%2)
                           : IsFourLine(style) ? grid_fx::pi*i/2. : grid_fx::pi*quadrant[i]/2.;
        mModCos[i] = std::cos(phase); mModSin[i] = std::sin(phase);
      }
      if (style == static_cast<int>(Style::Nebula))
        mLineGain[i]=std::pow(mGain,2.*(mBase[i]+1.)/(values[0]*.001*mRate));
    }
    if (style == static_cast<int>(Style::AuroraHall))
    {
      double meanBase = 0.;
      for (int i = 0; i < 8; ++i) meanBase += mBase[i] + 1.;
      meanBase /= 8.;
      for (int i = 0; i < 8; ++i)
        mLineGain[i] = std::min(.9995, std::pow(mGain, (mBase[i] + 1.) / std::max(1., meanBase)));
    }
    if (IsReflectionSpace(style))
    {
      double meanBase = 0.;
      for (int i = 0; i < 8; ++i) meanBase += mBase[8 + i] + 1.;
      meanBase /= 8.;
      for (int i = 0; i < 8; ++i)
        mLineGain[8 + i] = std::min(.9995, std::pow(mSpaceGain, (mBase[8 + i] + 1.) / std::max(1., meanBase)));
    }
    mLastValues = values;
    mLastStyle = style;
    mLastDraining = draining;
    mLastLive = live;
    mConfigured = true;
  }
  Stereo Tick(Stereo input)
  {
    mPhase = (mPhase+mPhaseStep)&0x3fffffffu;
    const double angle = 2.*grid_fx::pi*mPhase/1073741824.;
    const Stereo oscillator{std::sin(angle), std::cos(angle)};
    for (int ch = 0; ch < 2; ++ch)
    {
      mLfoValue[ch] = mLfoB*(oscillator[ch]+mLfoPrevious[ch])-mLfoA*mLfoValue[ch];
      mLfoPrevious[ch] = oscillator[ch];
    }
    Stereo out{};
    if (mStyle == 0)
    {
      auto scattered = mFeedback;
      // R(theta) tensor product: exactly the butterfly used by the model.
      for (int bit = 1; bit < 16; bit *= 2)
        for (int i = 0; i < 16; ++i)
          if ((i&bit) == 0)
          {
            const double a=scattered[i], b=scattered[i+bit];
            scattered[i]=mCos*a-mSin*b; scattered[i+bit]=mSin*a+mCos*b;
          }
      for (int i = 0; i < 16; ++i)
      {
        mFeedback[i] = mLines[i].Tick(mGain*scattered[i]+mInjection*mDryPrevious[i%2], Delay(i));
        out[i%2] += mFeedback[i]/std::sqrt(8.);
      }
    }
    else if (mStyle == 1)
    {
      out = input;
      for (int stage = 0; stage < 8; ++stage)
      {
        Stereo delayed{};
        for (int ch = 0; ch < 2; ++ch)
          delayed[ch] = mLines[stage*2+ch].Tick(mAllpass*mAPOutput[stage][ch]+mAPInput[stage][ch], Delay(stage*2+ch));
        const Stereo rotated{mCos*delayed[0]-mSin*delayed[1], mSin*delayed[0]+mCos*delayed[1]};
        for (int ch=0; ch<2; ++ch) mAPInput[stage][ch]=out[ch];
        for (int ch = 0; ch < 2; ++ch) out[ch] = rotated[ch]-mAllpass*out[ch];
        for (int ch=0; ch<2; ++ch) mAPOutput[stage][ch]=out[ch];
      }
      for (int ch = 0; ch < 2; ++ch)
      {
        const double value = out[ch]-mFeedthrough*input[ch];
        out[ch] = mFinishDelay[ch][mFinishIndex]; mFinishDelay[ch][mFinishIndex] = value;
      }
      mFinishIndex = (mFinishIndex+1)%32;
    }
    else if (mStyle == static_cast<int>(Style::Centaurus))
    {
      Quad x{input[0],input[1],input[0],input[1]};
      for (int stage=0; stage<4; ++stage) x = MatrixAllpass(x,stage);
      for (int ch=0; ch<2; ++ch)
      {
        const double value=x[ch]-mFeedthrough*input[ch];
        out[ch]=mFinishDelay[ch][mFinishIndex]; mFinishDelay[ch][mFinishIndex]=value;
      }
      mFinishIndex=(mFinishIndex+1)%32;
    }
    else if (mStyle == static_cast<int>(Style::GreatAnnihilator))
    {
      Quad x{};
      for (int ch=0; ch<4; ++ch)
        x[ch]=mLines[4*ch].Tick(mGlobalGain*mFeedback[ch]+mDryPrevious[ch%2],Delay(4*ch));
      x=Scatter(x);
      for (int stage=1; stage<4; ++stage) x=MatrixAllpass(x,stage);
      for (int ch=0; ch<4; ++ch) mFeedback[ch]=x[ch];
      out={x[0],x[1]};
    }
    else if (mStyle == static_cast<int>(Style::Lyra))
    {
      const auto scattered=Scatter({mFeedback[0],mFeedback[1],mFeedback[2],mFeedback[3]});
      for (int ch=0; ch<4; ++ch)
        mFeedback[ch]=mLines[ch].Tick(mGain*scattered[ch]+mInjection*mDryPrevious[ch%2],Delay(ch));
      out={(mFeedback[0]+mFeedback[2])/std::sqrt(2.),(mFeedback[1]+mFeedback[3])/std::sqrt(2.)};
    }
    else if (mStyle == static_cast<int>(Style::AuroraHall))
    {
      // Products of Givens rotations are orthogonal at every Density. At zero
      // each loop repeats independently; at full density all eight exchange
      // energy. No linear blend of feedback matrices or nonlinear saturation.
      std::array<double,8> scattered{};
      for (int i=0; i<8; ++i) scattered[i]=mFeedback[i];
      for (int bit=1; bit<8; bit*=2)
        for (int i=0; i<8; ++i) if ((i&bit)==0)
        {
          const double a=scattered[i], b=scattered[i+bit];
          scattered[i]=mCos*a-mSin*b; scattered[i+bit]=mSin*a+mCos*b;
        }
      const Stereo excitation{InputHP(mDryPrevious[0], 0), InputHP(mDryPrevious[1], 1)};
      const double diffusion=.65*mDensity;
      for (int i=0; i<8; ++i)
      {
        // Unit-norm stereo injection/output projections. Each loop has a
        // short allpass. At Density 0 it is a plain delay; increasing the
        // coefficient adds reflections without a lossy dry/diffused blend.
        const double sign=(i&2) ? -.5 : .5;
        const double value=mLines[i].Tick(mLineGain[i]*scattered[i]+sign*excitation[i%2],Delay(i));
        const double delayed=mLines[8+i].Tick(diffusion*mAPOutput[i][0]+mAPInput[i][0],Delay(8+i));
        const double diffused=delayed-diffusion*value;
        mAPInput[i][0]=value; mAPOutput[i][0]=diffused;
        // 20 Hz normalized loop DC blocker + user low-pass damping preserves low-end body
        // across long tails while remaining strictly passive at all frequencies.
        mFeedback[i]=LoopDamp(diffused,i);
        out[i%2]+=sign*mFeedback[i];
      }
    }
    else if (mStyle == static_cast<int>(Style::Pulsar))
    {
      // Only the end of the ladder regenerates. Four output taps preserve
      // a readable pulse pattern; each additional tap is not another loop.
      Stereo x{mDryPrevious[0]+mGlobalGain*mFeedback[1],mDryPrevious[1]+mGlobalGain*mFeedback[0]};
      for (int stage=0; stage<4; ++stage)
      {
        for (int ch=0; ch<2; ++ch)
        {
          const int i=2*stage+ch;
          x[ch]=Diffuse(stage,ch,8+i,mLines[i].Tick(x[ch],Delay(i)),.6*mDensity);
          x[ch]=Damp(x[ch],i);
        }
        x={mCos*x[0]-mSin*x[1],mSin*x[0]+mCos*x[1]};
        out[0]+=.25*x[0]; out[1]+=.25*x[1];
      }
      mFeedback[0]=x[0]; mFeedback[1]=x[1];
    }
    else if (mStyle == static_cast<int>(Style::Nebula))
    {
      std::array<double,8> late{},early{};
      for (int i=0; i<8; ++i) { late[i]=mFeedback[i]; early[i]=mFeedback[8+i]; }
      RotateEight(late); RotateEight(early);
      for (int i=0; i<8; ++i)
      {
        // A second orthogonal layer couples the two time scales. At Density
        // zero the long bank is unexcited and the short echoes remain clear.
        const double longInput=mCos*late[i]-mSin*early[i];
        const double shortInput=mSin*late[i]+mCos*early[i];
        const double sign=(i&2) ? -.5 : .5;
        mFeedback[i]=Damp(mLines[i].Tick(mLineGain[i]*longInput,Delay(i)),i);
        mFeedback[8+i]=Damp(mLines[8+i].Tick(mLineGain[8+i]*shortInput+sign*mDryPrevious[i%2],Delay(8+i)),8+i);
        out[i%2]+=sign*(mFeedback[8+i]+mBloomLongOutput*mFeedback[i]);
      }
    }
    else if (mStyle == static_cast<int>(Style::PhotonPlate))
    {
      Stereo excitation=mDryPrevious;
      // Low-cut the excitation once, retaining low-frequency body in the tank.
      for(int ch=0;ch<2;++ch)
      {
        const double high=excitation[ch]-mFilterInput[ch]+mHighPass*mFilterHigh[ch];
        mFilterInput[ch]=excitation[ch]; mFilterHigh[ch]=grid_fx::Flush(high);
        excitation[ch]=high*(.5*(1.+mHighPass));
      }
      for(int stage=0;stage<4;++stage)
        for(int ch=0;ch<2;++ch) excitation[ch]=Diffuse(stage,ch,2*stage+ch,excitation[ch],mPlateDiffusion[0]);
      const Stereo tail{mFeedback[0],mFeedback[1]}; // Both old tails before either update.
      for(int ch=0;ch<2;++ch)
      {
        const int first=8+4*ch;
        double x=.75*excitation[ch]+.25*excitation[1-ch]+mGlobalGain*mGlobalGain*tail[1-ch];
        x=Diffuse(4,ch,first,x,mPlateDiffusion[1]);
        x=mLines[first+1].Tick(x,Delay(first+1));
        x=mFilterLow[2+ch]=grid_fx::Flush((1.-mLowPass)*x+mLowPass*mFilterLow[2+ch]);
        x=Diffuse(5,ch,first+2,x,mPlateDiffusion[2]);
        mFeedback[ch]=mLines[first+3].Tick(x,Delay(first+3));
      }
      const auto tap=[&](int line,double fraction) {return mLines[line].ReadTap(mBase[line]*fraction);};
      out[0]=.35*tap(9,.17)+.25*tap(9,.61)-.25*tap(10,.43)+.2*tap(11,.73)-.25*tap(13,.29)-.2*tap(14,.59)+.2*tap(15,.37);
      out[1]=.35*tap(13,.13)+.25*tap(13,.67)-.25*tap(14,.31)+.2*tap(15,.83)-.25*tap(9,.41)-.2*tap(10,.23)+.2*tap(11,.53);
    }
    else if (IsReflectionSpace(mStyle))
      out = TickReflectionSpace(input, SpaceVoicing(mStyle));
    else // Virgo: cuts inside feedback, output after the matrix.
    {
      Quad x{};
      for (int i=0; i<4; ++i)
        x[i]=Cuts(mLines[i].Tick(mGain*mFeedback[i]+mInjection*mDryPrevious[i%2],Delay(i)),i);
      x=Scatter(x);
      for (int i=0; i<4; ++i) mFeedback[i]=x[i];
      out={x[0],x[1]};
    }
    mDryPrevious = input;
    if (mStyle != static_cast<int>(Style::Virgo) && mStyle < static_cast<int>(Style::AuroraHall)) for (int ch = 0; ch < 2; ++ch) out[ch] = Cuts(out[ch], ch);
    return out;
  }
private:
  Stereo TickReflectionSpace(const Stereo& input, const ReflectionSpace& space)
  {
    Stereo nearWall{}, farWall{}, side{};
    for (int ch=0; ch<2; ++ch)
    {
      // Fixed observation points keep the first wall reflections pitch-stable.
      // High-pass the excitation once at 60 Hz and low-pass before the walls so
      // long tails retain low-end body instead of compounding an 80 Hz loop HPF.
      const double cleanIn = InputHP(input[ch], ch);
      const double shapedIn = mFilterLow[8+ch] = grid_fx::Flush((1.-mLowPass)*cleanIn + mLowPass*mFilterLow[8+ch]);
      farWall[ch] = mLines[ch].Tick(shapedIn, mBase[ch]);
      nearWall[ch] = mLines[ch].ReadTap(.43*mBase[ch]);
      side[ch] = mLines[ch].ReadTap(.73*mBase[ch]);
    }
    Stereo out{}, excitation{};
    for (int ch=0; ch<2; ++ch)
    {
      const double walls = .62*nearWall[ch] - .34*side[1-ch] + .46*farWall[ch];
      excitation[ch] = .72*farWall[ch] + .28*side[1-ch];
      if (space.nearSend > 0.)
        excitation[ch] += space.nearSend*(nearWall[ch]-farWall[ch]);
      for (int stage=0; stage<3; ++stage)
        excitation[ch] = Diffuse(stage, ch, 2+2*stage+ch, excitation[ch], mSpaceDiffusion);
      out[ch] = space.earlyLevel*walls + space.diffusedLevel*excitation[ch];
    }

    std::array<double,8> field{};
    std::copy_n(mFeedback.begin(), field.size(), field.begin());
    RotateEight(field);
    for (int i=0; i<8; ++i)
    {
      const double send = (i&2) ? -.5 : .5;
      const double loop = mLines[8+i].Tick(send*excitation[i%2] + mLineGain[8+i]*field[i], Delay(8+i));
      mFeedback[i] = LoopDamp(loop, i);
      out[i%2] += ((i&4) ? -.5 : .5)*mFeedback[i];
    }
    return out;
  }
  void RotateEight(std::array<double,8>& field) const
  {
    for (int bit=1; bit<8; bit*=2)
      for (int i=0; i<8; ++i) if ((i&bit)==0)
      {
        const double a=field[i], b=field[i+bit];
        field[i]=mCos*a-mSin*b; field[i+bit]=mSin*a+mCos*b;
      }
  }
  double Diffuse(int stage, int ch, int line, double input, double coefficient)
  {
    const double delayed=mLines[line].Tick(coefficient*mAPOutput[stage][ch]+mAPInput[stage][ch],Delay(line));
    const double output=delayed-coefficient*input;
    mAPInput[stage][ch]=input; mAPOutput[stage][ch]=output;
    return output;
  }
  double Damp(double input, int channel)
  { return Cuts(input,channel)*(.5*(1.+mHighPass)); }
  double InputHP(double x, int ch)
  {
    const double high = x - mInputHPIn[ch] + mInputHP * mInputHPOut[ch];
    mInputHPIn[ch] = x; mInputHPOut[ch] = grid_fx::Flush(high);
    return high * (.5 * (1. + mInputHP));
  }
  double LoopDamp(double x, int i)
  {
    const double high = x - mLoopDCIn[i] + mLoopDC * mLoopDCOut[i];
    mLoopDCIn[i] = x; mLoopDCOut[i] = grid_fx::Flush(high);
    const double dcBlocked = high * (.5 * (1. + mLoopDC));
    return mFilterLow[i] = grid_fx::Flush((1. - mLowPass) * dcBlocked + mLowPass * mFilterLow[i]);
  }
  Quad Scatter(const Quad& x) const
  {
    const double cc=mCos*mCos, ss=mSin*mSin, cs=mCos*mSin;
    return {cc*x[0]-cs*x[1]-cs*x[2]+ss*x[3], cs*x[0]+cc*x[1]-ss*x[2]-cs*x[3],
            cs*x[0]-ss*x[1]+cc*x[2]-cs*x[3], ss*x[0]+cs*x[1]+cs*x[2]+cc*x[3]};
  }
  Quad MatrixAllpass(const Quad& input, int stage)
  {
    Quad delayed{};
    for (int ch=0; ch<4; ++ch)
    {
      const int line=4*ch+stage;
      delayed[ch]=mLines[line].Tick(mAllpass*mAPOutput[stage][ch]+mAPInput[stage][ch],Delay(line));
    }
    auto output=Scatter(delayed);
    mAPInput[stage]=input;
    for (int ch=0; ch<4; ++ch) output[ch]-=mAllpass*input[ch];
    mAPOutput[stage]=output;
    return output;
  }
  double Delay(int line) const
  {
    const double motion=mStyle >= static_cast<int>(Style::AuroraHall) ? std::min(mMotion,.01*mBase[line]) : mMotion;
    return std::clamp(mBase[line]+motion*(mLfoValue[0]*mModCos[line]+mLfoValue[1]*mModSin[line]), 2., 8.04*mRate+33.);
  }
  double Cuts(double input, int channel)
  {
    const double high = input-mFilterInput[channel]+mHighPass*mFilterHigh[channel];
    mFilterInput[channel] = input; mFilterHigh[channel] = grid_fx::Flush(high);
    return mFilterLow[channel] = grid_fx::Flush((1.-mLowPass)*high+mLowPass*mFilterLow[channel]);
  }
  std::array<Line, 16> mLines;
  std::array<double, 16> mFeedback{}, mBase{}, mModCos{}, mModSin{}, mLineGain{};
  std::array<Quad, 8> mAPOutput{}, mAPInput{};
  std::array<std::array<double, 32>, 2> mFinishDelay{};
  std::array<double,3> mPlateDiffusion{};
  Stereo mDryPrevious{}, mLfoPrevious{}, mLfoValue{}, mInputHPIn{}, mInputHPOut{};
  std::array<double, 16> mFilterInput{}, mFilterHigh{}, mFilterLow{};
  std::array<double, 8> mLoopDCIn{}, mLoopDCOut{};
  double mRate=48000., mGlobalGain=0., mGain=0., mInjection=1., mAllpass=0., mFeedthrough=0., mCos=1., mSin=0.;
  double mSpaceDiffusion=0., mSpaceGain=0., mBloomLongOutput=0.;
  double mLowPass=0., mHighPass=0., mInputHP=0., mLoopDC=0., mMotion=0., mLfoA=0., mLfoB=0., mDensity=0.;
  uint32_t mPhase=0, mPhaseStep=0;
  int mStyle=0, mFinishIndex=0;
  std::array<double, 7> mLastValues{};
  double mLastLive = 1.;
  int mLastStyle = -1;
  bool mLastDraining = false, mConfigured = false;
};
} // namespace grid_cosmic
