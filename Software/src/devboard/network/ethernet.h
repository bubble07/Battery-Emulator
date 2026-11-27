#pragma once

#include <IPAddress.h>
#include <WString.h>

// Wired Ethernet through a WIZnet W5500 SPI add-on board.
//
// Only built into firmware compiled with -D ETHERNET_W5500 (see platformio.ini),
// and only on boards whose HAL defines the W5500 pins. Everywhere else these
// functions are no-ops that report "no Ethernet", so callers need no #ifdefs.
//
// Ethernet is the preferred interface. Wi-Fi station mode is held back while
// Ethernet is up, and is used as the fallback when the W5500 is missing, has no
// cable or link, or gets no IP address. See ethernet_blocks_wifi_sta().

// Start the W5500. Call from the connectivity task before init_WiFi(), and only
// after init_CAN() has finished with the SPI buses.
void init_ethernet();

// True once the W5500 driver has started (the chip answered on SPI).
bool ethernet_started();

// Link is up and an IPv4 address has been obtained.
bool ethernet_connected();

// True while the Wi-Fi station should stay disconnected: Ethernet is up, or it
// was up (or has just started) less than a short grace period ago. Gives DHCP on
// the wire time to finish at boot and stops a brief cable re-plug from bouncing
// the station connection.
bool ethernet_blocks_wifi_sta();

IPAddress ethernet_localIP();
IPAddress ethernet_subnetMask();
IPAddress ethernet_gatewayIP();
IPAddress ethernet_dnsIP();
String ethernet_macAddress();
int ethernet_link_speed_mbps();
bool ethernet_full_duplex();
