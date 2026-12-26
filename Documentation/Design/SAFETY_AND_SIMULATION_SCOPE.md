# Safety and simulation scope

DEADLINE is a target-shooting game with believable physics. It is not a ballistic calculator or a training aid.

## Direction change

The first brief asked for invented units and an invented launcher. The project owner later asked for real physics and real-looking rifles in a natural world. The game now uses metres, 9.81 m/s² and a realistic bolt-action rifle. These limits stay:

- **No branded weapon.** The rifle is an original generic design. No manufacturer, model, cartridge or published specification appears.
- **No ballistic data.** One muzzle speed and one drag constant, both round numbers. No tables, no coefficients for real ammunition.
- **No adjustment procedure.** No turret values, angular units, holdover tables or zeroing steps. The reticle's ticks carry no scale. Arc Assist applies the drop correction without showing it.
- **No people or animals as targets.** Steel plates and plainly mechanical robots only. No blood or injury.
- **Lessons use neutral objects:** a ball, a cart, a lens. The physics is standard school mechanics.

Results in the game do not transfer to real equipment: see the simplifications in `PHYSICS_MODEL_SPEC.md`.
