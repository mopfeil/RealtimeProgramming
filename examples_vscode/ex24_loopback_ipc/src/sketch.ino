// ex24_loopback_ipc: two tasks on one ESP32 talk over sockets on 127.0.0.1
// (interprocess communication through the TCP/IP stack, no network needed).
//
// Sender (priority 3) sends a 16-byte message every 20 ms:
//   { sequence number, send time in us, 8 bytes payload }.
// Receivers (priority 2) measure latency = receive time - send time.
//
// DIP switches (ON = closed to GND), may be changed while running:
//   1 OFF/ON   transport UDP / TCP
//   2 ON       TCP with Nagle's algorithm (no TCP_NODELAY), message written
//              in two parts: header (8 bytes) + payload (8 bytes)
//   3 ON       load: 16 messages back to back per period, receiver needs
//              1 ms per message (slow consumer)
//   4 ON       baseline: FreeRTOS queue instead of sockets (ignores 1 and 2)
// Logic analyzer: D0 = GPIO18 sender inside send(), D1 = GPIO19 receiver
// got a message, D2 = GPIO21 receiver busy with a message.
#include <WiFi.h>
#include <lwip/sockets.h>

const int PIN_SEND = 18, PIN_RECV = 19, PIN_WORK = 21;
const int SW[4] = {32, 33, 25, 26};
const uint16_t UDP_PORT = 5000, TCP_PORT = 5001;
const TickType_t PERIOD = pdMS_TO_TICKS(20);
const int BURST = 16;

struct Msg { uint32_t seq; uint32_t t_us; uint8_t payload[8]; };
static_assert(sizeof(Msg) == 16, "16-byte message");

enum Mode { UDP_M, TCP_NODELAY_M, TCP_NAGLE_M, QUEUE_M };
const char *modeName[] = {"UDP", "TCP, TCP_NODELAY", "TCP, Nagle (2 writes)", "FreeRTOS queue"};

volatile Mode mode;
volatile bool burst;
int udpTx, udpRx, tcpTx, tcpRx;
QueueHandle_t q;

// statistics of the current mode, protected by a mutex
SemaphoreHandle_t statLock;
struct Stats { uint32_t n, lost, lat_min, lat_max, send_max; uint64_t lat_sum; uint32_t expect; } st;
void resetStats() { xSemaphoreTake(statLock, portMAX_DELAY); st = {0, 0, UINT32_MAX, 0, 0, 0, 0}; xSemaphoreGive(statLock); }

uint32_t now_us() { return (uint32_t)esp_timer_get_time(); }

void received(const Msg &m) {
  uint32_t lat = now_us() - m.t_us;
  digitalWrite(PIN_RECV, HIGH);
  xSemaphoreTake(statLock, portMAX_DELAY);
  if (st.n && m.seq > st.expect) st.lost += m.seq - st.expect;   // gap in the sequence
  st.expect = m.seq + 1;
  st.n++; st.lat_sum += lat;
  if (lat < st.lat_min) st.lat_min = lat;
  if (lat > st.lat_max) st.lat_max = lat;
  xSemaphoreGive(statLock);
  digitalWrite(PIN_RECV, LOW);
  if (burst) { digitalWrite(PIN_WORK, HIGH); esp_rom_delay_us(1000); digitalWrite(PIN_WORK, LOW); }
}

// ---------------------------------------------------------------- receivers
void udpReceiver(void *) {
  Msg m;
  for (;;) {                                        // one recv() = one datagram
    if (recv(udpRx, &m, sizeof m, 0) == sizeof m) received(m);
  }
}

void tcpReceiver(void *) {
  Msg m;
  for (;;) {                                        // byte stream: collect 16 bytes
    size_t got = 0;
    while (got < sizeof m) {
      int r = recv(tcpRx, (uint8_t *)&m + got, sizeof m - got, 0);
      if (r <= 0) { vTaskDelay(1); continue; }
      got += r;
    }
    received(m);
  }
}

void queueReceiver(void *) {
  Msg m;
  for (;;) if (xQueueReceive(q, &m, portMAX_DELAY)) received(m);
}

// ------------------------------------------------------------------- sender
Mode readMode() {
  if (!digitalRead(SW[3])) return QUEUE_M;
  if (digitalRead(SW[0])) return UDP_M;
  return digitalRead(SW[1]) ? TCP_NODELAY_M : TCP_NAGLE_M;
}

