# Gameplay systems

Rules live in `Source/DeadlineCore`. The Unreal module turns them into input, motion, picture and sound.

| System | Rules | Presentation |
| --- | --- | --- |
| Session flow and clock | – | `ADeadlineFlow` |
| Projectile, Arc Assist | `DLProjectile.h` | `ADeadlineTrajectory` |
| Wind and weather | `DLEnvironment.h` | `ADeadlineEnvironment`, `ADeadlineWindMast` |
| Targets and motion | `DLTargets.h` | `ADeadlineTarget` |
| Score, causes, explanation | `DLReview.h` | Results and replay screens |
| Lessons | `DLAcademy.h` | Academy screen |
| XP, achievements, bests | `DLProgress.h` | Progression screen, `UDeadlineSave` |
| Movement, optics, input | – | `ADeadlineCharacter`, `UDeadlineInstrument`, `ADeadlineController` |

## Rifle

`UDeadlineInstrument` owns the scope view (1x to 16x), breathing sway, recoil, muzzle flash and bolt cycle. The bolt takes 1.1 s, which is the minimum time between shots. The shot leaves along the camera's line of sight, after sway, so what the reticle covers is what the solver uses.

## Targets

One actor, configured by `FDeadlineTargetSpec`: model (plate, geometric, robot), face size and shape, motion and sensor. Motion is a pure function of time:

- **Shuttle** constant speed between two ends.
- **Sway** sinusoidal; `Speed` is the peak.
- **Stop and go** constant speed with a rest at each end.

## Multi-target runs

A station can list extra targets in `Course` and a `TimeLimit`. Attempt N uses the next target in the list. If time runs out during a flight, that flight still counts.

## What the bullet can hit

Only the active target's plane scores. Rocks and trees do not stop a bullet; a miss is followed on to the terrain for its dust and sound. The generator keeps the lane clear and verifies that every station is visible from the deck, so this is not visible in normal play. It would matter if the player could launch from anywhere.
