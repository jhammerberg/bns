#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <string.h>

#include "../../common/protocol.h"

constexpr uint8_t WIFI_CHANNEL = 2;
constexpr uint8_t SUB_CHANNEL = 100;
constexpr size_t SENDER_SLOTS = 4;

constexpr const char *SHAPE_NAMES[BNS_SHAPE_COUNT] = {
    "none", "triangle", "zigzag", "circle", "v", "s", "hourglass",
};
// Keep the shape-to-spell mapping in sync with base/src/game/spells.c.
constexpr const char *SPELL_NAMES[BNS_SHAPE_COUNT] = {
    nullptr, "Heal", "Lightning", "Shield", "Fireball", "Poison", "Meteor",
};

enum class FrameField { Sync, Version, Wand, Sequence, Shape };

struct Sender {
  uint8_t mac[6];
  FrameField field;
  bns_packet_t packet;
};

static Sender senders[SENDER_SLOTS];
static size_t senderCount;
static size_t nextSenderSlot;
static QueueHandle_t spellQueue;

static Sender &senderFor(const uint8_t *mac) {
  for (size_t i = 0; i < senderCount; ++i) {
    if (memcmp(senders[i].mac, mac, sizeof senders[i].mac) == 0) return senders[i];
  }

  Sender &sender = senders[nextSenderSlot];
  nextSenderSlot = (nextSenderSlot + 1) % SENDER_SLOTS;
  if (senderCount < SENDER_SLOTS) ++senderCount;
  memcpy(sender.mac, mac, sizeof sender.mac);
  sender.field = FrameField::Sync;
  return sender;
}

static void parseByte(Sender &sender, uint8_t byte) {
  // Only the sequence field can contain a sync byte as data.
  if (byte == BNS_UART_SYNC && sender.field != FrameField::Sequence) {
    sender.field = FrameField::Version;
    return;
  }

  switch (sender.field) {
    case FrameField::Sync:
      break;
    case FrameField::Version:
      sender.packet.version = byte;
      sender.field = byte == BNS_PROTOCOL_VERSION ? FrameField::Wand : FrameField::Sync;
      break;
    case FrameField::Wand:
      sender.packet.wand_id = byte;
      sender.field = byte >= 1 && byte <= 2 ? FrameField::Sequence : FrameField::Sync;
      break;
    case FrameField::Sequence:
      sender.packet.seq = byte;
      sender.field = FrameField::Shape;
      break;
    case FrameField::Shape:
      sender.field = FrameField::Sync;
      if ((byte & BNS_SHAPE_MASK) > BNS_SHAPE_NONE && (byte & BNS_SHAPE_MASK) < BNS_SHAPE_COUNT &&
          (byte & ~(BNS_SHAPE_MASK | BNS_SHAPE_PERFECT)) == 0) {
        sender.packet.shape = byte;
        xQueueSend(spellQueue, &sender.packet, 0);
      }
      break;
  }
}

static void onDataReceived(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
  if (len <= 1 || data[0] != SUB_CHANNEL) return;

  // Wireless_UART can split or combine frames when it chunks its UART input.
  // Decode per sender in the Wi-Fi task and print from the Arduino loop.
  Sender &sender = senderFor(info->src_addr);
  for (int i = 1; i < len; ++i) {
    parseByte(sender, data[i]);
  }
}

static bool checkRadio(esp_err_t result) {
  if (result == ESP_OK) return true;
  Serial.printf("BNS receiver radio error: %s\n", esp_err_to_name(result));
  return false;
}

void setup() {
  Serial.begin(115200);
  spellQueue = xQueueCreate(32, sizeof(bns_packet_t));
  if (!spellQueue) {
    Serial.println("Could not create spell queue");
    return;
  }
  if (!WiFi.mode(WIFI_STA)) {
    Serial.println("Could not start Wi-Fi station mode");
    return;
  }
  if (!checkRadio(esp_wifi_set_channel(WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE)) ||
      !checkRadio(esp_now_init()) || !checkRadio(esp_now_register_recv_cb(onDataReceived))) {
    return;
  }

  Serial.printf("BNS receiver ready on channel %u, sub-channel %u, MAC %s\n",
                unsigned(WIFI_CHANNEL), unsigned(SUB_CHANNEL), WiFi.macAddress().c_str());
}

void loop() {
  if (!spellQueue) {
    delay(1000);
    return;
  }

  bns_packet_t packet;
  if (xQueueReceive(spellQueue, &packet, pdMS_TO_TICKS(100)) == pdTRUE) {
    // the simulator's --serial reads this line, including " perfect"
    const uint8_t shape = packet.shape & BNS_SHAPE_MASK;
    Serial.printf("Received %s from wand %u seq=%u shape=%s%s\n", SPELL_NAMES[shape],
                  unsigned(packet.wand_id), unsigned(packet.seq), SHAPE_NAMES[shape],
                  packet.shape & BNS_SHAPE_PERFECT ? " perfect" : "");
  }
}
