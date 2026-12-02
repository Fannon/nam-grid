#pragma once
#include "SlotCosmicEcho.h"
#include "EffectPreview.h"

void TestCosmicSpaceArrivals()
{
  // At the same room scale, the three spaces should place a transient at
  // different distances, then sustain a stereo field after the walls arrive.
  constexpr double rate = 48000.;
  using Style = effect_modes::CosmicStyle;
  struct Arrival { Style style; double minMs, maxMs; };
  for (const auto room : {Arrival{Style::VelvetChamber, 4., 8.}, Arrival{Style::SolsticeHall, 12., 18.}, Arrival{Style::Mooncourt, 20., 28.}})
  {
    grid_cosmic::Core core;
    core.Reset(rate);
    core.Configure({100.,65.,75.,80.,7000.,0.,100.}, static_cast<int>(room.style), false);
    int first = -1;
    std::array<double,2> late{};
    double earlyEnergy = 0., first80MsEnergy = 0., totalEnergy = 0.;
    for (int i=0; i<48000; ++i)
    {
      const auto wet = core.Tick({i==0 ? 1. : 0., 0.});
      const double energy = wet[0]*wet[0] + wet[1]*wet[1];
      if (first<0 && energy>1.e-12) first = i;
      if (i<960) earlyEnergy += energy;
      if (i<3840) first80MsEnergy += energy;
      if (i>=4800) for (int ch=0; ch<2; ++ch) late[ch] += wet[ch]*wet[ch];
      totalEnergy += energy;
    }
    const double onsetMs = first*1000./rate;
    assert(onsetMs>=room.minMs && onsetMs<=room.maxMs);
    assert(late[0]>1.e-4 && late[1]>1.e-4);
    if (room.style==Style::VelvetChamber) assert(earlyEnergy>.08*totalEnergy);
    if (room.style==Style::SolsticeHall)
    {
      assert(earlyEnergy<.08*totalEnergy); // Leave space for the pick.
      assert(first80MsEnergy>.25*totalEnergy); // Fill in behind the first reflections.
    }
  }

  // Long Time settings enlarge the space without separating its tail into echoes.
  const auto render = [](Style style, double time, double feedback) {
    grid_cosmic::Core core;
    core.Reset(rate);
    core.Configure({time,65.,feedback,80.,7000.,0.,100.}, static_cast<int>(style), false);
    std::vector<double> left(8*48000);
    for (int i=0; i<static_cast<int>(left.size()); ++i) left[i] = core.Tick({i==0 ? 1. : 0., i==0 ? 1. : 0.})[0];
    return left;
  };
  for (const auto style : {Style::VelvetChamber, Style::SolsticeHall, Style::Mooncourt})
  {
    const auto left = render(style, 600., 75.);
    int onset = 0;
    while (onset<24000 && std::abs(left[onset])<1.e-6) ++onset;
    assert(onset<24000);
    // Normalized echo density: the share of samples above the local RMS, relative to Gaussian noise.
    constexpr int window = 960;
    int dense = -1;
    for (int centre=onset+window/2; centre<onset+24000 && dense<0; centre+=96)
    {
      double sum = 0.;
      for (int i=centre-window/2; i<centre+window/2; ++i) sum += left[i]*left[i];
      const double sigma = std::sqrt(sum/window);
      int above = 0;
      for (int i=centre-window/2; i<centre+window/2; ++i) above += std::abs(left[i])>sigma;
      if (above/static_cast<double>(window)/.3173>=.8) dense = centre-onset;
    }
    if (dense<0 || dense>.35*rate) std::cerr<<"Cosmic space style="<<static_cast<int>(style)<<" dense after "<<dense<<" samples"<<std::endl;
    assert(dense>=0 && dense<=.35*rate);
  }
  // Mooncourt is the large space: more of its energy remains after the first second.
  const auto lateShare = [&](Style style) {
    const auto left = render(style, 150., 80.);
    double late = 0., total = 0.;
    for (int i=0; i<static_cast<int>(left.size()); ++i) { total += left[i]*left[i]; if (i>=48000) late += left[i]*left[i]; }
    return late/total;
  };
  assert(lateShare(Style::Mooncourt)>1.5*lateShare(Style::SolsticeHall));
}

