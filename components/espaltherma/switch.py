import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import switch
from esphome import pins
from esphome.const import CONF_ID, CONF_PIN, CONF_TYPE
from . import espaltherma_ns

DEPENDENCIES = ["espaltherma"]

CONF_ACTIVE_HIGH = "active_high"

ThermostatSwitch = espaltherma_ns.class_(
    "ThermostatSwitch", switch.Switch, cg.Component
)
SafetyRelaySwitch = espaltherma_ns.class_(
    "SafetyRelaySwitch", switch.Switch, cg.Component
)

SWITCH_TYPES = {
    "thermostat": ThermostatSwitch,
    "safety_relay": SafetyRelaySwitch,
}

CONFIG_SCHEMA = (
    switch.switch_schema(ThermostatSwitch)
    .extend(
        {
            cv.Required(CONF_TYPE): cv.one_of(*SWITCH_TYPES, lower=True),
            cv.Required(CONF_PIN): pins.internal_gpio_output_pin_schema,
            cv.Optional(CONF_ACTIVE_HIGH, default=True): cv.boolean,
        }
    )
    .extend(cv.COMPONENT_SCHEMA)
)


async def to_code(config):
    switch_type = config[CONF_TYPE]
    cls = SWITCH_TYPES[switch_type]

    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await switch.register_switch(var, config)

    pin = await cg.gpio_pin_expression(config[CONF_PIN])
    cg.add(var.set_pin(pin))
    cg.add(var.set_active_high(config[CONF_ACTIVE_HIGH]))
