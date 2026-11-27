// ex25_remote_echo: the ESP32 talks to other hosts over Wi-Fi.
//
// 1. Works everywhere (wokwi.com, Wokwi for VS Code, wokwi-cli):
//    - DNS:  name -> address (UDP, one request/response)
//    - NTP:  4 timestamps, round-trip delay and clock offset (UDP)
//    - TCP:  connect() = three-way handshake (one round trip)
// 2. Needs Wokwi for VS Code (built-in private gateway, see ../README.md):
//    - DIP switch 2 ON at start: UDP or TCP echo to the PC every 50 ms,
//      host.wokwi.internal:5005, answered by examples/ex26_host_ipc/echo_server.py
//      (DIP switch 1 OFF/ON = UDP/TCP, may be changed while running)
//    - TCP echo server on port 7 of the ESP32; wokwi.toml forwards
//      localhost:8180 of the PC to it (port forwarding), test with
//      ./rtt_client tcp localhost 8180
// Logic analyzer: D0 = GPIO18 request sent, D1 = GPIO19 answer received.
#include <WiFi.h>
#include <WiFiUdp.h>

const int PIN_TX = 18, PIN_RX = 19, SW1 = 32, SW2 = 33;
const char *ECHO_HOST = "host.wokwi.internal";
const uint16_t ECHO_PORT = 5005;

struct Msg { uint32_t seq; uint32_t pad; uint64_t t_us; };      // same 16 bytes as ex26

uint64_t now_us() { return esp_timer_get_time(); }

// --------------------------------------------------------------------- NTP
// NTP timestamps: seconds since 1900 and 2^-32 fractions, big endian.
uint64_t ntpTime(const uint8_t *p) {
  uint32_t s = (p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3];
  uint32_t f = (p[4] << 24) | (p[5] << 16) | (p[6] << 8) | p[7];
  return (uint64_t)s * 1000000ULL + (((uint64_t)f * 1000000ULL) >> 32);   // in us
}

void ntp() {
  WiFiUDP u;
  u.begin(4123);
  IPAddress srv;
  if (!WiFi.hostByName("pool.ntp.org", srv)) { Serial.println("NTP: DNS failed"); return; }
  Serial.printf("\nNTP with %s (UDP port 123)\n", srv.toString().c_str());
  int64_t offset0 = 0;
  for (int i = 0; i < 4; i++) {
    uint8_t pkt[48] = {0x23};                     // LI 0, version 4, mode 3 (client)
    uint64_t t1 = now_us();                        // local clock, us since boot
    digitalWrite(PIN_TX, HIGH);
    u.beginPacket(srv, 123); u.write(pkt, 48); u.endPacket();
    digitalWrite(PIN_TX, LOW);
    while (!u.parsePacket()) {
      if (now_us() - t1 > 2000000) { Serial.println("  no answer (UDP: lost or filtered)"); goto next; }
      delay(1);
    }
    {
      uint64_t t4 = now_us();
      digitalWrite(PIN_RX, HIGH);
      u.read(pkt, 48);
      digitalWrite(PIN_RX, LOW);
      int64_t T2 = ntpTime(pkt + 32), T3 = ntpTime(pkt + 40);  // server receive / transmit
      // delay = (t4 - t1) - (T3 - T2); offset = ((T2 - t1) + (T3 - t4)) / 2
      int64_t delay_us = (int64_t)(t4 - t1) - (T3 - T2);
      int64_t offset = ((T2 - (int64_t)t1) + (T3 - (int64_t)t4)) / 2;
      if (i == 0) offset0 = offset;
      Serial.printf("  round trip %6.1f ms, server busy %5lld us, offset change %+6.1f ms\n",
                    delay_us / 1000.0, (long long)(T3 - T2), (offset - offset0) / 1000.0);
    }
  next:
    delay(500);
  }
}

// --------------------------------------------------------------------- TCP
void tcpConnect(const char *host) {
  WiFiClient c;
  IPAddress a;
  uint64_t t0 = now_us();
  if (!WiFi.hostByName(host, a)) { Serial.println("DNS failed"); return; }
  uint64_t t1 = now_us();
  bool ok = c.connect(a, 80);                     // SYN, SYN-ACK, ACK
  uint64_t t2 = now_us();
  Serial.printf("\nTCP %s (%s:80)\n  DNS %6.1f ms, connect (handshake) %6.1f ms\n", host,
                a.toString().c_str(), (t1 - t0) / 1000.0, (t2 - t1) / 1000.0);
  if (!ok) return;
  c.stop();
}

// --------------------------------------------- echo to the PC and from the PC
WiFiUDP echoUdp;
WiFiClient echoTcp;
WiFiServer server(7);
IPAddress echoAddr;

