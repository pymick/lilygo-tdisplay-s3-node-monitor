#include "qr.h"
#include <qrcode.h>

namespace {

QrCode* s_target = nullptr;   // esp_qrcode_generate() hands the code to a callback

void copyOut(esp_qrcode_handle_t q) {
  const int n = esp_qrcode_get_size(q);
  if (n > QrCode::MAX) return;
  for (int y = 0; y < n; y++)
    for (int x = 0; x < n; x++) s_target->m[y * n + x] = esp_qrcode_get_module(q, x, y) ? 1 : 0;
  s_target->n = n;
}

}  // namespace

bool QrCode::make(const char* text, bool lowEcc) {
  esp_qrcode_config_t c;
  c.display_func = copyOut;
  c.max_qrcode_version = 6;
  c.qrcode_ecc_level = lowEcc ? ESP_QRCODE_ECC_LOW : ESP_QRCODE_ECC_MED;   // raised where it still fits
  n = 0;
  s_target = this;
  const bool ok = esp_qrcode_generate(&c, text) == ESP_OK && n > 0;
  s_target = nullptr;
  if (!ok) n = 0;
  return ok;
}
