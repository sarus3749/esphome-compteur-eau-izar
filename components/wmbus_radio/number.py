import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import number
from esphome.const import ENTITY_CATEGORY_CONFIG

from . import RadioComponent, radio_ns

CONF_WMBUS_RADIO_ID = "wmbus_radio_id"
CONF_PARAMETER = "parameter"

TuneNumber = radio_ns.class_("TuneNumber", number.Number, cg.Component)

# nom du registre CC1101 : (indice dans le pilote, minimum, maximum)
PARAMETERS = {
    "fsctrl0": (0, -128, 127),
    "foccfg": (1, 0, 255),
    "bscfg": (2, 0, 255),
    "mdmcfg4": (3, 0, 255),
    "mdmcfg3": (4, 0, 255),
    "deviatn": (5, 0, 255),
    "agcctrl2": (6, 0, 255),
    "agcctrl1": (7, 0, 255),
    "agcctrl0": (8, 0, 255),
}

CONFIG_SCHEMA = (
    number.number_schema(
        TuneNumber,
        entity_category=ENTITY_CATEGORY_CONFIG,
        icon="mdi:tune",
    )
    .extend(
        {
            cv.GenerateID(CONF_WMBUS_RADIO_ID): cv.use_id(RadioComponent),
            cv.Required(CONF_PARAMETER): cv.one_of(*PARAMETERS, lower=True),
        }
    )
    .extend(cv.COMPONENT_SCHEMA)
)


async def to_code(config):
    index, low, high = PARAMETERS[config[CONF_PARAMETER]]
    var = await number.new_number(config, min_value=low, max_value=high, step=1)
    await cg.register_component(var, config)
    radio = await cg.get_variable(config[CONF_WMBUS_RADIO_ID])
    cg.add(var.set_radio(radio))
    cg.add(var.set_index(index))
