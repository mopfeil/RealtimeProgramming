// ex23_net_addressing: MAC addresses, IPv4 addresses, subnets, routing, ARP
// ESP32 in Wokwi, Wi-Fi access point "Wokwi-GUEST" (DHCP).
//
// After the connection the sketch prints the interface configuration and
// then waits for commands on the serial monitor (type a line, press Enter):
//
//   mac 24:0a:c4:00:01:10   decode a MAC address (I/G bit, U/L bit, OUI)
//   ip 192.168.17.77/20     network, broadcast, host range, address kind
//   route 8.8.8.8           next hop: on-link (direct) or via the gateway
//   send 10.10.0.99         send one UDP datagram there, then show the ARP table
//   arp                     show the ARP cache (IP -> MAC)
//   dns wokwi.com           resolve a name (one UDP request/response)
//   help
#include <WiFi.h>
#include <WiFiUdp.h>
#include "lwip/etharp.h"
#include "lwip/tcpip.h"

// ------------------------------------------------------------- MAC addresses
struct Oui { uint8_t b[3]; const char *vendor; };
static const Oui ouis[] = {                        // a few examples of the IEEE registry
  {{0x24, 0x0A, 0xC4}, "Espressif"}, {{0x30, 0xAE, 0xA4}, "Espressif"},
  {{0xB8, 0x27, 0xEB}, "Raspberry Pi"}, {{0xDC, 0xA6, 0x32}, "Raspberry Pi"},
  {{0x00, 0x1B, 0x21}, "Intel"}, {{0x00, 0x0C, 0x29}, "VMware"},
  {{0x00, 0x80, 0x41}, "Siemens"},
};

bool parseMac(const String &s, uint8_t m[6]) {
  unsigned v[6];
  if (sscanf(s.c_str(), "%x%*[:-]%x%*[:-]%x%*[:-]%x%*[:-]%x%*[:-]%x",
             &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) != 6) return false;
  for (int i = 0; i < 6; i++) { if (v[i] > 255) return false; m[i] = v[i]; }
  return true;
}

void printMac(const uint8_t m[6]) {
  Serial.printf("%02x:%02x:%02x:%02x:%02x:%02x", m[0], m[1], m[2], m[3], m[4], m[5]);
}

void decodeMac(const uint8_t m[6]) {
  Serial.print("  address      "); printMac(m); Serial.println();
  bool broadcast = true;
  for (int i = 0; i < 6; i++) broadcast &= (m[i] == 0xFF);
  Serial.printf("  first octet  %02x = ", m[0]);
  for (int b = 7; b >= 0; b--) Serial.print((m[0] >> b) & 1);
  Serial.println("  (bit 0 = I/G, bit 1 = U/L)");
  Serial.printf("  I/G bit 0    %s\n", broadcast ? "1: broadcast (all stations)"
                : (m[0] & 1) ? "1: group (multicast) address" : "0: individual (unicast) address");
  Serial.printf("  U/L bit 1    %s\n", (m[0] & 2) ? "1: locally administered (random, virtual, set by software)"
                                                 : "0: universally administered (OUI from the IEEE)");
  if (!(m[0] & 2)) {
    const char *vendor = "not in this small table";
    for (const Oui &o : ouis)
      if (!memcmp(o.b, m, 3)) vendor = o.vendor;
    Serial.printf("  OUI          %02x:%02x:%02x -> %s\n", m[0], m[1], m[2], vendor);
    Serial.printf("  device part  %02x:%02x:%02x (assigned by the vendor)\n", m[3], m[4], m[5]);
  }
  if (m[0] == 0x01 && m[1] == 0x00 && m[2] == 0x5E)
    Serial.println("  01:00:5e:... is an IPv4 multicast MAC (low 23 bits of the group address)");
  if (m[0] == 0x33 && m[1] == 0x33)
    Serial.println("  33:33:... is an IPv6 multicast MAC");
}

// ------------------------------------------------------------ IPv4 addresses
uint32_t u32(IPAddress a) { return ((uint32_t)a[0] << 24) | (a[1] << 16) | (a[2] << 8) | a[3]; }
IPAddress ip(uint32_t v) { return IPAddress(v >> 24, (v >> 16) & 255, (v >> 8) & 255, v & 255); }
uint32_t maskOf(int prefix) { return prefix == 0 ? 0 : 0xFFFFFFFFu << (32 - prefix); }
int prefixOf(uint32_t mask) { int n = 0; while (mask & 0x80000000u) { n++; mask <<= 1; } return n; }

