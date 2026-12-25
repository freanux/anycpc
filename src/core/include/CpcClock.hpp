#ifndef CPC_CLOCK_HPP
#define CPC_CLOCK_HPP

namespace CpcClock {

inline constexpr int NominalCpuHz = 4'000'000;
inline constexpr int PsgHz = NominalCpuHz / 4;

// The host pacing and PCM stream use the T-states in 50 standard PAL frames.
inline constexpr int PalFrameTStates = 312 * 256;
inline constexpr int PlaybackCpuHz = PalFrameTStates * 50;

} // namespace CpcClock

#endif
