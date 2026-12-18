# Circuit Panic

A maze shooter for the Arduboy / Arduboy FX-C and the CHGame. You run through rooms of heckling robots and shoot your way out. Don't touch the electrified walls, and don't hang around too long or the Floor Polisher rolls in to clean you up.

Working title. Early days.

## What's here

### `CircuitPanicZap/` — wall-zap death test bench (Arduboy)

A standalone sketch for tuning the death you get from touching a wall. It plays a 6-frame animation (touch → jolt/crackle flicker → fizz → crispy pile → smoke) along with a crinkly piezo crackle. The animation shows at 1× in a mini room and at 4× in a zoom box.

| Button | Action |
| --- | --- |
| A | Zap |
| B | Sound on/off |
| Up / Down | Crackle length (frames at 60 fps) |
| Left / Right | Toggle-interval ceiling (low = hissy/papery, high = buzzy/crunchy) |

The current values show on screen. Once it sounds right, copy them into the game.

**Build:** Arduino IDE with the Arduboy board package and the Arduboy2 library. Open `CircuitPanicZap/CircuitPanicZap.ino` and upload.

## Planned

- Arduboy game: 1-bit, HUD in a side strip, dashed lasers
- CHGame version: 128×128 color, walls recolor as you go deeper, LoRa Versus mode
