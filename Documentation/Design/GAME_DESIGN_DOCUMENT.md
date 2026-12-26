# Game design

## The loop

Observe → predict → fire → watch → review → try again. One attempt takes 20 to 40 seconds. The bullet arrives in 0.1 to 1.1 seconds; the ring of the steel comes back later still, because sound is slower.

| Step | Player does | Game gives back |
| --- | --- | --- |
| Observe | Reads flags, vanes, foliage, the weather panel | Local wind differs along the valley |
| Focus | Sets the scope's focus distance | Arc Assist handles still-air drop for that distance |
| Predict | Places an amber marker on the target plane | The marker is stored relative to the target's centre |
| Fire | Fires one round, then the bolt cycles | Report, recoil, vapour trail, echo |
| Review | Reads score, causes and graphs; scrubs the replay | One clear reason per influence |

**Arc Assist** exists so beginners start with one unknown (wind) instead of three. It solves the still-air arc to the focused distance. Wind, target motion and a wrong focus stay the player's problem. It can be turned off.

## Modes

| Mode | Shots | Conditions | Purpose |
| --- | --- | --- | --- |
| Training Academy | open | gentle | Eight guided steps, plus six physics lessons |
| Free Practice | open | player sets everything | Experiment |
| Precision Challenge | fixed | fixed | Smaller and farther targets |
| Moving Target Lab | open | light wind | Shuttle, sway, stop-and-go, moving robot |
| Environmental Challenge | fixed | gusts, fog, rain | Read changing conditions |
| Timed course | fixed, on a clock | fixed | Several targets in turn |

## Scoring

- Accuracy: `100 - 60 r`, where `r` is 0 at the centre and 1 at the edge. A miss scores 0. A square target uses its half width.
- Prediction: `100 e^(-error / tolerance)`, tolerance = the target's full size or 0.5 m, whichever is larger.
- Rings: five equal bands that match the painted rings.
- A challenge passes when mean accuracy reaches the station's pass mark.

## Progression

XP comes from accuracy (up to 10), prediction (up to 20), new achievements (25), first completion of a lesson (75) and passed challenges (50). Prediction pays twice as much as accuracy on purpose. Level n starts at `100 n (n-1)` XP. Levels are recognition only; nothing is locked behind them and nothing is sold.

Nine achievements: First ring, Dead centre, Called it, Honest miss, Wind reader, Moving mark, Curious, Scholar, Challenge clear.
