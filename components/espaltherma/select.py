import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import select
from esphome import pins
from esphome.const import CONF_ID
from . import espaltherma_ns

DEPENDENCIES = ["espaltherma"]

CONF_SG1_PIN = "sg1_pin"
CONF_SG2_PIN = "sg2_pin"
CONF_ACTIVE_HIGH = "active_high"

SmartGridSelect = espaltherma_ns.class_(
    "SmartGridSelect", select.Select, cg.Component
)

CONFIG_SCHEMA = select.select_schema(SmartGridSelect).extend(
    {
        cv.Required(CONF_SG1_PIN): pins.internal_gpio_output_pin_schema,
        cv.Required(CONF_SG2_PIN): pins.internal_gpio_output_pin_schema,
        cv.Optional(CONF_ACTIVE_HIGH, default=True): cv.boolean,
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = await select.new_select(
        config,
        options=["Free Running", "Forced Off", "Recommended On", "Forced On"],
    )
    await cg.register_component(var, config)

    sg1_pin = await cg.gpio_pin_expression(config[CONF_SG1_PIN])
    sg2_pin = await cg.gpio_pin_expression(config[CONF_SG2_PIN])
    cg.add(var.set_sg1_pin(sg1_pin))
    cg.add(var.set_sg2_pin(sg2_pin))
    cg.add(var.set_active_high(config[CONF_ACTIVE_HIGH]))
