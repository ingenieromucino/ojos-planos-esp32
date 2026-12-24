// Voltaje de la pila. Pin y divisor confirmados en el demo oficial (06_lvgl_battery) y en
// el plano de Waveshare: BAT_ADC en GPIO 5, a traves de 200K/100K (un tercio del voltaje).
// La placa no le avisa al programa si esta cargando: eso solo lo muestra su foquito rojo.
#pragma once

namespace bateria {
void begin();
int millivolts();  // ultima medicion; 0 = todavia no hay
}
