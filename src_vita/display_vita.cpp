// display_vita.cpp -- see display.h.
//
// The game draws into a 240x320 ARGB surface (0xAARRGGBB). The Vita samples a
// GXM texture, so the surface is converted to R,G,B,A bytes and uploaded into a
// linear strided texture the layer owns; vita2d draws it. Unlike a
// vita2d_create_empty_texture texture, that memory has to be mapped for the GPU
// by hand (sceGxmMapMemory) or the first draw is a GPU crash.
#include "display.h"
#include "platform.h"
#include "vita_platform.h"

#include <vita2d.h>
#include <psp2/display.h>
#include <psp2/gxm.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/sysmem.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace display {

namespace {

constexpr int kScreenW = 960, kScreenH = 544;
constexpr int kBaseW = ch::kScreenW, kBaseH = ch::kScreenH;
const char* kConfigPath = "ux0:data/CloneHome/display.cfg";

const int kFpsChoices[] = {0, 60, 90, 120, 144, 165, 240, -1};
constexpr int kFpsCount = (int)(sizeof kFpsChoices / sizeof kFpsChoices[0]);
int g_fpsIdx = 0;

Settings g_settings;

// ---- the screen texture
vita2d_texture g_texStorage;
vita2d_texture* g_tex = nullptr;
uint32_t* g_pixels = nullptr;
SceUID g_uid = -1;
void* g_base = nullptr;
SceSize g_bytes = 0;
int g_w = 0, g_h = 0;

int widthFor(Aspect m) {
  auto ratio = [](int num, int den) { return (kBaseH * num + den / 2) / den; };
  switch (m) {
    case Aspect::R4_3: return ratio(4, 3);
    case Aspect::R16_10: return ratio(16, 10);
    case Aspect::R16_9: return ratio(16, 9);
    case Aspect::R21_9: return ratio(21, 9);
    case Aspect::Auto:
      return std::clamp((int)((long long)kBaseH * kScreenW / kScreenH), kBaseW, ratio(24, 9));
    default: return kBaseW;
  }
}

void releaseTexture() {
  if (g_tex) vita2d_wait_rendering_done();
  if (g_base) {
    sceGxmUnmapMemory(g_base);
    g_base = nullptr;
  }
  if (g_uid >= 0) {
    sceKernelFreeMemBlock(g_uid);
    g_uid = -1;
  }
  g_tex = nullptr;
  g_pixels = nullptr;
  g_w = g_h = 0;
}

bool makeTexture(int w, int h) {
  if (g_pixels && w == g_w && h == g_h) return true;
  releaseTexture();
  if (w <= 0 || h <= 0) return false;

  const int strideBytes = w * 4;
  SceSize bytes = (SceSize)strideBytes * (SceSize)h;
  bytes = (bytes + 0xFFFu) & ~0xFFFu;
  g_uid = sceKernelAllocMemBlock("ch_screen", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, bytes, nullptr);
  if (g_uid < 0) {
    ch::audioLog("gxm: screen memblock allocation failed");
    return false;
  }
  void* base = nullptr;
  if (sceKernelGetMemBlockBase(g_uid, &base) < 0) {
    ch::audioLog("gxm: sceKernelGetMemBlockBase failed");
    return false;
  }
  if (sceGxmMapMemory(base, bytes, SCE_GXM_MEMORY_ATTRIB_READ) < 0) {
    ch::audioLog("gxm: sceGxmMapMemory failed");
    return false;
  }
  std::memset(base, 0, bytes);
  g_base = base;
  g_bytes = bytes;
  g_pixels = (uint32_t*)base;

  SceGxmTexture* t = &g_texStorage.gxm_tex;
  std::memset(&g_texStorage, 0, sizeof g_texStorage);
  if (sceGxmTextureInitLinearStrided(t, base, SCE_GXM_TEXTURE_FORMAT_A8B8G8R8, (unsigned)w, (unsigned)h,
                                     (unsigned)strideBytes) < 0) {
    ch::audioLog("gxm: sceGxmTextureInitLinearStrided failed");
    return false;
  }
  sceGxmTextureSetMinFilter(t, SCE_GXM_TEXTURE_FILTER_POINT);
  sceGxmTextureSetMagFilter(t, SCE_GXM_TEXTURE_FILTER_POINT);
  g_tex = &g_texStorage;
  g_w = w;
  g_h = h;
  return true;
}

}  // namespace

