# Monito de escritorio

Un monito con ojos animados, hora, fecha y clima para la placa **Waveshare ESP32-S3-LCD-2**.
Se prueba y se instala desde el navegador: **https://ingenieromucino.github.io/ojos-planos-esp32/**

## Uso

| Botón BOOT | Qué hace |
|---|---|
| Toque corto | Siguiente pantalla: monito, tablero, concentración, recordatorios, ojos, disfraz, cumpleaños, cuenta regresiva, pila, celular |
| 1 segundo | Siguiente emoción: normal, feliz, sorprendido, enojado, sueño. En concentración, empieza o detiene; en recordatorios, elige cada cuánto; en ojos y disfraz, cambia; en cumpleaños y cuenta regresiva, elige la fecha; en celular, cambia el código QR |

| Movimiento | Qué hace |
|---|---|
| Sacudirlo | Se marea y luego se enoja |
| Ponerlo de cabeza | La imagen se endereza |
| Inclinarlo | Mira hacia ese lado; si lo dejas así, se acostumbra en unos segundos |
| Pantalla hacia la mesa | Se duerme y baja el brillo; al levantarlo despierta sorprendido |

Concentración (técnica pomodoro): 25 minutos de trabajo y 5 de descanso (15 cada cuatro). Avisa con la pantalla y sigue corriendo
aunque cambies de pantalla. 
Recordatorios: agua, estirarse y descansar la vista, por turnos, cada 30, 60 o 90 minutos. Vienen apagados y la
elección se guarda en la placa. Solo salen sobre el monito y se quedan hasta tocar BOOT (máximo 2 minutos). Esperan si estás en los 25 minutos de trabajo, si es de noche o si está boca abajo.

El tablero alterna el clima de hoy, el de mañana y un aviso de paraguas si hay
50% o más de probabilidad de lluvia. 

Para elegir una fecha: mantén BOOT, cambia el mes con toques cortos, mantén para pasar al día y mantén para guardar.
Después de diciembre está la opción de quitarla. Las fechas se guardan solo en la placa. Las pantallas de ajustes
regresan solas al monito a los 30 segundos.

Con una pila LiPo de 3.7 V conectada, la pantalla de pila muestra cuánta queda (aproximado). Con 15% o menos el monito se ve
cansado, enseña el porcentaje y baja la luz. La placa no le avisa al programa si está cargando.

La pantalla de celular muestra un código QR. Al escanearlo se abre una página que sirve la propia placa (`src/celular.*`), para mandarle
mensajes de hasta 60 letras y cambiar emoción, pantalla, ajustes y nombre. Funciona solo en el mismo WiFi.

El nombre se escribe en la página antes de instalar y el monito se presenta con él. Va por USB a un sector propio de
la memoria (`web/nombre.js`, partición `nombre`); no pasa por el repositorio ni por internet.

Se disfraza solo según la fecha: Navidad (1 de diciembre al 6 de enero), Año Nuevo (31 de diciembre y 1 de enero),
14 de febrero, fiestas patrias (13 al 16 de septiembre) y Día de Muertos (31 de octubre al 2 de noviembre) y tu cumpleaños.
También se puede fijar uno en la pantalla de disfraz.

De 11 pm a 7 am baja el brillo y le da sueño. Si eliges otra emoción a esas horas, dura 30 segundos.
Sin WiFi el monito funciona; faltan la hora y el clima.

## WiFi y privacidad

No hay redes ni contraseñas en este repositorio. La clave se manda por USB (Improv Serial) y se guarda
en la memoria de la placa solo si logró conectar. Esa memoria no está cifrada: antes de regalar la
placa, reinstala marcando *Erase device*. Actualizar sin marcarlo conserva el WiFi.

El control por celular pide una clave de 12 letras al azar que crea cada placa y que solo viaja en el código QR. Quien lo
escanee y esté en el mismo WiFi puede manejar al monito. Para sacar a todos, mantén BOOT un segundo en esa pantalla y el código cambia.
Va por HTTP sin cifrar dentro de la red de casa; no permite ver ni cambiar el WiFi.

## Pines

Confirmados con el [demo oficial](https://files.waveshare.com/wiki/ESP32-S3-LCD-2/ESP32-S3-LCD-2-Demo.zip) de Waveshare:
SCLK 39, MOSI 38, CS 45, DC 42, luz 1, BOOT 0, CS de la microSD 41, sensor QMI8658 en SDA 48 y SCL 47 (0x6B). La pantalla no tiene pin de reset propio en el demo (-1).

## Cómo está hecho

- `lib/monito/`: dibujo, animación, botón y modo noche, en C++ sin dependencias.
- `src/`: lo propio de la placa (pantalla, sensor, WiFi, Improv, hora, clima, control por celular).
- `simulador/` y `web/`: la página. El simulador es `lib/monito` compilado a WebAssembly.
- `pruebas/`: pruebas sin placa.
- `.github/workflows/publicar.yml`: compila y prueba cada cambio; `main` se publica en Pages.

```bash
pip install platformio==6.2.0
FW_VERSION=dev pio run        # compila el firmware
scripts/build_wasm.sh         # compila el simulador (necesita clang y lld)
scripts/pruebas.sh            # pruebas
scripts/build_site.sh         # arma la página en _site/
```

## Créditos

Clima: [Open-Meteo](https://open-meteo.com/) (CC BY 4.0). Letra: Fredoka (SIL OFL 1.1).
Instalador: [ESP Web Tools](https://esphome.github.io/esp-web-tools/). Pantalla: [Arduino_GFX](https://github.com/moononournation/Arduino_GFX), la misma del demo de Waveshare.
