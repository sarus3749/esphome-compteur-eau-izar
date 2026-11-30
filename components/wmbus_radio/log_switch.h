#pragma once

#include "esphome/components/switch/switch.h"
#include "esphome/core/component.h"

#include "log_flags.h"

namespace esphome {
namespace wmbus_radio {

// Interrupteur Home Assistant : active ou coupe un journal de diagnostic.
class LogSwitch : public switch_::Switch, public Component {
public:
  void set_kind(uint8_t kind) { this->kind_ = kind; }

  void setup() override {
    const bool initial = this->get_initial_state_with_restore_mode().value_or(true);
    this->apply_(initial);
    this->publish_state(initial);
  }

protected:
  void write_state(bool state) override {
    this->apply_(state);
    this->publish_state(state);
  }

  void apply_(bool state) {
    switch (this->kind_) {
      case 0:
        log_trames = state;
        break;
      case 1:
        log_crc = state;
        break;
      default:
        log_octets = state;
        break;
    }
  }

  uint8_t kind_{0};
};

}  // namespace wmbus_radio
}  // namespace esphome
