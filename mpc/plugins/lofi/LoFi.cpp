// NAM Grid Lo-Fi for MPC (shown as NG Lo-Fi): LoFi Tape Machine, magnetic Tape and Bitcrusher behind one
// Type menu. Each type starts from its own starting settings.
#include "MPCEngine.h"

namespace mpc_plugins
{
inline const mpc_grid::PluginSpec& LoFiSpec()
{
  using namespace mpc_grid;
  static const PluginSpec spec{
    "NG Lo-Fi", MPC_FOURCC('N', 'G', 'L', 'f'), "nam-grid-lofi",
    {{"lofi", "LoFi",
      {{"lofi-tape", "LoFi Tape", SlotEffect::LoFiTape},
       {"tape", "Tape", SlotEffect::Tape, FileKind::None, -1, 0,
        {U(uTapeDrive), U(uTapeBump), U(uTapeOutput), U(uTapeMix), U(uTapeWow), U(uTapeFlutter)}},
       {"bitcrusher", "Bitcrusher", SlotEffect::Bitcrusher, FileKind::None, -1, 0,
        {U(uCrushBits), U(uCrushRate), U(uCrushTone), -1, U(uCrushOutput), U(uCrushMix), U(uCrushDrive)}}},
      0, false, true, "Type", false, {U(uTapeHeadroom), U(uCrushMode)}, 0, false, 2}},
    {{"LoFi Tape", {0}}, {"Tape", {1}}, {"Bitcrusher", {2}}},
  };
  return spec;
}
} // namespace mpc_plugins

MPC_GRID_PLUGIN(mpc_plugins::LoFiSpec)
