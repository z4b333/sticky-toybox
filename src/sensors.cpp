#include "sensors.h"

#include "board_pins.h"

#ifndef TOYBOX_HOST
#include <Wire.h>
#endif

// Register maps, from the datasheets. Nothing here has met real hardware yet;
// if a chip misbehaves on the bench, docs/BRINGUP.md section 5b is the place
// its symptoms are catalogued.
namespace sensors {
namespace {

constexpr uint8_t ADDR_GAUGE = 0x55;   // BQ27220
constexpr uint8_t ADDR_RTC = 0x51;     // PCF8563
constexpr uint8_t ADDR_SHT = 0x44;     // SHT40
constexpr uint8_t ADDR_IMU = 0x6A;     // LSM6DS3TR-C, SA0 low

bool g_gauge = false, g_rtc = false, g_sht = false, g_imu = false;
int g_orientation = 0;
#ifdef TOYBOX_HOST
int g_hostBattery = -1;
bool g_hostCharging = false;
#endif

#ifndef TOYBOX_HOST

bool probe(uint8_t addr) {
  Wire1.beginTransmission(addr);
  return Wire1.endTransmission() == 0;
}

// d78: three tries, 20 ms apart. One missed answer at boot used to mean a
// sensor was absent until the next power-on.
bool probeRetry(uint8_t addr) {
  for (int i = 0; i < 3; i++) {
    if (probe(addr)) return true;
    delay(20);
  }
  return false;
}

// d78 (owner, 1 Dec 2026): after an install over USB the Sticky came up with
// "The clock is not set yet" until it was switched off and on. The flasher
// resets the ESP32 by its EN line while the firmware may be half way through
// a read on this bus; the chip that was answering keeps SDA held low, waiting
// for clocks that never come, and every probe after the restart fails. A
// power-on resets the chips too, which is why switching off and on cured it.
// The standard way out: clock SCL by hand until the stuck chip lets go of
// SDA (nine clocks covers a whole byte and its ACK), then a STOP.
bool busClear() {
  pinMode(PIN_SENS_SDA, INPUT_PULLUP);
  pinMode(PIN_SENS_SCL, INPUT_PULLUP);
  delayMicroseconds(10);
  if (digitalRead(PIN_SENS_SDA) == HIGH && digitalRead(PIN_SENS_SCL) == HIGH) return false;
  pinMode(PIN_SENS_SCL, OUTPUT_OPEN_DRAIN);
  for (int i = 0; i < 9 && digitalRead(PIN_SENS_SDA) == LOW; i++) {
    digitalWrite(PIN_SENS_SCL, LOW);
    delayMicroseconds(5);
    digitalWrite(PIN_SENS_SCL, HIGH);
    delayMicroseconds(5);
  }
  // STOP: SDA low to high while SCL is high.
  pinMode(PIN_SENS_SDA, OUTPUT_OPEN_DRAIN);
  digitalWrite(PIN_SENS_SDA, LOW);
  delayMicroseconds(5);
  digitalWrite(PIN_SENS_SCL, HIGH);
  delayMicroseconds(5);
  digitalWrite(PIN_SENS_SDA, HIGH);
  delayMicroseconds(5);
  pinMode(PIN_SENS_SDA, INPUT_PULLUP);
  pinMode(PIN_SENS_SCL, INPUT_PULLUP);
  return true;
}

// d78: a sensor that did not answer at boot is asked again, at most once a
// minute, by the call that wants it -- so the clock appears on its own
// instead of needing a restart.
bool recheck(bool& present, uint8_t addr, uint32_t& lastTry) {
  if (present) return true;
  const uint32_t now = millis();
  if (lastTry != 0 && now - lastTry < 60000) return false;
  lastTry = now ? now : 1;
  present = probe(addr);
  if (present) Serial.printf("sensors: 0x%02x answered late\n", addr);
  return present;
}
uint32_t g_rtcTry = 0, g_shtTry = 0, g_gaugeTry = 0;

bool readRegs(uint8_t addr, uint8_t reg, uint8_t* buf, int n) {
  Wire1.beginTransmission(addr);
  Wire1.write(reg);
  if (Wire1.endTransmission(false) != 0) return false;
  if ((int)Wire1.requestFrom((int)addr, n) != n) return false;
  for (int i = 0; i < n; i++) buf[i] = Wire1.read();
  return true;
}

bool writeReg(uint8_t addr, uint8_t reg, uint8_t val) {
  Wire1.beginTransmission(addr);
  Wire1.write(reg);
  Wire1.write(val);
  return Wire1.endTransmission() == 0;
}

// BQ27220 standard commands are little-endian 16-bit reads.
int gauge16(uint8_t cmd) {
  uint8_t b[2];
  if (!readRegs(ADDR_GAUGE, cmd, b, 2)) return -1;
  return b[0] | (b[1] << 8);
}

uint8_t bcd(uint8_t v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }
uint8_t unbcd(uint8_t v) { return (uint8_t)(((v >> 4) * 10) + (v & 0x0F)); }

// SHT4x CRC-8, poly 0x31, init 0xFF.
uint8_t shtCrc(const uint8_t* d) {
  uint8_t crc = 0xFF;
  for (int i = 0; i < 2; i++) {
    crc ^= d[i];
    for (int b = 0; b < 8; b++) crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x31) : (uint8_t)(crc << 1);
  }
  return crc;
}

#endif  // !TOYBOX_HOST

}  // namespace