const char *kind(uint32_t a) {
  if ((a >> 24) == 10 || (a >> 20) == 0xAC1 || (a >> 16) == 0xC0A8) return "private (RFC 1918), not routed in the Internet";
  if ((a >> 24) == 127) return "loopback (this host)";
  if ((a >> 16) == 0xA9FE) return "link-local (169.254/16, no DHCP answer)";
  if ((a >> 22) == (100u << 2 | 1)) return "shared address space (100.64/10, carrier-grade NAT)";
  if ((a >> 28) == 0xE) return "multicast (224/4)";
  if (a == 0xFFFFFFFFu) return "limited broadcast";
  if ((a >> 24) == 0) return "\"this network\" (0/8)";
  return "public (globally routed)";
}

void analyse(uint32_t a, int prefix) {
  uint32_t mask = maskOf(prefix), net = a & mask, bc = net | ~mask;
  Serial.printf("  address      %s  (%s)\n", ip(a).toString().c_str(), kind(a));
  Serial.printf("  binary       ");
  for (int b = 31; b >= 0; b--) {
    Serial.print((a >> b) & 1);
    if (32 - b == prefix) Serial.print('|');
    else if (b % 8 == 0 && b) Serial.print('.');
  }
  Serial.printf("\n               network part = %d bits left of '|', host part = %d bits\n", prefix, 32 - prefix);
  Serial.printf("  netmask      %s (/%d)\n", ip(mask).toString().c_str(), prefix);
  Serial.printf("  network      %s\n", ip(net).toString().c_str());
  Serial.printf("  broadcast    %s\n", ip(bc).toString().c_str());
  if (prefix <= 30)
    Serial.printf("  hosts        %s .. %s (%lu usable)\n", ip(net + 1).toString().c_str(),
                  ip(bc - 1).toString().c_str(), (unsigned long)(bc - net - 1));
  if (a == net && prefix < 31) Serial.println("  note         this is the network address itself, not a host");
  if (a == bc && prefix < 31) Serial.println("  note         this is the broadcast address, not a host");
}

// next hop as the IP layer chooses it: same subnet -> direct, else -> default gateway
uint32_t nextHop(uint32_t dst, bool verbose) {
  uint32_t me = u32(WiFi.localIP()), mask = u32(WiFi.subnetMask()), gw = u32(WiFi.gatewayIP());
  bool onLink = (dst & mask) == (me & mask);
  if (verbose) {
    Serial.printf("  my address   %s/%d, network %s\n", WiFi.localIP().toString().c_str(), prefixOf(mask),
                  ip(me & mask).toString().c_str());
    Serial.printf("  destination  %s & %s = %s -> %s\n", ip(dst).toString().c_str(), ip(mask).toString().c_str(),
                  ip(dst & mask).toString().c_str(), onLink ? "same network" : "other network");
    Serial.printf("  next hop     %s (%s)\n", ip(onLink ? dst : gw).toString().c_str(),
                  onLink ? "deliver directly, ARP for the destination" : "default gateway, ARP for the router");
  }
  return onLink ? dst : gw;
}

// --------------------------------------------------------------------- ARP
// The ARP table belongs to the lwIP thread: read it with the core lock held.
void printArp() {
  Serial.println("  ARP cache    IP address        MAC address");
  int n = 0;
  LOCK_TCPIP_CORE();
  for (size_t i = 0; i < ARP_TABLE_SIZE; i++) {
    ip4_addr_t *a; struct netif *nif; struct eth_addr *e;
    if (etharp_get_entry(i, &a, &nif, &e)) {
      Serial.printf("               %-17s ", ip4addr_ntoa(a));
      printMac(e->addr); Serial.println();
      n++;
    }
  }
  UNLOCK_TCPIP_CORE();
  if (!n) Serial.println("               (empty)");
}

WiFiUDP udp;

