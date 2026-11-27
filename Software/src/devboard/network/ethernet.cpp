#include "ethernet.h"

#ifdef ETHERNET_W5500

#include <ETH.h>
#include <SPI.h>

#include "../hal/hal.h"
#include "../utils/logging.h"
#include "../wifi/wifi.h"  // wifi_static_* (the static IP settings are shared by both interfaces)
#include "hostname.h"
#include "network_status.h"

// How long Wi-Fi station mode is held back after Ethernet starts at boot (DHCP
// on the wire needs a few seconds), and after an established Ethernet
// connection drops (so re-plugging a cable doesn't bounce the Wi-Fi link).
static const unsigned long ETH_GRACE_MS = 10000;

// The W5500 is rated for 80 MHz SPI, but add-on boards on flying leads are not.
// 20 MHz is reliable on ~10 cm jumper wires and is far more than this firmware needs.
static const uint8_t W5500_SPI_FREQ_MHZ = 20;

static bool eth_started = false;
static volatile bool eth_link_up = false;
static volatile bool eth_has_ip = false;
// millis() of the last time Ethernet was known good (or when it started).
static volatile unsigned long eth_last_good_ms = 0;

static spi_host_device_t spi_host_for_bus(uint8_t arduino_bus) {
#ifdef CONFIG_IDF_TARGET_ESP32
  return arduino_bus == VSPI ? SPI3_HOST : SPI2_HOST;
#else
  return arduino_bus == HSPI ? SPI3_HOST : SPI2_HOST;
#endif
}

static void on_eth_event(arduino_event_id_t event, arduino_event_info_t info) {
  (void)info;
  switch (event) {
    case ARDUINO_EVENT_ETH_START:
      ETH.setHostname(active_hostname().c_str());
      break;
    case ARDUINO_EVENT_ETH_CONNECTED:
      eth_link_up = true;
      eth_last_good_ms = millis();
      logging.printf("Ethernet link up, %d Mbps %s duplex\n", ETH.linkSpeed(), ETH.fullDuplex() ? "full" : "half");
      break;
    case ARDUINO_EVENT_ETH_GOT_IP:
      eth_has_ip = true;
      eth_last_good_ms = millis();
      // Prefer Ethernet for outgoing traffic while both interfaces have an address.
      ETH.setDefault();
      network_bring_services_up(ETH.localIP());  // log IP + syslog_start() + init_mDNS()
      break;
    case ARDUINO_EVENT_ETH_LOST_IP:
      if (eth_has_ip) {
        eth_last_good_ms = millis();
      }
      eth_has_ip = false;
      logging.println("Ethernet lost its IP address");
      break;
    case ARDUINO_EVENT_ETH_DISCONNECTED:
      if (eth_link_up && eth_has_ip) {
        eth_last_good_ms = millis();
      }
      eth_link_up = false;
      eth_has_ip = false;
      logging.println("Ethernet link down");
      break;
    case ARDUINO_EVENT_ETH_STOP:
      eth_link_up = false;
      eth_has_ip = false;
      break;
    default:
      break;
  }
}

void init_ethernet() {
  const gpio_num_t sck = esp32hal->W5500_SCK();
  const gpio_num_t miso = esp32hal->W5500_MISO();
  const gpio_num_t mosi = esp32hal->W5500_MOSI();
  const gpio_num_t cs = esp32hal->W5500_CS();
  const gpio_num_t irq = esp32hal->W5500_INT();
  const gpio_num_t rst = esp32hal->W5500_RST();

  if (sck == GPIO_NUM_NC || miso == GPIO_NUM_NC || mosi == GPIO_NUM_NC || cs == GPIO_NUM_NC) {
    logging.println("Ethernet: this board has no W5500 pins defined, using Wi-Fi only");
    return;
  }

  if (!esp32hal->alloc_pins_ignore_unused("Ethernet", sck, miso, mosi, cs, irq, rst)) {
    logging.println("Ethernet: W5500 pins are already in use, using Wi-Fi only");
    return;
  }

  // Register before ETH.begin(), which fires ETH_START straight away. This runs
  // on the connectivity task before init_WiFi() registers its own handlers, so
  // the two never add to the event list concurrently.
  Network.onEvent(on_eth_event);

  // An unconnected INT pin makes the driver fall back to polling the chip.
  const int irq_pin = (irq == GPIO_NUM_NC) ? -1 : (int)irq;
  const int rst_pin = (rst == GPIO_NUM_NC) ? -1 : (int)rst;

  if (!ETH.begin(ETH_PHY_W5500, 1, (int)cs, irq_pin, rst_pin, spi_host_for_bus(esp32hal->W5500_BUS()), (int)sck,
                 (int)miso, (int)mosi, W5500_SPI_FREQ_MHZ)) {
    // Most likely cause: no W5500 connected, wrong wiring, or no power to the board.
    logging.println("Ethernet: W5500 not detected, using Wi-Fi only");
    return;
  }

  eth_started = true;
  eth_last_good_ms = millis();  // start of the boot grace period
  logging.println("Ethernet: W5500 started, waiting for link");

  if (wifi_static_IP_enabled && wifi_static_local_IP != IPAddress() && wifi_static_gateway != IPAddress() &&
      wifi_static_subnet != IPAddress()) {
    // Same reasoning as in init_WiFi(): with no DNS server given, use the gateway.
    IPAddress dns = (wifi_static_dns != IPAddress()) ? wifi_static_dns : wifi_static_gateway;
    if (!ETH.config(wifi_static_local_IP, wifi_static_gateway, wifi_static_subnet, dns)) {
      logging.println("Ethernet: static IP configuration rejected, falling back to DHCP");
    }
  }
}

bool ethernet_started() {
  return eth_started;
}

bool ethernet_connected() {
  return eth_started && eth_link_up && eth_has_ip;
}

bool ethernet_blocks_wifi_sta() {
  if (!eth_started) {
    return false;
  }
  if (ethernet_connected()) {
    return true;
  }
  return millis() - eth_last_good_ms < ETH_GRACE_MS;
}

IPAddress ethernet_localIP() {
  return ETH.localIP();
}

IPAddress ethernet_subnetMask() {
  return ETH.subnetMask();
}

IPAddress ethernet_gatewayIP() {
  return ETH.gatewayIP();
}

IPAddress ethernet_dnsIP() {
  return ETH.dnsIP();
}

String ethernet_macAddress() {
  return ETH.macAddress();
}

int ethernet_link_speed_mbps() {
  return eth_link_up ? ETH.linkSpeed() : 0;
}

bool ethernet_full_duplex() {
  return eth_link_up && ETH.fullDuplex();
}

#else  // ETHERNET_W5500

void init_ethernet() {}
bool ethernet_started() {
  return false;
}
bool ethernet_connected() {
  return false;
}
bool ethernet_blocks_wifi_sta() {
  return false;
}
IPAddress ethernet_localIP() {
  return IPAddress();
}
IPAddress ethernet_subnetMask() {
  return IPAddress();
}
IPAddress ethernet_gatewayIP() {
  return IPAddress();
}
IPAddress ethernet_dnsIP() {
  return IPAddress();
}
String ethernet_macAddress() {
  return String();
}
int ethernet_link_speed_mbps() {
  return 0;
}
bool ethernet_full_duplex() {
  return false;
}

#endif  // ETHERNET_W5500
