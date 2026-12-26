# Every IO we have, once the shield, the display and the submodule board are on

> Copied from team 32 on 5 December 2026. The board, shield, submodule board and backbone are the same for every team; pin allocations and protocol choices in it are team 32's, not ours.

Assembled 12 September 2026 from the PYNQ-Z2 user manual, the libpynq source, the bitstream
description, the assembly instructions photographs, and measurements on our own board with
`work/tools/io-map`. Where the sources disagree the board wins, and that happened twice.

## 1. The stack

Bottom to top: the PYNQ-Z2 sits on the submodule board; the TU/e safety shield presses onto
the PYNQ's two headers; the LCD plugs into the shield. A 40 way flat cable joins the shield to
the submodule board, and the submodule board carries the screw terminals, a breadboard, and the
black connector that goes to the backbone.

So a signal from the FPGA reaches our circuit through: Zynq pin, 200 ohm series resistor on the
PYNQ-Z2, shield protection circuit, flat cable, submodule board trace, screw terminal.

## 2. The Arduino header, which is what we actually get

26 pins to the PL. All of these come out on the submodule board's screw terminals, labelled
AR0 to AR6 with GND on one block and AR7 to AR13 on another; the silkscreen is legible in the
assembly instructions, printed pages 6 and 7.

| terminal | Zynq pin | terminal | Zynq pin |
|---|---|---|---|
| AR0 | T14 | AR7 | U17 |
| AR1 | U12 | AR8 | V17 |
| AR2 | U13 | AR9 | V18 |
| AR3 | V13 | AR10 | T16 |
| AR4 | V15 | AR11 | R17 |
| AR5 | T15 | AR12 | P18 |
| AR6 | R16 | AR13 | N17 |
| AR_SDA | P16 | AR_SCL | P15 |

Plus six analog inputs A0 to A5 (Y11, Y12, W11, V11, T5, U10). The manual says these go through
a divider so the XADC sees 0 to 1 V for 0 to 3.3 V in, and that they are "also connected
directly to the Zynq PL before the resistor divider circuit", so A0 to A5 can be digital IO as
well. AR0 to AR13 can additionally serve as differential analog inputs.

There is also a separate Arduino SPI header (AR_MISO W15, AR_SCK H15, AR_MOSI T12, AR_SS F16)
and AR_RST on PS_MIO12. Note these are **not** in libpynq's `pinmap.h`, so the switchbox cannot
route anything to them. They exist physically and are not usable from our C code.

## 3. The Raspberry Pi header, and what the display takes

26 pins, and this is where the LCD lives. Measured, not assumed: `tools/io-map` reads the
switchbox for all 64 pins, calls `display_init`, and reads them again.

    RBPI33  GPIO -> SPI1_MOSI
    RBPI35  GPIO -> SPI1_CLK
    RBPI36  GPIO -> SPI1_SS

and RBPI37, RBPI38 and RBPI40 stay GPIO, driven as the display's data/command, reset and
backlight lines. Six Raspberry Pi pins in total.

**The display costs us nothing on the Arduino header.** After `display_init` every one of AR0
to AR13, AR_SDA and AR_SCL still reads back as GPIO. The `/* AR_SDA */` and `/* AR13 */`
comments in `platform/lcdconfig.h` are wrong, or at least they are not the Arduino pins they
name; the constants next to them are `IO_RBPI33` and `IO_RBPI36`. I believed the comments at
first and wrote a whole argument on top of them. The board settled it.

Eight Pmod A pins are shared with the Raspberry Pi header, so Pmod A is not free real estate
either.

## 4. What the switchbox can put on a pin

Any of the 64 pins can take any of these, `switchbox_set_pin(pin, function)`:

| function | how many | note |
|---|---|---|
| GPIO | any | the power-on state of every pin |
| UART0 TX/RX, UART1 TX/RX | 2 UARTs | 9600 8N1, fixed in the bitstream |
| SPI0, SPI1 (CLK/MISO/MOSI/SS) | 2 | SPI1 is the display's |
| IIC0, IIC1 (SDA/SCL) | 2 | |
| PWM0 to PWM5 | **6, all working** | `switchbox.h` calls PWM2..PWM5 "not connected"; measured, and that comment is wrong |
| TIMER_G0, TIMER_G1 | 2 | G2 to G7 not connected |
| TIMER_IC0 to TIMER_IC7 | 8 | input capture |

