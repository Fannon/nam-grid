# Console and channel strip

**Outboard Channel** applies one-pole high- and low-pass cuts, a soft-knee
feed-forward compressor and optional saturation. Compress lowers the threshold
and raises the ratio. Speed shortens attack and recovery together. The
high-passed detector follows the larger channel peak so stereo placement
stays stable. The gain meter reports attenuation after the Mix weighting and
before makeup and Output. The compressor design follows
[Giannoulis, Massberg and Reiss](https://aes.org/publications/elibrary/elibrary-page/?id=16354).

**Console EQ** shares the strip's cuts. Its complementary first-order Bass,
Mid and Treble bands add back to the input at unity. Boosted bands compress
their added contribution as the level rises. Cuts retain their quiet-signal
gain at all levels. The Bass range mode preserves both saved frequency ranges.

**Console Colour** uses eight fixed combinations of bass, air, drive and bias.
They range from a dark rounded response to an open top or audible asymmetry
on peaks. Each voice's shaper has unity small-signal slope, with a DC blocker
on the nonlinear residual. Studio and Guitar stay 12 dB apart in drive, with
compensating wet trim in Guitar headroom. The published
[SDRR documentation](https://klanghelm.com/docs/SDRR2-manual.pdf) informed the
use of distinct harmonic balances and sensitivity to input level.

The nonlinear paths retain minimum-phase oversampling. Partial dry/wet blend
uses the corresponding dry phase reference where the nonlinear path is
oversampled. Console Colour and the strip preserve settled dry at Mix zero
with unity Output. Desk changes fade through dry without allocating in Process.