void begin() {
#ifndef TOYBOX_HOST
  const bool cleared = busClear();
  Wire1.begin(PIN_SENS_SDA, PIN_SENS_SCL, 400000);
  if (cleared) Serial.println("sensors: the bus was held; clocked it free");
  g_gauge = probe(ADDR_GAUGE);
  // Seen absent on two real boots and present after a restart both times: the
  // BQ27220 is still waking when the bus first asks. One retry after its
  // datasheet-scale settling time costs 60 ms on the boots where it is needed
  // and nothing when it is not.
  if (!g_gauge) {
    delay(60);
    g_gauge = probeRetry(ADDR_GAUGE);
  }
  g_rtc = probeRetry(ADDR_RTC);
  g_sht = probeRetry(ADDR_SHT);
  g_imu = probeRetry(ADDR_IMU);
  pinMode(PIN_CHARGE_STATE, INPUT);
  if (g_imu) {
    // CTRL1_XL (0x10): 26 Hz, +/-2 g. Low rate is plenty for orientation and
    // keeps the chip near its floor current.
    writeReg(ADDR_IMU, 0x10, 0x20);
  }
  Serial.printf("sensors: gauge %d rtc %d sht %d imu %d\n", g_gauge, g_rtc, g_sht, g_imu);
#endif
}

bool batteryPresent() { return g_gauge; }
bool clockPresent() { return g_rtc; }
bool climatePresent() { return g_sht; }
bool imuPresent() { return g_imu; }

#ifdef TOYBOX_HOST

