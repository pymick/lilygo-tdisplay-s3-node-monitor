// Desktop stand-in for TFT_eSPI: draws into a 16-bit frame buffer instead of
// the LCD. The routines the UI uses are ported line by line from TFT_eSPI
// 2.5.43 (TFT_eSPI.cpp / Extensions/Sprite.cpp) and use its real font data,
// so the pixels match what the sprite draws on the board.
// Only for tools/screensim -- never compiled into the firmware.
#pragma once
#include <Arduino.h>
#include <vector>
#include <functional>

#define PROGMEM
#define LOAD_GLCD
#define LOAD_FONT2
#define LOAD_GFXFF

// Same values as Setup206_LilyGo_T_Display_S3.h, so ui.cpp's setup check passes
#define TFT_PARALLEL_8_BIT
#define TFT_BL 38
#define TFT_WIDTH 170
#define TFT_HEIGHT 320

#define TFT_BLACK 0x0000
#define TFT_WHITE 0xFFFF
#define PSRAM_ENABLE 3

#define TL_DATUM 0
#define TC_DATUM 1
#define TR_DATUM 2
#define ML_DATUM 3
#define CL_DATUM 3
#define MC_DATUM 4
#define CC_DATUM 4
#define MR_DATUM 5
#define CR_DATUM 5
#define BL_DATUM 6
#define BC_DATUM 7
#define BR_DATUM 8
#define L_BASELINE 9
#define C_BASELINE 10
#define R_BASELINE 11

// Real font data from the TFT_eSPI library folder. Font16.h pulls in
// Font16.c, and gfxfont.h pulls in every FreeFont, as in TFT_eSPI itself.
#include <cstdlib>
#include <Fonts/glcdfont.c>
#include <Fonts/Font16.h>
#include <Fonts/GFXFF/gfxfont.h>

class TFT_eSPI {
 public:
  void begin() {}
  void writecommand(uint8_t) {}
  void writedata(uint8_t) {}
  void setRotation(uint8_t) {}
  void fillScreen(uint32_t) {}
};

class TFT_eSprite {
 public:
  explicit TFT_eSprite(TFT_eSPI*) {}

  // The simulator sets this to grab each finished frame
  static std::function<void(const TFT_eSprite&)> onPush;

  void setAttribute(uint8_t, uint8_t) {}
  void setColorDepth(int8_t b) { bpp_ = b; }
  int8_t getColorDepth() const { return bpp_; }
  void* createSprite(int16_t w, int16_t h) {
    w_ = w;
    h_ = h;
    buf_.assign((size_t)w * h, 0);
    return buf_.data();
  }
  void pushSprite(int32_t, int32_t) {
    if (onPush) onPush(*this);
  }
  int width() const { return w_; }
  int height() const { return h_; }
  // Pixels are stored byte-swapped, as in a real 16-bit TFT_eSprite, so code
  // that writes through getPointer() behaves the same on the desktop
  void* getPointer() { return buf_.empty() ? nullptr : buf_.data(); }
  uint16_t pixel(int x, int y) const { return swap16(buf_[(size_t)y * w_ + x]); }

