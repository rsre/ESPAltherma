import json
import os
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import uart, sensor, binary_sensor, text_sensor
from esphome.const import (
    CONF_ID,
    CONF_MODEL,
    CONF_SENSORS,
    CONF_NAME,
    DEVICE_CLASS_TEMPERATURE,
    DEVICE_CLASS_PRESSURE,
    DEVICE_CLASS_CURRENT,
    DEVICE_CLASS_VOLTAGE,
    DEVICE_CLASS_FREQUENCY,
)

CODEOWNERS = ["@rstrouse"]
DEPENDENCIES = ["uart"]
AUTO_LOAD = ["sensor", "binary_sensor", "text_sensor"]

CONF_PROTOCOL = "protocol"
CONF_LOCALE = "locale"
CONF_REGISTRY_ID = "registry_id"
CONF_OFFSET = "offset"
CONF_CONV_ID = "conv_id"
CONF_DATA_SIZE = "data_size"
CONF_DATA_TYPE = "data_type"

sensor_ns = cg.esphome_ns.namespace("sensor")
SENSOR_STATE_CLASS_MEASUREMENT = sensor_ns.STATE_CLASS_MEASUREMENT

espaltherma_ns = cg.esphome_ns.namespace("espaltherma")
ESPAltherma = espaltherma_ns.class_(
    "ESPAltherma", cg.PollingComponent, uart.UARTDevice
)

CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(ESPAltherma),
            cv.Optional(CONF_MODEL): cv.string,
            cv.Optional(CONF_LOCALE, default=""): cv.string,
            cv.Optional(CONF_PROTOCOL, default="I"): cv.one_of("I", "S"),
            cv.Optional(CONF_SENSORS): cv.ensure_list(cv.string),
        }
    )
    .extend(cv.polling_component_schema("30s"))
    .extend(uart.UART_DEVICE_SCHEMA),
)


def _get_models_dir():
    return os.path.join(os.path.dirname(__file__), "..", "..", "models")


def _load_model(model_name, locale=""):
    models_dir = _get_models_dir()
    if locale:
        path = os.path.join(models_dir, locale, f"{model_name}.json")
    else:
        path = os.path.join(models_dir, f"{model_name}.json")
    if not os.path.isfile(path):
        raise cv.Invalid(f"Model file not found: {path}")
    with open(path, "r") as f:
        return json.load(f)


def _sensor_type_from_conv_id(conv_id):
    if conv_id == 200 or (300 <= conv_id <= 307):
        return "binary_sensor"
    if conv_id in (201, 203, 204, 211, 215, 216, 217, 315, 316):
        return "text_sensor"
    return "sensor"


def _guess_unit_and_device_class(sensor_def):
    conv_id = sensor_def.get("conv_id", 0)
    data_type = sensor_def.get("data_type", -1)
    label = sensor_def.get("label", "")

    unit = sensor_def.get("unit")
    device_class = sensor_def.get("device_class")

    if unit and device_class:
        return unit, device_class

    label_lower = label.lower()

    if "delta t" in label_lower:
        return "K", None
    if "(a)" in label_lower or "current" in label_lower:
        return "A", DEVICE_CLASS_CURRENT
    if "voltage" in label_lower or "(v)" in label_lower:
        return "V", DEVICE_CLASS_VOLTAGE
    if "flow sensor" in label_lower and "l/min" in label_lower:
        return "l/min", None
    if "frequency" in label_lower and "rps" in label_lower:
        return "rps", DEVICE_CLASS_FREQUENCY
    if "fan" in label_lower and "step" in label_lower:
        return "step", None
    if "expansion valve" in label_lower and "pls" in label_lower:
        return "pls", None
    if "water pump signal" in label_lower:
        return "%", None
    if "cop" in label_lower or "be_cop" in label_lower:
        return "COP", None
    if data_type == 1 or (401 <= conv_id <= 406):
        return "\u00b0C", DEVICE_CLASS_TEMPERATURE
    if data_type == 2:
        if "water pressure" in label_lower:
            return "bar", DEVICE_CLASS_PRESSURE
        return "kgcm2", DEVICE_CLASS_PRESSURE

    return unit, device_class


