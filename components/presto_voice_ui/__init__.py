import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import touchscreen
from esphome.components.presto_display.display import PrestoDisplay, MaintenanceUI
from esphome.components.presto_touch_bus import PrestoTouchBus
from esphome.const import CONF_ID

DEPENDENCIES = ['display', 'touchscreen', 'presto_touch_bus', 'wifi']
ns = cg.esphome_ns.namespace('presto_voice_ui')
PrestoVoiceUI = ns.class_('PrestoVoiceUI', cg.Component, MaintenanceUI)
CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(): cv.declare_id(PrestoVoiceUI),
    cv.Required('display_id'): cv.use_id(PrestoDisplay),
    cv.Required('touchscreen_id'): cv.use_id(touchscreen.Touchscreen),
    cv.Required('bus_id'): cv.use_id(PrestoTouchBus),
}).extend(cv.COMPONENT_SCHEMA)

async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    for key, setter in [('display_id', var.set_display), ('touchscreen_id', var.set_touchscreen), ('bus_id', var.set_bus)]:
        cg.add(setter(await cg.get_variable(config[key])))
