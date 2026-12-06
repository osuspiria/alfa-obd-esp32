// Alfa 159 1.9 JTDM — protótipo de verificação pré-partida.
// ESP32 (clássico, WROOM-32) <-Bluetooth SPP-> vLinker MS <-OBD/CAN-> centralina Bosch EDC16.
//
// Só LÊ dados: modos 01 e 03 e comandos AT do adaptador. Nunca envia 04 (apagar erros) nem
// pedidos de escrita/ativação. Resultado na porta série (115200).

#include <Arduino.h>
#include <BluetoothSerial.h>

#include "config.h"
#include "elm.h"
#include "obd_parse.h"

#if !defined(CONFIG_BT_ENABLED) || !defined(CONFIG_BLUEDROID_ENABLED)
#error "Bluetooth clássico indisponível: esta placa não é um ESP32 clássico (S3/C3 não têm SPP)."
#endif

BluetoothSerial bt;
Elm elm(bt);

enum class Res { OK, AVISO, FALHA, ND };
static const char* resTxt(Res r) {
  switch (r) {
    case Res::OK: return "OK   ";
    case Res::AVISO: return "AVISO";
    case Res::FALHA: return "FALHA";
    default: return "N/D  ";
  }
}

struct Check {
  const char* nome;
  Res res = Res::ND;
  String detalhe;
};

static Check checks[] = {{"Bateria (ignicao)", Res::ND, ""},
                         {"Codigos de avaria", Res::ND, ""},
                         {"Tensao de carga", Res::ND, ""},
                         {"Pressao do rail", Res::ND, ""}};
enum { C_BATT, C_DTC, C_CHARGE, C_RAIL, C_COUNT };

static void report(int i) { Serial.printf("[%s] %-18s %s\n", resTxt(checks[i].res), checks[i].nome, checks[i].detalhe.c_str()); }

// ---------- ligação ----------

static bool connectAdapter() {
  bt.begin("alfa-esp32", true);  // modo master
  bt.setPin(ADAPTER_PIN);
  Serial.println("A ligar ao adaptador...");
#ifdef ADAPTER_MAC
  uint8_t mac[6];
  sscanf(ADAPTER_MAC, "%hhx:%hhx:%hhx:%hhx:%hhx:%hhx", &mac[0], &mac[1], &mac[2], &mac[3], &mac[4], &mac[5]);
  bool ok = bt.connect(mac);
#else
  bool ok = bt.connect(ADAPTER_NAME);
#endif
  Serial.println(ok ? "Bluetooth ligado." : "Nao consegui ligar por Bluetooth (nome/MAC/PIN? adaptador em modo BLE?).");
  return ok;
}

// ---------- leituras ----------

static bool readPid(uint8_t pid, std::vector<uint8_t>& out) {
  char cmd[8];
  snprintf(cmd, sizeof cmd, "01%02X", pid);
  std::string r = elm.send(cmd, ELM_TIMEOUT_MS);
  return !obd::isError(r) && obd::dataBytes(r, 0x01, pid, out);
}

static int readRpm() {
  std::vector<uint8_t> b;
  return readPid(0x0C, b) ? obd::rpm(b) : -1;
}

static float readVoltage() { return obd::parseVoltage(elm.send("ATRV", ELM_TIMEOUT_MS)); }

// ---------- verificações ----------

static void checkBattery() {
  float v = readVoltage();
  Check& c = checks[C_BATT];
  if (v < 0) { c.res = Res::ND; c.detalhe = "sem leitura (ATRV)"; return; }
  c.detalhe = String(v, 2) + " V";
  c.res = v >= BATT_OK_MIN ? Res::OK : (v >= BATT_WARN_MIN ? Res::AVISO : Res::FALHA);
  if (c.res != Res::OK) c.detalhe += v >= BATT_WARN_MIN ? " (bateria fraca?)" : " (bateria descarregada)";
}

static void checkDtcs() {
  Check& c = checks[C_DTC];
  std::vector<uint8_t> b;
  obd::MilStatus mil{false, -1};
  if (readPid(0x01, b)) mil = obd::milStatus(b);

  std::string r = elm.send("03", ELM_TIMEOUT_MS * 2);
  if (r.empty() || (obd::isError(r) && r.find("NO DATA") == std::string::npos)) {
    c.res = Res::ND; c.detalhe = "sem resposta ao modo 03";
    return;
  }
  auto codes = obd::parseDtcs(r);
  if (codes.empty()) {
    c.res = mil.mil ? Res::AVISO : Res::OK;
    c.detalhe = mil.mil ? "luz de avaria acesa mas sem codigos no modo 03" : "sem codigos";
    return;
  }
  c.res = Res::FALHA;
  c.detalhe = String((int)codes.size()) + ":";
  for (auto& code : codes) c.detalhe += " " + String(code.c_str());
  if (mil.mil) c.detalhe += " (luz acesa)";
}