Settings& settings() { return g_settings; }

void load() {
  FILE* f = std::fopen(kConfigPath, "r");
  if (!f) return;
  int a = -1, hz = -1, fps = -1;
  if (std::fscanf(f, "%d %d %d", &a, &hz, &fps) >= 2) {
    if (a >= 0 && a < (int)Aspect::Count) g_settings.aspect = (Aspect)a;
    if (hz >= 5 && hz <= 120) g_settings.hz = hz;
  }
  if (fps >= 0 && fps < kFpsCount) g_fpsIdx = fps;
  std::fclose(f);
}

void save() {
  sceIoMkdir("ux0:data/CloneHome", 0777);
  FILE* f = std::fopen(kConfigPath, "w");
  if (!f) return;
  std::fprintf(f, "%d %d %d\n", (int)g_settings.aspect, g_settings.hz, g_fpsIdx);
  std::fclose(f);
}

void cycleAspect(int dir) {
  int n = (int)Aspect::Count;
  g_settings.aspect = (Aspect)(((int)g_settings.aspect + dir + n) % n);
  save();
}

const char* aspectName() {
  switch (g_settings.aspect) {
    case Aspect::Auto: return "Auto";
    case Aspect::R4_3: return "4:3";
    case Aspect::R16_10: return "16:10";
    case Aspect::R16_9: return "16:9";
    case Aspect::R21_9: return "21:9";
    default: return "Original";
  }
}

const char16_t* aspectNameWide() {
  switch (g_settings.aspect) {
    case Aspect::Auto: return u"Auto";
    case Aspect::R4_3: return u"4:3";
    case Aspect::R16_10: return u"16:10";
    case Aspect::R16_9: return u"16:9";
    case Aspect::R21_9: return u"21:9";
    default: return u"Original";
  }
}

void cycleFps(int dir) {
  g_fpsIdx = (g_fpsIdx + dir + kFpsCount) % kFpsCount;
  g_settings.fps = kFpsChoices[g_fpsIdx];
  save();
}

const char* fpsName() {
  int v = kFpsChoices[g_fpsIdx];
  if (v == 0) return "Original";
  if (v < 0) return "Unlimited";
  static char buf[16];
  std::snprintf(buf, sizeof buf, "%d", v);
  return buf;
}

const char16_t* fpsNameWide() {
  int v = kFpsChoices[g_fpsIdx];
  if (v == 0) return u"Original";
  if (v < 0) return u"Unlimited";
  switch (v) {
    case 60: return u"60";
    case 90: return u"90";
    case 120: return u"120";
    case 144: return u"144";
    case 165: return u"165";
    default: return u"240";
  }
}

int logicalWidth() { return widthFor(g_settings.aspect); }

bool init() {
  if (!vita2d_init()) return false;
  vita2d_set_clear_color(0xFF000000);
  g_settings.fps = kFpsChoices[g_fpsIdx];
  return true;
}

void shutdown() {
  releaseTexture();
  vita2d_fini();
}

void present(const ch::Surface& s) {
  if (!makeTexture(s.w, s.h) || !g_pixels) return;

  // 0xAARRGGBB -> the texture's R,G,B,A byte order.
  const size_t n = (size_t)s.w * (size_t)s.h;
  const uint32_t* src = s.px.data();
  for (size_t i = 0; i < n; i++) {
    uint32_t c = src[i];
    g_pixels[i] = ((c >> 16) & 0xFFu) | (c & 0x0000FF00u) | ((c & 0xFFu) << 16) | (c & 0xFF000000u);
  }

  vita2d_start_drawing();
  vita2d_clear_screen();
  const float scale = std::min((float)kScreenW / (float)s.w, (float)kScreenH / (float)s.h);
  const float dw = s.w * scale, dh = s.h * scale;
  vita2d_draw_texture_part_scale(g_tex, (kScreenW - dw) * 0.5f, (kScreenH - dh) * 0.5f, 0.0f, 0.0f,
                                 (float)s.w, (float)s.h, scale, scale);
  vita2d_end_drawing();
  vita2d_common_dialog_update();
  vita2d_wait_rendering_done();
  vita2d_swap_buffers();
}

}  // namespace display
