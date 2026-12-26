# Physics model

Real units: metres, seconds, metres per second. Gravity is 9.81 m/s².

## Motion

```
a = -k · ρ · |v - w| · (v - w)  -  g ẑ
```

| Symbol | Meaning | Default |
| --- | --- | --- |
| v₀ | muzzle speed | 800 m/s |
| g | gravity | 9.81 m/s² |
| k | drag | 0.0009 1/m |
| ρ | air density factor, set by weather | 1.00 to 1.12 |
| w | wind at the bullet's position and time | 0 to 10 m/s |

These are round numbers for a generic full-size rifle. They are not measured from, or fitted to, any product or cartridge.

Integrated with fourth-order Runge-Kutta at 480 steps per second. The crossing of the target's plane is found by linear interpolation inside the last step. Flights end at 5 s.

## Simplifications

| Real effect | Here |
| --- | --- |
| Drag changes around the speed of sound | One constant quadratic coefficient |
| Spin drift, Coriolis, yaw | Ignored |
| Temperature, pressure, altitude | One density factor per weather preset |
| Line of sight above the barrel | The path starts at the eye |

So the *shape* of each effect is right (drop grows faster than distance, wind drift grows with lost speed), and the exact numbers should not be used outside the game.

## Wind

`Sample(position, time)` is a pure function: base speed and heading, slow gusts, faster local eddies, and zones that scale or turn the wind near a place. The same seed and time always give the same wind, which makes replays exact and lets flags tell the truth.

## Weather

Five presets (clear, cloudy, fog, light rain, heavy rain) hold cloud, fog, rain, visibility, air density, wind scale and gust scale. Changes blend smoothly and pause while a bullet is in the air.

## Explaining a result

For each shot the review re-flies it with one influence removed:

- **Wind**: the same shot in still air.
- **Air resistance**: still air with drag, against still air without drag, so wind is not counted twice.
- **Target motion**: the target frozen where it was when fired.
- **Aim**: where the sight line met the target plane.

Influences interact, so the shifts are not expected to add up exactly to the miss. The interface says what each one did, not that they sum.

## Evidence

`Tests/core_tests.cpp` checks the solver against closed-form answers: vacuum flight, and straight-line quadratic drag `v = v₀ e^(-kx)`. It also checks step-size independence, left-right symmetry, zero drift without drag, and every numerical claim made in the lesson text.
