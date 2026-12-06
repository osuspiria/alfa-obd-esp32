// Testes da interpretação das respostas, correm no PC: pio test -e native
#include <unity.h>

#include "../../src/obd_parse.cpp"

using namespace obd;

void setUp() {}
void tearDown() {}

void test_voltage() {
  TEST_ASSERT_FLOAT_WITHIN(0.01, 12.4, parseVoltage("12.4V\r\r>"));
  TEST_ASSERT_FLOAT_WITHIN(0.01, 14.1, parseVoltage("ATRV\r14.1V\r>"));
  TEST_ASSERT_EQUAL_FLOAT(-1, parseVoltage("?\r>"));
}

void test_rpm_with_searching_and_headers() {
  std::vector<uint8_t> b;
  TEST_ASSERT_TRUE(dataBytes("SEARCHING...\r41 0C 1A F8\r\r>", 0x01, 0x0C, b));
  TEST_ASSERT_EQUAL(1726, rpm(b));
  // com cabeçalhos CAN (ATH1): 7E8 04 41 0C 0B B8
  TEST_ASSERT_TRUE(dataBytes("7E8 04 41 0C 0B B8\r>", 0x01, 0x0C, b));
  TEST_ASSERT_EQUAL(750, rpm(b));
}

void test_no_data_is_error() {
  TEST_ASSERT_TRUE(isError("NO DATA\r\r>"));
  TEST_ASSERT_TRUE(isError("CAN ERROR\r>"));
  TEST_ASSERT_TRUE(isError(">"));
  TEST_ASSERT_FALSE(isError("41 0C 1A F8\r>"));
}

void test_rail_pressure() {
  std::vector<uint8_t> b;
  // 0x0BB8 = 3000 -> 30000 kPa = 300 bar
  TEST_ASSERT_TRUE(dataBytes("41 23 0B B8\r>", 0x01, 0x23, b));
  TEST_ASSERT_FLOAT_WITHIN(0.1, 300.0, railPressureBar(b));
}

void test_pid_supported() {
  // 0100 -> BE 1F A8 13 : PID 01 sim, 0C sim (bit 11), 23 fora do intervalo
  std::vector<uint8_t> bm = {0xBE, 0x1F, 0xA8, 0x13};
  TEST_ASSERT_TRUE(pidSupported(bm, 0x00, 0x01));
  TEST_ASSERT_TRUE(pidSupported(bm, 0x00, 0x0C));
  TEST_ASSERT_FALSE(pidSupported(bm, 0x00, 0x02));
  TEST_ASSERT_FALSE(pidSupported(bm, 0x00, 0x23));
  // 0120 -> bit para PID 23 = índice 2 -> 0x20 no 1.º byte
  std::vector<uint8_t> bm2 = {0x20, 0x00, 0x00, 0x00};
  TEST_ASSERT_TRUE(pidSupported(bm2, 0x20, 0x23));
}

void test_mil_status() {
  auto s = milStatus({0x83, 0x07, 0x65, 0x00});
  TEST_ASSERT_TRUE(s.mil);
  TEST_ASSERT_EQUAL(3, s.count);
  s = milStatus({0x00});
  TEST_ASSERT_FALSE(s.mil);
  TEST_ASSERT_EQUAL(0, s.count);
}

void test_dtcs() {
  // CAN com contagem: 43 02 01 33 04 01 -> P0133, P0401
  auto c = parseDtcs("43 02 01 33 04 01\r>");
  TEST_ASSERT_EQUAL(2, (int)c.size());
  TEST_ASSERT_EQUAL_STRING("P0133", c[0].c_str());
  TEST_ASSERT_EQUAL_STRING("P0401", c[1].c_str());
  // sem códigos
  TEST_ASSERT_EQUAL(0, (int)parseDtcs("43 00\r>").size());
  // formato antigo (sem contagem), padding a zeros
  c = parseDtcs("43 01 33 00 00 00 00\r>");
  TEST_ASSERT_EQUAL(1, (int)c.size());
  TEST_ASSERT_EQUAL_STRING("P0133", c[0].c_str());
  // classes C/B/U
  TEST_ASSERT_EQUAL_STRING("U0100", dtcFromBytes(0xC1, 0x00).c_str());
  TEST_ASSERT_EQUAL_STRING("C0035", dtcFromBytes(0x40, 0x35).c_str());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_voltage);
  RUN_TEST(test_rpm_with_searching_and_headers);
  RUN_TEST(test_no_data_is_error);
  RUN_TEST(test_rail_pressure);
  RUN_TEST(test_pid_supported);
  RUN_TEST(test_mil_status);
  RUN_TEST(test_dtcs);
  return UNITY_END();
}