  // ------------------------------------------------------------ primitives --
  void drawPixel(int32_t x, int32_t y, uint32_t c) {
    if (x < 0 || y < 0 || x >= w_ || y >= h_) return;
    buf_[(size_t)y * w_ + x] = swap16((uint16_t)c);
  }
  void fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t c) {
    if (w <= 0 || h <= 0) return;
    for (int32_t j = y; j < y + h; j++)
      for (int32_t i = x; i < x + w; i++) drawPixel(i, j, c);
  }
  void drawFastHLine(int32_t x, int32_t y, int32_t w, uint32_t c) { fillRect(x, y, w, 1, c); }
  void drawFastVLine(int32_t x, int32_t y, int32_t h, uint32_t c) { fillRect(x, y, 1, h, c); }
  void fillSprite(uint32_t c) { fillRect(0, 0, w_, h_, c); }

  void drawLine(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t color) {
    bool steep = abs(y1 - y0) > abs(x1 - x0);
    if (steep) { swap(x0, y0); swap(x1, y1); }
    if (x0 > x1) { swap(x0, x1); swap(y0, y1); }
    int32_t dx = x1 - x0, dy = abs(y1 - y0);
    int32_t err = dx >> 1, ystep = -1, xs = x0, dlen = 0;
    if (y0 < y1) ystep = 1;
    if (steep) {
      for (; x0 <= x1; x0++) {
        dlen++;
        err -= dy;
        if (err < 0) {
          if (dlen == 1) drawPixel(y0, xs, color);
          else drawFastVLine(y0, xs, dlen, color);
          dlen = 0;
          y0 += ystep; xs = x0 + 1;
          err += dx;
        }
      }
      if (dlen) drawFastVLine(y0, xs, dlen, color);
    } else {
      for (; x0 <= x1; x0++) {
        dlen++;
        err -= dy;
        if (err < 0) {
          if (dlen == 1) drawPixel(xs, y0, color);
          else drawFastHLine(xs, y0, dlen, color);
          dlen = 0;
          y0 += ystep; xs = x0 + 1;
          err += dx;
        }
      }
      if (dlen) drawFastHLine(xs, y0, dlen, color);
    }
  }

  void drawCircle(int32_t x0, int32_t y0, int32_t r, uint32_t color) {
    if (r <= 0) return;
    int32_t f = 1 - r, ddF_y = -2 * r, ddF_x = 1, xs = -1, xe = 0, len = 0;
    bool first = true;
    do {
      while (f < 0) { ++xe; f += (ddF_x += 2); }
      f += (ddF_y += 2);
      if (xe - xs > 1) {
        if (first) {
          len = 2 * (xe - xs) - 1;
          drawFastHLine(x0 - xe, y0 + r, len, color);
          drawFastHLine(x0 - xe, y0 - r, len, color);
          drawFastVLine(x0 + r, y0 - xe, len, color);
          drawFastVLine(x0 - r, y0 - xe, len, color);
          first = false;
        } else {
          len = xe - xs++;
          drawFastHLine(x0 - xe, y0 + r, len, color);
          drawFastHLine(x0 - xe, y0 - r, len, color);
          drawFastHLine(x0 + xs, y0 - r, len, color);
          drawFastHLine(x0 + xs, y0 + r, len, color);
          drawFastVLine(x0 + r, y0 + xs, len, color);
          drawFastVLine(x0 + r, y0 - xe, len, color);
          drawFastVLine(x0 - r, y0 - xe, len, color);
          drawFastVLine(x0 - r, y0 + xs, len, color);
        }
      } else {
        ++xs;
        drawPixel(x0 - xe, y0 + r, color);
        drawPixel(x0 - xe, y0 - r, color);
        drawPixel(x0 + xs, y0 - r, color);
        drawPixel(x0 + xs, y0 + r, color);
        drawPixel(x0 + r, y0 + xs, color);
        drawPixel(x0 + r, y0 - xe, color);
        drawPixel(x0 - r, y0 - xe, color);
        drawPixel(x0 - r, y0 + xs, color);
      }
      xs = xe;
    } while (xe < --r);
  }

  void fillCircle(int32_t x0, int32_t y0, int32_t r, uint32_t color) {
    int32_t x = 0, dx = 1, dy = r + r, p = -(r >> 1);
    drawFastHLine(x0 - r, y0, dy + 1, color);
    while (x < r) {
      if (p >= 0) {
        drawFastHLine(x0 - x, y0 + r, dx, color);
        drawFastHLine(x0 - x, y0 - r, dx, color);
        dy -= 2;
        p -= dy;
        r--;
      }
      dx += 2;
      p += dx;
      x++;
      drawFastHLine(x0 - r, y0 + x, dy + 1, color);
      drawFastHLine(x0 - r, y0 - x, dy + 1, color);
    }
  }

  void fillRoundRect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t color) {
    fillRect(x, y + r, w, h - r - r, color);
    fillCircleHelper(x + r, y + h - r - 1, r, 1, w - r - r - 1, color);
    fillCircleHelper(x + r, y + r, r, 2, w - r - r - 1, color);
  }

  void fillTriangle(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x2, int32_t y2,
                    uint32_t color) {
    int32_t a, b, y, last;
    if (y0 > y1) { swap(y0, y1); swap(x0, x1); }
    if (y1 > y2) { swap(y2, y1); swap(x2, x1); }
    if (y0 > y1) { swap(y0, y1); swap(x0, x1); }
    if (y0 == y2) {
      a = b = x0;
      if (x1 < a) a = x1;
      else if (x1 > b) b = x1;
      if (x2 < a) a = x2;
      else if (x2 > b) b = x2;
      drawFastHLine(a, y0, b - a + 1, color);
      return;
    }
    int32_t dx01 = x1 - x0, dy01 = y1 - y0, dx02 = x2 - x0, dy02 = y2 - y0, dx12 = x2 - x1,
            dy12 = y2 - y1, sa = 0, sb = 0;
    if (y1 == y2) last = y1;
    else last = y1 - 1;
    for (y = y0; y <= last; y++) {
      a = x0 + sa / dy01;
      b = x0 + sb / dy02;
      sa += dx01;
      sb += dx02;
      if (a > b) swap(a, b);
      drawFastHLine(a, y, b - a + 1, color);
    }
    sa = dx12 * (y - y1);
    sb = dx02 * (y - y0);
    for (; y <= y2; y++) {
      a = x1 + sa / dy12;
      b = x0 + sb / dy02;
      sa += dx12;
      sb += dx02;
      if (a > b) swap(a, b);
      drawFastHLine(a, y, b - a + 1, color);
    }
  }

  // ------------------------------------------------------------------ text --
  void setTextFont(uint8_t f) {
    textfont_ = f > 0 ? f : 1;
    gfxFont_ = nullptr;
  }
  void setTextSize(uint8_t s) { textsize_ = s > 0 ? s : 1; }
  void setTextColor(uint16_t c) { textcolor_ = textbgcolor_ = c; }
  void setTextDatum(uint8_t d) { textdatum_ = d; }

  void setFreeFont(const GFXfont* f) {
    if (f == nullptr) { setTextFont(1); return; }
    textfont_ = 1;
    gfxFont_ = f;
    glyph_ab_ = 0;
    glyph_bb_ = 0;
    const uint16_t numChars = f->last - f->first;
    for (uint16_t c = 0; c < numChars; c++) {
      const GFXglyph* g = &f->glyph[c];
      int8_t ab = -(uint8_t)g->yOffset;
      if (ab > glyph_ab_) glyph_ab_ = ab;
      int8_t bb = (uint8_t)g->height - ab;
      if (bb > glyph_bb_) glyph_bb_ = bb;
    }
  }

  int16_t textWidth(const char* s) { return textWidth(s, textfont_); }
  int16_t textWidth(const char* string, uint8_t font) {
    int32_t w = 0;
    if (font == 2) {
      while (*string) {
        uint8_t u = (uint8_t)*string++;
        w += (u > 31 && u < 128) ? widtbl_f16[u - 32] : widtbl_f16[0];
      }
    } else if (gfxFont_) {
      while (*string) {
        uint16_t u = (uint8_t)*string++;
        if (u >= gfxFont_->first && u <= gfxFont_->last) {
          const GFXglyph* g = &gfxFont_->glyph[u - gfxFont_->first];
          if (*string) w += g->xAdvance;
          else w += (int8_t)g->xOffset + g->width;
        }
      }
    } else {
      while (*string++) w += 6;
    }
    return (int16_t)(w * textsize_);
  }

  int16_t drawString(const char* string, int32_t poX, int32_t poY) {
    const uint8_t font = textfont_;
    uint16_t cwidth = textWidth(string, font);
    uint16_t cheight = 8 * textsize_;
    uint8_t baseline = 0;
    const bool freeFont = (font == 1 && gfxFont_);
    if (freeFont) {
      cheight = glyph_ab_ * textsize_;
      poY += cheight;
      baseline = cheight;
      if (textdatum_ == BL_DATUM || textdatum_ == BC_DATUM || textdatum_ == BR_DATUM)
        cheight += glyph_bb_ * textsize_;
    }
    if (font != 1) {
      baseline = (font == 2 ? baseline_f16 : 7) * textsize_;
      cheight = (font == 2 ? chr_hgt_f16 : 8) * textsize_;
    }
    switch (textdatum_) {
      case TC_DATUM: poX -= cwidth / 2; break;
      case TR_DATUM: poX -= cwidth; break;
      case ML_DATUM: poY -= cheight / 2; break;
      case MC_DATUM: poX -= cwidth / 2; poY -= cheight / 2; break;
      case MR_DATUM: poX -= cwidth; poY -= cheight / 2; break;
      case BL_DATUM: poY -= cheight; break;
      case BC_DATUM: poX -= cwidth / 2; poY -= cheight; break;
      case BR_DATUM: poX -= cwidth; poY -= cheight; break;
      case L_BASELINE: poY -= baseline; break;
      case C_BASELINE: poX -= cwidth / 2; poY -= baseline; break;
      case R_BASELINE: poX -= cwidth; poY -= baseline; break;
    }
    int16_t sumX = 0;
    while (*string) sumX += drawChar((uint8_t)*string++, poX + sumX, poY, font);
    return sumX;
  }

 private:
  template <typename T> static void swap(T& a, T& b) { T t = a; a = b; b = t; }
  static uint16_t swap16(uint16_t c) { return (uint16_t)((c >> 8) | (c << 8)); }

  void fillCircleHelper(int32_t x0, int32_t y0, int32_t r, uint8_t corner, int32_t delta,
                        uint32_t color) {
    int32_t f = 1 - r, ddF_x = 1, ddF_y = -r - r, y = 0;
    delta++;
    while (y < r) {
      if (f >= 0) {
        if (corner & 0x1) drawFastHLine(x0 - y, y0 + r, y + y + delta, color);
        if (corner & 0x2) drawFastHLine(x0 - y, y0 - r, y + y + delta, color);
        r--;
        ddF_y += 2;
        f += ddF_y;
      }
      y++;
      ddF_x += 2;
      f += ddF_x;
      if (corner & 0x1) drawFastHLine(x0 - r, y0 + y, r + r + delta, color);
      if (corner & 0x2) drawFastHLine(x0 - r, y0 - y, r + r + delta, color);
    }
  }

  int16_t drawChar(uint16_t c, int32_t x, int32_t y, uint8_t font) {
    if (!c) return 0;
    if (font == 1) {
      if (!gfxFont_) {                        // GLCD 5x7, transparent background
        if (c < 32 || c > 255) return 6 * textsize_;
        if (c > 175) c++;                     // _cp437 = false
        for (int8_t i = 0; i < 6; i++) {
          uint8_t line = i == 5 ? 0 : ::font[c * 5 + i];
          for (int8_t j = 0; j < 8; j++) {
            if (line & 0x1) {
              if (textsize_ == 1) drawPixel(x + i, y + j, textcolor_);
              else fillRect(x + i * textsize_, y + j * textsize_, textsize_, textsize_, textcolor_);
            }
            line >>= 1;
          }
        }
        return 6 * textsize_;
      }
      if (c < gfxFont_->first || c > gfxFont_->last) return 0;
      const GFXglyph* g = &gfxFont_->glyph[c - gfxFont_->first];
      const uint8_t* bitmap = gfxFont_->bitmap;
      uint32_t bo = g->bitmapOffset;
      const uint8_t w = g->width, h = g->height;
      const int8_t xo = g->xOffset, yo = g->yOffset;
      uint8_t bits = 0, bit = 0;
      uint16_t hpc = 0;
      for (uint8_t yy = 0; yy < h; yy++) {
        uint8_t xx;
        for (xx = 0; xx < w; xx++) {
          if (bit == 0) { bits = bitmap[bo++]; bit = 0x80; }
          if (bits & bit) hpc++;
          else if (hpc) { drawFastHLine(x + xo + xx - hpc, y + yo + yy, hpc, textcolor_); hpc = 0; }
          bit >>= 1;
        }
        if (hpc) { drawFastHLine(x + xo + xx - hpc, y + yo + yy, hpc, textcolor_); hpc = 0; }
      }
      return g->xAdvance * textsize_;
    }
    if (font == 2) {
      if (c < 32 || c > 127) return 0;
      c -= 32;
      const uint8_t* data = chrtbl_f16[c];
      const int32_t width = widtbl_f16[c];
      const int32_t wb = (width + 6) / 8;
      for (int32_t i = 0; i < chr_hgt_f16; i++) {
        for (int32_t k = 0; k < wb; k++) {
          const uint8_t line = data[wb * i + k];
          for (int b = 0; b < 8; b++)
            if (line & (0x80 >> b))
              fillRect(x + (k * 8 + b) * textsize_, y + i * textsize_, textsize_, textsize_, textcolor_);
        }
      }
      return width * textsize_;
    }
    return 0;                                 // fonts 4+ are not used by the UI
  }

  std::vector<uint16_t> buf_;
  int w_ = 0, h_ = 0;
  int8_t bpp_ = 16;
  uint8_t textfont_ = 1, textsize_ = 1, textdatum_ = TL_DATUM;
  uint16_t textcolor_ = 0xFFFF, textbgcolor_ = 0xFFFF;
  const GFXfont* gfxFont_ = nullptr;
  int8_t glyph_ab_ = 0, glyph_bb_ = 0;
};