// The host harness runs with every sensor absent, plus setters the tests use
// to fake presence where a guard needs it.
// The battery icon is only drawn when a gauge answers, so with every sensor
// absent the harness never rendered it at all -- which is how it reached
// hardware unlooked at. These let a guard put a number on it.
int batteryPercent() { return g_hostBattery; }
int batteryMillivolts() { return -1; }
bool charging() { return g_hostCharging; }
static bool g_hostClockSet = false;
void hostSetBattery(int pct, bool chg) {
  g_hostBattery = pct;
  g_hostCharging = chg;
}
bool clockValid() { return g_hostClockSet; }
static int g_hostMinute = 41;
bool readClock(Clock& out) {
  if (!g_hostClockSet) return false;
  out = Clock{};
  out.hour = 9;
  out.minute = g_hostMinute;   // 41: the hour every product shot keeps
  out.day = 10;
  out.month = 8;
  out.year = 2026;
  return true;
}
void hostSetClock(bool on) { g_hostClockSet = on; }
void hostSetMinute(int m) { g_hostMinute = m; }
bool setClock(const Clock&) { return false; }
bool setClockFromEpochMs(int64_t) { return false; }
static bool g_hostSht = false, g_hostBatT = false;
static int g_hostT = 0, g_hostRh = 0, g_hostBt = 0;
static int g_hax = 0, g_hay = -16384, g_haz = 0;
void hostSetClimate(bool on, int t, int rh) {
  g_hostSht = on;
  g_hostT = t;
  g_hostRh = rh;
}
void hostSetBatteryTemp(bool on, int t) {
  g_hostBatT = on;
  g_hostBt = t;
}
bool batteryTemp(int& t) {
  if (!g_hostBatT) return false;
  t = g_hostBt;
  return true;
}
bool readClimate(int& t, int& rh) {
  if (!g_hostSht) return false;
  t = g_hostT;
  rh = g_hostRh;
  return true;
}
void hostSetAccel(int ax, int ay, int az) {
  g_hax = ax;
  g_hay = ay;
  g_haz = az;
}
bool readAccel(int& ax, int& ay) {
  if (!g_imu) return false;
  ax = g_hax;
  ay = g_hay;
  return true;
}
bool readAccel3(int& ax, int& ay, int& az) {
  if (!g_imu) return false;
  ax = g_hax;
  ay = g_hay;
  az = g_haz;
  return true;
}
int orientation() { return g_orientation; }
void hostSetOrientation(int o) { g_orientation = o; }
void hostSetImu(bool on) { g_imu = on; }

#else

int batteryPercent() {
  if (!recheck(g_gauge, ADDR_GAUGE, g_gaugeTry)) return -1;
  const int soc = gauge16(0x2C);  // StateOfCharge, percent
  return (soc >= 0 && soc <= 100) ? soc : -1;
}

int batteryMillivolts() {
  if (!g_gauge) return -1;
  const int mv = gauge16(0x08);  // Voltage, mV
  return (mv > 2000 && mv < 5000) ? mv : -1;
}

bool charging() {
  // CHARGE_STATE comes from the BQ25616 charger. Polarity is unverified on
  // hardware; if the icon reads backwards on the bench, flip here.
  return digitalRead(PIN_CHARGE_STATE) == LOW;
}

bool clockValid() {
  if (!recheck(g_rtc, ADDR_RTC, g_rtcTry)) return false;
  uint8_t sec;
  if (!readRegs(ADDR_RTC, 0x02, &sec, 1)) return false;
  return (sec & 0x80) == 0;  // VL flag: set = oscillator stopped, time is junk
}

bool readClock(Clock& out) {
  if (!recheck(g_rtc, ADDR_RTC, g_rtcTry)) return false;
  uint8_t b[7];
  if (!readRegs(ADDR_RTC, 0x02, b, 7)) return false;
  if (b[0] & 0x80) return false;  // VL: never been set (or battery blipped)
  out.second = unbcd(b[0] & 0x7F);
  out.minute = unbcd(b[1] & 0x7F);
  out.hour = unbcd(b[2] & 0x3F);
  out.day = unbcd(b[3] & 0x3F);
  out.month = unbcd(b[5] & 0x1F);
  out.year = (uint16_t)(2000 + unbcd(b[6]));
  return true;
}

bool setClock(const Clock& c) {
  if (!g_rtc) {  // a clock being set is worth asking for straight away
    g_rtcTry = 0;
    if (!recheck(g_rtc, ADDR_RTC, g_rtcTry)) return false;
  }
  Wire1.beginTransmission(ADDR_RTC);
  Wire1.write(0x02);
  Wire1.write(bcd(c.second));  // writing seconds also clears the VL flag
  Wire1.write(bcd(c.minute));
  Wire1.write(bcd(c.hour));
  Wire1.write(bcd(c.day));
  Wire1.write(0);  // weekday, unused
  Wire1.write(bcd(c.month));
  Wire1.write(bcd((uint8_t)(c.year % 100)));
  return Wire1.endTransmission() == 0;
}

