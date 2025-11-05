// nRF24_ChatBidireccional.ino
#include <SPI.h>
#include <RF24.h>

#define PIN_CE  7
#define PIN_CSN 8
RF24 radio(PIN_CE, PIN_CSN);

// ==== CONFIGURA AQUÍ ====
// Node B
const bool IS_A = false;
// ========================

// Direcciones (5 bytes). Cada uno "escucha" su propia dirección y "escribe" a la del par.
const byte ADDR_A[6] = "NodeA";
const byte ADDR_B[6] = "NodeB";

const uint8_t PIPE_RX = 1;         // pipe para lectura
const size_t MAX_MSG = 30;         // máximo de caracteres por mensaje (nRF24 = 32 bytes)
char inputBuf[64];                  // buffer para texto de Serial (permitimos teclear >30; se recorta)
size_t inLen = 0;

void setup() {
  Serial.begin(115200);
  while (!Serial) { ; }

  if (!radio.begin()) {
    Serial.println(F("Fallo radio.begin(). Revisa 3.3V/cables/capacitor."));
    while (1);
  }

  radio.setPALevel(RF24_PA_LOW);      // si hay cortes, prueba RF24_PA_MIN; si necesitas alcance, RF24_PA_HIGH (con buen 3.3V)
  radio.setDataRate(RF24_1MBPS);      // 250KBPS mejora alcance/ruido; 2MBPS es mas sensible a errores
  radio.setRetries(5, 15);            // auto-ack: delay,retries
  radio.setAutoAck(true);
  radio.enableDynamicPayloads();      // para ajustar payload real enviado

  // Rol: este nodo lee en su dirección y escribe en la del peer
  const byte* MY_ADDR   = IS_A ? ADDR_A : ADDR_B;
  const byte* PEER_ADDR = IS_A ? ADDR_B : ADDR_A;

  radio.openReadingPipe(PIPE_RX, MY_ADDR);
  radio.openWritingPipe(PEER_ADDR);

  radio.startListening();

  Serial.println(F("\n=== nRF24 Chat Bidireccional ==="));
  Serial.print(F("Este nodo es: ")); Serial.println(IS_A ? F("A") : F("B"));
  Serial.println(F("Escribe un mensaje y presiona ENTER para enviarlo."));
  Serial.println(F("(Max 30 caracteres por mensaje)\n"));
}

void loop() {
  // 1) Recibir mensajes de radio (no bloqueante)
  if (radio.available()) {
    char rxBuf[33] = {0}; // 32 + null
    uint8_t len = radio.getDynamicPayloadSize();
    if (len > 0 && len <= 32) {
      radio.read(rxBuf, len);
      rxBuf[len] = '\0';
      Serial.print(F("[Peer] ")); Serial.println(rxBuf);
    } else {
      // Limpieza si payload inválido
      radio.flush_rx();
    }
  }

  // 2) Leer del Serial (construir mensaje hasta ENTER)
  while (Serial.available()) {
    char c = (char)Serial.read();

    if (c == '\r') {
      // ignorar CR (Windows)
      continue;
    }

    if (c == '\n') {
      // Tenemos una línea lista para enviar
      enviarMensaje(inputBuf, inLen);
      inLen = 0;
      inputBuf[0] = '\0';
    } else {
      // Acumular, con límite razonable del buffer
      if (inLen < sizeof(inputBuf) - 1) {
        inputBuf[inLen++] = c;
        inputBuf[inLen] = '\0';
      }
    }
  }
}

// Envía hasta MAX_MSG chars. Si hay más, recorta y avisa por Serial.
void enviarMensaje(const char* msg, size_t len) {
  if (len == 0) return;

  // Recortar a MAX_MSG y preparar payload
  char tx[32];
  size_t sendLen = (len > MAX_MSG) ? MAX_MSG : len;
  memcpy(tx, msg, sendLen);

  // Volver a escuchar después de transmitir (half-duplex)
  radio.stopListening();
  bool ok = radio.write(tx, sendLen);
  radio.startListening();

  if (ok) {
    Serial.print(F("[Yo]   "));
    // Mostrar exactamente lo que fue (posible recorte)
    for (size_t i = 0; i < sendLen; i++) Serial.print(tx[i]);
    if (len > MAX_MSG) Serial.print(F(" ...[RECORTADO]"));
    Serial.println();
  } else {
    Serial.println(F("(!) Envio falló (no ACK). Acerca los modulos o baja dataRate/PA."));
  }
}
