"""Dedicated bounded software I2C on the fixed RP2350B touch wiring."""
import esphome.codegen as cg
import esphome.config_validation as cv
import esphome.final_validate as fv
from esphome.components import i2c
from esphome.const import CONF_ID

DEPENDENCIES = ['rp2']
AUTO_LOAD = ['i2c']
ns = cg.esphome_ns.namespace('presto_touch_bus')
PrestoTouchBus = ns.class_('PrestoTouchBus', i2c.I2CBus, cg.Component)
CONFIG_SCHEMA = cv.Schema({cv.GenerateID(): cv.declare_id(PrestoTouchBus)}).extend(cv.COMPONENT_SCHEMA)


def validate_board(config):
    if fv.full_config.get()['rp2']['board'] != 'presto':
        raise cv.Invalid('This fixed bus requires the local RP2350B Presto board')
    return config


FINAL_VALIDATE_SCHEMA = validate_board


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