Two things worth pulling out of that table.

**All six PWM outputs work**, and the header comment that says otherwise is wrong. `switchbox.h`
marks `SWB_PWM2` to `SWB_PWM5` "not connected", but `work/tools/playground pwm` drives each
channel onto AR1 at half duty and reads it back on AR0 through the loopback jumper: all six
show about 2015 high against 1985 low over 4000 samples, and the negative control with AR1
held low as plain GPIO reads 0 high against 4000 low, so the test can tell a dead channel from
a live one. Six cores are in the bitstream and six reach a pin. The motor board needs two, so
there are four spare, which is worth knowing before anyone designs around a shortage that does
not exist.

**Eight timer input captures exist and nobody is using them.** Input capture timestamps an edge
in hardware instead of in a polling loop. That is the heartbeat submodule's whole problem:
measuring the interval between LED pulses to 1 ms while Linux is doing other things. Worth a
look before the heartbeat seat writes a polling loop.

## 5. Electrical limits

From the PYNQ-Z2 manual, for the Arduino digital pins:

| | absolute min | recommended min | recommended max | absolute max |
|---|---|---|---|---|
| powered | -0.4 V | -0.2 V | 3.4 V | 3.75 V |
| **unpowered** | -0.4 V | N/A | N/A | **0.55 V** |

Two things follow.

The 200 ohm series resistor that the protocol's wired-AND calculation depends on is real, and
it is on the **PYNQ-Z2 itself**, not on the TU/e shield: "There are 200 Ohm series resistors
between the FPGA and the digital I/O pins to help provide protection against accidental short
circuits." So that half of the assumption is now sourced. The protection diode on the shield is
still not, and the shield's schematic is not published.

The second is a problem for requirement R5. The protocol says boards may be powered in any
order and one may reboot while the others run. But an **unpowered** Arduino pin has an absolute
maximum of 0.55 V, and design A idles the shared line at 3.3 V through the pull-ups. A board
that is off while the other three are running would sit with 3.3 V on AR0 through its 200 ohm
resistor, far above that limit. Protecting exactly this is what the safety shield is for, and
it is the reason the shield exists at all, but we do not have its schematic and we have not
measured it. Until we do, R5 is not demonstrated, it is hoped for. Add it to the first-lab
list: power one board down with the other three running and measure what its AR0 terminal
actually sits at.

Also: the board is **not 5 V tolerant**. Nothing on the backbone may present 5 V logic.

## 6. What we have allocated, and what is left

Ours by choice, not by constraint:

| pin | use | whose |
|---|---|---|
| AR0, AR1, AR2 | the three backbone nets, Bus 4, 5, 6, see `common/signals.h` | communication |
| AR6 | serial console on the decision board (UART1 TX), reserved | communication |
| AR3, AR5 | PWM0 and PWM1 | motor driver, in `hal_pynq.c` |
| RBPI33/35/36/37/38/40 | LCD | everyone, fixed by libpynq |

Free on the Arduino header: **AR4, AR7, AR8, AR9, AR10, AR11, AR12, AR13, AR_SDA, AR_SCL**,
and A0 to A5 for analog in. That is ten digital pins and six analog, per board, after the
display, the three backbone nets and the console are paid for.

That is plenty, and it kills an argument I made earlier: design C, an I2C backbone, is not
blocked by the display, because AR_SDA and AR_SCL are free. The reasons to reject C are the
electrical ones already in `protocol.md` section 7, no more and no less.

Since 21 September the protocol uses three dedicated lines with one driver each
(`protocol.md` section 5), so AR0 to AR2 are the same on every board and the diode and
pull-up of the shared-wire design are gone.

## 7. The submodule board, completely

From the official annotated diagram at
https://pynq.tue.nl/5ewc0/ryb_and_programming/submodule-and-protection-shield/, which is a
page neither the course PDFs nor the navigation guide point at. Every screw terminal on the
board:

