// Configuração do protótipo. Mudar aqui, não no código.
#pragma once

// --- Adaptador ---------------------------------------------------------------
// Nome Bluetooth do adaptador (ver no telemóvel ao emparelhar). Ignorado se ADAPTER_MAC estiver definido.
#define ADAPTER_NAME "vLinker MS"
// Opcional, mais fiável que o nome: MAC do adaptador, ex. "AA:BB:CC:DD:EE:FF"
// #define ADAPTER_MAC "AA:BB:CC:DD:EE:FF"
#define ADAPTER_PIN "1234"

// Protocolo: "ATSP0" = automático. O 1.9 JTDM (Bosch EDC16) deve ser CAN 11 bit 500 kbit/s = "ATSP6".
// Começar com 0; se a deteção for lenta ou falhar, experimentar 6.
#define OBD_PROTOCOL "ATSP0"

// --- Verificação pré-partida -------------------------------------------------
// Bateria com igniçao ligada e motor parado (V)
#define BATT_OK_MIN 12.4f
#define BATT_WARN_MIN 12.0f
// Tensão de carga com o motor a trabalhar (V)
#define CHARGE_OK_MIN 13.5f
#define CHARGE_OK_MAX 14.8f

// Pressão do rail ao ralenti (bar). VALOR PROVISÓRIO: confirmar no AlfaOBD com o motor quente.
#define RAIL_MIN_IDLE_BAR 200.0f

// Quanto tempo esperar que o motor arranque depois dos testes de igniçao (ms)
#define WAIT_ENGINE_START_MS 90000UL
// Rotações a partir das quais se considera o motor a trabalhar
#define ENGINE_RUNNING_RPM 400
// Depois do arranque, esperar este tempo antes de medir o rail (ms)
#define RAIL_SETTLE_MS 5000UL

// --- Diversos ----------------------------------------------------------------
#define ELM_TIMEOUT_MS 3000UL
#define SERIAL_BAUD 115200
