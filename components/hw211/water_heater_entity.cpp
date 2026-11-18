#include "water_heater_entity.h"

#ifdef USE_HW211_WATER_HEATER
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

#include <algorithm>
#include <cmath>

namespace esphome::hw211 {

using namespace water_heater;
static const char *const TAG = "hw211.water_heater";

void Hw211WaterHeater::setup() {
  this->timeout_ms_ = std::max<uint32_t>(30000, this->parent_->get_update_interval() * 3);
  this->parent_->add_on_offline_callback([this](int, int) {
    this->received_ = 0;
    this->update();
  });
  for (uint8_t i = 0; i < this->sources_.size(); i++) {
    this->sources_[i]->add_on_state_callback([this, i](float value) {
      if (!std::isfinite(value) || value < 0 || value >= 32767 || (i == 0 && value > 1)) {
        this->received_ &= ~(1U << i);
      } else {
        this->received_ |= 1U << i;
        this->updated_[i] = millis();
      }
      this->update();
    });
  }
}

bool Hw211WaterHeater::fresh_() const {
  if (this->received_ != 0x0F)
    return false;
  for (auto updated : this->updated_)
    if (millis() - updated > this->timeout_ms_)
      return false;
  return true;
}

void Hw211WaterHeater::update() {
  if (!this->fresh_()) {
    if (!std::isnan(this->current_temperature_) || !std::isnan(this->target_temperature_)) {
      this->current_temperature_ = NAN;
      this->target_temperature_ = NAN;
      this->publish_state();
    }
    return;
  }
  const bool on = this->sources_[0]->state == 1;
  auto mode = WATER_HEATER_MODE_OFF;
  if (on) {
    auto found = std::find_if(this->modes_.begin(), this->modes_.end(), [this](const auto &entry) {
      return entry.second == this->sources_[1]->state;
    });
    if (found == this->modes_.end()) {
      this->status_set_warning("Controller mode is missing from mode_map");
      return;
    }
    mode = found->first;
  }
  this->status_clear_warning();
  const float current = this->sources_[2]->state * 0.5f - 30.0f;
  const float target = this->sources_[3]->state * 0.5f - 30.0f;
  if (this->mode_ == mode && this->is_on() == on && this->current_temperature_ == current &&
      this->target_temperature_ == target)
    return;
  this->mode_ = mode;
  this->set_state_flag_(WATER_HEATER_STATE_ON, on);
  this->current_temperature_ = current;
  this->target_temperature_ = target;
  this->publish_state();
}

WaterHeaterTraits Hw211WaterHeater::traits() {
  WaterHeaterTraits traits;
  traits.add_feature_flags(WATER_HEATER_SUPPORTS_CURRENT_TEMPERATURE | WATER_HEATER_SUPPORTS_TARGET_TEMPERATURE |
                           WATER_HEATER_SUPPORTS_OPERATION_MODE | WATER_HEATER_SUPPORTS_ON_OFF);
  WaterHeaterModeMask modes{WATER_HEATER_MODE_OFF};
  for (const auto &entry : this->modes_)
    modes.insert(entry.first);
  traits.set_supported_modes(modes);
  traits.set_min_temperature(10);
  traits.set_max_temperature(75);
  traits.set_target_temperature_step(1);
  return traits;
}

bool Hw211WaterHeater::write_register_(uint16_t address, uint16_t value) {
  const std::array<uint16_t, 1> values{value};
  if (this->write_multiple_registers(address, values))
    return true;
  ESP_LOGW(TAG, "Write to register %u was refused", address);
  return false;
}

void Hw211WaterHeater::control(const WaterHeaterCall &call) {
  auto on = call.get_on();
  if (call.get_mode().has_value()) {
    const auto mode = *call.get_mode();
    if (mode == WATER_HEATER_MODE_OFF) {
      on = false;
    } else {
      for (const auto &entry : this->modes_) {
        if (entry.first == mode) {
          if (!this->write_register_(1012, entry.second))
            return;
          on = true;
          break;
        }
      }
    }
  }
  const float target = call.get_target_temperature();
  if (std::isfinite(target)) {
    if (this->target_temperature_writable_) {
      if (!this->write_register_(1104, static_cast<uint16_t>(std::lround(target * 2 + 60))))
        return;
    } else {
      ESP_LOGI(TAG, "Target temperature is read-only; retaining controller value");
      this->publish_state();
    }
  }
  if (on.has_value())
    this->write_register_(1011, *on ? 1 : 0);
  // Writes are requests. Only register readback publishes the resulting state.
  this->parent_->update();
}

void Hw211WaterHeater::dump_config() {
  LOG_WATER_HEATER("", "HW211 water heater", this);
  ESP_LOGCONFIG(TAG, "  Target temperature writes: %s", YESNO(this->target_temperature_writable_));
}

}  // namespace esphome::hw211
#endif
