#include "obd_parse.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>

namespace obd {

namespace {

std::string upper(std::string s) {
  for (auto& c : s) c = (char)toupper((unsigned char)c);
  return s;
}

bool startsWith(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }

bool isHex(char c) { return isxdigit((unsigned char)c) != 0; }

// "41 0C 1A F8" ou "410C1AF8" -> bytes. Lê token a token, para que um cabeçalho CAN
// de 3 dígitos ("7E8") não desalinhe os pares seguintes; um token ímpar leva um 0 à esquerda.
std::vector<uint8_t> hexBytes(const std::string& line) {
  std::vector<uint8_t> out;
  std::string tok;
  auto flush = [&]() {
    if (tok.size() % 2) tok.insert(tok.begin(), '0');
    for (size_t i = 0; i + 1 < tok.size(); i += 2) out.push_back((uint8_t)strtol(tok.substr(i, 2).c_str(), nullptr, 16));
    tok.clear();
  };
  for (char c : line) {
    if (isHex(c)) tok += c;
    else flush();
  }
  flush();
  return out;
}

}  // namespace

std::vector<std::string> cleanLines(const std::string& raw) {
  std::vector<std::string> lines;
  std::string cur;
  auto flush = [&]() {
    std::string t;
    for (char c : cur)
      if (c != '>' && c != '\t') t += c;
    // trim
    size_t a = t.find_first_not_of(' ');
    size_t b = t.find_last_not_of(' ');
    t = (a == std::string::npos) ? "" : t.substr(a, b - a + 1);
    t = upper(t);
    if (!t.empty() && !startsWith(t, "SEARCHING") && !startsWith(t, "BUS INIT") && t != "OK")
      lines.push_back(t);
    cur.clear();
  };
  for (char c : raw) {
    if (c == '\r' || c == '\n') flush();
    else cur += c;
  }
  flush();
  return lines;
}

bool isError(const std::string& raw) {
  static const char* errs[] = {"NO DATA", "CAN ERROR", "UNABLE TO CONNECT", "BUS ERROR", "BUS BUSY",
                               "FB ERROR", "DATA ERROR", "STOPPED", "ERROR", "?", "BUFFER FULL"};
  for (auto& l : cleanLines(raw))
    for (auto* e : errs)
      if (l == e || startsWith(l, e)) return true;
  return cleanLines(raw).empty();
}

float parseVoltage(const std::string& raw) {
  for (auto& l : cleanLines(raw)) {
    std::string num;
    for (char c : l)
      if (isdigit((unsigned char)c) || c == '.') num += c;
    if (!num.empty() && l.find('V') != std::string::npos) return strtof(num.c_str(), nullptr);
  }
  return -1.0f;
}

bool dataBytes(const std::string& raw, uint8_t mode, uint8_t pid, std::vector<uint8_t>& out) {
  out.clear();
  const uint8_t resp = (uint8_t)(mode + 0x40);
  for (auto& l : cleanLines(raw)) {
    auto b = hexBytes(l);
    // Procura "resp pid" dentro da linha (salta cabeçalho CAN e byte de comprimento se existirem).
    for (size_t i = 0; i + 1 < b.size(); ++i) {
      if (b[i] == resp && b[i + 1] == pid) {
        out.assign(b.begin() + (long)i + 2, b.end());
        return !out.empty();
      }
    }
  }
  return false;
}

int rpm(const std::vector<uint8_t>& b) {
  if (b.size() < 2) return -1;
  return ((b[0] << 8) | b[1]) / 4;
}

float railPressureBar(const std::vector<uint8_t>& b) {
  if (b.size() < 2) return -1.0f;
  const float kpa = (float)((b[0] << 8) | b[1]) * 10.0f;
  return kpa / 100.0f;
}

bool pidSupported(const std::vector<uint8_t>& bitmap, uint8_t base, uint8_t pid) {
  if (bitmap.size() < 4 || pid <= base || pid > base + 0x20) return false;
  const int idx = pid - base - 1;  // bit 0 = PID base+1
  return (bitmap[idx / 8] >> (7 - idx % 8)) & 1;
}

MilStatus milStatus(const std::vector<uint8_t>& b) {
  if (b.empty()) return {false, -1};
  return {(b[0] & 0x80) != 0, b[0] & 0x7F};
}

std::string dtcFromBytes(uint8_t a, uint8_t b) {
  static const char sys[] = {'P', 'C', 'B', 'U'};
  char buf[8];
  snprintf(buf, sizeof buf, "%c%01X%01X%02X", sys[(a >> 6) & 3], (a >> 4) & 3, a & 0x0F, b);
  return buf;
}

std::vector<std::string> parseDtcs(const std::string& raw, uint8_t responseMode) {
  std::vector<std::string> codes;
  for (auto& l : cleanLines(raw)) {
    auto b = hexBytes(l);
    size_t i = 0;
    while (i < b.size() && b[i] != responseMode) ++i;  // salta cabeçalho
    if (i >= b.size()) continue;
    ++i;
    // Em CAN vem a contagem a seguir ao 43: o resto tem de ser par e a contagem bater certo.
    const size_t rest = b.size() - i;
    if (rest % 2 == 1 && b[i] * 2 == rest - 1) ++i;
    for (; i + 1 < b.size(); i += 2) {
      if (b[i] == 0 && b[i + 1] == 0) continue;
      codes.push_back(dtcFromBytes(b[i], b[i + 1]));
    }
  }
  return codes;
}

}  // namespace obd
