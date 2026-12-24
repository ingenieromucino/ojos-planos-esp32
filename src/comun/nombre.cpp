#include "nombre.h"

#include <Preferences.h>
#include <esp_partition.h>
#include <monito.h>

namespace nombre {
static const esp_partition_t* find() {
  return esp_partition_find_first(ESP_PARTITION_TYPE_DATA, esp_partition_subtype_t(0x40), "nombre");
}

bool leer(char* out) {
  uint8_t raw[monito::NAME_SECTOR];
  const esp_partition_t* p = find();
  return p && esp_partition_read(p, 0, raw, sizeof raw) == ESP_OK && monito::readName(raw, out);
}

bool guardar(const char* name) {
  uint8_t raw[monito::NAME_SECTOR];
  monito::writeName(name, raw);
  const esp_partition_t* p = find();
  if (!p) return false;
  Preferences a;  // ya nacio: con el nombre nuevo no vuelve a nacer
  if (a.begin("ajustes", false)) a.putString("nacio", name), a.end();
  return esp_partition_erase_range(p, 0, p->size) == ESP_OK && esp_partition_write(p, 0, raw, sizeof raw) == ESP_OK;
}
}  // namespace nombre
