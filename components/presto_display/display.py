import esphome.codegen as cg
import esphome.config_validation as cv
import esphome.final_validate as fv
from esphome.core import CORE
from esphome.components import display
from esphome.const import CONF_ID, CONF_LAMBDA

DEPENDENCIES = ['rp2']
ns = cg.esphome_ns.namespace('presto_display')
MaintenanceUI = ns.class_('MaintenanceUI')
PrestoDisplay = ns.class_('PrestoDisplay', display.DisplayBuffer)

CONFIG_SCHEMA = display.FULL_DISPLAY_SCHEMA.extend({
    cv.GenerateID(): cv.declare_id(PrestoDisplay),
    cv.Optional('indexed_480', default=False): cv.boolean,
    cv.Optional('psram_480', default=False): cv.boolean,
}).extend(cv.polling_component_schema('100ms'))

async def to_code(config):
    if 'wifi' not in CORE.config:
        cg.add_build_flag('-DPRESTO_SKIP_WIFI_INIT')
    var = cg.new_Pvariable(config[CONF_ID])
    await display.register_display(var, config)
    cg.add(var.set_psram_480(config['psram_480']))
    if config['indexed_480']:
        cg.add(var.set_indexed_480())
    if CONF_LAMBDA in config:
        writer = await cg.process_lambda(config[CONF_LAMBDA], [(display.DisplayRef, 'it')], return_type=cg.void)
        cg.add(var.set_writer(writer))

def validate_build(config):
    full = fv.full_config.get()
    if full['rp2']['board'] != 'presto':
        raise cv.Invalid('This bring-up driver requires the local Presto board definition')
    if config['indexed_480'] and (config['psram_480'] or 'presto_psram' in full):
        raise cv.Invalid('Indexed SRAM scanout requires PSRAM to be disabled')
    if config['psram_480'] and 'presto_psram' not in full:
        raise cv.Invalid('psram_480 requires presto_psram for pinned GP47 initialization')
    return config

FINAL_VALIDATE_SCHEMA = validate_build