void echoServerTask(void *) {                      // port 7, 16-byte messages
  for (;;) {
    WiFiClient cl = server.accept();
    if (!cl) { vTaskDelay(pdMS_TO_TICKS(10)); continue; }
    cl.setNoDelay(true);
    Serial.printf("[port 7] connection from %s:%u\n", cl.remoteIP().toString().c_str(), cl.remotePort());
    uint8_t buf[16];
    size_t got = 0;
    while (cl.connected()) {
      int r = cl.read(buf + got, sizeof buf - got);
      if (r > 0 && (got += r) == sizeof buf) { cl.write(buf, sizeof buf); got = 0; }
      else if (r <= 0) vTaskDelay(1);
    }
    Serial.println("[port 7] closed");
  }
}

void echoClientTask(void *) {
  uint32_t seq = 0, n = 0, lost = 0;
  uint64_t sum = 0, mn = UINT64_MAX, mx = 0, report = now_us();
  bool lastTcp = false;
  echoUdp.begin(5006);
  TickType_t last = xTaskGetTickCount();
  for (;;) {
    bool tcp = !digitalRead(SW1);
    if (tcp && !echoTcp.connected()) {
      if (echoTcp.connect(echoAddr, ECHO_PORT, 500)) echoTcp.setNoDelay(true);
    }
    if (tcp != lastTcp) { n = lost = 0; sum = 0; mn = UINT64_MAX; mx = 0; lastTcp = tcp; }
    Msg m = {seq++, 0, now_us()}, r;
    bool ok = false;
    digitalWrite(PIN_TX, HIGH);
    if (tcp) {
      if (echoTcp.connected() && echoTcp.write((uint8_t *)&m, sizeof m) == sizeof m) {
        echoTcp.setTimeout(1000);
        ok = echoTcp.readBytes((uint8_t *)&r, sizeof r) == sizeof r;
      }
    } else {
      echoUdp.beginPacket(echoAddr, ECHO_PORT);
      echoUdp.write((uint8_t *)&m, sizeof m);
      echoUdp.endPacket();
      digitalWrite(PIN_TX, LOW);
      while (now_us() - m.t_us < 1000000) {        // 1 s: count as lost
        if (echoUdp.parsePacket() == sizeof r) {
          echoUdp.read((uint8_t *)&r, sizeof r);
          if (r.seq == m.seq) { ok = true; break; }   // older answers are ignored
        }
        vTaskDelay(1);
      }
    }
    digitalWrite(PIN_TX, LOW);
    if (ok) {
      digitalWrite(PIN_RX, HIGH);
      uint64_t rtt = now_us() - m.t_us;
      n++; sum += rtt; if (rtt < mn) mn = rtt; if (rtt > mx) mx = rtt;
      digitalWrite(PIN_RX, LOW);
    } else lost++;
    if (now_us() - report > 2000000) {
      report = now_us();
      if (n) Serial.printf("echo %s %s:%u  n=%lu lost=%lu  RTT min/avg/max %.1f / %.1f / %.1f ms\n",
                           tcp ? "TCP" : "UDP", ECHO_HOST, ECHO_PORT, (unsigned long)n, (unsigned long)lost,
                           mn / 1000.0, sum / n / 1000.0, mx / 1000.0);
      else Serial.printf("echo %s: no answers (lost=%lu); runs only in Wokwi for VS Code with echo_server.py\n",
                         tcp ? "TCP" : "UDP", (unsigned long)lost);
      n = lost = 0; sum = 0; mn = UINT64_MAX; mx = 0;
    }
    vTaskDelayUntil(&last, pdMS_TO_TICKS(50));
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_TX, OUTPUT); pinMode(PIN_RX, OUTPUT); pinMode(SW1, INPUT_PULLUP); pinMode(SW2, INPUT_PULLUP);
  WiFi.begin("Wokwi-GUEST", "", 6);
  while (WiFi.status() != WL_CONNECTED) delay(50);
  Serial.printf("ex25: %s, gateway %s\n", WiFi.localIP().toString().c_str(), WiFi.gatewayIP().toString().c_str());
  ntp();
  tcpConnect("example.com");
  tcpConnect("example.com");                       // second connection: compare
  server.begin();
  xTaskCreate(echoServerTask, "srv7", 4096, nullptr, 2, nullptr);
  Serial.println("\nTCP echo server on port 7 (wokwi.toml forwards localhost:8180 to it)");
  if (digitalRead(SW2)) {
    Serial.println("DIP switch 2 OFF: no echo to the PC");
  } else if (WiFi.hostByName(ECHO_HOST, echoAddr)) {
    Serial.printf("%s = %s, echo every 50 ms\n", ECHO_HOST, echoAddr.toString().c_str());
    xTaskCreate(echoClientTask, "echo", 4096, nullptr, 3, nullptr);
  } else {
    Serial.printf("%s not resolvable: no private gateway\n", ECHO_HOST);
  }
}

void loop() { vTaskDelete(nullptr); }
