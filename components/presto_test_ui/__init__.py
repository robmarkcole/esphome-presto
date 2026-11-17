import esphome.codegen as cg
import esphome.config_validation as cv
from esphome import automation
from esphome.components import touchscreen
from esphome.components.presto_display.display import PrestoDisplay, MaintenanceUI
from esphome.components.presto_touch_bus import PrestoTouchBus
from esphome.const import CONF_ID

DEPENDENCIES = ['display', 'presto_touch_bus', 'touchscreen']
ns = cg.esphome_ns.namespace('presto_test_ui')
PrestoTestUI = ns.class_('PrestoTestUI', cg.Component, MaintenanceUI)
CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(): cv.declare_id(PrestoTestUI),
    cv.Required('display_id'): cv.use_id(PrestoDisplay),
    cv.Required('touchscreen_id'): cv.use_id(touchscreen.Touchscreen),
    cv.Required('bus_id'): cv.use_id(PrestoTouchBus),
    cv.Required('on_request'): automation.validate_automation(single=True),
}).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    for key, setter in [('display_id', var.set_display), ('touchscreen_id', var.set_touchscreen), ('bus_id', var.set_bus)]:
        cg.add(setter(await cg.get_variable(config[key])))
    await automation.build_automation(var.get_request_trigger(), [(cg.bool_, 'turn_on')], config['on_request'])
