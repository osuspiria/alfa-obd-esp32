#include "elm.h"

std::string Elm::send(const char* cmd, unsigned long timeoutMs) {
  while (io_.available()) io_.read();  // descarta lixo antigo
  io_.print(cmd);
  io_.print('\r');

  std::string resp;
  const unsigned long start = millis();
  while (millis() - start < timeoutMs) {
    while (io_.available()) {
      char c = (char)io_.read();
      if (c == '>') {
        if (trace) Serial.printf("  > %-6s | %s\n", cmd, resp.c_str());
        return resp;
      }
      if (c != 0) resp += c;
    }
    delay(2);
  }
  if (trace) Serial.printf("  > %-6s | (timeout) %s\n", cmd, resp.c_str());
  return "";
}

bool Elm::init(const char* protocol, unsigned long timeoutMs) {
  // ATZ faz reset e demora mais; algumas cópias do ELM respondem só ao segundo pedido.
  if (send("ATZ", timeoutMs * 2).empty() && send("ATZ", timeoutMs * 2).empty()) return false;
  send("ATE0", timeoutMs);   // sem eco
  send("ATL0", timeoutMs);   // sem linefeeds extra
  send("ATS1", timeoutMs);   // com espaços (mais fácil de ler no log)
  send("ATH0", timeoutMs);   // sem cabeçalhos CAN
  send("ATAT1", timeoutMs);  // timing adaptativo
  send(protocol, timeoutMs);
  // Primeiro pedido OBD: com ATSP0 aqui é que o adaptador deteta o protocolo (pode demorar).
  return !send("0100", timeoutMs * 4).empty();
}