def _make_struct_init(sensor_def):
    """Build a SensorConfig StructInitializer."""
    return cg.StructInitializer(
        espaltherma_ns.struct("SensorConfig"),
        ("registry_id", int(sensor_def["registry_id"], 0)),
        ("offset", sensor_def["offset"]),
        ("conv_id", sensor_def["conv_id"]),
        ("data_size", sensor_def["data_size"]),
        ("data_type", sensor_def.get("data_type", -1)),
    )


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)

    cg.add(var.set_protocol(ord(config[CONF_PROTOCOL])))

    # Shorthand sensor mode
    if CONF_SENSORS not in config or CONF_MODEL not in config:
        return

    model_data = _load_model(config[CONF_MODEL], config.get(CONF_LOCALE, ""))
    sensor_map = {s["id"]: s for s in model_data.get("sensors", [])}
    sensor_ids = config[CONF_SENSORS]

    # Pre-count entities by type so we can set ESPHOME_ENTITY_*_COUNT defines.
    # The framework only counts YAML-declared entities; our programmatic ones
    # need to be added manually for the StaticVector sizing.
    extra_sensors = 0
    extra_binary_sensors = 0
    extra_text_sensors = 0
    for sid in sensor_ids:
        if sid not in sensor_map:
            continue
        sdef = sensor_map[sid]
        stype = sdef.get("type", _sensor_type_from_conv_id(sdef["conv_id"]))
        if stype == "sensor":
            extra_sensors += 1
        elif stype == "binary_sensor":
            extra_binary_sensors += 1
        elif stype == "text_sensor":
            extra_text_sensors += 1

    cg.add_define("USE_SENSOR")
    cg.add_define("USE_BINARY_SENSOR")
    cg.add_define("USE_TEXT_SENSOR")
    # Override entity counts to include our programmatic entities.
    # Add generous headroom for any YAML-declared entities of the same type.
    cg.add_define("ESPHOME_ENTITY_SENSOR_COUNT", extra_sensors + 10)
    cg.add_define("ESPHOME_ENTITY_BINARY_SENSOR_COUNT", extra_binary_sensors + 10)
    cg.add_define("ESPHOME_ENTITY_TEXT_SENSOR_COUNT", extra_text_sensors + 10)

    for sensor_id in sensor_ids:
        if sensor_id not in sensor_map:
            raise cv.Invalid(
                f"Sensor '{sensor_id}' not found in model '{config[CONF_MODEL]}'"
            )

        sensor_def = sensor_map[sensor_id]
        sensor_type = sensor_def.get(
            "type", _sensor_type_from_conv_id(sensor_def["conv_id"])
        )
        label = sensor_def.get("label", sensor_id)
        sc = _make_struct_init(sensor_def)

        if sensor_type == "sensor":
            unit, device_class = _guess_unit_and_device_class(sensor_def)
            sid = cv.declare_id(sensor.Sensor)(f"sensor_{sensor_id}")
            sens = cg.new_Pvariable(sid)
            cg.add(sens.set_name(label))
            cg.add(sens.set_disabled_by_default(False))
            if unit:
                cg.add(sens.set_unit_of_measurement(unit))
            if device_class:
                cg.add(sens.set_device_class(device_class))
            cg.add(sens.set_state_class(SENSOR_STATE_CLASS_MEASUREMENT))
            cg.add(sens.set_accuracy_decimals(1))
            cg.add(cg.App.register_sensor(sens))
            cg.add(var.register_sensor(sens, sc))

        elif sensor_type == "binary_sensor":
            bid = cv.declare_id(binary_sensor.BinarySensor)(
                f"binary_sensor_{sensor_id}"
            )
            bsens = cg.new_Pvariable(bid)
            cg.add(bsens.set_name(label))
            cg.add(bsens.set_disabled_by_default(False))
            cg.add(cg.App.register_binary_sensor(bsens))
            cg.add(var.register_binary_sensor(bsens, sc))

        elif sensor_type == "text_sensor":
            tid = cv.declare_id(text_sensor.TextSensor)(
                f"text_sensor_{sensor_id}"
            )
            tsens = cg.new_Pvariable(tid)
            cg.add(tsens.set_name(label))
            cg.add(tsens.set_disabled_by_default(False))
            cg.add(cg.App.register_text_sensor(tsens))
            cg.add(var.register_text_sensor(tsens, sc))
