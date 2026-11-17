import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.components.presto_display.display import PrestoDisplay

DEPENDENCIES = ['rp2']
ns = cg.esphome_ns.namespace('presto_psram')
PrestoPSRAM = ns.class_('PrestoPSRAM', cg.Component)
CONFIG_SCHEMA = cv.Schema({cv.GenerateID(): cv.declare_id(PrestoPSRAM), cv.Required('display_id'): cv.use_id(PrestoDisplay)}).extend(cv.COMPONENT_SCHEMA)

async def to_code(config):
    cg.add_build_flag('-DRP2350_PSRAM_CS=47')
    cg.add_platformio_option('board_upload.psram_length', 8388608)
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    panel = await cg.get_variable(config['display_id'])
    cg.add(var.set_panel(panel))
