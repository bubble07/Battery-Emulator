#pragma once

#include <WiFi.h>

// Shared network-state helpers

bool network_connected();

// Address details of the active interface (Ethernet if up, otherwise Wi-Fi station)
IPAddress network_localIP();
IPAddress network_subnetMask();
IPAddress network_gatewayIP();
IPAddress network_dnsIP();

// Bring up the interface-agnostic services that run once any interface acquires
// an IP: log the address, start syslog, and start the mDNS responder. Called
// from GOT_IP handlers
void network_bring_services_up(const IPAddress& ip);
