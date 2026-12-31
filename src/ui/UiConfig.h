#pragma once

namespace lcd {
namespace scroll {
constexpr unsigned TitleMsPerPixel = 70;
constexpr unsigned StationMsPerPixel = 70;
constexpr unsigned ArtistMsPerPixel = 70;
constexpr unsigned RdsMsPerPixel = 60;
constexpr unsigned HoldMs = 1500;
constexpr int GapPixels = 18;
static_assert(TitleMsPerPixel>0 && StationMsPerPixel>0 && ArtistMsPerPixel>0 && RdsMsPerPixel>0, "Invalid scroll speed");

// Travel includes the blank gap. The hold is measured in real milliseconds.
inline int offset(unsigned elapsed, int period, unsigned msPerPixel){
  unsigned phase=elapsed % (HoldMs + period*msPerPixel);
  return phase<HoldMs ? 0 : (phase-HoldMs)/msPerPixel;
}
}
}
