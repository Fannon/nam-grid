# LoFi Tape Machine

Worn tape for lo-fi guitar sounds: tone that darkens with tape speed, wow, flutter, hiss, wear and dropouts. Find it under **Creative > LoFi Tape Machine**. Drive adds oversampled soft saturation before the transport; the separate [Tape](distortion.md#tape) module provides the full record/playback path, head bump and subtle Wow/Flutter. Use Output to match loudness as Drive rises.

![LoFi Tape Machine editor](../screenshots/modules/lofi-tape-machine.png)

## Starting points

| Sound | Speed (ips) | Wow | Flutter | Noise | Wear | Drive | Mix |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Subtle drift | 15 | 10% | 5% | 0% | 10% | 0 dB | 100% |
| Worn cassette | 3.75 | 35% | 25% | 20% | 50% | 5 dB | 100% |
| Damaged tape | 1.875 | 70% | 60% | 35% | 90% | 8 dB | 100% |
| Clean reel colour | 30 | 4% | 6% | 0% | 3% | 7 dB | 100% |
| Cassette double | 3.75 | 52% | 19% | 0% | 27% | 3 dB | 40% |
| Driven bedroom reel | 7.5 | 28% | 42% | 10% | 34% | 14 dB | 75% |

Try **Clean reel colour** for a little drive at the fastest tape speed, or **Cassette double** to blend a moving copy with the dry guitar. **Damaged tape** is fully wet and deliberately adds hiss and dropouts. The controls and their ranges are in the [module guide](creative.md#lofi-tape-machine).

## Good to know

- Slower **Speed** makes the tape darker and its wow and flutter slower, but it does not change the pitch of your guitar.
- The tape sound is slightly delayed. Partial **Mix** settings, or a clean signal in the other lane, therefore add some chorus and comb colouring; fully wet is the usual starting point.
- **Noise** hiss continues between notes. For silent pauses, lower Noise or place a gate after this module.

## Read the transport display

The display shows the actual pitch movement of the tape, not the pitch of your guitar:

- The **green** trace is wow and the **amber** trace is flutter, both over the last 2.56 seconds on a ±60 cent scale.
- Taller traces mean more pitch movement; more cycles mean faster movement. The number on the right is the largest movement in the window.
- Hiss and dropouts do not appear, because they do not move the pitch. The display dims when Mix is fully dry and clears when the module is bypassed.

LoFi Tape Machine is an original character effect, not a model of a specific tape deck, and it adds no latency.

## Saturation

Drive adds 4x oversampled saturation before the transport, using the same soft limiter as Space Tape Echo. It leaves head bump and the record/playback softening to the separate Tape module. Drive at zero bypasses saturation and retains the original transport sound. Wear continues to control bandwidth and dropouts independently; Mix leaves the dry path unchanged.
