"""Check mode validation and ownership of the water heater's register readers."""

import unittest

import esphome.config_validation as cv

from components import hw211


class WaterHeaterTest(unittest.TestCase):
    def test_mode_values_must_be_unambiguous_and_off_is_separate(self):
        for value in ({}, {"eco": 2, "heat_pump": 2}, {"off": 0}, {"auto": 0}, {"eco": -1}):
            with self.subTest(value=value), self.assertRaises(cv.Invalid):
                hw211._validate_mode_map(value)
        self.assertEqual(list(hw211._validate_mode_map({"eco": 2}).values()), [2])

    def test_native_entity_owns_duplicate_controls_and_reuses_power_reader(self):
        for controls in (False, True):
            for raw in (False, True):
                config = {
                    "sheet": "dtu_wifi", "name_prefix": "HW211",
                    "include_reserved": False, "create_sensors": True,
                    "create_binary_sensors": True, "create_controls": controls,
                    "raw_registers": raw, "create_operating_state": True,
                    "create_schedule": True, "water_heater": {},
                }
                hw211._declare_generated_ids(config)
                ids = [str(value) for value in config["_hw211_generated_ids"]]
                self.assertEqual(len(ids), len(set(ids)))
                for address in hw211.WATER_HEATER_OWNED_REGISTERS:
                    owned = [value for value in ids if value.startswith(f"hw211_{address}_")]
                    if address == 1012:
                        self.assertEqual(owned, [])
                    else:
                        self.assertEqual(len(owned), 1)
                        self.assertTrue(owned[0].endswith("_state_source"))


if __name__ == "__main__":
    unittest.main()
