// Interpretação das respostas do ELM327 (vLinker MS).
// Sem dependências do Arduino: compila e testa no PC (pio test -e native).
#pragma once

#include <stdint.h>
#include <string>
#include <vector>

namespace obd {

// Limpa a resposta: tira espaços, '>', ecos, "SEARCHING...", "BUS INIT", linhas vazias.
// Devolve as linhas úteis em maiúsculas.
std::vector<std::string> cleanLines(const std::string& raw);

// true se a resposta é um erro do ELM ("NO DATA", "CAN ERROR", "?", "UNABLE TO CONNECT"...).
bool isError(const std::string& raw);

// "12.4V" -> 12.4 ; devolve -1 se não conseguir ler.
float parseVoltage(const std::string& raw);

// Extrai os bytes de dados de uma resposta a um pedido modo 01/09/22.
// Ex.: pedido 010C, resposta "41 0C 1A F8" -> {0x1A, 0xF8}.
// Aceita várias ECUs a responder (usa a primeira resposta válida) e cabeçalhos CAN (ATH1).
bool dataBytes(const std::string& raw, uint8_t mode, uint8_t pid, std::vector<uint8_t>& out);

// Rotações (PID 0C): ((A*256)+B)/4
int rpm(const std::vector<uint8_t>& b);

// Pressão do rail, PID 23 (diesel, relativa à atmosfera): ((A*256)+B)*10 kPa -> bar
float railPressureBar(const std::vector<uint8_t>& b);

// PIDs suportados (0100, 0120, ...): bitmap de 4 bytes; base = 0x00, 0x20, ...
bool pidSupported(const std::vector<uint8_t>& bitmap, uint8_t base, uint8_t pid);

// Estado da luz de avaria e n.º de códigos (PID 01): A bit7 = MIL, A bits0-6 = n.º DTC
struct MilStatus { bool mil; int count; };
MilStatus milStatus(const std::vector<uint8_t>& b);

// Códigos de avaria do modo 03 (ou 07): "43 01 33 00 00 00 00" -> {"P0133"}
// Aceita resposta com ou sem o byte de contagem (CAN põe o n.º de códigos a seguir ao 43).
std::vector<std::string> parseDtcs(const std::string& raw, uint8_t responseMode = 0x43);

// Converte 2 bytes num código: 0x01,0x33 -> "P0133"
std::string dtcFromBytes(uint8_t a, uint8_t b);

}  // namespace obd