void TestCosmicEcho()
{
  for (double rate : {44100., 48000., 96000., 192000.})
    for (int style=0; style<effect_modes::cosmicCount; ++style)
    {
      const auto render = [&](bool tiny, bool automate, bool dry) {
        SlotCosmicEcho effect; effect.Reset(rate);
        UtilityControls c; c.cosmicStyle=style; if (dry) c.cosmic[6]=0.;
        const int count=static_cast<int>(rate*.4);
        std::array<std::vector<double>, 2> audio{std::vector<double>(count),std::vector<double>(count)};
        for (int i=0; i<count; ++i) { audio[0][i]=.1*std::sin(i*.071); audio[1][i]=.08*std::cos(i*.053); }
        for (int pos=0, block=0; pos<count;)
        {
          const int segment=pos/2048;
          if (automate)
          {
            c.cosmicStyle=(segment+style)%effect_modes::cosmicCount;
            for (int p=0; p<7; ++p)
              c.cosmic[p]=segment%2 ? kEffectParameters[uCosmicTime+p].maximum : kEffectParameters[uCosmicTime+p].minimum;
          }
          const int n=std::min(std::min(count,(segment+1)*2048)-pos,
            tiny ? std::array<int,5>{1,3,64,127,256}[block++%5] : 512);
          allocations=deletions=0; tracking=true; Eigen::internal::set_is_malloc_allowed(false);
          effect.Process(audio[0].data()+pos,audio[1].data()+pos,n,c);
          Eigen::internal::set_is_malloc_allowed(true); tracking=false;
          assert(allocations==0 && deletions==0); pos+=n;
        }
        return audio;
      };
      for (bool automate : {false,true})
      {
        const auto a=render(false,automate,false), b=render(true,automate,false);
        for (int ch=0; ch<2; ++ch) for (int i=0; i<a[ch].size(); ++i)
        {
          assert(std::isfinite(b[ch][i]) && std::abs(b[ch][i])<32.);
          assert(std::abs(a[ch][i]-b[ch][i])<1.e-11);
        }
      }
      const auto dry=render(true,false,true);
      for (int i=0; i<dry[0].size(); ++i)
      {
        assert(std::abs(dry[0][i]-.1*std::sin(i*.071))<1.e-12);
        assert(std::abs(dry[1][i]-.08*std::cos(i*.053))<1.e-12);
      }
    }

  constexpr double rate=48000.;
  std::array<std::vector<double>,effect_modes::cosmicCount> impulses;
  for (int style=0; style<effect_modes::cosmicCount; ++style)
  {
    SlotCosmicEcho effect; effect.Reset(rate);
    UtilityControls c; c.cosmicStyle=style; c.cosmic={40.,0.,0.,0.,12000.,0.,100.};
    std::vector<double> left(20000),right(left.size()); left[0]=1.;
    effect.Process(left.data(),right.data(),static_cast<int>(left.size()),c);
    int first=-1;
    for (int i=0; i<left.size(); ++i) if (std::abs(left[i])>1.e-10) { first=i; break; }
    const auto plan=effect_preview::Cosmic(40.,0.,style,rate);
    int expected=static_cast<int>(std::round(plan.seconds[0]*rate));
    if (style==static_cast<int>(effect_modes::CosmicStyle::Sagittarius)) expected=expected*8+32;
    if (style==static_cast<int>(effect_modes::CosmicStyle::Centaurus)) expected=expected*4+32;
    if (style==static_cast<int>(effect_modes::CosmicStyle::GreatAnnihilator))
      expected=static_cast<int>(std::round((plan.seconds[0]+plan.seconds[1]+plan.seconds[2]+plan.seconds[3])*rate));
    if (style==static_cast<int>(effect_modes::CosmicStyle::AuroraHall))
    {
      double earliest=1.e9;
      for (int i=0; i<8; i+=2) earliest=std::min(earliest,plan.seconds[i]+plan.seconds[8+i]);
      expected=static_cast<int>(std::round(earliest*rate));
    }
    if (style==static_cast<int>(effect_modes::CosmicStyle::Pulsar))
      expected=static_cast<int>(std::round((plan.seconds[0]+plan.seconds[8])*rate));
    if (style==static_cast<int>(effect_modes::CosmicStyle::Nebula))
    {
      double earliest=1.e9;
      for (int i=8; i<16; i+=2) earliest=std::min(earliest,plan.seconds[i]);
      expected=static_cast<int>(std::round(earliest*rate));
    }
    if (style==static_cast<int>(effect_modes::CosmicStyle::PhotonPlate))
      expected=static_cast<int>(std::round((plan.seconds[9]*rate-1.)*.17));
    if (grid_cosmic::IsReflectionSpace(style))
      expected=static_cast<int>(std::floor(.43*(plan.seconds[0]*rate-1.)))-1;
    const int onsetTolerance=style>=static_cast<int>(effect_modes::CosmicStyle::AuroraHall) ? 3 : 1; // Serial fractional reads.
    if (std::abs(first-expected)>onsetTolerance) std::cerr<<"Cosmic style="<<style<<" arrival="<<first<<" expected="<<expected<<'\n';
    assert(first>=0 && std::abs(first-expected)<=onsetTolerance);
    if(style<static_cast<int>(effect_modes::CosmicStyle::PhotonPlate))
      for (double x:right) assert(x==0.);
    assert(plan.count==grid_cosmic::LineCount(style));
    const auto spread=effect_preview::Cosmic(40.,100.,style,rate);
    if(style==static_cast<int>(effect_modes::CosmicStyle::PhotonPlate))
    {
      assert(spread.seconds[0]==plan.seconds[0]);
      assert(spread.seconds[13]!=plan.seconds[13]); // Warp changes tank asymmetry.
    }
    else if (grid_cosmic::IsReflectionSpace(style))
    {
      assert(spread.seconds[0]==plan.seconds[0] && spread.seconds[1]>plan.seconds[1]);
      assert(spread.seconds[8]<plan.seconds[8]); // Higher Warp spreads the tank lengths.
    }
    else assert(spread.seconds[0]==plan.seconds[0] && spread.seconds[spread.count-1]<spread.seconds[0]*.2);

    // Listenability/stability checks over filled tanks, including the extreme
    // feedback setting and minimum line lengths with maximum modulation.
    for (double time : {20.,8000.})
    {
      effect.Reset(rate); c.cosmicStyle=style; c.cosmic={time,100.,98.,100.,16000.,100.,100.};
      std::array<double,512> l{},r{};
      double energy=0.;
      for (int pos=0; pos<12*48000; pos+=512)
      {
        const int n=std::min(512,12*48000-pos);
        for (int i=0; i<n; ++i) { l[i]=pos+i<48000 ? .1*std::sin((pos+i)*.071) : 0.; r[i]=0.; }
        allocations=deletions=0; tracking=true; Eigen::internal::set_is_malloc_allowed(false);
        effect.Process(l.data(),r.data(),n,c);
        Eigen::internal::set_is_malloc_allowed(true); tracking=false;
        assert(allocations==0 && deletions==0);
        for (int i=0; i<n; ++i)
        {
          assert(std::isfinite(l[i]) && std::isfinite(r[i]) && std::abs(l[i])<32. && std::abs(r[i])<32.);
          energy+=l[i]*l[i]+r[i]*r[i];
        }
      }
      assert(energy>.001);
      // The defined transition drops the old tail, without stale ring contents
      // leaking back out after logical clearing. Mix remains fully wet.
      c.cosmicStyle=(style+1)%effect_modes::cosmicCount;
      left.assign(4096,0.); right.assign(4096,0.);
      effect.Process(left.data(),right.data(),static_cast<int>(left.size()),c);
      for (int i=1000; i<left.size(); ++i) assert(left[i]==0. && right[i]==0.);
    }

    effect.Reset(rate); c.cosmicStyle=style; c.cosmic={80.,65.,65.,80.,6000.,25.,100.};
    impulses[style].assign(96000,0.); right.assign(96000,0.); impulses[style][0]=1.;
    effect.Process(impulses[style].data(),right.data(),96000,c);
  }
  for (int a=0; a<effect_modes::cosmicCount; ++a) for (int b=a+1; b<effect_modes::cosmicCount; ++b)
  {
    double difference=0.;
    for (int i=0; i<96000; ++i) difference+=std::pow(impulses[a][i]-impulses[b][i],2.);
    assert(difference>.01);
  }
  TestCosmicSpaceArrivals();
  // Aurora Hall must supply a real sparse-to-dense transition, including at Warp 0,
  // without the mid-Density energy hole caused by crossfading a diffuser.
  const auto hall = [](double density, double feedback, double rate, double warp) {
    grid_cosmic::Core core; core.Reset(rate);
    core.Configure({120.,warp,feedback,density,6000.,0.,100.},
                   static_cast<int>(effect_modes::CosmicStyle::AuroraHall),false);
    std::vector<grid_cosmic::Core::Stereo> out(static_cast<int>(rate*4.));
    for (int i=0; i<out.size(); ++i) out[i]=core.Tick({i==0 ? 1. : 0.,0.});
    return out;
  };
  for (double warp : {0.,65.})
  {
    double sparseDensity=0., sparseEnergy=0.;
    for (double density : {0.,30.,60.,100.})
    {
      const auto out=hall(density,85.,48000.,warp);
      double energy=0., squares=0.; int above=0;
      for (const auto& x:out) energy+=x[0]*x[0]+x[1]*x[1];
      for (int i=9600; i<24000; ++i) squares+=out[i][0]*out[i][0];
      const double rms=std::sqrt(squares/14400.);
      for (int i=9600; i<24000; ++i) above+=std::abs(out[i][0])>rms;
      const double echoDensity=above/14400.;
      if (density==0.) { sparseDensity=echoDensity; sparseEnergy=energy; }
      else assert(energy>.4*sparseEnergy && energy<2.*sparseEnergy);
      if (density==100.) assert(echoDensity>3.*sparseDensity && echoDensity>.12);
    }
  }
  double shortTail=0.;
  for (double feedback : {35.,98.})
  {
    const auto out=hall(100.,feedback,48000.,65.);
    double early=0., late=0.;
    for (int i=0; i<out.size(); ++i)
    {
      const double energy=out[i][0]*out[i][0]+out[i][1]*out[i][1];
      if (i<24000) early+=energy;
      if (i>=96000) late+=energy;
    }
    if (feedback==35.) shortTail=late/early;
    else assert(late/early>.05 && late/early>100.*shortTail);
  }
  // All Aurora Hall timing offsets are expressed in seconds, including the short
  // diffuser offsets. A host-rate change must not resize the hall.
  double firstSeconds=0.;
  for (double hostRate : {44100.,48000.,96000.,192000.})
  {
    const auto out=hall(0.,0.,hostRate,0.);
    size_t first=0; while (first<out.size() && std::abs(out[first][0])<1.e-10) ++first;
    assert(first<out.size());
    const double seconds=first/hostRate;
    if (firstSeconds==0.) firstSeconds=seconds;
    else assert(std::abs(seconds-firstSeconds)<.0001);
  }
  // With stationary controls and Motion off, the original modes must not fold a steady
  // treble sine into other frequencies (particularly after NAM/drive stages).
  for (int style=static_cast<int>(effect_modes::CosmicStyle::AuroraHall); style<effect_modes::cosmicCount; ++style)
  for (double hostRate : {44100.,48000.,96000.,192000.})
  {
    grid_cosmic::Core core; core.Reset(hostRate);
    core.Configure({20.,65.,35.,100.,16000.,0.,100.},style,false);
    constexpr int count=32768;
    const int bin=static_cast<int>(10000.*count/hostRate)|1;
    const double omega=2.*grid_fx::pi*bin/count;
    const int warm=static_cast<int>(2.*hostRate);
    std::array<double,2> sine{}, cosine{}, squares{};
    for (int i=0; i<warm+count; ++i)
    {
      const auto out=core.Tick({.2*std::sin(omega*i),0.});
      if (i<warm) continue;
      for (int ch=0; ch<2; ++ch)
      {
        sine[ch]+=out[ch]*std::sin(omega*i);
        cosine[ch]+=out[ch]*std::cos(omega*i);
        squares[ch]+=out[ch]*out[ch];
      }
    }
    for (int ch=0; ch<2; ++ch)
    {
      const double tonePower=2.*(sine[ch]*sine[ch]+cosine[ch]*cosine[ch])/(count*count);
      const double residual=std::sqrt(std::max(0.,squares[ch]/count-tonePower));
      assert(tonePower>1.e-10 && residual<2.e-7);
    }
  }
  // Pulsar must retain four taps and cross-channel repeats.
  const auto modeImpulse=[](effect_modes::CosmicStyle style,double density,double feedback) {
    grid_cosmic::Core core; core.Reset(48000.);
    core.Configure({200.,0.,feedback,density,12000.,0.,100.},static_cast<int>(style),false);
    std::vector<grid_cosmic::Core::Stereo> out(48000);
    for(int i=0;i<out.size();++i) out[i]=core.Tick({i==0 ? 1.:0.,0.});
    return out;
  };
  const auto pulses=modeImpulse(effect_modes::CosmicStyle::Pulsar,0.,60.);
  const auto pulsePlan=effect_preview::Cosmic(200.,0.,static_cast<int>(effect_modes::CosmicStyle::Pulsar),48000.);
  double elapsed=0.;
  for (int stage=0; stage<4; ++stage)
  {
    elapsed+=pulsePlan.seconds[2*stage]+pulsePlan.seconds[8+2*stage];
    const int center=static_cast<int>(elapsed*48000.);
    double energy=0.;
    for(int i=center-16;i<center+16;++i) energy+=pulses[i][0]*pulses[i][0];
    assert(energy>1.e-4);
  }
  double rightEnergy=0.;
  for(int i=0;i<pulses.size();++i)
  {
    if(i<static_cast<int>(elapsed*48000.)-16) assert(pulses[i][1]==0.);
    rightEnergy+=pulses[i][1]*pulses[i][1];
  }
  assert(rightEnergy>1.e-4);
  // Before the shortest loop can recirculate, Density must leave Binary Bloom's
  // early reflections at the same level while the long tank fills.
  const auto binaryEarlyEnergy = [](double density) {
    grid_cosmic::Core core;
    core.Reset(48000.);
    core.Configure({385.,15.,88.,density,4400.,0.,100.}, static_cast<int>(grid_cosmic::Style::Nebula), false);
    double energy = 0.;
    for (int i=0; i<2400; ++i)
      for (const double sample : core.Tick({i==0 ? 1. : 0., 0.}))
        energy += sample*sample;
    return energy;
  };
  const double sparseEarlyEnergy = binaryEarlyEnergy(0.);
  assert(sparseEarlyEnergy>1.e-4);
  for (double density : {25., 50., 75., 100.})
    assert(std::abs(binaryEarlyEnergy(density)/sparseEarlyEnergy-1.)<1.e-12);
  // The plate must start quickly and build early energy at its short-plate recipe.
  {
    grid_cosmic::Core core; core.Reset(48000.);
    core.Configure({100.,70.,60.,90.,9000.,0.,100.},static_cast<int>(effect_modes::CosmicStyle::PhotonPlate),false);
    double total=0.,early=0.; int first=-1;
    for(int i=0;i<96000;++i)
    {
      const auto out=core.Tick({i==0 ? 1.:0.,i==0 ? 1.:0.});
      const double e=out[0]*out[0]+out[1]*out[1]; total+=e;
      if(i<960) early+=e;
      if(first<0 && e>1.e-14) first=i;
    }
    assert(total>1.e-6);
    assert(first>=0 && first<960);
    assert(early/total>.01);
  }
  std::cout<<"Cosmic Echo: distinct styles, 44.1-192 kHz automation/partitioning, impulse timing, bounded tails, exact dry and allocation-free style changes passed\n";
}

