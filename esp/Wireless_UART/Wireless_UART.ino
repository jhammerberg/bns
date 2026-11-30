/*
    Wireless UART Bridge via ESP-NOW
    James Carl - 2026

    This sketch allows you to easily turn a wired uart connection into a wireless one.
    It uses Espressif's ESP-NOW and work with most ESP32s. Tested on the ESP32-C6 Xiao board.

    Once flashed, there is a CLI available via the USB com port that is used to configure the device.
    CLI is built using Stefan Kremser's SimpleCLI (github.com/spacehuhn/SimpleCLI).
*/

#include "ESP32_NOW.h"
#include "esp_wifi.h"
#include "WiFi.h"
#include <Preferences.h>
#include <SimpleCLI.h>
#include <atomic>

#define version 1.03

#define LED_PIN 15

#define RING_BUF_SIZE 32
constexpr size_t MAX_PAYLOAD_SIZE = ESP_NOW_MAX_DATA_LEN_V2 - 1;

hw_timer_t *LED_timer = NULL;
bool led_on = false;

enum class SendState : uint8_t { Ready, UartPending, TextPending, TextSent, TextFailed };
std::atomic<SendState> send_state{SendState::Ready};

// Create CLI Object
SimpleCLI cli;

// Commands
Command cmdStatus;
Command cmdWifiChannel;
Command cmdSubChannel;
Command cmdUartBaud;
Command cmdSetPeer;
Command cmdSend;
Command cmdDebugBaud;
Command cmdReset;
Command cmdHelp;

struct RX_Buf_Packet {
  byte buffer[MAX_PAYLOAD_SIZE];
  uint length;
};

//ESP-NOW rx/tx buffers
RX_Buf_Packet rx_ring_buffer[RING_BUF_SIZE];
volatile byte head = 0;
volatile byte tail = 0;
byte wifi_tx_buffer[MAX_PAYLOAD_SIZE + 1];

//mux for buffer writes and reads
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
uint32_t rx_accepted = 0;
uint32_t rx_wrong_subchannel = 0;

//NV stored values
uint debug_baud;
uint uart_baud;
uint wifi_channel;
uint8_t sub_channel;

