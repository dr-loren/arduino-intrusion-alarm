# Arduino Intrusion Alarm

I built this alarm for my Computer Architecture class. I wrote the [Arduino code](alarm/alarm.ino) and [wired the circuit](docs/wiring.svg) myself.

It works in three stages. You get two warnings. If you're still moving after the second one, it goes into what I called combat mode. The motor kicks in, the red LED strip starts flashing a lot faster and the DFPlayer plays the third track.

## 3D animation showcase

*36 seconds, with sound and flashing lights.*

https://github.com/user-attachments/assets/89289ec8-4017-4d2c-b3e4-c1081d585040

> I used an AI model to generate the 3D parts so I could animate how the alarm works.
>
> — Loren

## How it works

The Arduino Uno R3 gives the HC-SR501 motion sensor a minute to warm up. Once it's armed, the first motion reading starts the countdown.

| Stage | What sets it off | What happens |
| --- | --- | --- |
| 1. First warning | The sensor picks up motion | Track 1 plays and the strip flashes once a second at 100/255 brightness. |
| 2. Final warning | The sensor reads HIGH at least 5 seconds into the first warning | Track 2 plays and the strip flashes 4 times a second at full brightness. |
| 3. Combat mode | The sensor reads HIGH at least 5 seconds into the final warning | Track 3 plays, the strip flashes about 8 times a second and the motor ramps up to 200/255 PWM in 1 second. |

If you back off, the warning ends after 15 seconds. Once you get to stage 3, it runs for the full 20 seconds even if you stop moving. Either way, the alarm waits 10 seconds before arming again.

One thing about the PIR sensor is that it can stay HIGH after you stop moving. The Arduino checks the level on D2, so one long signal can actually trigger all three stages. That's why I set the sensor to repeat mode (H) with the shortest hold time.

## The code

I used a state machine on the ATmega328P. The five states are `DISARMED`, `ARMING`, `ARMED`, `TRIGGERED` and `COOLDOWN`. All three stages happen inside `TRIGGERED`.

I used `millis()` to time everything so I could still disarm it while the LEDs were flashing or the motor was running. Each time through `loop()`, the Arduino checks the serial port first, reads the sensor and then updates the outputs.

## Wiring

![Arduino Uno, PIR sensor, DFPlayer Mini, motor and LED strip](docs/wiring.svg)

| Uno pin | What I connected |
| --- | --- |
| D2 | PIR output |
| D5 | Red LED strip through an IRLZ44N MOSFET |
| D6 | DC motor through a second IRLZ44N |
| D10 | DFPlayer TX to Arduino RX |
| D11 | Arduino TX through a 1 kΩ resistor to DFPlayer RX |
| D13 | Onboard status LED |

Each MOSFET gate has a 220 Ω series resistor and a 10 kΩ pull-down. The 1N4007 diode goes across the motor with the band facing positive. The speaker goes between SPK1 and SPK2 on the DFPlayer Mini.

The 5 V and 9 V supplies share a ground. Keep the positive rails separate. The strip I used was rated for 12 V, so it might be dim or stay off at 9 V.

## If you want to try it

1. Install Arduino AVR Boards and DFRobotDFPlayerMini in the Arduino IDE. Open [alarm.ino](alarm/alarm.ino) and select Arduino Uno.
2. Set the PIR to H and turn the hold time down to the minimum.
3. For sound, put your own `0001.mp3`, `0002.mp3` and `0003.mp3` in the `/mp3/` folder on a FAT32 microSD card. I left the standalone MP3s out of the repo. If the DFPlayer doesn't initialize, the rest still runs.
4. Keep the motor and LED strip disconnected while you upload the sketch. Open Serial Monitor at 9600 baud.

Send `s` to check the status, `d` to disarm or `a` to arm it again. You get 10 seconds to leave after sending `a`.

## References

[Arduino Uno R3](https://docs.arduino.cc/hardware/uno-rev3/) · [DFPlayer Mini](https://wiki.dfrobot.com/dfr0299) · [Arduino motor control](https://docs.arduino.cc/learn/electronics/transistor-motor-control/)
