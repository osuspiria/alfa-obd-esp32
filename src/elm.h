// Conversa em texto com um adaptador ELM327 (vLinker MS) através de qualquer Stream (Bluetooth).
#pragma once

#include <Arduino.h>

#include <string>

class Elm {
 public:
  explicit Elm(Stream& io) : io_(io) {}

  // Envia um comando ("ATRV", "010C"...) e devolve tudo até ao prompt '>'.
  // Devolve "" em timeout.
  std::string send(const char* cmd, unsigned long timeoutMs);

  // Sequência de arranque do adaptador. true se respondeu.
  bool init(const char* protocol, unsigned long timeoutMs);

  // Liga/desliga o eco dos comandos para a porta série (debug).
  bool trace = true;

 private:
  Stream& io_;
};