//Broadcast address (default send to all)
uint8_t broadcastAddress[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

//Non-volitile Object
Preferences nvmem;

void OnDataRecv(const esp_now_recv_info *recv_info, const uint8_t *data, int len){
  if (len <= 1 || len > ESP_NOW_MAX_DATA_LEN_V2) return;
  portENTER_CRITICAL(&mux);
  if (data[0] != sub_channel) {
    ++rx_wrong_subchannel;
    portEXIT_CRITICAL(&mux);
    return;
  }
  if(((head+1)%RING_BUF_SIZE) == tail){
    portEXIT_CRITICAL(&mux);
    Serial.println("ESPNow packet received but UART busy. Packet dropped(increase ring buffer size).");
    return;
  }
  memcpy(rx_ring_buffer[head].buffer, data+1, len-1);
  rx_ring_buffer[head].length = len-1;
  head = (head + 1) % RING_BUF_SIZE;
  ++rx_accepted;
  portEXIT_CRITICAL(&mux);
}

void OnDataSent(const wifi_tx_info_t *tx_info, esp_now_send_status_t status) {
  if (send_state.load() == SendState::TextPending) {
    send_state.store(status == ESP_NOW_SEND_SUCCESS ? SendState::TextSent : SendState::TextFailed);
  } else {
    send_state.store(SendState::Ready);
  }
}

// Both UART and CLI sends use the same peer and sub-channel header.
void sendPayload(size_t length, SendState pending) {
  wifi_tx_buffer[0] = sub_channel;
  send_state.store(pending);
  esp_err_t result = esp_now_send(broadcastAddress, wifi_tx_buffer, length + 1);
  if (result != ESP_OK) {
    send_state.store(SendState::Ready);
    Serial.printf("ESP-NOW could not start send: %s\r\n", esp_err_to_name(result));
  }
}

void printReceivedText(const byte *data, size_t length) {
  // The wire format has no text flag. Only echo printable ASCII and line whitespace.
  for (size_t i = 0; i < length; ++i) {
    byte c = data[i];
    if ((c < ' ' || c > '~') && c != '\t' && c != '\r' && c != '\n') return;
  }

  Serial.print("RX: ");
  Serial.write(data, length);
  if (data[length - 1] != '\n') Serial.println();
}

//timer to keep LED on for at least 50ms
void IRAM_ATTR ledTimer() {
  digitalWrite(LED_PIN, 1); //LED off
  timerStop(LED_timer);
}

// (Re)register broadcastAddress as the ESP-NOW peer on wifi_channel at 12 Mbps.
// Call after anything that changes the peer address or the Wi-Fi channel.
bool applyPeer() {
  esp_now_del_peer(broadcastAddress); // harmless if it wasn't registered
  esp_now_peer_info_t peerInfo = {};
  memcpy(peerInfo.peer_addr, broadcastAddress, 6);
  peerInfo.channel = wifi_channel;
  peerInfo.encrypt = false;
  if (esp_now_add_peer(&peerInfo) != ESP_OK) return false;
  esp_now_rate_config_t rate = {};
  rate.phymode = WIFI_PHY_MODE_11G;
  rate.rate = WIFI_PHY_RATE_12M;
  return esp_now_set_peer_rate_config(broadcastAddress, &rate) == ESP_OK;
}

//CLI Callbacks:
void helpCallback(cmd* c) {
  Serial.println("Instructions at github.com/EECS373/wireless-uart");
  Serial.println("Commands:");
  Serial.println();
  Serial.println(cli.toString());
}

//stat
void statusCallback(cmd* c) {
  portENTER_CRITICAL(&mux);
  uint32_t accepted = rx_accepted;
  uint32_t wrong_subchannel = rx_wrong_subchannel;
  portEXIT_CRITICAL(&mux);

  Serial.println("Status:");
  Serial.printf("  Version: %.2f\r\n", version);
  Serial.printf("  Wifi Channel: %d\r\n", wifi_channel);
  Serial.printf("  Sub-channel: %d\r\n", sub_channel);
  Serial.printf("  MAC Address: %s\r\n", WiFi.macAddress().c_str());
  Serial.printf("  Peer: %02X:%02X:%02X:%02X:%02X:%02X (FF:FF:FF:FF:FF:FF = broadcast mode)\r\n",
    broadcastAddress[0], broadcastAddress[1], broadcastAddress[2],
    broadcastAddress[3], broadcastAddress[4], broadcastAddress[5]);
  Serial.printf("  UART Baud Rate: %d\r\n", uart_baud);
  Serial.printf("  Terminal/USB Baud Rate: %d\r\n", debug_baud);
  Serial.printf("  ESP-NOW RX packets: %lu accepted, %lu sub-channel mismatches\r\n",
    (unsigned long)accepted, (unsigned long)wrong_subchannel);
}

void wifichannelCallback(cmd* c) {
  Command cmd(c);
  int channel = cmd.getArg(0).getValue().toInt();
  if(channel < 1 || channel > 11)
    Serial.println("Invalid channel, must be a number from 1 to 11");
  else{
    nvmem.begin("parameters", false);
    nvmem.putUInt("wifichannel", channel);
    nvmem.end();
    wifi_channel = channel;
    esp_wifi_set_channel(wifi_channel, WIFI_SECOND_CHAN_NONE);
    esp_wifi_scan_stop();
    if (!applyPeer())
      Serial.println("Failed to modify peer");
    else
      Serial.printf("Wi-Fi channel set to %d\r\n", wifi_channel);
  }
}

void subchannelCallback(cmd* c) {
  Command cmd(c);
  int channel = cmd.getArg(0).getValue().toInt();
  if(channel < 0 || channel > 255)
    Serial.println("Invalid channel, must be a number from 0 to 255");
  else{
    nvmem.begin("parameters", false);
    nvmem.putUChar("subchannel", channel);
    nvmem.end();
    portENTER_CRITICAL(&mux);
    sub_channel = channel;
    portEXIT_CRITICAL(&mux);
    Serial.printf("Sub-channel set to %d\r\n", sub_channel);
  }
}

void uartCallback(cmd* c) {
  Command cmd(c);
  int baud = cmd.getArg(0).getValue().toInt();
  if(baud < 1 || baud > 5000000)
    Serial.println("Invalid baudrate, must be a number from 1 to 5000000");
  else{
    nvmem.begin("parameters", false);
    nvmem.putUInt("uartbaud", baud);
    nvmem.end();

    uart_baud = baud;
    Serial0.begin(uart_baud);
    Serial0.setRxFIFOFull(64);
    Serial.printf("UART baud set to %d\r\n", baud);
  }
}

void debugCallback(cmd* c) {
  Command cmd(c);
  int baud = cmd.getArg(0).getValue().toInt();
  if(baud < 1 || baud > 5000000)
    Serial.println("Invalid baudrate, must be a number from 1 to 5000000");
  else{
    nvmem.begin("parameters", false);
    nvmem.putUInt("debugbaud", baud);
    nvmem.end();

    debug_baud = baud;
    Serial.begin(debug_baud);
    Serial.printf("Terminal/USB baud set to %d\r\n", baud);
  }
}

//peer
void setPeerCallback(cmd* c){
  Command cmd(c);
  String macStr = cmd.getArg(0).getValue();
  uint8_t mac[6];
  if(sscanf(macStr.c_str(), "%hhx:%hhx:%hhx:%hhx:%hhx:%hhx",
            &mac[0],&mac[1],&mac[2],&mac[3],&mac[4],&mac[5]) != 6){
      Serial.println("Invalid MAC. Format: 12:34:56:78:9A:BC");
      return;
  }
  // Remove the OLD peer first
  esp_now_del_peer(broadcastAddress);

  memcpy(broadcastAddress, mac, 6);
  nvmem.begin("parameters", false);
  nvmem.putBytes("peer", broadcastAddress, 6);
  nvmem.end();

  if(applyPeer())
      Serial.printf("Peer set to %s\r\n", macStr.c_str());
  else
      Serial.println("Failed to modify peer");

}

void sendCallback(cmd* c) {
  Command cmd(c);
  String message = cmd.getArg(0).getValue();
  if (message.length() == 0) {
    Serial.println("Usage: send <text>");
    return;
  }
  if (message.length() > MAX_PAYLOAD_SIZE) {
    Serial.printf("Text exceeds the %u-byte payload limit\r\n", (unsigned)MAX_PAYLOAD_SIZE);
    return;
  }
  if (send_state.load() != SendState::Ready) {
    Serial.println("ESP-NOW is busy. Try again.");
    return;
  }

  memcpy(wifi_tx_buffer + 1, message.c_str(), message.length());
  sendPayload(message.length(), SendState::TextPending);
}

//reset
void resetCallback(cmd* c) {
  // Remove the OLD peer first (before the address is overwritten)
  esp_now_del_peer(broadcastAddress);

  memset(broadcastAddress, 0xFF, 6);
  nvmem.begin("parameters", false);
  nvmem.putUInt("wifichannel", 1);
  nvmem.putUInt("debugbaud", 115200);
  nvmem.putUInt("uartbaud", 115200);
  nvmem.putUChar("subchannel", 0);
  nvmem.putBytes("peer", broadcastAddress, 6);
  nvmem.end();
  wifi_channel = 1;
  uart_baud = 115200;
  debug_baud = 115200;
  portENTER_CRITICAL(&mux);
  sub_channel = 0;
  portEXIT_CRITICAL(&mux);

  esp_wifi_set_channel(wifi_channel, WIFI_SECOND_CHAN_NONE);
  esp_wifi_scan_stop();
  if (!applyPeer()) {
    Serial.println("Failed to modify peer");
  }
  Serial0.begin(uart_baud);
  Serial0.setRxFIFOFull(64);
  Serial.begin(debug_baud);
  Serial.println("Reset to defaults");
}

// Callback in case of an error
void errorCallback(cmd_error* e) {
    CommandError cmdError(e); // Create wrapper object

    Serial.print("ERROR: ");
    Serial.println(cmdError.toString());

    if (cmdError.hasCommand()) {
        Serial.print("Did you mean \"");
        Serial.print(cmdError.getCommand().toString());
        Serial.println("\"?");
    }
}

void setup() {
  //Initialize LED
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, 0); //indicate that in setup
  
  // Open namespace "parameters" in read-write mode (false)
  nvmem.begin("parameters", false);

  //start timer
  LED_timer = timerBegin(1000000); // 1 MHz

  //trigger interrupt with timer every 100ms
  timerAttachInterrupt(LED_timer, &ledTimer);

  // Get stored values
  debug_baud = nvmem.getUInt("debugbaud", 115200);
  uart_baud = nvmem.getUInt("uartbaud", 115200);
  wifi_channel = nvmem.getUInt("wifichannel", 1);
  sub_channel = nvmem.getUChar("subchannel", 0);
  if(nvmem.getBytesLength("peer") == 6){
    nvmem.getBytes("peer", broadcastAddress, 6);
  }

  nvmem.end();

  //Increase UART buffer size
  Serial0.setTxBufferSize(16384);
  Serial0.setRxBufferSize(131072);

  //Start USB Serial for debug messages
  Serial.begin(debug_baud);

  //Start UART Serial
  Serial0.setTimeout(3); //set timeout to 3 milliseconds, will transmit after timeout
  Serial0.begin(uart_baud);
  Serial0.setRxFIFOFull(64);

  // Set device as a Wi-Fi Station
  WiFi.mode(WIFI_STA);
  esp_wifi_set_channel(wifi_channel, WIFI_SECOND_CHAN_NONE);
  esp_wifi_scan_stop();

  // Init ESP-NOW
  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return;
  }
  if (!applyPeer()) {
    Serial.println("Failed to set peer");
  }

  //CLI command

  cmdStatus = cli.addCommand("stat", statusCallback);
  cmdStatus.setDescription("  See configured channel and baud rates");

  cmdWifiChannel = cli.addSingleArgCmd("channel", wifichannelCallback);
  cmdWifiChannel.setDescription("  Set wifi channel (1-11)");

  cmdSubChannel = cli.addSingleArgCmd("subchannel", subchannelCallback);
  cmdSubChannel.setDescription("  Set sub-channel (0-255)");

  cmdUartBaud = cli.addSingleArgCmd("uartbaud", uartCallback);
  cmdUartBaud.setDescription("  Configure uart port baud rate");

  cmdDebugBaud = cli.addSingleArgCmd("debugbaud", debugCallback);
  cmdDebugBaud.setDescription("  Configure baud rate for this terminal(USB)");

  cmdSetPeer = cli.addSingleArgCmd("peer", setPeerCallback);
  cmdSetPeer.setDescription("  Set the receiving peer (limit 1). Format: 01:23:45:67:89:AB");

  cmdSend = cli.addSingleArgCmd("send", sendCallback);
  cmdSend.setDescription("  Send text over ESP-NOW. Usage: send <text>");

  cmdReset = cli.addCommand("reset", resetCallback);
  cmdReset.setDescription("  Reset all configurations to default.\r\n  WiFi Channel to 1.\r\n  UART and USB baud rate to 115200.\r\n");

  cmdHelp = cli.addCommand("help", helpCallback);
  cmdHelp.setDescription("  Help:\n\r  List of commands:\n\r");

  cli.setOnError(errorCallback);

  //ESPNow receive callback
  esp_now_register_recv_cb(OnDataRecv);

  //ESPNow sent callback
  esp_now_register_send_cb(OnDataSent);

  digitalWrite(LED_PIN, 1); //setup done, turn off LED
}

