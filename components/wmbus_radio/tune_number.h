#pragma once

#include "esphome/components/number/number.h"
#include "esphome/core/component.h"
#include "esphome/core/preferences.h"

#include "component.h"

namespace esphome {
namespace wmbus_radio {

// Champ numérique Home Assistant : règle un registre du CC1101 en direct (sans reflasher).
// La valeur est mémorisée (flash de l'ESP32) et réappliquée au démarrage ; sans valeur mémorisée,
// la radio garde celle du code.
class TuneNumber : public number::Number, public Component {
public:
  void set_radio(Radio *radio) { this->radio_ = radio; }
  void set_index(uint8_t index) { this->index_ = index; }

  void setup() override {
    if (this->radio_ == nullptr)
      return;
    this->pref_ = global_preferences->make_preference<float>(this->get_preference_hash());
    float saved;
    if (this->pref_.load(&saved)) {
      this->radio_->request_radio_tune(this->index_, (uint8_t) ((int) saved & 0xFF));
      this->publish_state(saved);
    } else {
      this->publish_state(this->radio_->radio_tune_default(this->index_));
    }
  }

protected:
  void control(float value) override {
    if (this->radio_ != nullptr)
      this->radio_->request_radio_tune(this->index_, (uint8_t) ((int) value & 0xFF));
    this->pref_.save(&value);
    this->publish_state(value);
  }

  ESPPreferenceObject pref_;

  Radio *radio_{nullptr};
  uint8_t index_{0};
};

}  // namespace wmbus_radio
}  // namespace esphome