static bool waitEngineStart() {
  Serial.println("\nArranca o motor (a esperar ate " + String(WAIT_ENGINE_START_MS / 1000) + " s)...");
  const unsigned long start = millis();
  elm.trace = false;
  while (millis() - start < WAIT_ENGINE_START_MS) {
    int r = readRpm();
    if (r >= ENGINE_RUNNING_RPM) {
      elm.trace = true;
      Serial.printf("Motor a trabalhar: %d rpm\n", r);
      return true;
    }
    delay(500);
  }
  elm.trace = true;
  return false;
}

static void checkCharging() {
  float v = readVoltage();
  Check& c = checks[C_CHARGE];
  if (v < 0) { c.res = Res::ND; c.detalhe = "sem leitura"; return; }
  c.detalhe = String(v, 2) + " V";
  if (v < CHARGE_OK_MIN) { c.res = Res::FALHA; c.detalhe += " (alternador nao carrega?)"; }
  else if (v > CHARGE_OK_MAX) { c.res = Res::AVISO; c.detalhe += " (tensao alta)"; }
  else c.res = Res::OK;
}

static void checkRail() {
  Check& c = checks[C_RAIL];
  std::vector<uint8_t> bm;
  if (!readPid(0x20, bm) || !obd::pidSupported(bm, 0x20, 0x23)) {
    c.res = Res::ND;
    c.detalhe = "PID 23 nao suportado: precisa do pedido Bosch (ver guia AlfaOBD)";
    return;
  }
  // Média de algumas leituras ao ralenti
  float sum = 0; int n = 0;
  for (int i = 0; i < 5; ++i) {
    std::vector<uint8_t> b;
    if (readPid(0x23, b)) { sum += obd::railPressureBar(b); ++n; }
    delay(300);
  }
  if (!n) { c.res = Res::ND; c.detalhe = "sem leitura"; return; }
  float bar = sum / n;
  c.detalhe = String(bar, 0) + " bar (min " + String(RAIL_MIN_IDLE_BAR, 0) + ", provisorio)";
  c.res = bar >= RAIL_MIN_IDLE_BAR ? Res::OK : Res::AVISO;
}

// ---------- programa ----------

void setup() {
  Serial.begin(SERIAL_BAUD);
  delay(500);
  Serial.println("\n=== Alfa 159 — verificacao pre-partida ===");

  if (!connectAdapter()) return;
  if (!elm.init(OBD_PROTOCOL, ELM_TIMEOUT_MS)) {
    Serial.println("O adaptador nao respondeu ou nao encontrou a centralina. Ignicao ligada?");
    return;
  }
  Serial.println("Protocolo: " + String(elm.send("ATDP", ELM_TIMEOUT_MS).c_str()));

  Serial.println("\n--- Testes com ignicao ligada ---");
  checkBattery(); report(C_BATT);
  checkDtcs(); report(C_DTC);

  if (waitEngineStart()) {
    delay(RAIL_SETTLE_MS);
    Serial.println("\n--- Testes com motor a trabalhar ---");
    checkCharging(); report(C_CHARGE);
    checkRail(); report(C_RAIL);
  } else {
    Serial.println("Motor nao arrancou no tempo previsto: testes com motor ficam N/D.");
  }

  int falhas = 0, avisos = 0;
  for (int i = 0; i < C_COUNT; ++i) {
    if (checks[i].res == Res::FALHA) ++falhas;
    if (checks[i].res == Res::AVISO) ++avisos;
  }
  Serial.println("\n=== Resumo ===");
  for (int i = 0; i < C_COUNT; ++i) report(i);
  Serial.printf("\n%s\n", falhas ? "NAO OK — ver falhas acima" : (avisos ? "OK com avisos" : "TUDO OK, boa viagem"));
}

void loop() {
  // Modo monitor simples: rotações e tensão a cada 2 s, para ver se a ligação se mantém.
  static unsigned long last = 0;
  if (bt.connected() && millis() - last > 2000) {
    last = millis();
    elm.trace = false;
    Serial.printf("rpm=%d  V=%.2f\n", readRpm(), readVoltage());
  }
}