void sendOne(Mode md, Msg &m) {
  uint32_t t0 = now_us();
  m.t_us = t0;
  digitalWrite(PIN_SEND, HIGH);
  switch (md) {
    case UDP_M:   send(udpTx, &m, sizeof m, 0); break;          // may be dropped
    case QUEUE_M: xQueueSend(q, &m, portMAX_DELAY); break;
    case TCP_NODELAY_M: send(tcpTx, &m, sizeof m, 0); break;
    case TCP_NAGLE_M:                                           // write-write
      send(tcpTx, &m, 8, 0);
      send(tcpTx, (uint8_t *)&m + 8, 8, 0);
      break;
  }
  digitalWrite(PIN_SEND, LOW);
  uint32_t d = now_us() - t0;
  if (d > st.send_max) st.send_max = d;
}

void sender(void *) {
  uint32_t seq = 0;
  TickType_t last = xTaskGetTickCount();
  for (;;) {
    Mode md = readMode();
    bool b = !digitalRead(SW[2]);
    if (md != mode || b != burst) {
      mode = md; burst = b;
      int one = (md == TCP_NAGLE_M) ? 0 : 1;
      setsockopt(tcpTx, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
      vTaskDelay(pdMS_TO_TICKS(300));               // let old messages drain
      resetStats();
      Serial.printf("\n--- mode: %s%s ---\n", modeName[md], b ? ", burst, slow receiver" : "");
      last = xTaskGetTickCount();
    }
    Msg m;
    memset(m.payload, 0xA5, sizeof m.payload);
    for (int i = 0; i < (burst ? BURST : 1); i++) { m.seq = seq++; sendOne(md, m); }
    vTaskDelayUntil(&last, PERIOD);
  }
}

void reporter(void *) {
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(2000));
    xSemaphoreTake(statLock, portMAX_DELAY);
    Stats s = st;
    st.n = 0; st.lost = 0; st.lat_sum = 0; st.lat_min = UINT32_MAX; st.lat_max = 0; st.send_max = 0;
    xSemaphoreGive(statLock);
    if (s.n)
      Serial.printf("%-22s n=%4lu lost=%4lu  latency min/avg/max = %6lu / %6lu / %6lu us  send() max %5lu us\n",
                    modeName[mode], (unsigned long)s.n, (unsigned long)s.lost, (unsigned long)s.lat_min,
                    (unsigned long)(s.lat_sum / s.n), (unsigned long)s.lat_max, (unsigned long)s.send_max);
    else
      Serial.printf("%-22s nothing received\n", modeName[mode]);
  }
}

// -------------------------------------------------------------------- setup
void openSockets() {
  sockaddr_in a = {};
  a.sin_family = AF_INET;
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);       // 127.0.0.1

  udpRx = socket(AF_INET, SOCK_DGRAM, 0);
  a.sin_port = htons(UDP_PORT);
  bind(udpRx, (sockaddr *)&a, sizeof a);
  udpTx = socket(AF_INET, SOCK_DGRAM, 0);
  connect(udpTx, (sockaddr *)&a, sizeof a);         // fixes the destination only

  int srv = socket(AF_INET, SOCK_STREAM, 0);
  a.sin_port = htons(TCP_PORT);
  bind(srv, (sockaddr *)&a, sizeof a);
  listen(srv, 1);
  tcpTx = socket(AF_INET, SOCK_STREAM, 0);
  uint32_t t0 = now_us();
  connect(tcpTx, (sockaddr *)&a, sizeof a);         // three-way handshake
  tcpRx = accept(srv, nullptr, nullptr);
  Serial.printf("TCP connection on 127.0.0.1:%u established in %lu us\n", TCP_PORT,
                (unsigned long)(now_us() - t0));
  close(srv);
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_SEND, OUTPUT); pinMode(PIN_RECV, OUTPUT); pinMode(PIN_WORK, OUTPUT);
  for (int p : SW) pinMode(p, INPUT_PULLUP);
  WiFi.mode(WIFI_STA);                              // starts the TCP/IP stack (lwIP)
  statLock = xSemaphoreCreateMutex();
  q = xQueueCreate(32, sizeof(Msg));
  openSockets();
  mode = (Mode)-1;
  xTaskCreatePinnedToCore(udpReceiver, "udpRx", 4096, nullptr, 2, nullptr, 1);
  xTaskCreatePinnedToCore(tcpReceiver, "tcpRx", 4096, nullptr, 2, nullptr, 1);
  xTaskCreatePinnedToCore(queueReceiver, "qRx", 4096, nullptr, 2, nullptr, 1);
  xTaskCreatePinnedToCore(reporter, "report", 4096, nullptr, 1, nullptr, 1);
  xTaskCreatePinnedToCore(sender, "sender", 4096, nullptr, 3, nullptr, 1);
}

void loop() { vTaskDelete(nullptr); }
