import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import switch
from esphome.const import ENTITY_CATEGORY_CONFIG

from . import radio_ns

CONF_LOG = "log"

LogSwitch = radio_ns.class_("LogSwitch", switch.Switch, cg.Component)

LOGS = {"trames": 0, "crc": 1, "octets": 2}

CONFIG_SCHEMA = (
    switch.switch_schema(
        LogSwitch,
        entity_category=ENTITY_CATEGORY_CONFIG,
        icon="mdi:text-box-outline",
    )
    .extend({cv.Required(CONF_LOG): cv.one_of(*LOGS, lower=True)})
    .extend(cv.COMPONENT_SCHEMA)
)


async def to_code(config):
    var = await switch.new_switch(config)
    await cg.register_component(var, config)
    cg.add(var.set_kind(LOGS[config[CONF_LOG]]))
