import esphome.codegen as cg
import esphome.config_validation as cv
import esphome.final_validate as fv
from esphome.components import display
from esphome.const import CONF_ID, CONF_LAMBDA

DEPENDENCIES = ['rp2']
ns = cg.esphome_ns.namespace('presto_display')
PrestoDisplay = ns.class_('PrestoDisplay', display.DisplayBuffer)

CONFIG_SCHEMA = display.FULL_DISPLAY_SCHEMA.extend({
    cv.GenerateID(): cv.declare_id(PrestoDisplay),
}).extend(cv.polling_component_schema('100ms'))

async def to_code(config):
    cg.add_build_flag('-DPRESTO_SKIP_WIFI_INIT')
    var = cg.new_Pvariable(config[CONF_ID])
    await display.register_display(var, config)
    if CONF_LAMBDA in config:
        writer = await cg.process_lambda(config[CONF_LAMBDA], [(display.DisplayRef, 'it')], return_type=cg.void)
        cg.add(var.set_writer(writer))

def validate_build(config):
    full = fv.full_config.get()
    if full['rp2']['board'] != 'presto':
        raise cv.Invalid('This bring-up driver requires the local Presto board definition')
    if 'wifi' in full:
        raise cv.Invalid('This milestone isolates display scanout; omit Wi-Fi')
    return config

FINAL_VALIDATE_SCHEMA = validate_build