| group | terminals | goes to |
|---|---|---|
| backbone bus | **Bus 4 to Bus 20**, 17 lines | the backbone connector |
| dedicated serial | **Rx Serial, Tx Serial, GND Serial** | the backbone connector |
| baby, motors | Motor A (+ -), Motor F (+ -) | the backbone connector |
| baby, sensors | HB1, HB2, HB3, Mic (- +) | the backbone connector |
| PYNQ digital | AR0 to AR13, SDA, SCL, GND | ribbon cable to the shield |
| PYNQ analog | A0 to A5 | ribbon cable to the shield |
| power | Power 1, Power 2, Power 3, each (+ -) | bench supply |
| jumpers | S7 Pynq positive, S8 Pynq negative, S9 Pynq negative to common ground | |

So the assumption `protocol.md` has been carrying since 6 September, "Bus 4 to Bus 20, Rx
Serial, Tx Serial and GND Serial on the backbone side, and AR0 to AR13, SDA, SCL, A0 to A5 and
GND on the PYNQ side", is exactly right. It is now sourced rather than assumed.

Photographs of our own boards, taken 17 September, are in `photos/`: the backbone with two
submodule boards and their PYNQs, the backbone's terminal blocks (Bus 10 down to Bus 4, GND, TX
and RX next to HB1 to HB3 and Mic; Bus 11* onwards on the next block; Power 1 to 3 as banana
jacks and the 12 V jack), and one submodule board's terminals (Serial RX, Serial TX, Serial GND
and Bus 4 to Bus 10 on one block, Bus 11 to Bus 20 on the next, AR0 to AR13, A0 to A5, SDA and
SCL, and the jumpers S7 to S9). The backbone's silkscreen says Backbone Interconnect Board V3.

Two things in that table are worth a second look.

**There are dedicated serial lines on the backbone.** Rx Serial, Tx Serial and GND Serial are
not general Bus lines, they are named for the job design A wants to do. Whether all four slots
share one Rx net and one Tx net, or whether Rx of one slot is wired to Tx of the next as a
chain, decides whether design A can use them directly instead of the wired-AND trick on a Bus
line. That is the single most valuable thing to measure in the first lab, and section 11 of
`protocol.md` already has the test.

**Seventeen Bus lines is a lot.** Design B wants three shared lines and worried about whether
three exist. If Bus 4 to Bus 20 are all shared between slots, that worry is gone.

## 7b. The backbone board itself

The same page carries a drawing of the backbone, and it does not match the submodule board.
Its terminals, left to right: Motor A (+ -), Motor F (+ -), **Bus 20 down to Bus 11**, the
12 V DC jack, Power 3, Power 2, Power 1 as red and black banana jacks, **Bus 10 down to
Bus 1**, Mic (+ -), HB1, HB2, HB3.

Two things there that nothing else says.

**The backbone has Bus 1, Bus 2 and Bus 3, and the submodule board does not break them out.**
The submodule starts at Bus 4. So three of the twenty bus lines are not reachable from a
submodule board at all, at least not through a screw terminal.

**Bus 11 to Bus 17 are printed with an asterisk**, as `Bus 11*`, `Bus 12*` and so on up to
`Bus 17*`. Bus 1 to 10 and Bus 18 to 20 have no asterisk. Nothing on the page, and nothing in
any course document, says what the asterisk means. It plainly means something, and the obvious
guesses, that those lines are already used by the cradle or that they are not carried to every
slot, both matter to us: they are seven of the seventeen lines we can reach. This is now a
specific question for tech support rather than a vague request for a pinout.

## 7c. The connectors themselves

**Submodule to shield: FC-40P.** Legible on the part in the assembly photographs. A 40 way
2x20 IDC box header on 2.54 mm pitch with the usual latches, and a 40 way flat cable. That is
the ribbon TU/e tells you must be plugged in or the PYNQ gets no power from the backbone.
40 ways is comfortably more than the 26 Arduino signals plus grounds and rails it carries.

**Submodule to backbone: not identified, and not published.** TU/e call it only "the large
serial connector". From the photographs it is a board-edge mounted connector with a metal shell
and a keyed slot, on a bracket, roughly 60 mm long. That is as far as a photograph gets us: no
part number, no pin count, no pinout, in any course document, on either 5EWC0 page, or anywhere
on pynq.tue.nl. I looked.

