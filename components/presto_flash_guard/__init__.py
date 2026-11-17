import esphome.codegen as cg
import esphome.config_validation as cv
import esphome.final_validate as fv
from esphome.components.presto_display.display import PrestoDisplay
from esphome.components.presto_test_ui import PrestoTestUI
from esphome.const import CONF_ID

DEPENDENCIES = ['rp2','display','presto_test_ui','preferences']
ns=cg.esphome_ns.namespace('presto_flash_guard')
PrestoFlashGuard=ns.class_('PrestoFlashGuard',cg.Component)
CONFIG_SCHEMA=cv.Schema({cv.GenerateID():cv.declare_id(PrestoFlashGuard),
                        cv.Required('display_id'):cv.use_id(PrestoDisplay),
                        cv.Required('ui_id'):cv.use_id(PrestoTestUI)}).extend(cv.COMPONENT_SCHEMA)

def validate(config):
    full=fv.full_config.get()
    if full['rp2']['board']!='presto':raise cv.Invalid('Requires the pinned local Presto board')
    if not full.get('safe_mode',{}).get('disabled',False):raise cv.Invalid('Disable safe_mode: its direct preference writes are not guarded')
    if full['preferences']['flash_write_interval'].total_milliseconds != 4294967295:
        raise cv.Invalid('Use preferences flash_write_interval: never; periodic sync bypasses the guard')
    return config

FINAL_VALIDATE_SCHEMA=validate

async def to_code(config):
    var=cg.new_Pvariable(config[CONF_ID]);await cg.register_component(var,config)
    cg.add(var.set_display(await cg.get_variable(config['display_id'])))
    cg.add(var.set_ui(await cg.get_variable(config['ui_id'])))