bool setClockFromEpochMs(int64_t localEpochMs) {
  // Civil-from-days, Howard Hinnant's algorithm.
  int64_t secs = localEpochMs / 1000;
  int64_t days = secs / 86400;
  int rem = (int)(secs % 86400);
  if (rem < 0) { rem += 86400; days--; }
  days += 719468;
  const int64_t era = (days >= 0 ? days : days - 146096) / 146097;
  const unsigned doe = (unsigned)(days - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const int64_t y = (int64_t)yoe + era * 400;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  const unsigned d = doy - (153 * mp + 2) / 5 + 1;
  const unsigned m = mp < 10 ? mp + 3 : mp - 9;

  Clock c;
  c.year = (uint16_t)(y + (m <= 2));
  c.month = (uint8_t)m;
  c.day = (uint8_t)d;
  c.hour = (uint8_t)(rem / 3600);
  c.minute = (uint8_t)((rem % 3600) / 60);
  c.second = (uint8_t)(rem % 60);
  return setClock(c);
}

bool readClimate(int& tempDeciC, int& rhPercent) {
  if (!recheck(g_sht, ADDR_SHT, g_shtTry)) return false;
  Wire1.beginTransmission(ADDR_SHT);
  Wire1.write(0xFD);  // high-precision single shot
  if (Wire1.endTransmission() != 0) return false;
  delay(10);
  uint8_t b[6];
  if (Wire1.requestFrom((int)ADDR_SHT, 6) != 6) return false;
  for (int i = 0; i < 6; i++) b[i] = Wire1.read();
  if (shtCrc(b) != b[2] || shtCrc(b + 3) != b[5]) return false;
  const int tRaw = (b[0] << 8) | b[1];
  const int hRaw = (b[3] << 8) | b[4];
  tempDeciC = -450 + (int)((1750LL * tRaw) / 65535);
  rhPercent = -6 + (int)((125LL * hRaw) / 65535);
  if (rhPercent < 0) rhPercent = 0;
  if (rhPercent > 100) rhPercent = 100;
  return true;
}

bool readAccel3(int& ax, int& ay, int& az) {
  if (!g_imu) return false;
  uint8_t b[6];
  if (!readRegs(ADDR_IMU, 0x28, b, 6)) return false;  // OUTX_L_XL .. OUTZ_H_XL
  ax = (int16_t)(b[0] | (b[1] << 8));
  ay = (int16_t)(b[2] | (b[3] << 8));
  az = (int16_t)(b[4] | (b[5] << 8));
  return true;
}

bool batteryTemp(int& deciC) {
  if (!g_gauge) return false;
  const int k = gauge16(0x06);  // Temperature, 0.1 K
  if (k <= 0) return false;
  deciC = k - 2732;
  return true;
}

bool readAccel(int& ax, int& ay) {
  if (!g_imu) return false;
  uint8_t b[4];
  if (!readRegs(ADDR_IMU, 0x28, b, 4)) return false;  // OUTX_L_XL
  ax = (int16_t)(b[0] | (b[1] << 8));
  ay = (int16_t)(b[2] | (b[3] << 8));
  return true;
}

int orientation() {
  int ax = 0, ay = 0;
  if (!readAccel(ax, ay)) return g_orientation;
  // Only change our mind when gravity clearly favours one axis: a device flat
  // on a table, or mid-turn, keeps the previous answer instead of flickering.
  const int TH = 8000;  // ~0.5 g at +/-2 g full scale
  // Axis-to-panel mapping is unverified on hardware; BRINGUP 5b covers
  // re-mapping if the panel rotates the wrong way on the bench.
  if (ay < -TH && abs(ax) < TH) g_orientation = 0;
  else if (ay > TH && abs(ax) < TH) g_orientation = 2;
  else if (ax < -TH && abs(ay) < TH) g_orientation = 1;
  else if (ax > TH && abs(ay) < TH) g_orientation = 3;
  return g_orientation;
}

#endif  // TOYBOX_HOST

}  // namespace sensors
