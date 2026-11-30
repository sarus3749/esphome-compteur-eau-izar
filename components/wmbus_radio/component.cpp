#include "component.h"
#include "log_flags.h"

#include "esphome/core/hal.h"

#include "freertos/queue.h"
#include "freertos/task.h"

#define ASSERT(expr, expected, before_exit)                                    \
  {                                                                            \
    auto result = (expr);                                                      \
    if (!!result != expected) {                                                \
      ESP_LOGE(TAG, "Assertion failed: %s -> %d", #expr, (int)(uintptr_t)result);              \
      before_exit;                                                             \
      return;                                                                  \
    }                                                                          \
  }

#define ASSERT_SETUP(expr) ASSERT(expr, 1, this->mark_failed())

namespace esphome {
namespace wmbus_radio {

volatile bool log_trames = false;
volatile bool log_crc = true;
volatile bool log_octets = false;
static const char *TAG = "wmbus";

void Radio::setup() {
  ASSERT_SETUP(this->packet_queue_ = xQueueCreate(3, sizeof(Packet *)));

  // High priority to avoid FIFO overflow (fills in 5.12ms at 100kbps).
  // Pin to core 1 on dual-core to avoid WiFi ISR preemption on core 0.
#if portNUM_PROCESSORS > 1
  ASSERT_SETUP(xTaskCreatePinnedToCore((TaskFunction_t)this->receiver_task, "radio_recv",
                           8 * 1024, this, 24, &(this->receiver_task_handle_), 1));
#else
  ASSERT_SETUP(xTaskCreate((TaskFunction_t)this->receiver_task, "radio_recv",
                           8 * 1024, this, 24, &(this->receiver_task_handle_)));
#endif

  ESP_LOGI(TAG, "Receiver task created [%p]", this->receiver_task_handle_);

  this->radio->attach_data_interrupt(Radio::wakeup_receiver_task_from_isr,
                                     &(this->receiver_task_handle_));
}

void Radio::loop() {
  Packet *p;
  if (xQueueReceive(this->packet_queue_, &p, 0) != pdPASS)
    return;

  // Diagnostic temporaire : résultat des CRC des trames de 45 octets, à rapprocher de la ligne FREQEST.
  // (la taille doit être lue avant convert_to_frame, qui consomme les données)
  const bool full_frame = p->raw_size() == 45;
  // Octets bruts (avant décodage) des trames fortes, pour voir où elles se cassent.
  char hex[45 * 2 + 1] = {0};
  const int8_t rssi_dbm = p->raw_rssi();
  const bool log_hex = log_octets && full_frame && rssi_dbm > -75;
  if (log_hex) {
    const auto &raw = p->raw_data();
    for (size_t i = 0; i < 45; i++)
      snprintf(hex + i * 2, 3, "%02X", raw[i]);
  }
  auto frame = p->convert_to_frame();

  if (full_frame && log_crc)
    ESP_LOGI(TAG, "Trame de 45 octets : CRC %s", frame ? "valide" : "faux");
  if (log_hex)
    ESP_LOGI(TAG, "Octets bruts (%d dBm, CRC %s) : %s", (int) rssi_dbm, frame ? "valide" : "faux", hex);

  if (!frame)
    return;

  ESP_LOGV(TAG, "Have data (%zu bytes) [RSSI: %ddBm, mode: %s %s]",
           frame->data().size(), frame->rssi(), toString(frame->link_mode()),
           frame->format().c_str());

  uint8_t packet_handled = 0;
  for (auto &handler : this->handlers_)
    handler(&frame.value());

  if (frame->handlers_count())
    ESP_LOGV(TAG, "Telegram handled by %d handlers", frame->handlers_count());
  else {
    ESP_LOGD(TAG, "Telegram not handled by any handler");
    Telegram t;
    if (t.parseHeader(frame->data()) && t.addresses.empty()) {
      ESP_LOGD(TAG, "Check if telegram can be parsed on:");
    } else {
      ESP_LOGD(TAG, "Check if telegram with address %s can be parsed on:",
               t.addresses.back().id.c_str());
    }
    ESP_LOGD(TAG,
             (std::string{"https://wmbusmeters.org/analyze/"} + frame->as_hex())
                 .c_str());
  }
}

void Radio::wakeup_receiver_task_from_isr(TaskHandle_t *arg) {
  BaseType_t xHigherPriorityTaskWoken = pdFALSE;
  vTaskNotifyGiveFromISR(*arg, &xHigherPriorityTaskWoken);
  portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}

void Radio::receive_frame() {
  // A radio may ask for its receiver to be restarted at a short interval while it
  // waits for a frame (CC1101 does, as version_3 did). It is only restarted while idle,
  // never once a sync word or FIFO data was seen. The overall 60 s timeout is kept.
  const uint32_t refresh_ms = this->radio->idle_refresh_interval_ms();
  uint32_t got = 0;
  if (refresh_ms == 0) {
    got = ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(60000));
  } else {
    const uint32_t start = millis();
    while (true) {
      got = ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(refresh_ms));
      if (got)
        break;
      if (this->radio->idle_restart_ready()) {
        // An interrupt may have arrived during the check: keep that packet.
        got = ulTaskNotifyTake(pdTRUE, 0);
        if (got)
          break;
        this->radio->restart_rx();
      }
      if (millis() - start >= 60000)
        break;
    }
  }
  if (!got) {
    this->radio->restart_rx();
    return;
  }

  auto packet = std::make_unique<Packet>();

  if (!this->radio->read_in_task(packet->rx_data_ptr(), packet->rx_capacity(), 0)) {
    this->radio->restart_rx();
    return;
  }

  if (!packet->calculate_payload_size()) {
    this->radio->restart_rx();
    return;
  }

  if (!this->radio->read_in_task(packet->rx_data_ptr(), packet->rx_capacity(), 3)) {
    this->radio->restart_rx();
    return;
  }

  packet->set_rssi(this->radio->get_rssi());

  // Re-arm sync word detector for next packet
  this->radio->restart_rx();

  auto packet_ptr = packet.get();

  if (xQueueSend(this->packet_queue_, &packet_ptr, 0) == pdTRUE) {
    ESP_LOGV(TAG, "Queue items: %zu",
             uxQueueMessagesWaiting(this->packet_queue_));
    ESP_LOGV(TAG, "Queue send success");
    packet.release();
  } else
    ESP_LOGW(TAG, "Queue send failed");
}

void Radio::receiver_task(Radio *arg) {
  while (true)
    arg->receive_frame();
}

void Radio::add_frame_handler(std::function<void(Frame *)> &&callback) {
  this->handlers_.push_back(std::move(callback));
}

} // namespace wmbus_radio
} // namespace esphome