void sendProbe(uint32_t dst) {
  uint32_t hop = nextHop(dst, true);
  udp.beginPacket(ip(dst), 9);                     // port 9 = discard service
  udp.print("probe");
  int ok = udp.endPacket();
  Serial.printf("  sent         UDP to %s:9 -> %s\n", ip(dst).toString().c_str(),
                ok ? "handed to the driver" : "not sent (no ARP answer yet: lwIP queues one packet)");
  delay(1500);                                     // time for ARP request and reply
  printArp();
  if (hop == dst && dst != u32(WiFi.gatewayIP()))
    Serial.println("  An on-link host that does not exist never answers the ARP request:\n"
                   "  no entry, the datagram is dropped silently (UDP has no error report).");
}

// -------------------------------------------------------------------- setup
void showInterface() {
  uint8_t m[6];
  WiFi.macAddress(m);
  Serial.println("\n=== Interface (station) ===");
  Serial.print("MAC address   "); printMac(m); Serial.println();
  decodeMac(m);
  Serial.printf("AP (BSSID)    %s, channel %ld, RSSI %d dBm\n", WiFi.BSSIDstr().c_str(),
                (long)WiFi.channel(), WiFi.RSSI());
  Serial.printf("IP address    %s (from DHCP)\n", WiFi.localIP().toString().c_str());
  Serial.printf("netmask       %s (/%d)\n", WiFi.subnetMask().toString().c_str(), prefixOf(u32(WiFi.subnetMask())));
  Serial.printf("gateway       %s\n", WiFi.gatewayIP().toString().c_str());
  Serial.printf("DNS server    %s\n", WiFi.dnsIP().toString().c_str());
  analyse(u32(WiFi.localIP()), prefixOf(u32(WiFi.subnetMask())));
}

void setup() {
  Serial.begin(115200);
  Serial.println("ex23_net_addressing: connecting to Wokwi-GUEST ...");
  uint32_t t0 = millis();
  WiFi.begin("Wokwi-GUEST", "", 6);
  while (WiFi.status() != WL_CONNECTED) delay(50);
  Serial.printf("connected after %lu ms (association + DHCP)\n", (unsigned long)(millis() - t0));
  showInterface();
  udp.begin(4000);
  Serial.println("\nCommands: mac <aa:bb:..>, ip <a.b.c.d/n>, route <a.b.c.d>, send <a.b.c.d>, arp, dns <name>, help");
}

void command(String line) {
  line.trim();
  int sp = line.indexOf(' ');
  String cmd = sp < 0 ? line : line.substring(0, sp);
  String arg = sp < 0 ? "" : line.substring(sp + 1);
  arg.trim();
  Serial.printf("\n> %s\n", line.c_str());
  IPAddress a;
  if (cmd == "mac") {
    uint8_t m[6];
    if (parseMac(arg, m)) decodeMac(m); else Serial.println("  format: mac 24:0a:c4:00:01:10");
  } else if (cmd == "ip") {
    int slash = arg.indexOf('/');
    int prefix = slash < 0 ? prefixOf(u32(WiFi.subnetMask())) : arg.substring(slash + 1).toInt();
    if (a.fromString(slash < 0 ? arg : arg.substring(0, slash)) && prefix >= 0 && prefix <= 32)
      analyse(u32(a), prefix);
    else Serial.println("  format: ip 192.168.17.77/20");
  } else if (cmd == "route") {
    if (a.fromString(arg)) nextHop(u32(a), true); else Serial.println("  format: route 8.8.8.8");
  } else if (cmd == "send") {
    if (a.fromString(arg)) sendProbe(u32(a)); else Serial.println("  format: send 10.10.0.99");
  } else if (cmd == "arp") {
    printArp();
  } else if (cmd == "dns") {
    uint32_t t = micros();
    if (WiFi.hostByName(arg.c_str(), a))
      Serial.printf("  %s -> %s in %lu ms (UDP to %s:53)\n", arg.c_str(), a.toString().c_str(),
                    (unsigned long)((micros() - t) / 1000), WiFi.dnsIP().toString().c_str());
    else Serial.println("  no answer");
  } else if (cmd == "show") {
    showInterface();
  } else {
    Serial.println("  mac <addr> | ip <addr>/<prefix> | route <addr> | send <addr> | arp | dns <name> | show");
  }
}

void loop() {
  static String line;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r' || c == '\n') { if (line.length()) command(line); line = ""; }
    else line += c;
  }
}
