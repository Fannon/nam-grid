#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
// Airwindows Tape, Copyright (c) 2018 Chris Johnson, MIT (see LICENSE).
// Original TapeProc.cpp notice: Copyright (c) 2016 airwindows, Airwindows uses the MIT license.
// Source: airwindows/airwindows b79c7a3f9053f408f38f740bef56ca3291a09ad4,
// plugins/WinVST/Tape/Tape.h and TapeProc.cpp, double processing path.
// Adaptation: SDK-free class, deterministic local seeds, explicit sample rate;
// Processing math and upstream denormal handling retained. A mono entry uses
// the identical left-channel math; Set caches rate/drive coefficients. Both entries ramp
// the input and head-bump gains linearly across each call from the previous Set (a
// deliberate deviation), so automation does not step them at the caller's control rate.
class AirwindowsTape
{
public:
  // The memoryless Spiral stage only; the complete tape processor also has
  // stateful softening, head-bump and clipping stages.
  static double Spiral(double input)
  {
    if (input > 1.2533141373155) input = 1.2533141373155;
    if (input < -1.2533141373155) input = -1.2533141373155;
    return sin(input * fabs(input)) / ((fabs(input) == 0.0) ? 1 : fabs(input));
  }
  AirwindowsTape() { ConfigureFilters(); Set(0., 50.); mSnapApplied = true; }
  void Reset(double rate)
  {
    *this = AirwindowsTape{};
    mRate = std::isfinite(rate) ? std::clamp(rate, 1., 1'000'000.) : 48000.;
    ConfigureFilters();
    Set(0., 50.);
    mSnapApplied = true;
  }
  void Set(double driveDB, double bump)
  {
    A = static_cast<float>(driveDB / 24. + .5); B = static_cast<float>(bump * .01);
    mInputGain = pow(10.0, ((A - 0.5) * 24.0) / 20.0);
    mBumpGain = B * 0.1;
    double scale = 1.0; scale /= 44100.0; scale *= mRate;
    mHeadFrequency = std::min(0.5, 0.12 / scale);
    mRollAmount = std::min(0.999999, (1.0 - 0.618033988749894848204586) / scale);
    if (mSnapApplied) // The first settings after a reset apply without a ramp.
    {
      mAppliedInputGain = mInputGain; mAppliedBumpGain = mBumpGain; mSnapApplied = false;
    }
  }
  void Process(double** inputs, double** outputs, int sampleFrames)
{
    double* in1  =  inputs[0];
    double* in2  =  inputs[1];
    double* out1 = outputs[0];
    double* out2 = outputs[1];
	
	double overallscale = 1.0;
	overallscale /= 44100.0;
	overallscale *= getSampleRate();
	
	const double inputgainStep = sampleFrames > 0 ? (mInputGain - mAppliedInputGain) / sampleFrames : 0.;
	const double bumpgainStep = sampleFrames > 0 ? (mBumpGain - mAppliedBumpGain) / sampleFrames : 0.;
	const bool ramping = inputgainStep != 0. || bumpgainStep != 0.;
	double inputgain = mAppliedInputGain;
	double bumpgain = mAppliedBumpGain;
	mAppliedInputGain = mInputGain;
	mAppliedBumpGain = mBumpGain;
	if (!ramping) { inputgain = mInputGain; bumpgain = mBumpGain; }
	double HeadBumpFreq = mHeadFrequency;
	double softness = 0.618033988749894848204586;
	double RollAmount = mRollAmount;
	int remaining = sampleFrames;
    while (--sampleFrames >= 0)
    {
		if (ramping)
		{
			// The last sample lands exactly on the new values.
			--remaining;
			inputgain = remaining ? inputgain + inputgainStep : mInputGain;
			bumpgain = remaining ? bumpgain + bumpgainStep : mBumpGain;
		}
		double inputSampleL = *in1;
		double inputSampleR = *in2;
		if (fabs(inputSampleL)<1.18e-23) inputSampleL = fpdL * 1.18e-17;
		if (fabs(inputSampleR)<1.18e-23) inputSampleR = fpdR * 1.18e-17;
		
		if (inputgain < 1.0) {
			inputSampleL *= inputgain;
			inputSampleR *= inputgain;
		} //gain cut before anything, even dry
		
		double drySampleL = inputSampleL;
		double drySampleR = inputSampleR;
		
		double HighsSampleL = 0.0;
		double HighsSampleR = 0.0;
		double NonHighsSampleL = 0.0;
		double NonHighsSampleR = 0.0;
		double tempSample;
		
		if (flip)
		{
			iirMidRollerAL = (iirMidRollerAL * (1.0 - RollAmount)) + (inputSampleL * RollAmount);
			iirMidRollerAR = (iirMidRollerAR * (1.0 - RollAmount)) + (inputSampleR * RollAmount);
			HighsSampleL = inputSampleL - iirMidRollerAL;
			HighsSampleR = inputSampleR - iirMidRollerAR;
			NonHighsSampleL = iirMidRollerAL;
			NonHighsSampleR = iirMidRollerAR;
			
			iirHeadBumpAL += (inputSampleL * 0.05);
			iirHeadBumpAR += (inputSampleR * 0.05);
			iirHeadBumpAL -= (iirHeadBumpAL * iirHeadBumpAL * iirHeadBumpAL * HeadBumpFreq);
			iirHeadBumpAR -= (iirHeadBumpAR * iirHeadBumpAR * iirHeadBumpAR * HeadBumpFreq);
			iirHeadBumpAL = sin(iirHeadBumpAL);
			iirHeadBumpAR = sin(iirHeadBumpAR);
			
			tempSample = (iirHeadBumpAL * biquadAL[2]) + biquadAL[7];
			biquadAL[7] = (iirHeadBumpAL * biquadAL[3]) - (tempSample * biquadAL[5]) + biquadAL[8];
			biquadAL[8] = (iirHeadBumpAL * biquadAL[4]) - (tempSample * biquadAL[6]);
			iirHeadBumpAL = tempSample; //interleaved biquad
			if (iirHeadBumpAL > 1.0) iirHeadBumpAL = 1.0;
			if (iirHeadBumpAL < -1.0) iirHeadBumpAL = -1.0;
			iirHeadBumpAL = asin(iirHeadBumpAL);
			
			tempSample = (iirHeadBumpAR * biquadAR[2]) + biquadAR[7];
			biquadAR[7] = (iirHeadBumpAR * biquadAR[3]) - (tempSample * biquadAR[5]) + biquadAR[8];
			biquadAR[8] = (iirHeadBumpAR * biquadAR[4]) - (tempSample * biquadAR[6]);
			iirHeadBumpAR = tempSample; //interleaved biquad
			if (iirHeadBumpAR > 1.0) iirHeadBumpAR = 1.0;
			if (iirHeadBumpAR < -1.0) iirHeadBumpAR = -1.0;
			iirHeadBumpAR = asin(iirHeadBumpAR);
			
			inputSampleL = sin(std::clamp(inputSampleL, -1.57079633, 1.57079633));
			tempSample = (inputSampleL * biquadCL[2]) + biquadCL[7];
			biquadCL[7] = (inputSampleL * biquadCL[3]) - (tempSample * biquadCL[5]) + biquadCL[8];
			biquadCL[8] = (inputSampleL * biquadCL[4]) - (tempSample * biquadCL[6]);
			inputSampleL = tempSample; //interleaved biquad
			if (inputSampleL > 1.0) inputSampleL = 1.0;
			if (inputSampleL < -1.0) inputSampleL = -1.0;
			inputSampleL = asin(inputSampleL);
			
			inputSampleR = sin(std::clamp(inputSampleR, -1.57079633, 1.57079633));
			tempSample = (inputSampleR * biquadCR[2]) + biquadCR[7];
			biquadCR[7] = (inputSampleR * biquadCR[3]) - (tempSample * biquadCR[5]) + biquadCR[8];
			biquadCR[8] = (inputSampleR * biquadCR[4]) - (tempSample * biquadCR[6]);
			inputSampleR = tempSample; //interleaved biquad
			if (inputSampleR > 1.0) inputSampleR = 1.0;
			if (inputSampleR < -1.0) inputSampleR = -1.0;
			inputSampleR = asin(inputSampleR);
		} else {
			iirMidRollerBL = (iirMidRollerBL * (1.0 - RollAmount)) + (inputSampleL * RollAmount);
			iirMidRollerBR = (iirMidRollerBR * (1.0 - RollAmount)) + (inputSampleR * RollAmount);
			HighsSampleL = inputSampleL - iirMidRollerBL;
			HighsSampleR = inputSampleR - iirMidRollerBR;
			NonHighsSampleL = iirMidRollerBL;
			NonHighsSampleR = iirMidRollerBR;
			
			iirHeadBumpBL += (inputSampleL * 0.05);
			iirHeadBumpBR += (inputSampleR * 0.05);
			iirHeadBumpBL -= (iirHeadBumpBL * iirHeadBumpBL * iirHeadBumpBL * HeadBumpFreq);
			iirHeadBumpBR -= (iirHeadBumpBR * iirHeadBumpBR * iirHeadBumpBR * HeadBumpFreq);
			iirHeadBumpBL = sin(iirHeadBumpBL);
			iirHeadBumpBR = sin(iirHeadBumpBR);
			
			tempSample = (iirHeadBumpBL * biquadBL[2]) + biquadBL[7];
			biquadBL[7] = (iirHeadBumpBL * biquadBL[3]) - (tempSample * biquadBL[5]) + biquadBL[8];
			biquadBL[8] = (iirHeadBumpBL * biquadBL[4]) - (tempSample * biquadBL[6]);
			iirHeadBumpBL = tempSample; //interleaved biquad
			if (iirHeadBumpBL > 1.0) iirHeadBumpBL = 1.0;
			if (iirHeadBumpBL < -1.0) iirHeadBumpBL = -1.0;
			iirHeadBumpBL = asin(iirHeadBumpBL);
			
			tempSample = (iirHeadBumpBR * biquadBR[2]) + biquadBR[7];
			biquadBR[7] = (iirHeadBumpBR * biquadBR[3]) - (tempSample * biquadBR[5]) + biquadBR[8];
			biquadBR[8] = (iirHeadBumpBR * biquadBR[4]) - (tempSample * biquadBR[6]);
			iirHeadBumpBR = tempSample; //interleaved biquad
			if (iirHeadBumpBR > 1.0) iirHeadBumpBR = 1.0;
			if (iirHeadBumpBR < -1.0) iirHeadBumpBR = -1.0;
			iirHeadBumpBR = asin(iirHeadBumpBR);
			
			inputSampleL = sin(std::clamp(inputSampleL, -1.57079633, 1.57079633));
			tempSample = (inputSampleL * biquadDL[2]) + biquadDL[7];
			biquadDL[7] = (inputSampleL * biquadDL[3]) - (tempSample * biquadDL[5]) + biquadDL[8];
			biquadDL[8] = (inputSampleL * biquadDL[4]) - (tempSample * biquadDL[6]);
			inputSampleL = tempSample; //interleaved biquad
			if (inputSampleL > 1.0) inputSampleL = 1.0;
			if (inputSampleL < -1.0) inputSampleL = -1.0;
			inputSampleL = asin(inputSampleL);
			
			inputSampleR = sin(std::clamp(inputSampleR, -1.57079633, 1.57079633));
			tempSample = (inputSampleR * biquadDR[2]) + biquadDR[7];
			biquadDR[7] = (inputSampleR * biquadDR[3]) - (tempSample * biquadDR[5]) + biquadDR[8];
			biquadDR[8] = (inputSampleR * biquadDR[4]) - (tempSample * biquadDR[6]);
			inputSampleR = tempSample; //interleaved biquad
			if (inputSampleR > 1.0) inputSampleR = 1.0;
			if (inputSampleR < -1.0) inputSampleR = -1.0;
			inputSampleR = asin(inputSampleR);
		}
		flip = !flip;
		
		double groundSampleL = drySampleL - inputSampleL; //set up UnBox
		double groundSampleR = drySampleR - inputSampleR; //set up UnBox
		
		if (inputgain > 1.0) {
			inputSampleL *= inputgain;
			inputSampleR *= inputgain;
		} //gain boost inside UnBox: do not boost fringe audio
		
		double applySoften = fabs(HighsSampleL)*1.57079633;
		if (applySoften > 1.57079633) applySoften = 1.57079633;
		applySoften = 1-cos(applySoften);
		if (HighsSampleL > 0) inputSampleL -= applySoften;
		if (HighsSampleL < 0) inputSampleL += applySoften;
		//apply Soften depending on polarity
		applySoften = fabs(HighsSampleR)*1.57079633;
		if (applySoften > 1.57079633) applySoften = 1.57079633;
		applySoften = 1-cos(applySoften);
		if (HighsSampleR > 0) inputSampleR -= applySoften;
		if (HighsSampleR < 0) inputSampleR += applySoften;
		//apply Soften depending on polarity
		
		inputSampleL = Spiral(inputSampleL);
		inputSampleR = Spiral(inputSampleR);
		
		double suppress = (1.0-fabs(inputSampleL)) * 0.00013;
		if (iirHeadBumpAL > suppress) iirHeadBumpAL -= suppress;
		if (iirHeadBumpAL < -suppress) iirHeadBumpAL += suppress;
		if (iirHeadBumpBL > suppress) iirHeadBumpBL -= suppress;
		if (iirHeadBumpBL < -suppress) iirHeadBumpBL += suppress;
		//restrain resonant quality of head bump algorithm
		suppress = (1.0-fabs(inputSampleR)) * 0.00013;
		if (iirHeadBumpAR > suppress) iirHeadBumpAR -= suppress;
		if (iirHeadBumpAR < -suppress) iirHeadBumpAR += suppress;
		if (iirHeadBumpBR > suppress) iirHeadBumpBR -= suppress;
		if (iirHeadBumpBR < -suppress) iirHeadBumpBR += suppress;
		//restrain resonant quality of head bump algorithm
		
		inputSampleL += groundSampleL; //apply UnBox processing
		inputSampleR += groundSampleR; //apply UnBox processing
		
		inputSampleL += ((iirHeadBumpAL + iirHeadBumpBL) * bumpgain);//and head bump
		inputSampleR += ((iirHeadBumpAR + iirHeadBumpBR) * bumpgain);//and head bump
		
		if (lastSampleL >= 0.99)
		{
			if (inputSampleL < 0.99) lastSampleL = ((0.99*softness) + (inputSampleL * (1.0-softness)));
			else lastSampleL = 0.99;
		}
		
		if (lastSampleL <= -0.99)
		{
			if (inputSampleL > -0.99) lastSampleL = ((-0.99*softness) + (inputSampleL * (1.0-softness)));
			else lastSampleL = -0.99;
		}
		
		if (inputSampleL > 0.99)
		{
			if (lastSampleL < 0.99) inputSampleL = ((0.99*softness) + (lastSampleL * (1.0-softness)));
			else inputSampleL = 0.99;
		}
		
		if (inputSampleL < -0.99)
		{
			if (lastSampleL > -0.99) inputSampleL = ((-0.99*softness) + (lastSampleL * (1.0-softness)));
			else inputSampleL = -0.99;
		}
		lastSampleL = inputSampleL; //end ADClip L
		
		
		if (lastSampleR >= 0.99)
		{
			if (inputSampleR < 0.99) lastSampleR = ((0.99*softness) + (inputSampleR * (1.0-softness)));
			else lastSampleR = 0.99;
		}
		
		if (lastSampleR <= -0.99)
		{
			if (inputSampleR > -0.99) lastSampleR = ((-0.99*softness) + (inputSampleR * (1.0-softness)));
			else lastSampleR = -0.99;
		}
		
		if (inputSampleR > 0.99)
		{
			if (lastSampleR < 0.99) inputSampleR = ((0.99*softness) + (lastSampleR * (1.0-softness)));
			else inputSampleR = 0.99;
		}
		
		if (inputSampleR < -0.99)
		{
			if (lastSampleR > -0.99) inputSampleR = ((-0.99*softness) + (lastSampleR * (1.0-softness)));
			else inputSampleR = -0.99;
		}
		lastSampleR = inputSampleR; //end ADClip R		
		
		if (inputSampleL > 0.99) inputSampleL = 0.99;
		if (inputSampleL < -0.99) inputSampleL = -0.99;
		//final iron bar
		if (inputSampleR > 0.99) inputSampleR = 0.99;
		if (inputSampleR < -0.99) inputSampleR = -0.99;
		//final iron bar
		
		//begin 64 bit stereo floating point dither
		//int expon; frexp((double)inputSampleL, &expon);
		fpdL ^= fpdL << 13; fpdL ^= fpdL >> 17; fpdL ^= fpdL << 5;
		//inputSampleL += ((double(fpdL)-uint32_t(0x7fffffff)) * 1.1e-44l * pow(2,expon+62));
		//frexp((double)inputSampleR, &expon);
		fpdR ^= fpdR << 13; fpdR ^= fpdR >> 17; fpdR ^= fpdR << 5;
		//inputSampleR += ((double(fpdR)-uint32_t(0x7fffffff)) * 1.1e-44l * pow(2,expon+62));
		//end 64 bit stereo floating point dither
		
		*out1 = inputSampleL;
		*out2 = inputSampleR;

		++in1;
		++in2;
		++out1;
		++out2;
    }
}
  // Same left-channel algorithm, without calculating a discarded right channel.
  void ProcessMono(double* data, int sampleFrames)
{
    double* in1  =  data;
    double* out1 = data;

	double overallscale = 1.0;
	overallscale /= 44100.0;
	overallscale *= getSampleRate();

	const double inputgainStep = sampleFrames > 0 ? (mInputGain - mAppliedInputGain) / sampleFrames : 0.;
	const double bumpgainStep = sampleFrames > 0 ? (mBumpGain - mAppliedBumpGain) / sampleFrames : 0.;
	const bool ramping = inputgainStep != 0. || bumpgainStep != 0.;
	double inputgain = mAppliedInputGain;
	double bumpgain = mAppliedBumpGain;
	mAppliedInputGain = mInputGain;
	mAppliedBumpGain = mBumpGain;
	if (!ramping) { inputgain = mInputGain; bumpgain = mBumpGain; }
	double HeadBumpFreq = mHeadFrequency;
	double softness = 0.618033988749894848204586;
	double RollAmount = mRollAmount;
	int remaining = sampleFrames;
    while (--sampleFrames >= 0)
    {
		if (ramping)
		{
			// The last sample lands exactly on the new values.
			--remaining;
			inputgain = remaining ? inputgain + inputgainStep : mInputGain;
			bumpgain = remaining ? bumpgain + bumpgainStep : mBumpGain;
		}
		double inputSampleL = *in1;
		if (fabs(inputSampleL)<1.18e-23) inputSampleL = fpdL * 1.18e-17;

		if (inputgain < 1.0) {
			inputSampleL *= inputgain;
		} //gain cut before anything, even dry

		double drySampleL = inputSampleL;

		double HighsSampleL = 0.0;
		double NonHighsSampleL = 0.0;
		double tempSample;

		if (flip)
		{
			iirMidRollerAL = (iirMidRollerAL * (1.0 - RollAmount)) + (inputSampleL * RollAmount);
			HighsSampleL = inputSampleL - iirMidRollerAL;
			NonHighsSampleL = iirMidRollerAL;

			iirHeadBumpAL += (inputSampleL * 0.05);
			iirHeadBumpAL -= (iirHeadBumpAL * iirHeadBumpAL * iirHeadBumpAL * HeadBumpFreq);
			iirHeadBumpAL = sin(iirHeadBumpAL);

			tempSample = (iirHeadBumpAL * biquadAL[2]) + biquadAL[7];
			biquadAL[7] = (iirHeadBumpAL * biquadAL[3]) - (tempSample * biquadAL[5]) + biquadAL[8];
			biquadAL[8] = (iirHeadBumpAL * biquadAL[4]) - (tempSample * biquadAL[6]);
			iirHeadBumpAL = tempSample; //interleaved biquad
			if (iirHeadBumpAL > 1.0) iirHeadBumpAL = 1.0;
			if (iirHeadBumpAL < -1.0) iirHeadBumpAL = -1.0;
			iirHeadBumpAL = asin(iirHeadBumpAL);

			inputSampleL = sin(std::clamp(inputSampleL, -1.57079633, 1.57079633));
			tempSample = (inputSampleL * biquadCL[2]) + biquadCL[7];
			biquadCL[7] = (inputSampleL * biquadCL[3]) - (tempSample * biquadCL[5]) + biquadCL[8];
			biquadCL[8] = (inputSampleL * biquadCL[4]) - (tempSample * biquadCL[6]);
			inputSampleL = tempSample; //interleaved biquad
			if (inputSampleL > 1.0) inputSampleL = 1.0;
			if (inputSampleL < -1.0) inputSampleL = -1.0;
			inputSampleL = asin(inputSampleL);

		} else {
			iirMidRollerBL = (iirMidRollerBL * (1.0 - RollAmount)) + (inputSampleL * RollAmount);
			HighsSampleL = inputSampleL - iirMidRollerBL;
			NonHighsSampleL = iirMidRollerBL;

			iirHeadBumpBL += (inputSampleL * 0.05);
			iirHeadBumpBL -= (iirHeadBumpBL * iirHeadBumpBL * iirHeadBumpBL * HeadBumpFreq);
			iirHeadBumpBL = sin(iirHeadBumpBL);

			tempSample = (iirHeadBumpBL * biquadBL[2]) + biquadBL[7];
			biquadBL[7] = (iirHeadBumpBL * biquadBL[3]) - (tempSample * biquadBL[5]) + biquadBL[8];
			biquadBL[8] = (iirHeadBumpBL * biquadBL[4]) - (tempSample * biquadBL[6]);
			iirHeadBumpBL = tempSample; //interleaved biquad
			if (iirHeadBumpBL > 1.0) iirHeadBumpBL = 1.0;
			if (iirHeadBumpBL < -1.0) iirHeadBumpBL = -1.0;
			iirHeadBumpBL = asin(iirHeadBumpBL);

			inputSampleL = sin(std::clamp(inputSampleL, -1.57079633, 1.57079633));
			tempSample = (inputSampleL * biquadDL[2]) + biquadDL[7];
			biquadDL[7] = (inputSampleL * biquadDL[3]) - (tempSample * biquadDL[5]) + biquadDL[8];
			biquadDL[8] = (inputSampleL * biquadDL[4]) - (tempSample * biquadDL[6]);
			inputSampleL = tempSample; //interleaved biquad
			if (inputSampleL > 1.0) inputSampleL = 1.0;
			if (inputSampleL < -1.0) inputSampleL = -1.0;
			inputSampleL = asin(inputSampleL);

		}
		flip = !flip;

		double groundSampleL = drySampleL - inputSampleL; //set up UnBox

		if (inputgain > 1.0) {
			inputSampleL *= inputgain;
		} //gain boost inside UnBox: do not boost fringe audio

		double applySoften = fabs(HighsSampleL)*1.57079633;
		if (applySoften > 1.57079633) applySoften = 1.57079633;
		applySoften = 1-cos(applySoften);
		if (HighsSampleL > 0) inputSampleL -= applySoften;
		if (HighsSampleL < 0) inputSampleL += applySoften;
		//apply Soften depending on polarity

		inputSampleL = Spiral(inputSampleL);

		double suppress = (1.0-fabs(inputSampleL)) * 0.00013;
		if (iirHeadBumpAL > suppress) iirHeadBumpAL -= suppress;
		if (iirHeadBumpAL < -suppress) iirHeadBumpAL += suppress;
		if (iirHeadBumpBL > suppress) iirHeadBumpBL -= suppress;
		if (iirHeadBumpBL < -suppress) iirHeadBumpBL += suppress;
		//restrain resonant quality of head bump algorithm

		inputSampleL += groundSampleL; //apply UnBox processing

		inputSampleL += ((iirHeadBumpAL + iirHeadBumpBL) * bumpgain);//and head bump

		if (lastSampleL >= 0.99)
		{
			if (inputSampleL < 0.99) lastSampleL = ((0.99*softness) + (inputSampleL * (1.0-softness)));
			else lastSampleL = 0.99;
		}

		if (lastSampleL <= -0.99)
		{
			if (inputSampleL > -0.99) lastSampleL = ((-0.99*softness) + (inputSampleL * (1.0-softness)));
			else lastSampleL = -0.99;
		}

		if (inputSampleL > 0.99)
		{
			if (lastSampleL < 0.99) inputSampleL = ((0.99*softness) + (lastSampleL * (1.0-softness)));
			else inputSampleL = 0.99;
		}

		if (inputSampleL < -0.99)
		{
			if (lastSampleL > -0.99) inputSampleL = ((-0.99*softness) + (lastSampleL * (1.0-softness)));
			else inputSampleL = -0.99;
		}
		lastSampleL = inputSampleL; //end ADClip L

		if (inputSampleL > 0.99) inputSampleL = 0.99;
		if (inputSampleL < -0.99) inputSampleL = -0.99;
		//final iron bar

		//begin 64 bit stereo floating point dither
		//int expon; frexp((double)inputSampleL, &expon);
		fpdL ^= fpdL << 13; fpdL ^= fpdL >> 17; fpdL ^= fpdL << 5;
		//inputSampleL += ((double(fpdL)-uint32_t(0x7fffffff)) * 1.1e-44l * pow(2,expon+62));
		//end 64 bit stereo floating point dither

		*out1 = inputSampleL;

		++in1;
		++out1;
    }
}

private:
  // These upstream coefficients depend only on rate. Keep the histories at
  // indices 7/8 intact during processing; configure only while resetting.
  void ConfigureFilters()
  {
    double overallscale = 1.;
    overallscale /= 44100.;
    overallscale *= getSampleRate();
    biquadAL[0] = biquadBL[0] = biquadAR[0] = biquadBR[0] = std::min(0.49, 0.0072 / overallscale);
    biquadAL[1] = biquadBL[1] = biquadAR[1] = biquadBR[1] = 0.0009;
    double K = tan(3.14159265358979323846 * biquadBR[0]);
    double norm = 1.0 / (1.0 + K / biquadBR[1] + K * K);
    biquadAL[2] = biquadBL[2] = biquadAR[2] = biquadBR[2] = K / biquadBR[1] * norm;
    biquadAL[4] = biquadBL[4] = biquadAR[4] = biquadBR[4] = -biquadBR[2];
    biquadAL[5] = biquadBL[5] = biquadAR[5] = biquadBR[5] = 2.0 * (K * K - 1.0) * norm;
    biquadAL[6] = biquadBL[6] = biquadAR[6] = biquadBR[6] = (1.0 - K / biquadBR[1] + K * K) * norm;
    biquadCL[0] = biquadDL[0] = biquadCR[0] = biquadDR[0] = std::min(0.49, 0.032 / overallscale);
    biquadCL[1] = biquadDL[1] = biquadCR[1] = biquadDR[1] = 0.0007;
    K = tan(3.14159265358979323846 * biquadDR[0]);
    norm = 1.0 / (1.0 + K / biquadDR[1] + K * K);
    biquadCL[2] = biquadDL[2] = biquadCR[2] = biquadDR[2] = K / biquadDR[1] * norm;
    biquadCL[4] = biquadDL[4] = biquadCR[4] = biquadDR[4] = -biquadDR[2];
    biquadCL[5] = biquadDL[5] = biquadCR[5] = biquadDR[5] = 2.0 * (K * K - 1.0) * norm;
    biquadCL[6] = biquadDL[6] = biquadCR[6] = biquadDR[6] = (1.0 - K / biquadDR[1] + K * K) * norm;
  }
  double getSampleRate() const { return mRate; }
  double mRate = 48000.;
  double mInputGain = 1., mBumpGain = .05, mHeadFrequency = .11025, mRollAmount = 0.;
  double mAppliedInputGain = 1., mAppliedBumpGain = .05; // ProcessMono ramps from these.
  bool mSnapApplied = true;
	double iirMidRollerAL = 0.;
	double iirMidRollerBL = 0.;
	double iirHeadBumpAL = 0.;
	double iirHeadBumpBL = 0.;
	
	double iirMidRollerAR = 0.;
	double iirMidRollerBR = 0.;
	double iirHeadBumpAR = 0.;
	double iirHeadBumpBR = 0.;
	
	double biquadAL[9]{};
	double biquadBL[9]{};
	double biquadCL[9]{};
	double biquadDL[9]{};
	
	double biquadAR[9]{};
	double biquadBR[9]{};
	double biquadCR[9]{};
	double biquadDR[9]{};
	bool flip = false;
	
	double lastSampleL = 0.;
	double lastSampleR = 0.;
	
	uint32_t fpdL = 0x12345678u;
	uint32_t fpdR = 0x87654321u;

 float A = .5f, B = .5f;
};
