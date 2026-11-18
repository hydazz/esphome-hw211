#pragma once

#include "esphome/core/defines.h"

#ifdef USE_HW211_WATER_HEATER
#include "esphome/components/modbus_controller/modbus_controller.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/water_heater/water_heater.h"
#include "esphome/core/component.h"

#include <array>
#include <vector>

namespace esphome::hw211 {

class Hw211WaterHeater : public water_heater::WaterHeater,
                         public PollingComponent,
                         public modbus_controller::WriterEntity {
 public:
  Hw211WaterHeater() : PollingComponent(1000) {}
  void set_parent(modbus_controller::ModbusController *parent) {
    this->parent_ = parent;
    this->set_controller_(parent);
  }
  void set_source(uint8_t index, sensor::Sensor *source) { this->sources_[index] = source; }
  void add_mode(water_heater::WaterHeaterMode mode, uint16_t value) { this->modes_.emplace_back(mode, value); }
  void set_target_temperature_writable(bool value) { this->target_temperature_writable_ = value; }
  void setup() override;
  void update() override;
  void dump_config() override;
  water_heater::WaterHeaterCallInternal make_call() override { return water_heater::WaterHeaterCallInternal(this); }
  void control(const water_heater::WaterHeaterCall &call) override;

 protected:
  water_heater::WaterHeaterTraits traits() override;
  bool write_register_(uint16_t address, uint16_t value);
  bool fresh_() const;

  modbus_controller::ModbusController *parent_{};
  // Power, active mode, display temperature, target temperature (raw words).
  std::array<sensor::Sensor *, 4> sources_{};
  std::array<uint32_t, 4> updated_{};
  std::vector<std::pair<water_heater::WaterHeaterMode, uint16_t>> modes_;
  uint32_t timeout_ms_{};
  uint8_t received_{};
  bool target_temperature_writable_{true};
};

}  // namespace esphome::hw211
#endif
