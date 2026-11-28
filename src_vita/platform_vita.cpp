// platform_vita.cpp -- the parts of ../src/platform.h that talked to Windows.
//
// On the PC these were MCI (MIDI) and PlaySound (WAV); here they are SDL2_mixer
// and the memory card. The MIDP/player surface the game sees is unchanged: a
// Player is createPlayer() -> realize/prefetch -> start/stop -> close, and a
// resource either decodes as a WAV chunk or is skipped (the Vita build has no
// MIDI decoder, so the music simply stays silent).
#include "platform.h"
#include "gen/classes.h"
#include "display.h"
#include "vita_platform.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_mixer.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace ch {

namespace {

const char* kHomeDir = "ux0:data/CloneHome";

int64_t nowMs() { return (int64_t)(sceKernelGetProcessTimeWide() / 1000); }

// Clips stay allocated while their channel plays; pumpAudio() releases them.
struct ActiveClip {
  Mix_Chunk* chunk;
  int channel;
};
std::vector<ActiveClip> g_active;
bool g_midiWarned = false;

int wavMillis(const Arr<int8_t>& d) {
  if (d.length() < 44) return 0;
  const uint8_t* p = (const uint8_t*)d.data();
  auto u32 = [&](int o) {
    return (uint32_t)p[o] | (uint32_t)p[o + 1] << 8 | (uint32_t)p[o + 2] << 16 | (uint32_t)p[o + 3] << 24;
  };
  uint32_t byteRate = 0, dataLen = 0;
  for (int o = 12; o + 8 <= d.length();) {
    uint32_t id = u32(o), len = u32(o + 4);
    if (id == 0x20746D66) byteRate = u32(o + 16);  // "fmt "
    if (id == 0x61746164) {                        // "data"
      dataLen = len;
      break;
    }
    o += 8 + (int)len + (int)(len & 1);
  }
  return byteRate ? (int)((int64_t)dataLen * 1000 / byteRate) : 0;
}

}  // namespace

// What a "no sound" report should attach.
void audioLog(const std::string& line) {
  sceIoMkdir(kHomeDir, 0777);
  FILE* f = std::fopen("ux0:data/CloneHome/audio.log", "a");
  if (!f) return;
  std::fprintf(f, "%s\n", line.c_str());
  std::fclose(f);
}

namespace vita {

bool initAudio() {
  if (Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 4096) < 0) {
    audioLog(std::string("mixer: Mix_OpenAudio failed: ") + Mix_GetError());
    return false;
  }
  Mix_AllocateChannels(16);
  audioLog("audio: " + std::to_string(Mix_GetNumChunkDecoders()) + " chunk decoders, " +
           std::to_string(Mix_GetNumMusicDecoders()) + " music decoders");
  return true;
}

void pumpAudio() {
  for (size_t i = 0; i < g_active.size();) {
    if (Mix_Playing(g_active[i].channel) == 0) {
      Mix_FreeChunk(g_active[i].chunk);
      g_active.erase(g_active.begin() + i);
    } else {
      i++;
    }
  }
}

void shutdownAudio() {
  for (auto& c : g_active) Mix_FreeChunk(c.chunk);
  g_active.clear();
  Mix_CloseAudio();
}

}  // namespace vita

// ---------------------------------------------------------------- Player
void Player::start() {
  if (data == nullptr) return;
  state_ = 400;
  if (isMidi()) {
    if (!g_midiWarned) {
      g_midiWarned = true;
      audioLog("midi: no MIDI decoder in this SDL2_mixer build, music is skipped");
    }
    endTime_ = 0;
    return;
  }
  SDL_RWops* rw = SDL_RWFromConstMem(data.data(), data.length());
  if (!rw) return;
  Mix_Chunk* chunk = Mix_LoadWAV_RW(rw, 1);
  if (!chunk) {
    audioLog(std::string("wav: Mix_LoadWAV_RW failed: ") + Mix_GetError());
    state_ = 300;
    return;
  }
  int channel = Mix_PlayChannel(-1, chunk, loops_ < 0 ? -1 : 0);
  if (channel < 0) {
    audioLog(std::string("wav: no free mixer channel: ") + Mix_GetError());
    Mix_FreeChunk(chunk);
    state_ = 300;
    return;
  }
  channel_ = channel;
  g_active.push_back({chunk, channel});
  int ms = wavMillis(data);
  endTime_ = loops_ < 0 || ms == 0 ? 0 : nowMs() + ms;
}

void Player::stop() {
  bool wasPlaying = state_ == 400;
  state_ = 300;
  if (!wasPlaying || channel_ < 0) return;
  Mix_HaltChannel(channel_);
  channel_ = -1;
}

void Player::close() {
  stop();
  state_ = 0;
}

void Player::pumpLoops() { vita::pumpAudio(); }

int Player::getState() {
  if (state_ == 400 && endTime_ && nowMs() >= endTime_) state_ = 300;
  return state_;
}

// ---------------------------------------------------------------- options
// Rows of the game's Settings screen: Resolution, Screen, Speed, FPS.
namespace {

const int kSpeeds[] = {15, 20, 25, 30, 40, 50, 60, 75, 100, 120};

}  // namespace

String Port::label(int row) {
  switch (row) {
    case 0: return String(u"Resolution: ") + String(display::aspectNameWide());
    case 1: return String(u"Screen: 960x544");
    case 2:
      return String(u"Speed: ") + String::valueOf(RatchetMIDlet::game ? RatchetMIDlet::game->targetFps : 25) +
             String(u" Hz");
    default: return String(u"FPS: ") + String(display::fpsNameWide());
  }
}

void Port::change(int row, int dir) {
  Game* game = RatchetMIDlet::game;
  switch (row) {
    case 0: display::cycleAspect(dir); break;
    case 1: break;  // the Vita screen is fixed
    case 2: {
      if (!game) break;
      int n = (int)(sizeof kSpeeds / sizeof *kSpeeds), idx = 0;
      for (int i = 0; i < n; i++)
        if (kSpeeds[i] <= game->targetFps) idx = i;
      idx = idx + dir < 0 ? 0 : idx + dir >= n ? n - 1 : idx + dir;
      game->targetFps = kSpeeds[idx];
      display::settings().hz = game->targetFps;
      display::save();
      break;
    }
    default: display::cycleFps(dir); break;
  }
}

}  // namespace ch
