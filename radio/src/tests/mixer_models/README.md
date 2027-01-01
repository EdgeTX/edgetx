# Mixer test models

## Templates

Templates by Mike Shellim (https://rc-soar.com/edgetx/), used with his
permission. They chain many virtual channels, which makes them good test
cases for the mixer's channel dependency handling.

| File | Template |
|---|---|
| `esoarplus.yml` | E-Soar Plus 4.0.0, X-tail variant |
| `f3f.yml` | F3F 6.2.0, V-tail variant |
| `dlg6s.yml` | DLG 6S 2.2.0 |
| `esoarplus310.yml` | E-Soar Plus 3.1.0, V-tail variant: 58 mixes; the model behind the startup stutter of #5976 |
| `esoarplus310x.yml` | E-Soar Plus 3.1.0, X-tail variant for the TX16S: 54 mixes, camber and crow preset, Thermal fades (2 s in, 3 s out), 5 s slow on the Landing crow compensation |

The files are the original models from the templates' `.etx` packages
(E-Soar Plus 3.1.0, both variants: as sent by Mike Shellim, saved by EdgeTX
2.12.5), with a blanked `modelRegistrationID`.

## Plane with landing gear

`plane_gear.yml` is our own: aileron, elevator, throttle and rudder on
channels 1 to 4, gear doors and gear on channels 5 and 6. The sequence of the
doors and the gear is a [mixer program](../../../../docs/development/mixer-programs.md)
in `plane_gear.prg`. SA down extends the gear, SB down selects the flight mode
Landing with 1 s fades.

To use the model in the simulator or on a radio, copy both files to `MODELS/`
with the same name, which must start with `model`: `model9.yml` and
`model9.prg`.

## Comparison with Lua

`lua_compare.yml` runs four mixer programs (`lua_compare.prg`, channels 1 to 10)
and Lua mixer scripts with the same functions (channels 17 to 26). Copy the
model as above, and the scripts from `tools/mixprog/examples/lua/` to
`SCRIPTS/MIXES/`.