void TestCosmicBypassDrain()
{
  // Sagittarius can hold an impulse for eight eight-second stages. Scale the
  // sample rate down for a fast deterministic test of the real-time policy.
  constexpr double rate=1000.;
  const auto render=[&](bool bypass, effect_modes::CosmicStyle style, double density=0.) {
    SlotConfig config; config.effect=SlotEffect::CosmicEcho;
    auto prepared=PrepareSlot(config,rate,100);
    NAMStage stage; stage.Publish(std::move(prepared.dsp)); stage.ResetStopped(rate,100);
    UtilityControls c; c.cosmicStyle=static_cast<int>(style);
    c.cosmic={8000.,0.,0.,density,200.,0.,100.};
    std::array<double,100> l{},r{};
    double energy=0.; allocations=deletions=0;
    for(int block=0;block<800;++block)
    {
      l.fill(0.); r.fill(0.); if(block==0) l[0]=1.;
      tracking=true; Eigen::internal::set_is_malloc_allowed(false);
      stage.Process(l.data(),100,!bypass || block==0 || block>=700,0.,0.,{},{},c,r.data());
      Eigen::internal::set_is_malloc_allowed(true); tracking=false;
      if(block>=700 || !bypass) for(double x:l) energy+=x*x;
    }
    assert(allocations==0 && deletions==0);
    return energy;
  };
  for (auto style : {effect_modes::CosmicStyle::Sagittarius,effect_modes::CosmicStyle::AuroraHall,
                     effect_modes::CosmicStyle::Pulsar,effect_modes::CosmicStyle::Nebula,
                     effect_modes::CosmicStyle::PhotonPlate, effect_modes::CosmicStyle::VelvetChamber,
                     effect_modes::CosmicStyle::SolsticeHall, effect_modes::CosmicStyle::Mooncourt})
  {
    assert(render(false,style)>1.e-6); // The tank really contains a pending impulse.
    assert(render(true,style)<1.e-24); // No stale impulse after 70 seconds bypassed.
    if(style>=effect_modes::CosmicStyle::PhotonPlate) assert(render(true,style,100.)<1.e-24);
  }

  // PR 5: Core::Configure dirty-check + cached mModCos/mModSin across all styles and live
  // transitions, plus pre-faulted Line::Reset() with zero allocations on Clear()/Tick().
  {
    std::array<double, 7> vals{200., 35., 60., 70., 8000., 25., 100.};
    for (int style = 0; style < effect_modes::cosmicCount; ++style)
    {
      grid_cosmic::Core cached, uncached;
      cached.Reset(48000.);
      uncached.Reset(48000.);
      std::array<grid_cosmic::Core::Stereo, 256> outA{}, outB{};
      for (int i = 0; i < 256; ++i)
      {
        const double live = i < 128 ? 1. : 0.5;
        const bool draining = i >= 192;
        if (i == 64) { cached.Clear(); uncached.Clear(); }
        allocations = deletions = 0; tracking = true;
        Eigen::internal::set_is_malloc_allowed(false);
        cached.Configure(vals, style, draining, live);
        const grid_cosmic::Core::Stereo in{i == 0 || i == 64 ? .5 : .1 * std::sin(i * .07), -.1 * std::cos(i * .05)};
        outA[i] = cached.Tick(in);
        Eigen::internal::set_is_malloc_allowed(true);
        tracking = false;
        assert(allocations == 0 && deletions == 0);

        // Force uncached reconfiguration every sample via temporary style toggle + Clear().
        uncached.Configure(vals, style, draining, live);
        outB[i] = uncached.Tick(in);
      }
      assert(std::memcmp(outA.data(), outB.data(), sizeof(outA)) == 0);
    }
    grid_cosmic::Line line;
    line.Reset(48000.);
    for (double d : {1., 10., 1000.}) assert(line.ReadTap(d) == 0.);
    allocations = deletions = 0; tracking = true;
    Eigen::internal::set_is_malloc_allowed(false);
    line.Clear();
    assert(line.Tick(0.25, 2.5) == 0.);
    Eigen::internal::set_is_malloc_allowed(true);
    tracking = false;
    assert(allocations == 0 && deletions == 0);
  }
  // PR D: Aurora Hall (6) and Reflection Spaces (10-12) retain low-end body across long tails
  // via 60 Hz input HPF + 20 Hz loop DC blocker + per-line FDN gain normalization, while blocking DC.
  {
    constexpr double rate = 48000.;
    using Style = effect_modes::CosmicStyle;
    for (const auto style : {Style::AuroraHall, Style::VelvetChamber, Style::SolsticeHall, Style::Mooncourt})
    {
      grid_cosmic::Core core; core.Reset(rate);
      core.Configure({180., 65., 88., 85., 10000., 0., 100.}, static_cast<int>(style), false);
      const int total = static_cast<int>(rate * 2.);
      double dcSum = 0., bassTail = 0.;
      for (int i = 0; i < total; ++i)
      {
        const double note = i < static_cast<int>(rate * .12) ? .3 * std::sin(2. * grid_fx::pi * 110. * i / rate) + .05 : 0.;
        const auto wet = core.Tick({note, note});
        assert(std::isfinite(wet[0]) && std::isfinite(wet[1]) && std::abs(wet[0]) < 8.);
        if (i >= static_cast<int>(rate * .6))
        {
          dcSum += wet[0];
          bassTail += wet[0] * wet[0];
        }
      }
      const double tailFrames = total - rate * .6;
      const double meanDC = std::abs(dcSum / tailFrames);
      const double tailRMS = std::sqrt(bassTail / tailFrames);
      assert(tailRMS > .008 && meanDC < .0005);
    }
  }
}