Counting what has to cross it gives a lower bound. Bus 4 to Bus 20 is 17, Rx, Tx and GND Serial
is 3, Motor A and Motor F are 4, Mic is 2, HB1 to HB3 is 3, and the 12 V rail and its return
are 2. That is 31 signals at minimum, so the connector is in the 30 to 50 way class. If the
backbone also carries Bus 1 to Bus 3 through to every slot, which its own silkscreen suggests,
it is more.

This matters more than it looks. We do not need the part number to write the protocol, but we
do need to know which of its ways are common to all four slots, and that is the same question
as the asterisk. Read the part number off the connector when the hardware arrives; it is
printed on most of them, as `FC-40P` was.

## 8. The protection shield, as far as it is published

From the same page, plus its annotated board drawing:

- **Diodes on the Arduino pins**: "the circuit uses a diode to reduce reverse voltage to ground
  when polarity is switched. This enables these pins safely for both input and output." The
  drawing shows one discrete per pin in a row under AR0 to AR13, SDA and SCL. So the Arduino
  pins stay bidirectional, which design A needs.
- **Buffer circuits on the analog pins**, three SOIC-8 parts, which make A0 to A5 **input
  only**. The page is explicit and it is a trap worth repeating to the motor seat: the
  switchbox will happily route an output to an analog pin, but "with the shield on, they only
  accept input to protect the Analog to Digital converter [...] Keep this in mind when trying
  to generate a PWM signal." So the two PWM outputs must go on AR pins, never on A0 to A5.
- General "overcurrent and voltage spike regulation".

No component values and no schematic anywhere. So the diode is real, its forward drop is not
known, and the wired-AND level calculation in `protocol.md` section 5 still needs a
measurement before anyone trusts it.

## 9. Power, which changes the R5 picture

To run from the backbone rather than USB: set the jumpers on **S7 and S8** on the submodule
board, move the PYNQ's own power jumper from **USB to REG**, switch the PYNQ on, and connect
the 12 V supply (physical cradle only). The ribbon cable must be connected or the PYNQ gets no
power from the backbone.

This softens the unpowered-pin hazard in section 5, though it does not remove it. All four
boards draw from the same backbone supply, so they normally come up and go down together,
rather than one sitting unpowered on a live bus. A board switched off at its own power switch,
or halfway through a reboot, still gets there. Measure it anyway.

## 10. Still unknown

Two things, and only two.

**Which lines are shared between the four slots.** We now know the names, Bus 4 to Bus 20 and
the three serial lines, and we know from the Main Document that "all connections are identical
for every sub-module board". What no document says is whether Bus 7 on slot 1 is the same
copper as Bus 7 on slot 2, or whether each slot has its own run to the baby. The name and the
count both point at shared, but a bus that is not shared would take design A with it, so it
gets measured before anything is built on it.

**The shield's component values.** The diodes exist and the buffers exist; what they are is not
published. Since the protocol moved to one driver per net (21 September) the diode drop enters
no calculation any more; it stays unknown and it no longer matters to us.

Everything else on this page is now sourced or measured.

## Sources

- Course PDFs in `project/docs/course/`, all ten, and the Navigation Guide which enumerates the
  whole package and lists no backbone or shield specification in it
- https://pynq.tue.nl/5ewc0/ryb_and_programming/submodule-and-protection-shield/
- https://pynq.tue.nl/5ewc0/ryb_and_programming/io/
- https://pynq.tue.nl/doc/pynqz2_user_manual_v1_0.pdf, sections 17 and 18
- libpynq 5EWC0-2023-v0.2.6 source: `platform/lcdconfig.h`, `library/pinmap.h`,
  `library/switchbox.h`, `library/display.c`
- `/boot/io0.2.0.hwh` on the board, and `work/tools/io-map` run on our own board

## 11. Handling, because it breaks the display

The shield and the LCD both come off the Raspberry Pi header, and the course page warns that
lifting either from the sides "may bend the Raspberry Pi Headers and potentially disable some
of them which is a common occurrance". The LCD is on exactly those pins, RBPI33 to RBPI40, so a
bent header is a dead display and there is no second set of pins to move it to. Lift from the
head and the back, never the sides.
