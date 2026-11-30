#pragma once

#include "esphome/components/number/number.h"
#include "esphome/core/component.h"

#include "component.h"

namespace esphome {
namespace wmbus_radio {

// Champ numérique Home Assistant : règle un registre du CC1101 en direct (sans reflasher).
// La valeur n'est pas mémorisée : au redémarrage, la radio reprend les valeurs du code.
class TuneNumber : public number::Number, public Component {
public:
  void set_radio(Radio *radio) { this->radio_ = radio; }
  void set_index(uint8_t index) { this->index_ = index; }

  void setup() override {
    if (this->radio_ != nullptr)
      this->publish_state(this->radio_->radio_tune_default(this->index_));
  }

protected:
  void control(float value) override {
    if (this->radio_ != nullptr)
      this->radio_->request_radio_tune(this->index_, (uint8_t) ((int) value & 0xFF));
    this->publish_state(value);
  }

  Radio *radio_{nullptr};
  uint8_t index_{0};
};

}  // namespace wmbus_radio
}  // namespace esphome
