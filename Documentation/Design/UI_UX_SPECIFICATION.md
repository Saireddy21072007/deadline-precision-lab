# Interface specification

Slate, written in C++, over the live valley. Tokens live in `DeadlineStyle.h`.

## Rules

- One accent for actual (cyan, circle), one for predicted (amber, diamond).
- Sentence case. Units are always shown: m, m/s, s.
- A play view stays clean: nothing appears that does not help the next decision.
- Mouse, keyboard and gamepad reach every control, with a visible focus state.
- Text scale, reduced motion, reticle colour and a minimal HUD are settings.

## Screens

| Screen | Contents |
| --- | --- |
| Main menu | New game, Continue, Training academy, Free practice, Challenges, Progression, Settings, Exit |
| Environment select | Stations by mode with best scores; future environments labelled as planned |
| Academy | Lesson list, ideas, one variable, a prediction, graph, explanation |
| Practice setup | Target, motion, wind, weather, hour, Arc Assist |
| HUD | Focus, magnification, wind arrow, marker, attempts, time, key prompts |
| Weather panel | Conditions and how they affect the air |
| Results | Score, prediction, target face, causes, explanation |
| Replay | Scrub, four rates, side and top graphs |
| Progression | Level, means, bests, lessons, achievements, history |
| Settings | Audio, display, controls with remapping, accessibility |
| Pause | Resume, settings, menu |

## Optical view

One camera with a narrowed field of view and a painted lens mask, instead of a second scene render. This keeps the full frame budget on an integrated GPU. The reticle is a broken ring, a centre dot and plain ticks with no measurement scale.
