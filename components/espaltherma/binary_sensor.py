import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import binary_sensor
from esphome.const import CONF_ID
from . import ESPAltherma, espaltherma_ns, CONF_REGISTRY_ID, CONF_OFFSET, CONF_CONV_ID, CONF_DATA_SIZE, CONF_DATA_TYPE

DEPENDENCIES = ["espaltherma"]

CONFIG_SCHEMA = binary_sensor.binary_sensor_schema().extend(
    {
        cv.GenerateID("espaltherma_id"): cv.use_id(ESPAltherma),
        cv.Required(CONF_REGISTRY_ID): cv.hex_uint8_t,
        cv.Required(CONF_OFFSET): cv.int_,
        cv.Required(CONF_CONV_ID): cv.int_,
        cv.Optional(CONF_DATA_SIZE, default=1): cv.int_range(min=1, max=4),
        cv.Optional(CONF_DATA_TYPE, default=-1): cv.int_,
    }
)


async def to_code(config):
    hub = await cg.get_variable(config["espaltherma_id"])
    sens = await binary_sensor.new_binary_sensor(config)
    cg.add(
        hub.register_binary_sensor(
            sens,
            cg.StructInitializer(
                espaltherma_ns.struct("SensorConfig"),
                ("registry_id", config[CONF_REGISTRY_ID]),
                ("offset", config[CONF_OFFSET]),
                ("conv_id", config[CONF_CONV_ID]),
                ("data_size", config[CONF_DATA_SIZE]),
                ("data_type", config[CONF_DATA_TYPE]),
            ),
        )
    )