void loop() {
  SendState state = send_state.load();
  if (state == SendState::TextSent || state == SendState::TextFailed) {
    Serial.println(state == SendState::TextSent ? "TX: ESP-NOW send completed" : "TX: ESP-NOW send failed");
    send_state.store(SendState::Ready);
  }

  if (Serial0.available() && send_state.load() == SendState::Ready) {
    size_t bytes_received = Serial0.readBytes(&wifi_tx_buffer[1], MAX_PAYLOAD_SIZE);
    if (bytes_received > 0) sendPayload(bytes_received, SendState::UartPending);
  }

  while(true) {
    byte temp_buf[MAX_PAYLOAD_SIZE];
    uint temp_length;

    portENTER_CRITICAL(&mux);
    if(tail == head) {
      portEXIT_CRITICAL(&mux);
      break;
    }
    memcpy(temp_buf, rx_ring_buffer[tail].buffer, rx_ring_buffer[tail].length);
    temp_length = rx_ring_buffer[tail].length;
    tail = (tail + 1) % RING_BUF_SIZE;
    portEXIT_CRITICAL(&mux);

    digitalWrite(LED_PIN, 0); //LED on
    Serial0.write(temp_buf, temp_length);
    printReceivedText(temp_buf, temp_length);

    timerRestart(LED_timer); //reset timer to 0
    timerAlarm(LED_timer, 50000, false, 0); // trigger an interrupt at 50ms
    timerStart(LED_timer); // start timer
  }
  if (Serial.available()) {
        String input = Serial.readStringUntil('\n');
        if (input.length() > 0) {
            Serial.print("# ");
            Serial.println(input);
            cli.parse(input);
        }
    }
}
