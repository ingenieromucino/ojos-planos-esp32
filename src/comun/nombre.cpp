#include "nombre.h"

#include <esp_partition.h>
#include <monito.h>

namespace nombre {
bool leer(char* out) {
  uint8_t raw[monito::NAME_SECTOR];
  const esp_partition_t* p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, esp_partition_subtype_t(0x40), "nombre");
  return p && esp_partition_read(p, 0, raw, sizeof raw) == ESP_OK && monito::readName(raw, out);
}
}  // namespace nombre
