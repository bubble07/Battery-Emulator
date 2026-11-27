#include "network_status.h"

#include <WiFi.h>

#include "../utils/logging.h"  // logging, syslog_start()
#include "../wifi/wifi.h"      // wifi_connected()
#include "ethernet.h"          // ethernet_connected()
#include "mdns.h"              // init_mDNS()

bool network_connected() {
  return ethernet_connected() || wifi_connected();
}

// Ethernet is preferred whenever it is up; Wi-Fi station mode is the fallback.
IPAddress network_localIP() {
  return ethernet_connected() ? ethernet_localIP() : WiFi.localIP();
}

IPAddress network_subnetMask() {
  return ethernet_connected() ? ethernet_subnetMask() : WiFi.subnetMask();
}

IPAddress network_gatewayIP() {
  return ethernet_connected() ? ethernet_gatewayIP() : WiFi.gatewayIP();
}

IPAddress network_dnsIP() {
  return ethernet_connected() ? ethernet_dnsIP() : WiFi.dnsIP();
}

void network_bring_services_up(const IPAddress& ip) {
  LOG_SET_NEXT_SEVERITY(5);  // notice
  logging.printf("Got IP address: %s\n", ip.toString().c_str());
  syslog_start();  // safe to call more than once
#ifndef SMALL_FLASH_DEVICE
  init_mDNS();
#endif
}
