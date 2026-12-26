import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components.presto_display.display import MaintenanceUI, PrestoDisplay
from esphome.const import CONF_ID

DEPENDENCIES = ["display"]
ns = cg.esphome_ns.namespace("presto_dashboard")
Dashboard = ns.class_("Dashboard", cg.Component, MaintenanceUI)
CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(): cv.declare_id(Dashboard),
    cv.Required("display_id"): cv.use_id(PrestoDisplay),
}).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add(var.set_display(await cg.get_variable(config["display_id"])))
