#pragma once

namespace esphome {
namespace wmbus_radio {

// Journaux de diagnostic activables depuis Home Assistant (interrupteurs « Journal … »).
// Définis dans component.cpp ; actifs par défaut tant qu'aucun interrupteur ne les change.
extern volatile bool log_trames;   // ligne « Trame : FREQEST=… RSSI brut=… »
extern volatile bool log_crc;      // ligne « Trame de 45 octets : CRC valide/faux »
extern volatile bool log_octets;   // ligne « Octets bruts (… dBm, CRC …) : … »

}  // namespace wmbus_radio
}  // namespace esphome
