// Bits the Vita layer owns: the mixer, and the helpers the presentation uses.
#pragma once

namespace ch {
namespace vita {

bool initAudio();     // SDL2_mixer open; false when the device could not be opened
void pumpAudio();     // frees clips whose channel finished playing
void shutdownAudio();

}  // namespace vita
}  // namespace ch
